    HWND home{},slider{},toggle{};
    HFONT menuFont{};
    HIMAGELIST icons{};
    HBITMAP art[9]{};
    int scale=1000,strip=106;
    bool pausedFull=false,dragging=false,activeIcon=false,initialScan=false;
    ULONGLONG pausedAt=0;
    enum {Power=700,Question,BackTrack,ForwardTrack,Toggle,Progress,Overflow,FileOptions};
    int unit(int n)const{return MulDiv(n,scale,1000);}
    HWND owner()const{return home&&!IsWindowVisible(window)?home:window;}
    void present(){
        if(!home)return;
        if(publication.loose){
            ShowWindow(window,SW_HIDE);ShowWindow(home,SW_RESTORE);SetForegroundWindow(home);
        }else{
            ShowWindow(window,IsIconic(window)?SW_RESTORE:SW_SHOW);
            SetForegroundWindow(window);SetFocus(list);
        }
    }
    void loadArt(){
        auto h=GetModuleHandleW(nullptr);
        for(int i=0;i<9;++i)
            art[i]=(HBITMAP)LoadImageW(h,MAKEINTRESOURCEW(401+i),IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION);
        // These two original button images have straight alpha. GDI StretchBlt
        // ignores it, so composite their shadows once when loading the DIB.
        for(int i:{3,4,7,8}){
            BITMAP b{};
            if(!GetObjectW(art[i],sizeof b,&b)||!b.bmBits)continue;
            int bytes=b.bmBitsPixel/8;
            if(bytes<3||(i<7&&bytes!=4))continue;
            auto bg=GetSysColor(COLOR_BTNFACE);
            for(int y=0;y<b.bmHeight;++y){
                BYTE* p=(BYTE*)b.bmBits+y*b.bmWidthBytes;
                for(int x=0;x<b.bmWidth;++x,p+=bytes){
                    int alpha=i<7?p[3]:(p[0]==192&&p[1]==192&&p[2]==192?0:255);
                    for(int c=0;c<3;++c)
                        p[c]=BYTE((p[c]*alpha+((bg>>(8*(2-c)))&255)*(255-alpha)+127)/255);
                }
            }
        }
        auto icon=(HICON)LoadImageW(h,MAKEINTRESOURCEW(412),IMAGE_ICON,px(16),px(16),LR_SHARED);
        if(icon){
            icons=ImageList_Create(px(16),px(16),ILC_COLOR32|ILC_MASK,1,1);
            if(icons)ImageList_AddIcon(icons,icon);
        }
    }
    void freeArt(){
        if(icons)ImageList_Destroy(icons);
        for(auto b:art)if(b)DeleteObject(b);
        if(menuFont)DeleteObject(menuFont);
    }
    bool paintImage(HDC dc,int id,int x,int y,int w,int h,int offset=0){
        BITMAP bm{};
        if(!GetObjectW(art[id],sizeof bm,&bm))return false;
        HDC src=CreateCompatibleDC(dc);
        if(!src)return false;
        auto prev=SelectObject(src,art[id]);
        int old=SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
        BOOL ok=StretchBlt(dc,x,y,w,h,src,offset,0,id>=7?32:bm.bmWidth,bm.bmHeight,SRCCOPY);
        SetStretchBltMode(dc,old);SelectObject(src,prev);DeleteDC(src);return ok;
    }
    void toolbar(DRAWITEMSTRUCT& d){
        int side=px(32),shift=px(3)+!!(d.itemState&ODS_SELECTED);
        FillRect(d.hDC,&d.rcItem,GetSysColorBrush(COLOR_BTNFACE));
        if(night||!paintImage(d.hDC,activeIcon?8:7,shift,shift,side,side,32*(d.CtlID-Open)))
            drawAction(d,night);
        else if(d.itemState&(ODS_SELECTED|ODS_FOCUS))DrawFocusRect(d.hDC,&d.rcItem);
    }
    void backdrop(HDC dc){
        RECT rc{};GetClientRect(home,&rc);FillRect(dc,&rc,GetSysColorBrush(COLOR_BTNFACE));
        int saved=SaveDC(dc);IntersectClipRect(dc,0,0,unit(967),unit(373));
        paintImage(dc,0,0,0,unit(970),unit(400));
        RestoreDC(dc,saved);
        RECT left{0,0,unit(strip),unit(487)};
        SetDCBrushColor(dc,night?RGB(0,0,0):RGB(68,128,170));
        FillRect(dc,&left,(HBRUSH)GetStockObject(DC_BRUSH));
    }
    void drawHome(DRAWITEMSTRUCT& d){
        auto dc=d.hDC;auto r=d.rcItem;
        bool down=d.itemState&ODS_SELECTED;
        bool menu=d.CtlID>=Overflow;
        int saved=SaveDC(dc);
        SetDCBrushColor(dc,menu?(night?RGB(0,0,0):down||d.itemState&ODS_FOCUS?RGB(42,98,140):RGB(68,128,170)):GetSysColor(COLOR_BTNFACE));
        FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
        int id=d.CtlID==Toggle?(activeIcon?5:6):int(d.CtlID)-Power+1;
        int w=id<=2?100:id<=4?64:90,h=w==64?66:w;
        if(menu||!paintImage(dc,id,(r.right-unit(w))/2+down,(r.bottom-unit(h))/2+down,unit(w),unit(h))){
            wchar_t label[512]{};GetWindowTextW(d.hwndItem,label,512);
            SelectObject(dc,menuFont);SetBkMode(dc,TRANSPARENT);
            SetTextColor(dc,menu?(night?RGB(255,245,90):RGB(255,255,255)):GetSysColor(COLOR_BTNTEXT));
            DrawTextW(dc,label,-1,&r,DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
        }
        if(!menu&&id<=2)FrameRect(dc,&r,(HBRUSH)GetStockObject(WHITE_BRUSH));
        if(d.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
        RestoreDC(dc,saved);
    }
    HWND button(int id,const wchar_t* label,int x,int y,int w,int h){
        return CreateWindowW(L"BUTTON",label,WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,unit(x),unit(y),unit(w),unit(h),
                             home,(HMENU)(UINT_PTR)id,nullptr,nullptr);
    }
    W bookLabel(const W& path){
        W dir=displayPath(daisy::folder(path),root);
        W name=dir.substr(dir.find_last_of(L"\\/")+1),label;
        for(auto c:name)if((c>=0x4e00&&c<=0x9fff)||c==L'-')label+=c;
        return label.empty()?name:label;
    }
    void refreshHome(){
        if(!home)return;
        for(int i:{FileOptions,Overflow})if(auto b=GetDlgItem(home,i))DestroyWindow(b);
        for(int i=0;i<12;++i)if(auto b=GetDlgItem(home,ShelfBase+i))DestroyWindow(b);
        strip=106;
        std::vector<W> labels;
        for(size_t i=0;i<paths.size()&&i<12;++i){
            W name=bookLabel(paths[i]);
            if(name.empty())name=L"教材";
            for(size_t j=0;j<paths.size();++j)if(j!=i&&bookLabel(paths[j])==name){
                name+=L" "+std::to_wstring(i+1);break;
            }
            strip=std::max(strip,std::min(280,30+19*int(name.size())));
            labels.push_back(name);
        }
        if(paths.empty())button(FileOptions,L"打开教材",0,0,strip,37);
        for(size_t i=0;i<labels.size();++i)button(ShelfBase+i,labels[i].c_str(),0,37*i,strip,37);
        if(paths.size()>12)button(Overflow,L"全部教材",0,444,strip,37);
        InvalidateRect(home,nullptr,TRUE);
    }
    void makeHome(HINSTANCE h,const wchar_t* cls,int show){
        RECT area{};SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
        DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
        RECT r{};AdjustWindowRect(&r,style,FALSE);
        int width=area.right-area.left,height=area.bottom-area.top;
        scale=std::max(400,std::min({px(1000),MulDiv(width-r.right+r.left,1000,967),MulDiv(height-r.bottom+r.top,1000,487)}));
        int w=unit(967)+r.right-r.left,y=unit(487)+r.bottom-r.top;
        home=CreateWindowW(cls,L"视障学生声音场景融合出版工程",style,area.left+(width-w)/2,area.top+(height-y)/2,w,y,nullptr,nullptr,h,nullptr);
        if(!home)throw std::runtime_error("home");
        menuFont=CreateFontW(-unit(19),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei");
        button(Power,L"退出",861,5,100,100);button(Question,L"帮助和文件",861,112,100,100);
        button(BackTrack,L"上一首",313,395,90,90);button(ForwardTrack,L"下一首",566,395,90,90);
        toggle=button(Toggle,L"播放",437,383,90,90);
        slider=CreateWindowW(TRACKBAR_CLASSW,L"播放进度",WS_CHILD|WS_VISIBLE|TBS_AUTOTICKS,unit(728),unit(410),unit(210),unit(45),home,(HMENU)Progress,h,nullptr);
        SendMessageW(slider,TBM_SETRANGE,TRUE,MAKELONG(0,1000));SendMessageW(slider,TBM_SETTICFREQ,100,0);
        refreshHome();ShowWindow(home,show);UpdateWindow(home);
    }
    void options(bool all){
        HMENU m=all?shelfMenu:CreatePopupMenu();
        if(!all){
            for(auto a:{Action{Help,L"听按键说明"},Action{Guide,L"查看按键说明"},Action{Open,L"打开教材…"},
                        Action{PickFolder,L"打开教材文件夹…"},Action{PickDisc,L"打开光盘"},Action{Refresh,L"重新扫描教材"},
                        Action{Recover,L"恢复声音"},Action{Model,L"切换识别模型"},Action{Contrast,L"高对比度"}})
                AppendMenuW(m,MF_STRING,a.id,a.label);
        }
        POINT p{};GetCursorPos(&p);
        int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,home,nullptr);
        if(!all)DestroyMenu(m);
        if(id)PostMessageW(home,WM_COMMAND,id,0);
    }
    void playPause(){
        if(!dynamic()){options(false);return;}
        if(playback.process&&pendingSection<0){
            auto frame=playback.position;bool full=playing;stop();pausedAt=frame;pausedFull=full;say(L"已暂停。");return;
        }
        int row=pendingSection>=0?pendingSection:current,part=pendingSection>=0?pendingPart:segment;
        present();select(row,true,part,pausedAt);
    }
    int rangeStart(){
        int i=segment;
        const auto& clips=publication.clips;
        if(playing||pausedFull)
            while(i>publication.entries[current].first&&i>0&&clips[i-1].file==clips[i].file&&clips[i-1].end==clips[i].begin)--i;
        return i;
    }
    bool canSeek(){
        return segment>=0&&pendingSection<0&&(playback.process||pausedAt)&&
               playback.limit>ULONGLONG(publication.clips[rangeStart()].begin);
    }
    void progress(){
        if(!home)return;
        bool active=bool(playback.process)&&pendingSection<0;
        if(active!=activeIcon){
            activeIcon=active;
            for(HWND b:{toggle,bar[1]}){
                SetWindowTextW(b,active?L"暂停":L"播放");InvalidateRect(b,nullptr,FALSE);
            }
        }
        if(!dragging){
            int value=0;
            if(canSeek()){
                auto start=ULONGLONG(publication.clips[rangeStart()].begin);
                auto pos=pausedAt?pausedAt:playback.position;
                if(pos>start)value=int(1000.0*(pos-start)/(playback.limit-start));
            }
            if(SendMessageW(slider,TBM_GETPOS,0,0)!=value)SendMessageW(slider,TBM_SETPOS,TRUE,value);
        }
    }
    void seek(int code){
        dragging=code==TB_THUMBTRACK;
        if(dragging||code==TB_ENDTRACK||!canSeek())return;
        auto start=ULONGLONG(publication.clips[rangeStart()].begin);
        auto pos=SendMessageW(slider,TBM_GETPOS,0,0);
        auto frame=start+(playback.limit-start-1)*pos/1000;
        int part=rangeStart();
        while(part+1<runEnd&&ULONGLONG(publication.clips[part+1].begin)<=frame)++part;
        select(current,playing||pausedFull,part,frame);
    }
