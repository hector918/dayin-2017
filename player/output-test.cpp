#define _WIN32_WINNT 0x0601
#define NOMINMAX
#include "output.hpp"
#include <cstdio>
#include <cassert>
int wmain(int argc,wchar_t** argv){
    setbuf(stdout,nullptr);
    if(argc==3&&std::wstring(argv[1])==L"--dayin-output"){
        HANDLE handle=(HANDLE)(uintptr_t)_wcstoui64(argv[2],nullptr,10);
        OutputView v((OutputRequest*)MapViewOfFile(handle,FILE_MAP_WRITE,0,0,sizeof(OutputRequest)));
        if(!v)return 4;
        if(std::wstring(v->path)==L"stall"){
            InterlockedExchange64(&v->position,44100);
            InterlockedExchange(&v->ready,1);
            Sleep(25000);return 3;
        }
        if(std::wstring(v->path)==L"next"){
            if(v->begin!=44100)return 2;
            InterlockedExchange64(&v->position,88200);
            return 0;
        }
        return outputChild(handle);
    }
    Output out;
    auto run=[&](const wchar_t* path,ULONGLONG begin,ULONGLONG end){
        assert(out.start(path,begin,end));auto start=GetTickCount64();
        for(;;){
            Sleep(25);
            auto state=out.poll(GetTickCount64());
            if(state!=OutputState::Opening&&state!=OutputState::Running){
                printf("result=%d frame=%llu time=%llu ms\n",int(state),out.position,GetTickCount64()-start);
                return state;
            }
        }
    };
    assert(run(L"stall",0,88200)==OutputState::Stalled);
    assert(!out.process&&out.position==44100);
    assert(run(L"next",out.position,88200)==OutputState::Complete&&out.position==88200);
    assert(run(L"absent.wav",0,0)==OutputState::FileError);
    Reconnect r;
    assert(r.schedule(0)&&!r.retry(999)&&r.retry(1000));
    assert(r.schedule(1000)&&!r.retry(3999)&&r.retry(4000));
    assert(r.schedule(4000)&&!r.retry(9999)&&r.retry(10000));
    assert(!r.schedule(10000));r.clear();assert(!r.retry(20000));
    auto state=run(L"voice.wav",0,44100);
    assert(state==(argc==2?OutputState::Complete:OutputState::DeviceError));
    if(argc==2)assert(out.position==44100);
    puts("OK");
    return 0;
}
