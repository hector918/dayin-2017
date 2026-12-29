    HWND illustration{},line{};
    bool tactile=false;
    Device dots;
    W lastLine,picturePath;
    Background<illustrations::Image> loader;
    illustrations::Image picture;
    void accessibleTick(){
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
        if(tactile&&lastLine!=text){
            lastLine=text;SetWindowTextW(line,text.c_str());
            SendMessageW(line,EM_SETSEL,0,0);
            NotifyWinEvent(EVENT_OBJECT_VALUECHANGE,line,OBJID_CLIENT,CHILDID_SELF);
            if(!text.empty()&&daisy::plainFile(root+L"nvdaControllerClient32.dll"))
                dots.braille(text);
        }
    }
    void toggleBraille(){
        tactile=!tactile;lastLine.clear();dots.reset();layout();
        if(tactile){follow();SetFocus(line);say(L"点显跟随已开启，请使用读屏软件读取当前文字。");}
        else{SetFocus(body);say(L"点显跟随已关闭。");}
    }
    void legacyReader(){
        if(!dynamic()||publication.loose){say(L"请先打开 DAISY 教材。");return;}
        wchar_t path[MAX_PATH]{};
        OPENFILENAMEW dialog{};dialog.lStructSize=sizeof dialog;dialog.hwndOwner=window;
        dialog.lpstrTitle=L"请选择已安装的原版 MSIDE.exe，再从原版点显器菜单启用文星";
        dialog.lpstrFilter=L"原配阅读器\0MSIDE.exe\0\0";dialog.lpstrFile=path;dialog.nMaxFile=MAX_PATH;
        dialog.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
        if(!GetOpenFileNameW(&dialog))return;
        W exe=path,dir=daisy::folder(exe);
        if(_wcsicmp(exe.c_str()+dir.size(),L"MSIDE.exe")||!daisy::plainFile(exe))return;
        W message=L"即将使用您选择的原版程序打开当前教材。请确认这是可信的出版方程序。\n"+exe;
        if(MessageBoxW(window,message.c_str(),L"文星点显器",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
        stop();save();
        W cmd=L"\""+exe+L"\" \""+publication.source+L"\"";
        STARTUPINFOW si{};si.cb=sizeof si;PROCESS_INFORMATION pi{};
        if(!CreateProcessW(path,cmd.data(),nullptr,nullptr,FALSE,0,nullptr,dir.c_str(),&si,&pi)){
            MessageBoxW(window,L"原版程序未能启动，请检查原配驱动和运行库。",L"点显器",MB_OK);return;
        }
        CloseHandle(pi.hProcess);CloseHandle(pi.hThread);
    }
    void publicationHelp(){
        for(auto sub:{L"readme.pdf",L"Release\\readme.pdf"}){
            W p=root+sub;
            if(daisy::plainFile(p)&&INT_PTR(ShellExecuteW(owner(),L"open",p.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32)return;
        }
        MessageBoxW(owner(),L"未找到出版方的 readme.pdf 或无法打开。下面显示内置按键说明。",L"教材帮助",MB_OK);
        action(Guide);
    }
