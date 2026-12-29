    std::vector<HTREEITEM> nodes;
    HWND bar[8]{},tab{},tip{};
    int point=14, dpi=96,shown=-1;
    bool syncing=false,rich=false,night=false,prompts=true,continuous=false,continuousChosen=false,sidebar=true;
    HKEY prefs=nullptr;
    W identity;
    std::vector<CHARRANGE> ranges;
    int px(int v)const{return MulDiv(v,dpi,96);}
    void cue(int id,bool force=false){
        if(prompts||force)prompt.start(id);
    }
    void say(const wchar_t* s,int id=0){
        SendMessageW(status,SB_SETTEXTW,0,(LPARAM)s);
        NotifyWinEvent(EVENT_OBJECT_NAMECHANGE,status,OBJID_CLIENT,CHILDID_SELF);
        if(id)cue(id);
    }
    int voiceRate=0,voiceVolume=90;
    void narrate(const W& phrase,int fallback=0,bool force=false){
        say(phrase.c_str());sendText(phrase);
        if(!phrase.empty()&&(force||prompts)&&!recording){
            if(!prompt.speak(phrase,voiceRate,voiceVolume,fallback)&&fallback)cue(fallback,true);
        }
    }
    void info(){
        if(!dynamic())return;
        auto& e=publication.entries[current];
        int count=0,at=0;
        for(int i=e.first;i>=0&&i<e.last;++i){
            auto group=publication.clips[i].par;
            if(i==e.first||!group||group!=publication.clips[i-1].par)++count;
            if(i==segment)at=count;
        }
        auto t=segment<0?W(L"缺录音"):L"同步段 "+std::to_wstring(at)+L" / "+std::to_wstring(count);
        t+=playback.halves==2?L"  1×":playback.halves==3?L"  1.5×":L"  2×";
        SendMessageW(status,SB_SETTEXTW,1,(LPARAM)t.c_str());
        SendMessageW(status,SB_SETTEXTW,2,(LPARAM)worker.label());
    }
    DWORD pref(const W& key,DWORD initial){
        DWORD n=sizeof(DWORD),v=0;
        return prefs&&RegGetValueW(prefs,nullptr,key.c_str(),RRF_RT_REG_DWORD,nullptr,&v,&n)==ERROR_SUCCESS?v:initial;
    }
    void remember(const W& key,DWORD v){
        if(prefs)RegSetValueExW(prefs,key.c_str(),0,REG_DWORD,(BYTE*)&v,sizeof(v));
    }
    static W keyFor(const W& source,const W& root){
        unsigned long long hash=14695981039346656037ULL;
        for(wchar_t c:source.substr(source.find(root)==0?root.size():0))hash=(hash^c)*1099511628211ULL;
        return std::to_wstring(hash);
    }
    W locationKey(int row,int part)const{
        const auto& c=publication.clips[part];
        return keyFor(publication.entries[row].title+L"\n"+c.anchor+L"\n"+c.text,L"");
    }
    int markSlot=1;
    W place(bool mark)const{
        return identity+(mark?W(L".bookmark2")+(markSlot==1?W{}:L"."+std::to_wstring(markSlot)):W(L".resume2"));
    }
    bool save(bool mark=false){
        if(!prefs||!dynamic()||segment<0||identity.empty()||pendingSection>=0)return false;
        W key=place(mark),value=locationKey(current,segment);
        return RegSetValueExW(prefs,key.c_str(),0,REG_SZ,(BYTE*)value.c_str(),DWORD((value.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
    }
    bool locate(bool mark,int& row,int& part){
        W target=prefText((place(mark)).c_str());
        if(target.empty())return false;
        for(int i=0;i<size();++i){
            auto& e=publication.entries[i];
            for(int j=e.first;j>=0&&j<e.last;j++){
                if(!publication.clips[j].file.empty()&&locationKey(i,j)==target){row=i;part=j;return true;}
            }
        }
        return false;
    }
    bool restore(bool mark){
        int row,part;
        if(!locate(mark,row,part))return false;
        select(row,true,part);return true;
    }
    void checkMenus(){
        for(auto pair:{std::pair<int,bool>{Braille,displayMode==2},{OriginalDots,pref(L"OriginalDots",1)!=0},{DirectStar,displayMode==1},{Sim20,displayMode==20},{Sim40,displayMode==40},{ShowTree,sidebar},{Contrast,night},{Voice,prompts},{Continuous,continuous}})
            CheckMenuItem(GetMenu(window),pair.first,MF_BYCOMMAND|(pair.second?MF_CHECKED:MF_UNCHECKED));
    }
    void layout(){
        if(!body||!status)return;
        RECT rc{};GetClientRect(window,&rc);
        int w=rc.right,h=rc.bottom,split=sidebar?std::min(w/2,std::max(px(245),w*29/100)):0;
        int x=px(5),top=px(44);
        for(int i=0;i<8;i++){
            if(i==2||i==5)x+=px(6);
            MoveWindow(bar[i],x,px(2),px(38),px(38),TRUE);x+=px(39);
        }
        SendMessageW(status,WM_SIZE,0,0);RECT sr{};GetWindowRect(status,&sr);
        int parts[]={w-px(194),w-px(76),-1};SendMessageW(status,SB_SETPARTS,3,(LPARAM)parts);
        int height=std::max<int>(1,h-(sr.bottom-sr.top)-top);
        ShowWindow(list,sidebar?SW_SHOW:SW_HIDE);ShowWindow(tab,sidebar?SW_SHOW:SW_HIDE);
        MoveWindow(list,px(4),top,split>0?split-px(8):1,std::max(1,height-px(27)),TRUE);
        MoveWindow(tab,px(5),top+height-px(26),px(116),px(24),TRUE);
        int band=tactile?std::min(height/4,px(50)):0;
        int img=picture.pixels.empty()?0:std::min(height/3,px(230));
        ShowWindow(line,band?SW_SHOWNA:SW_HIDE);ShowWindow(illustration,img?SW_SHOWNA:SW_HIDE);
        MoveWindow(line,split,top+height-band,std::max(1,w-split),band,TRUE);
        MoveWindow(illustration,split,top,std::max(1,w-split),img,TRUE);
        MoveWindow(body,split,top+img,std::max(1,w-split),height-band-img,TRUE);
        if(rich){RECT r{};GetClientRect(body,&r);InflateRect(&r,-px(12),-px(9));SendMessageW(body,EM_SETRECT,0,(LPARAM)&r);}
    }
    void appearance(){
        auto old=font;
        font=CreateFontW(-MulDiv(point, dpi,72),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei");
        for(HWND h:{list,body,line})SendMessageW(h,WM_SETFONT,(WPARAM)font,TRUE);
        if(old)DeleteObject(old);
        TreeView_SetItemHeight(list,MulDiv(point,dpi,72)+px(6));
        TreeView_SetBkColor(list,night?RGB(0,0,0):GetSysColor(COLOR_WINDOW));
        TreeView_SetTextColor(list,night?RGB(255,245,90):RGB(0,0,190));
        if(rich)SendMessageW(body,EM_SETBKGNDCOLOR,!night,0);
        shown=-1;layout();checkMenus();
        if(dynamic())showText();
        InvalidateRect(window,nullptr,TRUE);
    }
    void showText(){
        const auto& e=publication.entries[current];info();follow();
        if(shown!=current){
            shown=current;
            SendMessageW(body,WM_SETREDRAW,FALSE,0);
            W s;ranges.clear();
            auto paragraph=[&](const W& line){
                if(!s.empty())s+=rich?L"\r":L"\r\n";
                LONG start=LONG(s.size());s+=line;
                return CHARRANGE{start,LONG(s.size())};
            };
            if(current==0&&!publication.title.empty()&&publication.title!=e.title)paragraph(publication.title);
            auto heading=paragraph(e.title);
            if(e.first<0)paragraph(L"此处缺少录音。");
            for(int j=e.first;j>=0&&j<e.last;j++){
                const auto& c=publication.clips[j];
                if(j>e.first&&c.par&&publication.clips[j-1].par==c.par){
                    ranges.push_back(ranges.back());continue;
                }
                ranges.push_back(j==e.first&&c.text==e.title?heading:paragraph(c.text.empty()?L"音频片段":c.text));
            }
            SetWindowTextW(body,s.c_str());
            if(rich){
                auto format=[&](int end,int pt,bool bold){
                    SendMessageW(body,EM_SETSEL,0,end);
                    CHARFORMAT2W f{};f.cbSize=sizeof(f);f.dwMask=CFM_COLOR|CFM_BOLD|CFM_SIZE|CFM_FACE;
                    f.dwEffects=bold?CFE_BOLD:0;
                    f.yHeight=pt*20;f.crTextColor=night?RGB(255,245,90):GetSysColor(COLOR_WINDOWTEXT);
                    std::copy_n(L"SimSun",7,f.szFaceName);
                    SendMessageW(body,EM_SETCHARFORMAT,SCF_SELECTION,(LPARAM)&f);
                };
                format(-1,point,false);
                PARAFORMAT2 para{};para.cbSize=sizeof(para);para.dwMask=PFM_SPACEAFTER;para.dySpaceAfter=200;
                SendMessageW(body,EM_SETPARAFORMAT,0,(LPARAM)&para);
                format(heading.cpMax,point+9,true);
            }
            SendMessageW(body,EM_SETSEL,0,0);
            SendMessageW(body,EM_SCROLLCARET,0,0);
            SendMessageW(body,WM_SETREDRAW,TRUE,0);InvalidateRect(body,nullptr,TRUE);
        }
        if(rich)SendMessageW(body,EM_HIDESELECTION,FALSE,0);
        if(segment>=0){
            auto range=ranges.at(segment-e.first);
            // Scroll the beginning (not the last line of a long paragraph) into view.
            SendMessageW(body,EM_SETSEL,range.cpMin,range.cpMin);
            SendMessageW(body,EM_SCROLLCARET,0,0);
            auto first=SendMessageW(body,EM_GETFIRSTVISIBLELINE,0,0);
            SendMessageW(body,EM_SETSEL,range.cpMin,range.cpMax);
            auto diff=first-SendMessageW(body,EM_GETFIRSTVISIBLELINE,0,0);
            if(diff)SendMessageW(body,EM_LINESCROLL,0,diff);
            NotifyWinEvent(EVENT_OBJECT_SELECTION,body,OBJID_CLIENT,CHILDID_SELF);
        }
    }
    HWND tree(int id){
        return CreateWindowExW(WS_EX_CLIENTEDGE,WC_TREEVIEWW,L"目录列表",WS_CHILD|WS_TABSTOP|TVS_HASLINES|TVS_LINESATROOT|TVS_HASBUTTONS|TVS_SHOWSELALWAYS|TVS_DISABLEDRAGDROP,
                0,0,0,0,window,(HMENU)(UINT_PTR)id,nullptr,nullptr);
    }
    void install(daisy::Book& bookData,int target=-1,bool pick=false,bool greet=false){
        auto pathKey=keyFor(bookData.source,root);
        auto newKey=keyFor(pathKey+L"|"+bookData.uid,L"");
        W title=L"无障碍学习软件 - ["+bookData.source.substr(bookData.source.find_last_of(L"\\/")+1)+L"]";
        if(bookData.skipped)title+=L"  已略过 "+std::to_wstring(bookData.skipped)+L" 个缺录音条目";
        std::vector<HTREEITEM> fresh;
        fresh.reserve(bookData.entries.size());
        HWND replacement=tree(203);
        if(!replacement)throw std::bad_alloc();
        if(icons)TreeView_SetImageList(replacement,icons,TVSIL_NORMAL);
        try{
            for(int i=0;i<int(bookData.entries.size());++i){
                auto& e=bookData.entries[i];
                TVINSERTSTRUCTW v{};v.hParent=e.parent<0?TVI_ROOT:fresh.at(e.parent);
                v.hInsertAfter=TVI_LAST;
                v.item.mask=TVIF_TEXT|TVIF_PARAM|TVIF_STATE|TVIF_IMAGE|TVIF_SELECTEDIMAGE;
                v.item.stateMask=TVIS_EXPANDED;v.item.state=TVIS_EXPANDED;
                v.item.pszText=e.title.data();v.item.lParam=i;
                auto h=TreeView_InsertItem(replacement,&v);
                if(!h)throw std::bad_alloc();
                fresh.push_back(h);
            }
            save();
        }catch(...){DestroyWindow(replacement);throw;}
        auto old=list;list=replacement;SetWindowLongPtrW(list,GWLP_ID,201);
        nodes.swap(fresh);publication=std::move(bookData);identity=std::move(newKey);
        if(!continuousChosen)continuous=publication.loose;
        current=0;segment=-1;shown=-1;DestroyWindow(old);
        SetWindowTextW(window,title.c_str());storeText(L"LastBook",pathKey);
        sidebar=true;appearance();if(IsWindowVisible(window))SetFocus(list);
        if(pick&&publication.loose){
            segment=publication.entries.front().first;showText();
            PostMessageW(home,WM_APP+22,0,0);return;
        }
        if(target>=0){select(target,true);return;}
        int row=0,part=publication.entries[0].first;
        bool restored=locate(false,row,part);
        if(!restored&&publication.legacy&&size()>1&&publication.entries[1].first>=0){
            row=1;part=publication.entries[row].first;
        }
        if(part<0){
            while(row<size()&&publication.entries[row].first<0)++row;
            if(row>=size())return;
            part=publication.entries[row].first;
        }
        if(greet){
            current=row;segment=part;showText();
            greetingWait=true;greetingFull=restored||publication.loose;
            queueText(greeting,CueWelcome);return;
        }
        announce(row,part,restored||publication.loose);
    }
    void printSection(){
        stop();

        if(!rich||!dynamic()){say(L"请先打开教材。");return;}
        PRINTDLGW pd{};pd.lStructSize=sizeof(pd);pd.hwndOwner=window;
        pd.Flags=PD_RETURNDC|PD_NOSELECTION|PD_NOPAGENUMS|PD_USEDEVMODECOPIESANDCOLLATE;
        if(PrintDlgW(&pd)){
            const bool wasNight=night;
            if(wasNight){night=false;appearance();}
            HDC dc=pd.hDC;
            FORMATRANGE range{};range.hdc=range.hdcTarget=dc;
            range.rcPage={0,0,MulDiv(GetDeviceCaps(dc,HORZRES),1440,GetDeviceCaps(dc,LOGPIXELSX)),
                MulDiv(GetDeviceCaps(dc,VERTRES),1440,GetDeviceCaps(dc,LOGPIXELSY))};
            range.rc=range.rcPage;InflateRect(&range.rc,-540,-540);
            range.chrg.cpMax=-1;
            DOCINFOW job{};job.cbSize=sizeof(job);job.lpszDocName=publication.entries[current].title.c_str();
            bool ok=StartDocW(dc,&job)>0;
            if(ok){
                LONG len=GetWindowTextLengthW(body);
                while(ok&&range.chrg.cpMin<len){
                    if(StartPage(dc)<=0){ok=false;break;}
                    LONG next=LONG(SendMessageW(body,EM_FORMATRANGE,TRUE,(LPARAM)&range));
                    ok=next>range.chrg.cpMin&&EndPage(dc)>0;
                    range.chrg.cpMin=next;
                }
                if(ok)ok=EndDoc(dc)>0;else AbortDoc(dc);
            }
            SendMessageW(body,EM_FORMATRANGE,FALSE,0);DeleteDC(dc);
            if(wasNight){night=true;appearance();}
            say(ok?L"已提交打印。":L"未完成打印。");
        }
        if(pd.hDevMode)GlobalFree(pd.hDevMode);
        if(pd.hDevNames)GlobalFree(pd.hDevNames);
    }
    void action(int id){
        if(nodes.empty()&&id!=PickFolder&&id!=Refresh&&id!=PickDisc&&id!=Open&&id!=ChangeBook&&id!=Help&&id!=Leave&&id!=Guide&&id!=ShowPdf&&id!=About&&id!=Voice)return;
        switch(id){
        case Braille:toggleBraille();break;
        case Sim20:case Sim40:case DirectStar:setDisplay(id==Sim20?20:id==Sim40?40:1);break;
        case DotPrev:case DotNext:case DotCursor:case DotRate:case DotTest:displayAction(id);break;
        case PluginInfo:pluginInfo();break;
        case OriginalDots:{
            remember(L"OriginalDots",!pref(L"OriginalDots",1));
            if(display.process){int mode=displayMode;displayMode=0;setDisplay(mode);}
            checkMenus();break;
        }
        case Legacy:legacyReader();break;
        case About:MessageBoxW(owner(),L"大音无障碍学习软件 R2.7\n视障学生声音场景融合出版工程\n离线阅读及语音查找",L"关于",MB_OK);break;
        case ShowPdf:publicationHelp();break;
        case Open:choose();break;
        case PickFolder:openFolder();break;
        case PickDisc:request(Disc);break;
        case Recover:reopen(true);break;
        case Refresh:
            if(!external.empty()&&external.back()!=L'\\')request(Direct,external);
            else request(Scan,external);
            break;
        case Leave:PostMessageW(window,WM_CLOSE,0,0);break;
        case Print:printSection();break;
        case Play:playPause();break;
        case Halt:stop();SendMessageW(body,EM_SETSEL,-1,0);say(L"已停止。",CueStop);break;
        case PrevSection:case NextSection:paragraph(id==PrevSection?-1:1);break;
        case ResetSize:point=12;remember(L"Size",point);appearance();break;
        case Slower:case Faster:case Normal:rate(id==Normal?-2:id==Slower?-1:1);break;
        case Forward:case Rewind:jump(id==Forward?5:-5);break;
        case Louder:case Quieter:
            playback.volume(id==Louder?10:-10);
            narrate(L"音量百分之"+std::to_wstring(playback.gain));break;
        case Previous:case Next:
            if(segment>=0){
                const auto& e=publication.entries[current];
                int delta=id==Previous?-1:1;
                int next=segment+delta;
                auto& clips=publication.clips;
                auto here=clips[segment].par;
                while(next>=e.first&&next<e.last&&(clips[next].file.empty()||
                      (here&&clips[next].par==here)))next+=delta;
                if(next>=e.first&&next<e.last)startClip(firstInPar(e.first,next),false);
                else if(current+delta>=0&&current+delta<size()){
                    for(int i=current+delta;i>=0&&i<size();i+=delta){
                        auto& dest=publication.entries[i];
                        if(dest.first<0)continue;
                        int part=delta<0?dest.last-1:dest.first;
                        for(;part>=dest.first&&part<dest.last;part+=delta){
                            if(!publication.clips[part].file.empty()){select(i,false,firstInPar(dest.first,part));return;}
                        }
                    }
                    say(L"已到边界。",delta<0?CueFirst:CueLast);
                }
                else say(L"已到本节边界。",delta<0?CueFirst:CueLast);
            }
            break;
        case UpLevel:case DownLevel:{
            int parent=publication.entries[current].parent;
            if(id==UpLevel&&parent>=0)select(parent);
            else if(id==DownLevel&&current+1<size()&&publication.entries[current+1].parent==current)select(current+1);
            else say(id==UpLevel?L"已到顶层。":L"没有下级目录。",id==UpLevel?CueFirst:CueLast);
            break;
        }
        case ChangeBook:cycle();break;
        case Model:
            if(recording||worker.engine.process||lookup.busy()){say(L"请在语音查找结束后切换。");break;}
            worker.change();info();
            if(worker.active==Recognition::None)say(L"未安装识别模型，请用左右键。",CueFail);
            else if(worker.active==Recognition::Small)say(L"当前使用 Small 模型。",CueSmall);
            else say(L"当前使用 Base 模型。",CueBase);
            break;
        case TrackMenu:
            if(publication.loose)trackList();
            else say(L"请在左侧选择普通音频文件夹。",CueFolder);
            break;
        case SpeakList:readDirectory();break;
        case VoiceFaster:case VoiceSlower:case VoiceLouder:case VoiceQuieter:
            if(id==VoiceFaster||id==VoiceSlower)voiceRate=std::clamp(voiceRate+(id==VoiceFaster?1:-1),-5,5);
            else voiceVolume=std::clamp(voiceVolume+(id==VoiceLouder?10:-10),10,100);
            remember(L"VoiceRate",voiceRate+5);remember(L"VoiceVolume",voiceVolume);
            narrate(L"提示语速第"+std::to_wstring(voiceRate+6)+L"档，音量百分之"+std::to_wstring(voiceVolume),CueOn,true);
            break;
        case Voice:stop();prompts=!prompts;remember(L"Voice",prompts);
            say(prompts?L"中文提示已打开。":L"中文提示已关闭。");cue(prompts?CueOn:CueOff,true);break;
        case Contrast:if(home)InvalidateRect(home,nullptr,TRUE);night=!night;remember(L"Contrast",night);appearance();break;
        case Zoom:case Smaller:point=std::clamp(point+(id==Zoom?2:-2),12,32);remember(L"Size",point);appearance();break;
        case FocusText:if(GetFocus()==body&&!sidebar){sidebar=true;layout();}
            SetFocus(GetFocus()==body?list:body);break;
        case ShowTree:sidebar=!sidebar;layout();SetFocus(sidebar?list:body);break;
        case ImportMarks:importBookmarks();break;
        case AddMark:{
            markSlot=1+int(pref(identity+L".slot",prefText((identity+L".bookmark2").c_str()).empty()?0:1)%5);
            if(save(true)){
                remember(identity+L".slot",markSlot);
                narrate(L"已保存书签"+std::to_wstring(markSlot),CueMark);
            }else say(L"书签未保存。",CueSaveFail);
            break;
        }
        case ReadMark:case Mark2:case Mark3:case Mark4:case Mark5:
            markSlot=id==ReadMark?1:id-Mark2+2;
            if(!restore(true))say(L"此位置没有书签。",CueNoMark);
            break;
        case Continuous:stop();continuousChosen=true;continuous=!continuous;
            say(continuous?L"连续播放已打开。":L"连续播放已关闭。",continuous?CueContinuous:CueSingle);break;
        case Help:stop();say(L"正在播放按键说明。");cue(CueHelp,true);break;
        case Guide:stop();MessageBoxW(owner(),L"封面：按住空格说话，左右切曲，上减速，下加速。\n阅读：空格播放或暂停，左右换句（同步段），上下换段（标题），Esc 停止。\n按住 Ctrl 时，左右快退快进，上下调音量，加减号调速。\nCtrl+D 添加书签，Ctrl+1 到 5 返回对应书签。",L"无障碍学习软件 · 按键说明",MB_OK);break;
        }
        checkMenus();
    }
    void makeView(HWND w){
        auto dc=GetDC(w);dpi=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(w,dc);
        loadArt();
        bool test=GetEnvironmentVariableW(L"DAYIN_UI_TEST",nullptr,0)!=0;
        RegCreateKeyExW(HKEY_CURRENT_USER,test?L"Software\\Dayin\\ReaderTest":L"Software\\Dayin\\Reader",0,nullptr,0,KEY_READ|KEY_WRITE,nullptr,&prefs,nullptr);
        point=std::clamp(int(pref(L"Size",12)),12,32);
        voiceRate=std::clamp(int(pref(L"VoiceRate",5)),0,10)-5;
        voiceVolume=std::clamp(int(pref(L"VoiceVolume",90)),10,100);
        night=pref(L"Contrast",0)!=0;prompts=pref(L"Voice",1)!=0;
        auto menu=createMenus();shelfMenu=CreatePopupMenu();
        InsertMenuW(GetSubMenu(menu,0),4,MF_BYPOSITION|MF_POPUP,(UINT_PTR)shelfMenu,L"教材列表");
        SetMenu(w,menu);refreshMenu();
        tip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP,0,0,0,0,w,nullptr,nullptr,nullptr);
        int i=0;
        for(auto a:actions){
            auto b=CreateWindowW(L"BUTTON",a.label,WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,0,0,0,0,w,(HMENU)(UINT_PTR)a.id,nullptr,nullptr);
            bar[i++]=b;
            TOOLINFOW t{};t.cbSize=sizeof(t);t.uFlags=TTF_IDISHWND|TTF_SUBCLASS;t.hwnd=w;t.uId=(UINT_PTR)b;
            t.lpszText=const_cast<wchar_t*>(a.label);
            SendMessageW(tip,TTM_ADDTOOLW,0,(LPARAM)&t);
        }
        tab=CreateWindowW(L"STATIC",L"导航栏",WS_VISIBLE|WS_CHILD|SS_CENTER|SS_CENTERIMAGE|SS_SUNKEN,0,0,0,0,w,nullptr,nullptr,nullptr);
        illustration=CreateWindowW(L"STATIC",L"教材插图",WS_CHILD|SS_OWNERDRAW,0,0,0,0,w,(HMENU)211,nullptr,nullptr);
        line=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|ES_READONLY|ES_AUTOHSCROLL,0,0,0,0,w,(HMENU)212,nullptr,nullptr);
        list=tree(201);
        status=CreateWindowW(STATUSCLASSNAMEW,nullptr,WS_VISIBLE|WS_CHILD|SBARS_SIZEGRIP,0,0,0,0,w,nullptr,nullptr,nullptr);
        const DWORD style=WS_VISIBLE|WS_CHILD|WS_TABSTOP|ES_READONLY|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL;
        body=CreateWindowExW(WS_EX_CLIENTEDGE,L"RichEdit20W",L"",style,0,0,0,0,w,(HMENU)202,nullptr,nullptr);
        rich=body!=nullptr;
        if(!body)body=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",style,0,0,0,0,w,(HMENU)202,nullptr,nullptr);
        if(!line||!illustration||!list||!body||!status||!SetTimer(w,1,50,nullptr))throw std::runtime_error("controls");
        if(rich){SendMessageW(body,EM_AUTOURLDETECT,FALSE,0);SendMessageW(body,EM_EXLIMITTEXT,0,1024*1024);}
        appearance();
        say(L"文件菜单可打开教材、文件夹或光盘。");
    }
