// End-to-end UI state machine with simulated device children. No test switch
// is present in the release executable. Run in the isolated R23cases fixture.
#include "main.cpp"
#include <cassert>
#include <cstdio>
int wmain(int argc,wchar_t** argv){
    setbuf(stdout,nullptr);
    if(argc==3){
        auto h=(HANDLE)(uintptr_t)_wcstoui64(argv[2],nullptr,10);
        if(!wcscmp(argv[1],L"--dayin-output")){
            OutputView v(static_cast<OutputRequest*>(MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(OutputRequest))));
            if(!v)return 2;
            InterlockedExchange64(&v->limit,441000);
            InterlockedExchange(&v->ready,1);
            InterlockedExchange64(&v->position,v->begin+22050);
            Sleep(20000);return 0;
        }
        if(!wcscmp(argv[1],L"--dayin-device")){
            DeviceRequest* v=(DeviceRequest*)MapViewOfFile(h,FILE_MAP_WRITE,0,0,sizeof(DeviceRequest));
            if(!v)return 3;
            if(v->cue==CueSlow){Sleep(30000);return 0;}
            if(v->cue)return 0;
            int mode=GetEnvironmentVariableW(L"DAYIN_STALL_TEST",nullptr,0);
            if(mode){Sleep(30000);return 3;}
            if(GetEnvironmentVariableW(L"DAYIN_SHORT_TEST",nullptr,0)){v->count=500;return 0;}
            if(GetEnvironmentVariableW(L"DAYIN_ASR_TEST",nullptr,0)){v->count=8000;return 0;}
            return 3;
        }
    }
    SetEnvironmentVariableW(L"DAYIN_UI_TEST",L"1");
    RegDeleteKeyW(HKEY_CURRENT_USER,L"Software\\Dayin\\ReaderTest");
    OleInitialize(nullptr);
    INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_TREEVIEW_CLASSES|ICC_BAR_CLASSES};
    InitCommonControlsEx(&ic);
    app=std::make_unique<Reader>();
    WNDCLASSW wc{};wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=dispatch;wc.lpszClassName=L"ReaderFixture";
    assert(RegisterClassW(&wc));
    HWND w=CreateWindowW(wc.lpszClassName,L"Test",WS_OVERLAPPEDWINDOW,0,0,900,600,nullptr,nullptr,wc.hInstance,nullptr);
    assert(w);
    Reader& r=*app;
    auto wait=[&](auto ready){
        auto due=GetTickCount64()+8000;
        while(!ready()&&GetTickCount64()<due){Sleep(15);r.tick();}
        assert(ready());
    };
    auto active=[&](const wchar_t* title){
        wait([&]{return r.dynamic()&&r.publication.entries[r.current].key==title&&r.playback.process&&r.playback.position>0;});
    };
    auto tap=[&](int key){r.key(key,true,false);r.key(key,false,false);};
    active(L"笛子");assert(r.paths.size()==4);
    auto pauseFrame=r.playback.position;
    r.playPause();assert(!r.playback.process&&r.pausedAt==pauseFrame);
    r.playPause();assert(r.playback.view&&r.playback.view->begin==pauseFrame);
    active(L"笛子");
    wait([&]{return r.canSeek();});
    r.slider=CreateWindowW(TRACKBAR_CLASSW,L"",WS_CHILD,0,0,200,20,w,nullptr,nullptr,nullptr);
    SendMessageW(r.slider,TBM_SETRANGE,TRUE,MAKELONG(0,1000));
    SendMessageW(r.slider,TBM_SETPOS,TRUE,500);r.seek(TB_THUMBPOSITION);
    assert(r.playback.view&&r.playback.view->begin==220499);
    puts("pause, resume and seek OK");
    tap(VK_RIGHT);active(L"练习");
    tap(VK_RIGHT);active(L"雷声");
    tap(VK_LEFT);active(L"练习");assert(r.publication.source.find(L"第一期")!=std::wstring::npos);
    puts("broken issue skipped both ways");
    assert(r.save());
    r.request(Reader::Startup);active(L"练习");
    assert(r.playing&&r.pendingSection<0&&wcsstr(r.playback.view->path,L"练习"));
    puts("loose resume starts saved track, no first-track announcement");
    assert(r.worker.active==Recognition::None);
    auto activeProcess=r.playback.process.get();
    tap(VK_SPACE);
    assert(!r.mic.process&&r.playback.process.get()==activeProcess);
    puts("core edition: no microphone access or interruption");
    // The fixture contains deliberately invalid, nonempty engine files.
    r.worker.init(L"stub\\");
    assert(r.worker.active==Recognition::Base);
    auto checkResume=[&]{
        auto frame=r.playback.position;
        tap(VK_SPACE);
        wait([&]{return r.playback.view&&r.playback.view->begin==frame&&r.playback.position>frame;});
    };
    checkResume();puts("no microphone: resumed at saved frame");
    SetEnvironmentVariableW(L"DAYIN_STALL_TEST",L"1");
    checkResume();puts("hung microphone: killed and resumed");
    SetEnvironmentVariableW(L"DAYIN_STALL_TEST",nullptr);
    for(auto flag:{L"DAYIN_SHORT_TEST",L"DAYIN_ASR_TEST"}){
        SetEnvironmentVariableW(flag,L"1");checkResume();SetEnvironmentVariableW(flag,nullptr);
    }
    puts("short input and absent ASR worker resumed");
    auto paused=r.playback.position;
    r.interrupted={r.current,r.segment,true,paused};r.playback.reset();
    r.search(L"练习");
    wait([&]{return r.playback.view&&r.playback.view->begin==paused;});
    puts("ambiguous match resumed");
    r.cue(CueSlow,true);Sleep(100);assert(r.prompt.process);
    assert(r.prompt.poll(r.prompt.launched+20001)==Device::Failed);r.prompt.reset();
    puts("hung prompt deadline OK");
    r.stop();r.search(L"练习");
    wait([&]{return !r.lookup.busy();});
    assert(!r.playback.process&&r.index&&r.index->find(L"练习").book==-2);
    r.search(L"第三期练习");active(L"练习");
    assert(r.publication.source.find(L"第三期")!=std::wstring::npos);
    r.stop();r.search(L"我想听笛子");active(L"笛子");
    r.stop();r.search(L"天气");active(L"雷声");
    puts("name, qualified duplicate, cross-book and folder search OK");
    r.stop();
    for(int i=0;i<100;i++){
        r.search(L"笛子");r.stop();r.search(L"雷声");
        active(L"雷声");r.stop();
    }
    puts("100 cancel/replace cycles OK");
    DestroyWindow(w);app.reset();OleUninitialize();
    RegDeleteKeyW(HKEY_CURRENT_USER,L"Software\\Dayin\\ReaderTest");
    return 0;
}
