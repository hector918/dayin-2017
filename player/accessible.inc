    HWND illustration{},line{};
    bool tactile=false;
    Device dots;
    brl::Session display;
    int displayMode=0;
    bool originalActive=false;
    W pluginHost()const{return root+L"legacy\\DayinPlugins.exe";}
    bool openDisplay(int mode,bool original){
        originalActive=original&&daisy::plainFile(pluginHost());
        auto mask=pref(L"DotMask",192),period=pref(L"DotPeriod",500);
        if(originalActive&&display.open(mode,mask,period,pluginHost()))return true;
        originalActive=false;
        return display.open(mode,mask,period);
    }
    void pluginInfo(){
        auto v=display.view.get();
        W status;
        if(!v)status=daisy::plainFile(pluginHost())?L"请选择模拟或直连点显器以加载插件。":L"未找到原版插件包。";
        else if(!InterlockedCompareExchange(&v->ready,0,0))status=L"正在启动点显器。";
        else if(!originalActive)status=L"正在使用 Liblouis 通用盲文。";
        else{
            status=L"原版中文盲文。已注册的模块";
            DWORD bit=1;
            for(auto name:{L"内建 1",L"内建 2",L"CoreUI",L"语音合成",L"Braille",L"BrailleMetec",L"OSEx",L"StarkLib"}){
                if(v->plugins&bit)status+=W(L"\n")+name;
                bit<<=1;
            }
        }
        MessageBoxW(owner(),status.c_str(),L"插件状态",MB_OK);
    }
    void setDisplay(int mode){
        if(mode==1&&legacyProcess){say(L"请先关闭原配阅读器。");return;}
        if(displayMode==mode)mode=0;
        display.close();dots.reset();lastLine.clear();
        bool failed=mode&&mode!=2&&!openDisplay(mode,pref(L"OriginalDots",1));
        if(failed)mode=2;
        displayMode=mode;tactile=mode!=0;
        remember(L"Display",mode);
        layout();checkMenus();SetWindowTextW(line,L"");
        if(tactile)follow();
        if(IsWindowVisible(window))SetFocus(tactile?line:body);
        if(failed){say(L"点显启动失败，已切换当前文字。",CueProblem);return;}
        say(mode==1?L"正在连接文星点显器。":mode==2?L"点显文字跟随已开启。":mode?L"已开启模拟点显器。":L"点显已关闭。");
    }
    void displayAction(int id){
        auto v=display.view.get();
        if(!v){say(L"请先选择文星或模拟点显器。");return;}
        if(id==DotTest){
            lastLine.clear();display.set(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890ABCDNEXT",true);
            say(L"已输出测试点阵，请翻页检查。");
        }else if(id==DotRate){
            LONG period=v->period==500?250:v->period==250?1000:500;
            InterlockedExchange(&v->period,period);remember(L"DotPeriod",period);
            say(period==250?L"快速闪烁":period==500?L"正常闪烁":L"慢速闪烁");
        }else if(id==DotCursor){
            LONG mask=v->mask==192?255:v->mask==255?0:192;
            InterlockedExchange(&v->mask,mask);remember(L"DotMask",mask);
            InterlockedExchange(&v->command,1);
            say(mask==255?L"块状光标":mask?L"下划线光标":L"隐藏光标");
        }else InterlockedExchange(&v->command,id==DotPrev?42:45);
    }
    W lastLine,picturePath;
    Background<illustrations::Image> loader;
    illustrations::Image picture;
    Handle legacyProcess;
    void accessibleTick(){
        if(legacyProcess&&WaitForSingleObject(legacyProcess.get(),0)==WAIT_OBJECT_0){
            legacyProcess.reset();
            if(displayMode==1){
                displayMode=0;setDisplay(1);
            }
            if(IsWindowVisible(window))SetFocus(list);
        }
        if(!display.tick()){
            if(originalActive&&openDisplay(displayMode,false)){
                display.set(lastLine);
                say(L"原版点显插件不可用，已切换通用盲文。",CueProblem);
            }else{
                setDisplay(2);
                say(L"点显连接失败，请检查驱动和翻译表。已切换为当前文字。",CueProblem);
            }
        }
        if(auto* v=display.view.get()){
            if(InterlockedExchange(&v->error,0))say(L"盲文转换失败。",CueProblem);
            if(InterlockedCompareExchange(&v->output,0,0)){
                W cells;
                for(int i=0;i<(displayMode==20?20:40);++i)cells+=wchar_t(0x2800+v->page[i]);
                InterlockedExchange(&v->output,0);
                SetWindowTextW(line,cells.c_str());
                NotifyWinEvent(EVENT_OBJECT_VALUECHANGE,line,OBJID_CLIENT,CHILDID_SELF);
            }
        }
        illustrations::Image next;
        if(loader.take(next)>0&&next.path==picturePath&&!next.pixels.empty()){
            picture=std::move(next);layout();InvalidateRect(illustration,nullptr,TRUE);
        }
        auto state=dots.poll(GetTickCount64());
        if(state==Device::Done||state==Device::Failed){
            dots.reset();
            if(state==Device::Failed)say(L"点显消息未发送，请检查读屏软件。当前文字可从下方读取。");
        }
    }
    void sendText(const W& text){
        if(!tactile||lastLine==text)return;
        lastLine=text;
        if(display.process){display.set(text);return;}
        SetWindowTextW(line,text.c_str());
        SendMessageW(line,EM_SETSEL,0,0);
        NotifyWinEvent(EVENT_OBJECT_VALUECHANGE,line,OBJID_CLIENT,CHILDID_SELF);
        if(!text.empty()&&daisy::plainFile(root+L"nvdaControllerClient32.dll"))
            dots.braille(text);
    }
    void follow(){
        W text,path,alt;
        if(dynamic()&&segment>=0){
            const auto& c=publication.clips[segment];
            text=c.text;path=c.image;alt=c.alt;
            if(!alt.empty()&&text!=alt)text+=L" 图片："+alt;
        }
        if(text.empty()&&dynamic())text=publication.entries[current].title;
        if(path!=picturePath){
            loader.cancel();picturePath=path;picture={};layout();
            if(!path.empty()){
                SetWindowTextW(illustration,alt.empty()?L"教材插图":alt.c_str());
                loader.submit([path](illustrations::Image& dst,const std::atomic<bool>& cancel){
                    illustrations::decode(dst,path,cancel);
                });
            }
        }
        sendText(text);
    }
    void toggleBraille(){setDisplay(2);}
    void legacyReader(){
        if(!dynamic()||publication.loose){say(L"请先打开 DAISY 教材。");return;}
        if(legacyProcess){say(L"原配阅读器已经打开。");return;}
        W bundled=root+L"daisy\\MSIDE.exe";
        wchar_t path[MAX_PATH]{};
        OPENFILENAMEW dialog{};dialog.lStructSize=sizeof dialog;dialog.hwndOwner=window;
        dialog.lpstrTitle=L"请选择已安装的原版 MSIDE.exe，再从原版点显器菜单启用文星";
        dialog.lpstrFilter=L"原配阅读器\0MSIDE.exe\0\0";dialog.lpstrFile=path;dialog.nMaxFile=MAX_PATH;
        dialog.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
        W exe=bundled;
        if(!daisy::plainFile(exe)){
            if(!GetOpenFileNameW(&dialog))return;
            exe=path;
        }
        W dir=daisy::folder(exe);
        if(_wcsicmp(exe.c_str()+dir.size(),L"MSIDE.exe")||!daisy::plainFile(exe))return;
        W message=L"即将使用您选择的原版程序打开当前教材。请确认这是可信的出版方程序。\n"+exe;
        if(MessageBoxW(window,message.c_str(),L"文星点显器",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
        stop();save();
        W cmd=L"\""+exe+L"\" \""+publication.source+L"\"";
        STARTUPINFOW si{};si.cb=sizeof si;PROCESS_INFORMATION pi{};
        if(displayMode==1)display.close();
        if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,dir.c_str(),&si,&pi)){
            if(displayMode==1){displayMode=0;setDisplay(1);}
            MessageBoxW(window,L"原版程序未能启动，请检查原配驱动和运行库。",L"点显器",MB_OK);return;
        }
        legacyProcess.reset(pi.hProcess);CloseHandle(pi.hThread);
    }
    void publicationHelp(){
        for(auto sub:{L"readme.pdf",L"Release\\readme.pdf"}){
            W p=root+sub;
            if(daisy::plainFile(p)&&INT_PTR(ShellExecuteW(owner(),L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32)return;
        }
        MessageBoxW(owner(),L"未找到出版方的 readme.pdf 或无法打开。下面显示内置按键说明。",L"教材帮助",MB_OK);
        action(Guide);
    }
