#pragma once
#include "worker.hpp"
#include "sound.hpp"
#include "voices.h"
#include <cstring>
#include <sapi.h>
#include <sphelper.h>

// The parent owns the job. Closing it also aborts a wedged WinMM call.
// Each child receives one anonymous mapping, never a file containing voice data.
template<class Request> struct DeviceProcess {
    struct UnmapView { void operator()(Request* p) const {UnmapViewOfFile(p);} };
    Handle job,map,process;
    std::unique_ptr<Request,UnmapView> view;
    ULONGLONG launched=0;
    void reset(){job.reset();process.reset();view.reset();map.reset();}
    template<class Init> bool spawn(const wchar_t* mode,Init init,const std::wstring& executable={}){
        reset();
        wchar_t path[MAX_PATH]{};
        DWORD n=GetModuleFileNameW(nullptr,path,MAX_PATH);
        if(!n||n>=MAX_PATH)return false;
        Handle group(CreateJobObjectW(nullptr,nullptr));
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if(!group||!SetInformationJobObject(group.get(),JobObjectExtendedLimitInformation,&limits,sizeof(limits)))return false;
        SECURITY_ATTRIBUTES attr{sizeof(attr),nullptr,TRUE};
        Handle shared(CreateFileMappingW(INVALID_HANDLE_VALUE,&attr,PAGE_READWRITE,0,sizeof(Request),nullptr));
        if(!shared)return false;
        decltype(view) v(static_cast<Request*>(MapViewOfFile(shared.get(),FILE_MAP_WRITE,0,0,sizeof(Request))));
        if(!v)return false;
        init(*v);
        auto program=executable.empty()?path:executable.c_str();
        std::wstring cmd=L"\""+std::wstring(program)+L"\" "+mode+L" "+std::to_wstring(reinterpret_cast<uintptr_t>(shared.get()));
        STARTUPINFOW si{};si.cb=sizeof(si);
        PROCESS_INFORMATION pi{};
        if(!CreateProcessW(program,cmd.data(),nullptr,nullptr,TRUE,CREATE_SUSPENDED|CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi))return false;
        Handle child(pi.hProcess),thread(pi.hThread);
        SetHandleInformation(shared.get(),HANDLE_FLAG_INHERIT,0);
        if(!AssignProcessToJobObject(group.get(),child.get())||ResumeThread(thread.get())==DWORD(-1)){
            TerminateProcess(child.get(),1);return false;
        }
        launched=GetTickCount64();
        process=std::move(child);job=std::move(group);map=std::move(shared);view=std::move(v);
        return true;
    }
};
struct DeviceRequest {
    volatile LONG release,ready;
    int cue;
    wchar_t phrase[1024];
    int rate,volume;
    bool tactile,fallbackUsed;
    DWORD count;
    int16_t pcm[MIC_LIMIT];
};
// SAPI runs only in a disposable process. Never interpret book titles as SSML.
inline bool speakLocal(const DeviceRequest& r){
    if(!r.phrase[0]||r.phrase[1023])return false;
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return false;
    ISpVoice* voice=nullptr;
    IEnumSpObjectTokens* all=nullptr;
    ISpObjectToken* token=nullptr;
    bool ok=false;
    if(SUCCEEDED(CoCreateInstance(CLSID_SpVoice,nullptr,CLSCTX_INPROC_SERVER,IID_ISpVoice,(void**)&voice))&&
       SUCCEEDED(SpEnumTokens(SPCAT_VOICES,L"Language=804",nullptr,&all))&&all&&
       all->Next(1,&token,nullptr)==S_OK&&SUCCEEDED(voice->SetVoice(token))){
        voice->SetRate(std::clamp(r.rate,-8,8));
        voice->SetVolume(USHORT(std::clamp(r.volume,1,100)));
        ok=SUCCEEDED(voice->Speak(r.phrase,SPF_IS_NOT_XML,nullptr));
    }
    if(token)token->Release();
    if(all)all->Release();
    if(voice)voice->Release();
    CoUninitialize();return ok;
}
inline int deviceChild(HANDLE handle){
    SetErrorMode(SEM_NOGPFAULTERRORBOX|SEM_FAILCRITICALERRORS);
    std::unique_ptr<DeviceRequest,DeviceProcess<DeviceRequest>::UnmapView>
        v(static_cast<DeviceRequest*>(MapViewOfFile(handle,FILE_MAP_WRITE,0,0,sizeof(DeviceRequest))));
    if(!v)return 2;
    if(v->tactile){
        wchar_t exe[MAX_PATH]{};
        auto n=GetModuleFileNameW(nullptr,exe,MAX_PATH);
        if(!n||n>=MAX_PATH||!v->phrase[0]||v->phrase[1023])return 2;
        auto file=std::wstring(exe).substr(0,std::wstring(exe).find_last_of(L"\\")+1)+L"nvdaControllerClient32.dll";
        auto client=LoadLibraryExW(file.c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
        if(!client)return 2;
        using Message=LONG(WINAPI*)(const wchar_t*);
        Message send=nullptr;
        auto proc=GetProcAddress(client,"nvdaController_brailleMessage");
        static_assert(sizeof(send)==sizeof(proc));
        std::memcpy(&send,&proc,sizeof send);
        bool ok=send&&send(v->phrase)==0;
        FreeLibrary(client);return ok?0:2;
    }
    if(v->phrase[0]&&speakLocal(*v))return 0;
    if(v->phrase[0]&&!v->cue)return 2;
    if(v->cue){
        v->fallbackUsed=v->phrase[0]!=0;
        if(v->cue<CueHelp||v->cue>CueNoVoice)return 2;
        return PlaySoundW(MAKEINTRESOURCEW(v->cue),GetModuleHandleW(nullptr),SND_RESOURCE|SND_SYNC|SND_NODEFAULT)?0:2;
    }
    auto mic=std::make_unique<Sound>();
    if(!mic->record())return 3;
    InterlockedExchange(&v->ready,1);
    auto start=GetTickCount64();
    while(!mic->finished&&!InterlockedCompareExchange(&v->release,0,0)&&GetTickCount64()-start<8000)Sleep(8);
    mic->close();
    v->count=DWORD(mic->used);
    std::copy_n(mic->samples.data(),mic->used,v->pcm);
    mic->wipe();
    return 0;
}
struct Device:DeviceProcess<DeviceRequest>{
    ULONGLONG released=0;
    bool signalled=false;
    bool start(int id=0){
        released=0;signalled=false;
        return spawn(L"--dayin-device",[id](DeviceRequest& r){r.cue=id;});
    }
    bool speak(const std::wstring& text,int rate,int volume,int fallback){
        return spawn(L"--dayin-device",[&](DeviceRequest& r){
            r.cue=fallback;r.rate=rate;r.volume=volume;
            std::copy_n(text.data(),std::min<size_t>(1023,text.size()),r.phrase);
        });
    }
    bool braille(const std::wstring& text){
        return spawn(L"--dayin-device",[&](DeviceRequest& r){
            r.tactile=true;
            std::copy_n(text.data(),std::min<size_t>(1023,text.size()),r.phrase);
        });
    }
    void finish(){
        if(view&&!released){released=GetTickCount64();InterlockedExchange(&view->release,1);}
    }
    enum State{Idle,Busy,Ready,Done,Failed};
    State poll(ULONGLONG now){
        if(!process)return Idle;
        DWORD wait=WaitForSingleObject(process.get(),0),code=1;
        if(wait==WAIT_OBJECT_0&&GetExitCodeProcess(process.get(),&code)&&!code)return Done;
        if(wait!=WAIT_TIMEOUT)return Failed;
        if(view->tactile)return now-launched>=3000?Failed:Busy;
        if(view->phrase[0])return now-launched>=90000?Failed:Busy;
        if(view->cue)return now-launched>=20000?Failed:Busy;
        if((released&&now-released>=1800)||now-launched>=11000)return Failed;
        if(!signalled&&InterlockedCompareExchange(&view->ready,0,0)){signalled=true;return Ready;}
        if(!signalled&&now-launched>=3000)return Failed;
        return Busy;
    }
};
