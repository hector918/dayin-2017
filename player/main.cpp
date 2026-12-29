#define _WIN32_WINNT 0x0601
#define NOMINMAX
#include <stdexcept>
#include "worker.hpp"
#include "models.hpp"
#include "sound.hpp"
#include "daisy.hpp"
#include <commdlg.h>
#include "controls.hpp"
#include "background.hpp"
#include "output.hpp"
#include <shlobj.h>
#include <shellapi.h>
#include "search.hpp"
#include <windows.h>

namespace {
struct Reader {
    HWND list{},status{};
    HFONT font{};
    Device mic,prompt;
    Recognition worker;
    int current=0;
    bool recording=false,playing=false;

    std::wstring root;
    bool welcomePending=false;
    void stop(){
        pausedFull=false;pausedAt=0;welcomePending=false;
        prompt.reset();
        books.cancel();pendingSection=-1;retry.clear();deviceLost=false;
        playback.reset();
        worker.cancel();
        mic.reset();lookup.cancel();interrupted={};resumeWhenQuiet=false;
        playing=recording=false;
    }
    using W=std::wstring;
    daisy::Book publication;
    std::vector<W> paths;
    HWND body{},window{};
    int segment=-1,runEnd=-1;
    bool dynamic() const {return !publication.entries.empty();}
    int size() const {return int(publication.entries.size());}
#include "library.inc"
#include "view.inc"
#include "speech.inc"
#include "home.inc"
    void startClip(int index,bool full,ULONGLONG frame=0){
        stop();
        auto& e=publication.entries[current];
        segment=index;showText();
        if(index<0||publication.clips[index].file.empty()){
            say(L"这段教材缺少录音。请用左右键继续选择。",CueMissing);return;
        }
        const auto& clips=publication.clips;
        auto& c=clips[index];
        runEnd=index+1;
        // Keep one decoder for adjacent intervals to avoid gaps at paragraph boundaries.
        while(full&&runEnd<e.last&&clips[runEnd].file==c.file&&clips[runEnd].begin==clips[runEnd-1].end)++runEnd;
        playing=full;
        auto end=ULONGLONG(clips[runEnd-1].end);
        auto begin=ULONGLONG(c.begin);
        if(frame>begin&&(!end||frame<end))begin=frame;
        playRange(c.file,begin,end);
        say(full?L"正在播放本节。":L"按住空格说话，左右键切换播放。");
    }
    void choose(){
        stop();
        wchar_t file[MAX_PATH]{};
        OPENFILENAMEW dialog{};
        dialog.lStructSize=sizeof(dialog);dialog.hwndOwner=owner();
        dialog.lpstrFilter=L"DAISY 教材\0*.opf;ncc.html\0\0";
        dialog.lpstrFile=file;dialog.nMaxFile=MAX_PATH;
        dialog.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
        if(GetOpenFileNameW(&dialog))request(Direct,file);
    }
    void select(int index,bool full=false,int part=-1,ULONGLONG frame=0){
        stop();
        if(!dynamic())return;
        current=std::clamp(index,0,size()-1);
        syncing=true;
        TreeView_SelectItem(list,nodes.at(current));
        TreeView_EnsureVisible(list,nodes[current]);
        syncing=false;
        startClip(part>=0?part:publication.entries[current].first,full,frame);
    }
    void tick(){
        pollBackground();
        speechTick();
        auto now=GetTickCount64();
        if(retry.retry(now)){reopen(false);return;}
        auto state=playback.poll(now);
        if(state==OutputState::Opening&&seekingCue&&now-started>=800){
            seekingCue=false;cue(CueSlow);
        }
        if(state==OutputState::Running&&!seekingCue){prompt.reset();seekingCue=true;}
        if(state==OutputState::Running&&now-started>10000&&started)retry.clear();
        if(state!=OutputState::Idle&&dynamic()&&playing&&segment>=0){
            auto frame=playback.position;
            int old=segment;
            while(segment+1<runEnd&&frame>=ma_uint64(publication.clips[segment+1].begin))++segment;
            if(old!=segment){showText();save();}
        }
        if(state==OutputState::DeviceError||state==OutputState::Stalled){
            if(pendingSection>=0){afterTitle();return;}
            lost();return;
        }
        if(state==OutputState::Complete||state==OutputState::FileError){
            bool bad=state==OutputState::FileError;
            if(pendingSection>=0){afterTitle();return;}
            if(bad){say(L"录音不完整。左右键换一首。",CueBroken);}
            else if(dynamic()&&playing&&runEnd<publication.entries[current].last){
                int end=publication.entries[current].last;
                while(runEnd<end&&publication.clips[runEnd].file.empty())++runEnd;
                if(runEnd<end){startClip(runEnd,true);return;}
                playing=false;say(L"后续片段缺失。",CueMissing);
            }
            else if(playing&&continuous&&current+1<size()){
                int i=current+1;
                while(i<size()&&publication.entries[i].first<0)++i;
                if(i<size()){select(i,true);return;}
                say(L"播放结束。",CueFinish);
            }
            else if(playing)say(L"播放结束。",CueFinish);
            else if(welcomePending){welcomePending=false;cue(CueWelcome);}
            playing=false;
        }
    }
    void changeTrack(int step){
        int row=pendingSection>=0?pendingSection:current;
        for(int i=row+step;i>=0&&i<size();i+=step){
            if(publication.entries[i].first>=0){select(i,true);return;}
        }
        auto it=std::find(paths.begin(),paths.end(),publication.source);
        if(it!=paths.end()){
            int adjacent=int(it-paths.begin())+step;
            if(adjacent>=0&&adjacent<int(paths.size())){
                request(Direct,paths[adjacent],step);return;
            }
        }
        if(step<0&&publication.entries[row].first>=0)select(row,true);
        else say(step<0?L"已到开头。":L"已到末尾。",step<0?CueFirst:CueLast);
    }
    unsigned held=0;
    bool key(WPARAM key,bool down,bool repeat){
        if(key!=VK_SPACE&&(key<VK_LEFT||key>VK_DOWN))return false;
        unsigned mask=key==VK_SPACE?1u:2u<<(key-VK_LEFT);
        if(down){
            if(GetKeyState(VK_CONTROL)<0||GetKeyState(VK_SHIFT)<0||GetKeyState(VK_MENU)<0)return false;
            if(repeat||(held&mask)||!dynamic())return true;
            held|=mask;
            if(key==VK_SPACE)begin();
            return true;
        }
        if(!(held&mask))return false;
        held&=~mask;
        if(key==VK_SPACE)end();
        else if(dynamic()&&!recording){
            if(key==VK_LEFT||key==VK_RIGHT)changeTrack(key==VK_LEFT?-1:1);
            else {
                playback.speed(key==VK_UP?-1:1);
                info();
                cue(playback.halves==2?CueNormal:playback.halves==3?CueFaster:CueFastest);
                say(playback.halves==2?L"正常速度。":playback.halves==3?L"一点五倍速。":L"两倍速。");
            }
        }
        return true;
    }
    void init(HWND w){
        wchar_t exe[MAX_PATH]{};
        DWORD n=GetModuleFileNameW(nullptr,exe,MAX_PATH);
        if(!n||n>=MAX_PATH)throw std::runtime_error("path");
        root=std::wstring(exe).substr(0,std::wstring(exe).find_last_of(L"\\")+1);
        worker.init(root);
        window=w;
        makeView(w);
        int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        W path=argc>1?argv[1]:L"";
        if(argv)LocalFree(argv);
        if(path.empty())request(Startup);
        else {
            wchar_t full[MAX_PATH]{};auto len=GetFullPathNameW(path.c_str(),MAX_PATH,full,nullptr);
            if(len&&len<MAX_PATH)path=full;
            request(daisy::suffix(path,L".opf")||daisy::suffix(path,L"ncc.html")?Direct:Scan,path);
        }
    }
    ~Reader(){stop();freeArt();if(prefs)RegCloseKey(prefs);if(font)DeleteObject(font);}
};
std::unique_ptr<Reader> app;
LRESULT CALLBACK dispatch(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    try{
        auto& r=*app;
        switch(msg){
        case WM_CREATE:r.init(w);return 0;
        case WM_SIZE:r.layout();return 0;
        case WM_DRAWITEM:if(wp>=Open&&wp<=Help){r.toolbar(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;}break;
        case WM_NOTIFY:{
            auto* nm=reinterpret_cast<NMHDR*>(lp);
            if(nm->hwndFrom==r.list&&!r.syncing){
                if(nm->code==TVN_SELCHANGEDW){
                    auto event=reinterpret_cast<NMTREEVIEWW*>(lp);
                    if(event->itemNew.hItem)r.select(int(event->itemNew.lParam));
                }else if(nm->code==NM_DBLCLK&&r.dynamic()&&r.current+1<r.size()&&
                    r.publication.entries[r.current+1].parent==r.current)return FALSE;
                else if(nm->code==NM_DBLCLK)r.action(Play);
            }
            break;
        }
        case WM_GETMINMAXINFO:reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize={560,360};return 0;
        case WM_ACTIVATEAPP:if(!wp)r.held=0;if(!wp&&r.recording)r.failed(L"已取消录音。",CueCancelled);break;
        case WM_SETFOCUS:SetFocus(r.list);return 0;
        case WM_TIMER:r.tick();r.progress();return 0;
        case WM_APP+21:
            if(GetEnvironmentVariableW(L"DAYIN_UI_TEST",nullptr,0))return r.playback.halves;
            break;
        case WM_DEVICECHANGE:
            if(r.deviceLost&&r.dynamic())r.retry.due=GetTickCount64()+750;
            break;
        case WM_CTLCOLORBTN:
            if(r.night)return (LRESULT)GetStockObject(BLACK_BRUSH);
            break;
        case WM_COMMAND:
            if(LOWORD(wp)>=ShelfBase&&size_t(LOWORD(wp)-ShelfBase)<r.paths.size()){
                r.request(Reader::Direct,r.paths[LOWORD(wp)-ShelfBase]);return 0;
            }
            if(LOWORD(wp)>=Open&&LOWORD(wp)<=Recover){
                r.action(LOWORD(wp));if(lp)SetFocus(r.sidebar?r.list:r.body);return 0;
            }
            break;
        case WM_CLOSE:
            r.save();
            if(r.home&&IsWindowVisible(w)){
                r.stop();ShowWindow(w,SW_HIDE);ShowWindow(r.home,SW_RESTORE);SetForegroundWindow(r.home);
            }else DestroyWindow(w);
            return 0;
        case WM_DESTROY:KillTimer(w,1);r.stop();PostQuitMessage(0);return 0;
        }
    }catch(...){
        app->stop();
        if(msg==WM_CREATE)return -1;
        app->say(L"操作未完成，请改用左右键选择。",CueProblem);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
LRESULT CALLBACK homeDispatch(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    try{
        auto& r=*app;
        switch(msg){
        case WM_PAINT:{
            PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);r.backdrop(dc);EndPaint(w,&ps);return 0;
        }
        case WM_ERASEBKGND:return TRUE;
        case WM_DRAWITEM:r.drawHome(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;
        case WM_HSCROLL:if(HWND(lp)==r.slider)r.seek(LOWORD(wp));return 0;
        case WM_ACTIVATEAPP:if(!wp)r.held=0;break;
        case WM_CONTEXTMENU:r.options(false);return 0;
        case WM_COMMAND:
            switch(LOWORD(wp)){
            case Reader::Power:PostMessageW(w,WM_CLOSE,0,0);break;
            case Reader::Question:case Reader::FileOptions:r.options(false);break;
            case Reader::Overflow:r.options(true);break;
            case Reader::Toggle:r.playPause();break;
            case Reader::BackTrack:case Reader::ForwardTrack:
                if(r.dynamic()){r.present();r.changeTrack(LOWORD(wp)==Reader::BackTrack?-1:1);}break;
            default:SendMessageW(r.window,WM_COMMAND,wp,0);break;
            }
            return 0;
        case WM_CLOSE:r.save();DestroyWindow(r.window);DestroyWindow(w);return 0;
        }
    }catch(...){app->stop();app->cue(CueProblem);return 0;}
    return DefWindowProcW(w,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR args,int show) try {
    constexpr wchar_t deviceArg[]=L"--dayin-device ";
    if(!wcsncmp(args,deviceArg,std::size(deviceArg)-1))
        return deviceChild(reinterpret_cast<HANDLE>(static_cast<uintptr_t>(_wcstoui64(args+std::size(deviceArg)-1,nullptr,10))));
    constexpr wchar_t outputArg[]=L"--dayin-output ";
    if(!wcsncmp(args,outputArg,std::size(outputArg)-1))
        return outputChild(reinterpret_cast<HANDLE>(static_cast<uintptr_t>(_wcstoui64(args+std::size(outputArg)-1,nullptr,10))));
    SetErrorMode(SEM_FAILCRITICALERRORS);
    OleInitialize(nullptr);
    SetProcessDPIAware();
    INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_TREEVIEW_CLASSES|ICC_BAR_CLASSES};
    InitCommonControlsEx(&ic);
    wchar_t dir[MAX_PATH]{};
    if(GetSystemDirectoryW(dir,MAX_PATH))LoadLibraryW((std::wstring(dir)+L"\\riched20.dll").c_str());
    app=std::make_unique<Reader>();
    WNDCLASSW wc{};
    wc.hIcon=LoadIconW(h,MAKEINTRESOURCEW(411));wc.hInstance=h;wc.lpszClassName=L"DayinReader";wc.lpfnWndProc=dispatch;
    wc.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClassW(&wc))return 1;
    HWND w=CreateWindowW(wc.lpszClassName,L"大音 · 教材阅读",WS_OVERLAPPEDWINDOW,
                         CW_USEDEFAULT,CW_USEDEFAULT,960,650,nullptr,nullptr,h,nullptr);
    if(!w)return 2;
    wc.lpszClassName=L"DayinHome";wc.lpfnWndProc=homeDispatch;
    wc.hIcon=LoadIconW(h,MAKEINTRESOURCEW(410));
    if(!RegisterClassW(&wc))return 1;
    app->makeHome(h,wc.lpszClassName,show);
    MSG m{};
    while(GetMessageW(&m,nullptr,0,0)>0){
        try{
            // The native tree would otherwise move the selection on paging keys.
            if(m.hwnd==app->list&&m.message==WM_KEYDOWN&&
               (m.wParam==VK_HOME||m.wParam==VK_END||m.wParam==VK_PRIOR||m.wParam==VK_NEXT))continue;
            if((m.message==WM_KEYDOWN||m.message==WM_KEYUP)&&
               app->key(m.wParam,m.message==WM_KEYDOWN,(m.lParam&(1L<<30))!=0))continue;
            TranslateMessage(&m);DispatchMessageW(&m);
        }catch(...){app->stop();app->say(L"本次操作已取消，可继续使用方向键。",CueProblem);}
    }
    app.reset();OleUninitialize();return 0;
}catch(...){return 3;}
