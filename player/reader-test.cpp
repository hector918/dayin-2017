// End-to-end UI state machine with simulated device children. No test switch
// is present in the release executable. Run in the isolated R23cases fixture.
#include "main.cpp"
#include <cassert>
#include <cstdio>
int wmain(int argc,wchar_t** argv){
    setbuf(stdout,nullptr);
    if(argc==2&&!wcscmp(argv[1],L"--no-window")){Sleep(60000);return 0;}
    if(argc==3){
        auto h=(HANDLE)(uintptr_t)_wcstoui64(argv[2],nullptr,10);
        if(!wcscmp(argv[1],L"--dayin-braille"))return brl::child(h);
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
            if(v->cue||v->phrase[0])return 0;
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
    {
        auto& clip=r.publication.clips.at(r.segment);
        auto old=clip;
        clip.text=L"测试文字";clip.alt=L"插图说明";
        clip.image=r.root+L"test.bmp";
        r.action(Braille);
        wchar_t value[128]{};
        GetWindowTextW(r.line,value,128);
        assert(std::wstring(value)==L"测试文字 图片：插图说明");
        if(daisy::plainFile(clip.image)){
            wait([&]{return r.picture.width>0;});
            puts("WIC bitmap OK");
        }
        clip=old;r.follow();assert(!r.picture.width);
        r.action(Braille);assert(!r.tactile);
        puts("current text and alt OK");
    }
    assert(!r.voiceCommand(L"播放竹笛"));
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
    r.action(Quieter);assert(r.playback.gain==90&&r.playback.view->gain==90);
    r.action(Louder);assert(r.playback.gain==100);
    r.action(Faster);assert(r.playback.halves==3);
    r.action(Normal);assert(r.playback.halves==2);
    wait([&]{return r.canSeek();});
    r.playPause();auto base=r.pausedAt;r.jump(-5);assert(!r.playback.process);
    r.jump(5);assert(r.pausedAt==base);r.playPause();
    for(int i=1;i<=5;++i){r.action(AddMark);assert(r.markSlot==i);}
    for(int i=1;i<=5;++i){
        assert(r.shortcut('0'+i)==r.shortcut(VK_NUMPAD0+i));
        r.action(r.shortcut('0'+i));assert(r.playback.process&&r.markSlot==i);
    }
    assert(r.shortcut('D')==AddMark&&r.shortcut('L')==PickDisc);
    assert(r.shortcut(VK_LEFT)==Rewind&&r.shortcut(VK_RIGHT)==Forward);
    puts("volume, rate, pause seek, five bookmarks OK");
    auto frame=r.playback.position;
    r.interrupted={r.current,r.segment,true,frame};r.playback.reset();
    r.search(L"暂停！");assert(!r.playback.process&&r.pausedAt==frame);
    r.search(L"继续");assert(r.playback.view&&r.playback.view->begin==frame);
    assert(!r.voiceCommand(L"播放笛子"));
    r.search(L"下一首");active(L"练习");r.search(L"上一首");active(L"笛子");
    r.search(L"开始");assert(r.playback.process);
    r.search(L"播放");assert(r.playback.process);
    puts("six spoken actions OK");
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
    for(int i=0;i<(GetEnvironmentVariableW(L"DAYIN_QUICK",nullptr,0)?1:100);i++){
        r.search(L"笛子");r.stop();r.search(L"雷声");
        active(L"雷声");r.stop();
    }
    puts("cancel/replace cycles OK");
    r.playPause();wait([&]{return r.canSeek();});
    r.playPause();r.jump(-5);assert(r.paused&&r.pausedAt==0&&r.canSeek());
    r.jump(5);assert(!r.playback.process&&r.pausedAt==220500);
    r.stop();r.queueText(L"第一句\n第二句\n第三句",CueWelcome);
    assert(r.sequencing&&r.phrases.size()==2&&r.prompt.view&&std::wstring(r.prompt.view->phrase)==L"第一句");
    wait([&]{return !r.sequencing;});
    r.search(L"我想听第一期");assert(r.sequencing&&!r.phrases.empty()&&r.phrases[0].find(L"乐器")!=std::wstring::npos);
    r.stop();assert(r.phrases.empty()&&!r.pendingBook);
    assert(r.index&&r.index->find(L"搜索曲目笛").row==0);
    puts("zero frame pause, spoken directory, queue and cancellation OK");
    if(daisy::plainFile(r.root+L"sample\\ncc.html")){
        if(daisy::plainFile(r.root+L"sample\\conflict\\ncc.html")){
            daisy::Issues reports;
            auto bad=daisy::load(r.root+L"sample\\conflict\\ncc.html",nullptr,&reports);
            assert(reports.total>=2&&bad.clips.size()==3);
            assert(bad.clips[0].begin==44100&&!bad.clips[0].end);
            for(auto& part:bad.clips)assert(!part.end||part.end>part.begin);
            puts("Conflicting shared boundaries never invert range OK");
        }
        auto demo=daisy::load(r.root+L"sample\\ncc.html");
        auto& c=demo.clips;
        assert(c.size()==7&&c[0].par&&c[0].par!=c[1].par&&c[1].par==c[2].par);
        assert(c[0].end==44100&&c[1].begin==44100&&c[2].begin==88200);
        assert(!c[5].file.empty()&&c[6].file==c[5].file&&c[6].sharedWith==5);
        assert(c[6].text==L"five"&&c[5].text==L"four"&&!daisy::contiguous(c[5],c[6]));
        daisy::studentView(demo);assert(demo.entries.size()==3);
        r.install(demo,0);
        auto finish=[&]{
            assert(r.playback.process&&TerminateProcess(r.playback.process.get(),0));
            assert(WaitForSingleObject(r.playback.process.get(),2000)==WAIT_OBJECT_0);
            r.tick();
        };
        r.select(0,false,3);r.greeting.clear();r.prompts=true;r.welcomePending=true;
        finish();assert(r.segment==4&&r.welcomePending);
        finish();assert(!r.welcomePending&&r.prompt.view&&r.prompt.view->cue==CueWelcome);
        r.select(0);r.pendingSection=1;r.pendingPart=5;r.paragraph(1);
        assert(r.current==2&&r.segment==6&&r.playback.view->begin==0);
        r.select(1,true);r.continuous=true;finish();assert(!r.playback.process);
        r.action(Next);assert(r.segment==6&&r.playback.view->begin==0);
        r.select(0);
        auto& parts=r.publication.clips;
        auto backup=parts[0];
        parts[0].end=0;parts[1].begin=0;
        r.select(0,true,1);assert(r.rangeStart()==1);
        parts[0]=backup;parts[1].begin=44100;
        assert(r.rangeStart()==0);
        r.select(0);
        puts("Shared audio title, pending navigation and multi-file welcome OK");
        r.paragraph(-1);assert(r.segment==0);
        r.paragraph(1);assert(r.segment==5);
        r.paragraph(1);assert(r.segment==6);
        r.continuous=false;r.paragraph(1);assert(r.segment==6);
        r.continuous=true;r.paragraph(1);assert(r.segment==0);
        r.paragraph(1);assert(r.segment==5);
        r.action(Previous);assert(r.segment==3);
        r.paragraph(1);r.paragraph(-1);assert(r.segment==0);
        r.action(Next);assert(r.segment==1&&r.runEnd==3);
        assert(r.ranges[1].cpMin==r.ranges[2].cpMin);
        r.action(Next);assert(r.segment==3&&r.runEnd==4);
        r.action(Previous);assert(r.segment==1);
        std::vector<char> bm(15464);
        memcpy(bm.data()+20,"ncc.html",9);memcpy(bm.data()+1045,"001.smil#tcp2",14);memcpy(bm.data()+2070,"dtb2",5);
        assert(r.importRecords(bm)==1&&r.importRecords(bm)==0);
        r.action(ReadMark);assert(r.segment==1);
        puts("NCC sentence, paragraph and legacy mark OK");
    }
    r.stop();
    brl::Display cells;cells.width=20;cells.cells.assign(41,1);
    assert(!cells.key(42)&&cells.key(45)&&cells.key(45)&&!cells.key(45));
    assert(cells.page()[0]==1&&!cells.page()[1]&&cells.key(1)&&cells.page(192)[0]==193);
    assert(cells.key(42)&&cells.offset==20&&brl::ascii(0xf8f5)==0);
    if(daisy::plainFile(r.root+L"braille\\liblouis.dll")){
        auto check=[&](int width,int first,int second){
            wchar_t s[64]{};GetWindowTextW(r.line,s,64);
            return int(wcslen(s))==width&&s[0]==0x2800+first&&s[1]==0x2800+second;
        };
        r.setDisplay(20);r.sendText(L"中国乐器");
        wait([&]{return check(20,12,50);});
        if(daisy::plainFile(r.pluginHost())){
            auto v=r.display.view.get();
            BYTE expected[]={12,50,27,21,0,62,5,10};
            printf("original=%d registered=%lu cells=%lu\n",r.originalActive,v?v->plugins:0,v?v->total:0);
            assert(r.originalActive&&v&&v->plugins==255&&v->total==8&&std::equal(expected,expected+8,v->page));
            puts("Mini Core: 8 plugins and original Chinese dots OK");
            TerminateProcess(r.display.process.get(),5);
            wait([&]{return !r.originalActive&&r.display.view&&r.display.view->total&&check(20,12,50);});
            puts("Child crash: Liblouis fallback OK");
        }
        puts("Chinese Common Braille and simulated 20-cell display OK");
        r.display.set(std::wstring(20,L'A')+L"B",true);wait([&]{return check(20,1,1);});
        r.action(DotNext);wait([&]{return check(20,3,0);});
        r.action(DotPrev);wait([&]{return check(20,1,1);});
        r.display.set(L"");wait([&]{return check(20,0,0);});
        r.sendText(L"盲文备用测试");
        InterlockedExchange(&r.display.view->error,1);r.accessibleTick();
        wchar_t fallback[64]{};GetWindowTextW(r.line,fallback,64);
        assert(r.displayMode==2&&r.pref(L"Display",0)==20&&std::wstring(fallback)==L"盲文备用测试");
        puts("Translation error preserves preferred mode and text OK");
        if(GetEnvironmentVariableW(L"DAYIN_MOCK_DISPLAY",nullptr,0)){
            r.setDisplay(1);r.display.set(std::wstring(40,L'A')+L"B",true);
            wait([&]{return check(40,3,0);});
            puts("40-cell mock driver output and hardware page key OK");
            r.display.close();
            STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
            wchar_t exe[MAX_PATH]{};GetModuleFileNameW(nullptr,exe,MAX_PATH);
            std::wstring cmd=L"\""+std::wstring(exe)+L"\" --no-window";
            assert(CreateProcessW(exe,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi));
            CloseHandle(pi.hThread);r.watchLegacy(pi.hProcess);
            r.monitorLegacy(r.legacyDeadline);
            assert(r.legacyClosing);
            r.monitorLegacy(r.legacyDeadline);
            assert(WaitForSingleObject(r.legacyProcess.get(),2000)==WAIT_OBJECT_0);
            r.legacyCheck=0;r.accessibleTick();
            wait([&]{return !r.legacyProcess&&r.display.view&&r.display.view->ready;});
            assert(r.displayMode==1&&r.pref(L"Display",0)==1);
            puts("Legacy startup timeout, return and driver reconnect OK");
        }
        r.setDisplay(0);
    }
    DestroyWindow(w);app.reset();OleUninitialize();
    RegDeleteKeyW(HKEY_CURRENT_USER,L"Software\\Dayin\\ReaderTest");
    return 0;
}
