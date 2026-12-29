#pragma once
#include "device.hpp"
#include "sound.hpp"

// Separate device lifetime from the UI. Even a driver stuck during waveOutClose
// cannot block the window thread. No named IPC or temporary audio files.
struct OutputRequest {
    wchar_t path[MAX_PATH];
    ULONGLONG begin,end;
    alignas(8) volatile LONG64 position,limit;
    volatile LONG ready,halves,gain;
};
struct OutputUnmap {void operator()(OutputRequest* q) const {UnmapViewOfFile(q);}};
using OutputView=std::unique_ptr<OutputRequest,OutputUnmap>;
enum class OutputState {Idle,Opening,Running,Complete,FileError,DeviceError,Stalled};
inline int outputChild(HANDLE handle){
    SetErrorMode(SEM_NOGPFAULTERRORBOX|SEM_FAILCRITICALERRORS);
    OutputView v(static_cast<OutputRequest*>(MapViewOfFile(handle,FILE_MAP_WRITE,0,0,sizeof(OutputRequest))));
    if(!v||!v->path[0]||v->path[MAX_PATH-1])return 2;
    auto sound=std::make_unique<Sound>();
    sound->halves=InterlockedCompareExchange(&v->halves,0,0);
    sound->gain=InterlockedCompareExchange(&v->gain,0,0);
    auto rc=sound->range(v->path,v->begin,v->end);
    if(rc!=Sound::Ok)return rc==Sound::Missing?2:3;
    InterlockedExchange64(&v->limit,sound->duration);
    InterlockedExchange(&v->ready,1);
    while(!sound->finished){
        sound->halves=InterlockedCompareExchange(&v->halves,0,0);
        sound->gain=InterlockedCompareExchange(&v->gain,0,0);
        InterlockedExchange64(&v->position,sound->position.load());
        Sleep(20);
    }
    InterlockedExchange64(&v->position,sound->position.load());
    bool bad=sound->bad;
    sound->close();
    return bad?2:0;
}
struct Output:DeviceProcess<OutputRequest> {
    int halves=2,gain=100;
    void volume(int delta){
        gain=std::clamp(gain+delta,10,100);
        if(view)InterlockedExchange(&view->gain,gain);
    }
    void speed(int delta){
        halves=std::clamp(halves+delta,2,4);
        if(view)InterlockedExchange(&view->halves,halves);
    }
    ULONGLONG position=0,lastAdvance=0,limit=0;
    bool start(const std::wstring& path,ULONGLONG begin,ULONGLONG end){
        reset();
        if(path.empty()||path.size()>=MAX_PATH)return false;
        if(!spawn(L"--dayin-output",[&](OutputRequest& r){
            std::copy(path.begin(),path.end(),r.path);
            r.begin=begin;r.end=end;r.position=begin;r.halves=halves;r.gain=gain;
        }))return false;
        limit=end;position=begin;lastAdvance=launched;
        return true;
    }
    OutputState poll(ULONGLONG now){
        if(!process)return OutputState::Idle;
        auto wait=WaitForSingleObject(process.get(),0);
        limit=InterlockedCompareExchange64(&view->limit,0,0);
        auto pos=ULONGLONG(InterlockedCompareExchange64(&view->position,0,0));
        if(pos!=position){position=pos;lastAdvance=now;}
        if(wait==WAIT_TIMEOUT){
            bool ready=InterlockedCompareExchange(&view->ready,0,0)!=0;
            if(now-lastAdvance<(ready?3500ULL:15000ULL))
                return ready?OutputState::Running:OutputState::Opening;
            reset();return OutputState::Stalled;
        }
        DWORD code=3;
        if(wait==WAIT_OBJECT_0)GetExitCodeProcess(process.get(),&code);
        reset();
        return code==0?OutputState::Complete:code==2?OutputState::FileError:OutputState::DeviceError;
    }
};
struct Reconnect {
    unsigned attempts=0;
    ULONGLONG due=0;
    void clear(){attempts=0;due=0;}
    bool schedule(ULONGLONG now){
        static constexpr unsigned delay[]={1000,3000,6000};
        if(attempts>=std::size(delay))return false;
        due=now+delay[attempts++];return true;
    }
    bool retry(ULONGLONG now){
        if(!due||now<due)return false;
        due=0;return true;
    }
};
