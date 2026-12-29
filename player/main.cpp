#define _WIN32_WINNT 0x0601
#define NOMINMAX
#include <stdexcept>
#include <deque>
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
#include "picture.hpp"
#include "braille.hpp"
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
    bool welcomePending=false,greetingWait=false,greetingFull=false;
    void stop(){
        cancelSpeech();menuVoice.reset();paused=pausedFull=false;pausedAt=0;welcomePending=greetingWait=false;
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
#include "accessible.inc"
#include "library.inc"
#include "view.inc"
#include "speech.inc"
#include "home.inc"
#include "narration.inc"
#include "marks.inc"
    void startClip(int index,bool full,ULONGLONG frame=0){
        stop();
        auto& e=publication.entries[current];
        segment=index;playing=full;showText();
        if(index<0||publication.clips[index].file.empty()){
            say(L"这段教材缺少录音。请用左右键继续选择。",CueMissing);return;
        }
        const auto& clips=publication.clips;
        auto& c=clips[index];
        runEnd=index+1;
        // Keep one decoder for adjacent intervals to avoid gaps at paragraph boundaries.
        while(runEnd<e.last&&(full||(c.par&&clips[runEnd].par==c.par))&&
              daisy::contiguous(clips[runEnd-1],clips[runEnd]))++runEnd;
        auto end=ULONGLONG(clips[runEnd-1].end);
        auto begin=ULONGLONG(c.begin);
        if(frame>begin&&(!end||frame<end))begin=frame;
        playRange(c.file,begin,end);
        say(full?L"正在播放本节。":L"正在试听。空格播放或暂停。");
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
    bool coveredByRun(int next)const{
        auto& clips=publication.clips;
        return segment>=0&&next>=runEnd&&clips[next].sharedWith>=0&&
               (clips[next].sharedWith==segment||clips[next].sharedWith==clips[segment].sharedWith);
    }
    void tick(){
        accessibleTick();pollBackground();
        speechTick();
        auto now=GetTickCount64();
        if(retry.retry(now)){reopen(false);return;}
        auto state=playback.poll(now);
        if(state==OutputState::Opening&&seekingCue&&now-started>=800){
            seekingCue=false;cue(CueSlow);
        }
        if(state==OutputState::Running&&!seekingCue){prompt.reset();seekingCue=true;}
        if(state==OutputState::Running&&now-started>10000&&started)retry.clear();
        if(state!=OutputState::Idle&&dynamic()&&segment>=0&&pendingSection<0){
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
            else if(dynamic()&&!playing&&segment>=0){
                const auto& clips=publication.clips;
                int limit=publication.entries[current].last;
                int next=runEnd;
                while(next<limit&&(clips[next].file.empty()||coveredByRun(next)))++next;
                if(next<limit&&clips[segment].par&&clips[next].par==clips[segment].par){
                    bool welcome=welcomePending;
                    startClip(next,false);welcomePending=welcome;return;
                }
                if(welcomePending){
                    welcomePending=false;
                    if(greeting.empty())cue(CueWelcome);else narrate(greeting,CueWelcome);
                }
            }
            else if(dynamic()&&playing&&!publication.loose){
                auto& clips=publication.clips;
                bool missing=false;
                for(int i=current;i<size()&&(i==current||continuous);++i){
                    auto& entry=publication.entries[i];
                    if(entry.first<0)continue;
                    int next=i==current?runEnd:entry.first;
                    while(next<entry.last&&(clips[next].file.empty()||coveredByRun(next))){
                        missing|=clips[next].file.empty();++next;
                    }
                    if(next<entry.last){select(i,true,next);return;}
                }
                if(missing)say(L"后续片段缺失。",CueMissing);
                else say(L"播放结束。",CueFinish);
            }
            else if(playing&&continuous&&current+1<size()){select(current+1,true);return;}
            else if(playing&&continuous&&publication.loose&&std::find(paths.begin(),paths.end(),publication.source)!=paths.end()){
                changeTrack(1);
            }
            else if(playing)say(L"播放结束。",CueFinish);
            playing=false;
        }
    }
    void paragraph(int step){
        if(publication.loose){changeTrack(step);return;}
        // Reader title navigation stays in this book. The cover changes books.
        int row=pendingSection>=0?pendingSection:current;
        for(int i=row+step;i>=0&&i<size();i+=step){
            if(publication.entries[i].first>=0){select(i,true);return;}
        }
        if(step<0||continuous){
            for(int i=0;i<size();++i)if(publication.entries[i].first>=0){select(i,true);return;}
        }
        say(L"已到末尾。",CueLast);
    }
    int firstInPar(int first,int part)const{
        const auto& clips=publication.clips;
        auto group=clips[part].par;
        if(!group)return part;
        while(part>first&&clips[part-1].par==group)--part;
        while(clips[part].file.empty())++part;
        return part;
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
    void rate(int delta){
        playback.speed(delta);
        info();
        cue(playback.halves==2?CueNormal:playback.halves==3?CueFaster:CueFastest);
        say(playback.halves==2?L"正常速度。":playback.halves==3?L"一点五倍速。":L"两倍速。");
    }
    void jump(int seconds){
        if(!canSeek()){say(L"请先播放。");return;}
        int part=rangeStart();
        auto lo=ULONGLONG(publication.clips[part].begin);
        auto pos=paused?pausedAt:playback.position;
        auto dest=ULONGLONG(std::clamp<LONGLONG>(LONGLONG(pos)+seconds*44100,LONGLONG(lo),LONGLONG(playback.limit-1)));
        while(part+1<runEnd&&ULONGLONG(publication.clips[part+1].begin)<=dest)++part;
        if(paused){segment=part;pausedAt=dest;showText();}
        else select(current,playing,part,dest);
    }
    static int shortcut(WPARAM code){
        switch(code){
        case 'O':return Open;
        case 'L':return PickDisc;
        case 'Z':return Zoom;
        case 'R':return ResetSize;
        case 'D':return AddMark;
        case 'N':return Normal;
        case VK_ADD:case VK_OEM_PLUS:return Faster;
        case VK_SUBTRACT:case VK_OEM_MINUS:return Slower;
        case VK_LEFT:return Rewind;
        case VK_RIGHT:return Forward;
        case VK_UP:return Louder;
        case VK_DOWN:return Quieter;
        }
        if(code>=VK_NUMPAD1&&code<=VK_NUMPAD5)code=code-VK_NUMPAD1+'1';
        if(code=='1')return ReadMark;
        if(code>='2'&&code<='5')return Mark2+int(code-'2');
        return 0;
    }
    unsigned held=0;
    bool key(WPARAM key,bool down,bool repeat,bool reader=false){
        if(reader&&down&&GetKeyState(VK_CONTROL)<0&&GetKeyState(VK_MENU)>=0){
            int id=shortcut(key);
            if(id){if(!repeat||id==Forward||id==Rewind||id==Louder||id==Quieter)action(id);return true;}
        }
        if(reader&&key==VK_ESCAPE){
            if(down&&!repeat)action(Halt);
            return true;
        }
        if(key!=VK_SPACE&&(key<VK_LEFT||key>VK_DOWN))return false;
        unsigned mask=key==VK_SPACE?1u:2u<<(key-VK_LEFT);
        if(down){
            if(GetKeyState(VK_CONTROL)<0||GetKeyState(VK_SHIFT)<0||GetKeyState(VK_MENU)<0)return false;
            if(repeat||(held&mask)||!dynamic())return true;
            held|=mask;
            if(!reader&&key==VK_SPACE)begin();
            return true;
        }
        if(!(held&mask))return false;
        held&=~mask;
        if(reader){
            if(key==VK_SPACE)playPause();
            else if(key==VK_LEFT||key==VK_RIGHT)action(key==VK_LEFT?Previous:Next);
            else paragraph(key==VK_UP?-1:1);
        }else if(key==VK_SPACE)end();
        else if(dynamic()&&!recording){
            if(key==VK_LEFT||key==VK_RIGHT)changeTrack(key==VK_LEFT?-1:1);
            else rate(key==VK_UP?-1:1);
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
        auto mode=pref(L"Display",0);
        if(mode==1||mode==20||mode==40||mode==2)setDisplay(int(mode),false);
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
        case WM_MENUSELECT:r.menuSpeech(wp,lp);break;
        case WM_CREATE:r.init(w);return 0;
        case WM_SIZE:r.layout();return 0;
        case WM_DRAWITEM:
            if(wp==211){auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);r.picture.draw(d.hDC,d.rcItem,r.night);return TRUE;}
            if(wp>=Open&&wp<=Help){r.toolbar(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;}break;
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
        case WM_SETFOCUS:SetFocus(r.tactile?r.line:r.sidebar?r.list:r.body);return 0;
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
            if(LOWORD(wp)>=Open&&LOWORD(wp)<=LastAction){
                r.action(LOWORD(wp));if(lp)SetFocus(r.tactile?r.line:r.sidebar?r.list:r.body);return 0;
            }
            break;
        case WM_CLOSE:
            r.save();
            if(r.home&&IsWindowVisible(w)){
                r.stop();ShowWindow(w,SW_HIDE);ShowWindow(r.home,SW_RESTORE);SetForegroundWindow(r.home);
            }else DestroyWindow(w);
            return 0;
        case WM_DESTROY:r.display.close();KillTimer(w,1);r.stop();PostQuitMessage(0);return 0;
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
        case WM_MENUSELECT:r.menuSpeech(wp,lp);break;
        case WM_APP+22:r.trackList();return 0;
        case WM_COMMAND:
            if(LOWORD(wp)>=ShelfBase){
                size_t i=LOWORD(wp)-ShelfBase;
                if(lp)r.chooseGroup(i);
                else if(i<r.paths.size())r.request(Reader::Direct,r.paths[i],0,true);
                return 0;
            }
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
    constexpr wchar_t brlArg[]=L"--dayin-braille ";
    if(!wcsncmp(args,brlArg,std::size(brlArg)-1))
        return brl::child(reinterpret_cast<HANDLE>(static_cast<uintptr_t>(_wcstoui64(args+std::size(brlArg)-1,nullptr,10))));
    constexpr wchar_t deviceArg[]=L"--dayin-device ";
    if(!wcsncmp(args,deviceArg,std::size(deviceArg)-1))
        return deviceChild(reinterpret_cast<HANDLE>(static_cast<uintptr_t>(_wcstoui64(args+std::size(deviceArg)-1,nullptr,10))));
    constexpr wchar_t outputArg[]=L"--dayin-output ";
    if(!wcsncmp(args,outputArg,std::size(outputArg)-1))
        return outputChild(reinterpret_cast<HANDLE>(static_cast<uintptr_t>(_wcstoui64(args+std::size(outputArg)-1,nullptr,10))));
    Handle singleton;
    if(!GetEnvironmentVariableW(L"DAYIN_UI_TEST",nullptr,0)){
        HANDLE lock=CreateMutexW(nullptr,FALSE,L"dayin");
        bool duplicate=GetLastError()==ERROR_ALREADY_EXISTS;
        singleton.reset(lock);
        if(duplicate){
            HWND old=FindWindowW(L"DayinReader",nullptr);
            if(!old||!IsWindowVisible(old))old=FindWindowW(L"DayinHome",nullptr);
            if(old){if(IsIconic(old))ShowWindowAsync(old,SW_RESTORE);SetForegroundWindow(old);}
            return 0;
        }
    }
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
               app->key(m.wParam,m.message==WM_KEYDOWN,(m.lParam&(1L<<30))!=0,GetAncestor(m.hwnd,GA_ROOT)==w))continue;
            TranslateMessage(&m);DispatchMessageW(&m);
        }catch(...){app->stop();app->say(L"本次操作已取消，可继续使用方向键。",CueProblem);}
    }
    app.reset();OleUninitialize();return 0;
}catch(...){return 3;}
