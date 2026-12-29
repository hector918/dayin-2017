#pragma once
#include "../prototype/native/message.h"
#include <windows.h>
#include <string>
#include <memory>
#include <array>
#include <algorithm>

struct Close { void operator()(void* h) const { CloseHandle(h); } };
struct Unmap { void operator()(DayinMessage* p) const {UnmapViewOfFile(p);} };
using Handle=std::unique_ptr<void,Close>;
struct Worker {
    Handle job,map,process;
    std::unique_ptr<DayinMessage,Unmap> message;
    ULONGLONG started=0;
    DWORD deadline=15000;
    DWORD lastCode=0;
    void cancel() {
        job.reset();  // KILL_ON_JOB_CLOSE, including when the host exits.
        process.reset();
        message.reset();
        map.reset();
    }
    bool launch(const std::wstring& exe,const int16_t* pcm,size_t count,
                unsigned capMiB,DWORD limit=15000) {
        cancel();
        if(!pcm || count<1360 || count>MIC_LIMIT)return false;
        Handle group(CreateJobObjectW(nullptr,nullptr));
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE|
            JOB_OBJECT_LIMIT_PROCESS_MEMORY|JOB_OBJECT_LIMIT_ACTIVE_PROCESS;
        limits.BasicLimitInformation.ActiveProcessLimit=1;
        limits.ProcessMemoryLimit=size_t(capMiB)*1024*1024;
        if(!group||!SetInformationJobObject(group.get(),JobObjectExtendedLimitInformation,&limits,sizeof(limits)))return false;
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        Handle mem(CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(DayinMessage),nullptr));
        if(!mem)return false;
        std::unique_ptr<DayinMessage,Unmap> view(static_cast<DayinMessage*>(MapViewOfFile(mem.get(),FILE_MAP_WRITE,0,0,sizeof(DayinMessage))));
        if(!view)return false;
        view->count=static_cast<uint32_t>(count);
        std::copy_n(pcm,count,view->pcm);
        std::wstring line=L"\""+exe+L"\" --mapping "+std::to_wstring(reinterpret_cast<uintptr_t>(mem.get()));
        STARTUPINFOW si{};si.cb=sizeof(si);
        PROCESS_INFORMATION pi{};
        if(!CreateProcessW(exe.c_str(),line.data(),nullptr,nullptr,TRUE,CREATE_SUSPENDED|CREATE_NO_WINDOW,
                           nullptr,nullptr,&si,&pi))return false;
        Handle child(pi.hProcess),thread(pi.hThread);
        SetHandleInformation(mem.get(),HANDLE_FLAG_INHERIT,0);
        if(!AssignProcessToJobObject(group.get(),child.get())||ResumeThread(thread.get())==DWORD(-1)){
            TerminateProcess(child.get(),1);
            return false;
        }
        started=GetTickCount64(); deadline=limit;
        map=std::move(mem);message=std::move(view);process=std::move(child);job=std::move(group);
        return true;
    }
    enum State {Idle,Running,Failed,Timeout,Done};
    State poll(std::wstring& text){
        if(!process)return Idle;
        DWORD status=WaitForSingleObject(process.get(),0),code=0;
        if(status==WAIT_TIMEOUT && GetTickCount64()-started<deadline)return Running;
        lastCode=0;
        State result=status==WAIT_TIMEOUT?Timeout:Failed;
        if(status==WAIT_OBJECT_0 && GetExitCodeProcess(process.get(),&code)&&code==0){
            auto& data=message->result;
            auto len=std::find(std::begin(data),std::end(data),'\0')-data;
            if(len<static_cast<ptrdiff_t>(sizeof(data))){
                std::array<wchar_t,2048> temp{};
                int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data,int(len),temp.data(),int(temp.size()));
                if(n>0||len==0){text.assign(temp.data(),n);result=Done;}
            }
        }
        cancel();
        lastCode=code;
        return result;
    }
};
