    W greeting;
    static W welcomeFile(const W& path){
        if(!daisy::plainFile(path))return {};
        Handle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
        if(file.get()==INVALID_HANDLE_VALUE){file.release();return {};}
        char buf[2048];DWORD n=0;
        if(!ReadFile(file.get(),buf,sizeof(buf),&n,nullptr)||!n)return {};
        wchar_t text[2048];
        for(auto cp:{65001,936}){
            int len=MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,buf,n,text,2048);
            if(len)return daisy::trim(W(text,len).substr(text[0]==0xfeff?1:0,512));
        }
        return {};
    }
    struct Shelf {
        W greeting;
        bool pick=false;
        int entry=-1;
        bool skipped=false,limited=false,refresh=false;
        daisy::Book book;
        std::vector<W> files;
        W external;
    };
    Background<Shelf> books;
    Output playback;
    Reconnect retry;
    bool deviceLost=false;
    W external;
    HMENU shelfMenu{};
    bool pendingFull=false;
    int pendingSection=-1,pendingPart=-1;
    bool loadingCue=false,seekingCue=false;
    ULONGLONG started=0;
    W prefText(const wchar_t* name){
        wchar_t buf[MAX_PATH]{};DWORD bytes=sizeof(buf);
        if(prefs&&RegGetValueW(prefs,nullptr,name,RRF_RT_REG_SZ,nullptr,buf,&bytes)==ERROR_SUCCESS)return buf;
        return {};
    }
    void storeText(const wchar_t* name,const W& value){
        if(prefs)RegSetValueExW(prefs,name,0,REG_SZ,(BYTE*)value.c_str(),DWORD((value.size()+1)*sizeof(wchar_t)));
    }
    static W displayPath(W file,const W& base){
        if(file.find(base)==0)file.erase(0,base.size());
        if(!file.empty()&&file.back()==L'\\')file.pop_back();
        return file;
    }
    void refreshMenu(){
        refreshHome();
        if(!shelfMenu)return;
        while(GetMenuItemCount(shelfMenu)>0)DeleteMenu(shelfMenu,0,MF_BYPOSITION);
        for(size_t i=0;i<paths.size();++i){
            W label=displayPath(paths[i],root);
            for(size_t n=0;(n=label.find(L'&',n))!=W::npos;n+=2)label.insert(n,1,L'&');
            AppendMenuW(shelfMenu,MF_STRING|(paths[i]==publication.source?MF_CHECKED:0),ShelfBase+i,label.c_str());
        }
        if(paths.empty())AppendMenuW(shelfMenu,MF_GRAYED,0,L"暂无教材");
    }
    enum Source {Startup,Scan,Direct,Disc,Rotate};
    void request(Source mode,W input={},int direction=0,bool pick=false){
        stop();initialScan=mode==Startup;started=GetTickCount64();loadingCue=true;
        say(L"正在打开教材。");
        auto base=root;
        auto previous=publication.source;
        auto last=prefText(L"LastBook");
        auto candidates=(mode==Direct||mode==Rotate)?paths:std::vector<W>{};
        auto ext=external;
        W saved=mode==Startup?prefText(L"External"):W{};
        books.submit([=](Shelf& s,const std::atomic<bool>& cancel) mutable {
            s.pick=pick;
            if(mode==Startup)s.greeting=welcomeFile(base+L"welcome.txt");
            s.refresh=mode!=Direct&&mode!=Rotate;
            auto add=[&](const W& path){
                if(s.files.size()>=1024){s.limited=true;return;}
                if(std::find(s.files.begin(),s.files.end(),path)==s.files.end())s.files.push_back(path);
            };
            auto scan=[&](W path){
                if(path.empty())return;
                if(path.back()!=L'\\')path+=L'\\';
                daisy::Issues issues;
                for(auto& f:daisy::discover(path,&cancel,&issues))add(f);
                if(issues.total)s.limited=true;
            };
            W wanted;
            if(mode==Direct||mode==Rotate){
                s.files=candidates;s.external=ext;
                if(mode==Direct){
                    wanted=input;
                    if(std::find(s.files.begin(),s.files.end(),input)==s.files.end()){
                        if(s.files.size()>=1024)throw daisy::Error();
                        add(input);s.external=input;
                    }
                }
            }else if(mode==Disc){
                DWORD mask=GetLogicalDrives();
                for(int i=0;i<26&&!cancel;++i)if(mask&(1u<<i)){
                    W drive=L"A:\\";drive[0]+=i;
                    if(GetDriveTypeW(drive.c_str())==DRIVE_CDROM)scan(drive);
                }
            }else if(mode==Scan&&!input.empty()){
                if(input.back()!=L'\\')input+=L'\\';
                scan(input);s.external=input;
            }else{
                scan(base+L"Release\\data\\");scan(base+L"data\\");
                if(mode==Startup&&s.files.empty()&&!saved.empty()){
                    if(saved.back()==L'\\')scan(saved);else add(saved);
                    s.external=saved;
                }
            }
            if(s.files.empty())throw daisy::Error();
            size_t start=0;
            for(size_t i=0;i<s.files.size();i++){
                if(mode==Rotate&&s.files[i]==previous)start=(i+1)%s.files.size();
                if(mode==Direct&&s.files[i]==wanted)start=i;
                if((mode==Startup||mode==Scan)&&keyFor(s.files[i],base)==last)start=i;
            }
            for(size_t n=0;n<s.files.size()&&!cancel;++n){
                if(direction&&((direction<0&&n>start)||(direction>0&&start+n>=s.files.size())))break;
                const auto& file=s.files[direction<0?start-n:(start+n)%s.files.size()];
                try{
                    auto b=daisy::load(file,&cancel);
                    daisy::studentView(b);
                    // Check the incoming edge on the loader thread. A valid
                    // OPF or WAV extension alone cannot prove it will decode.
                    if(direction){
                        int row=direction>0?0:int(b.entries.size())-1;
                        auto probe=std::make_unique<Sound>();
                        int16_t samples[256];
                        while(row>=0&&row<int(b.entries.size())&&!cancel){
                            const auto& e=b.entries[row];
                            if(e.first>=0){
                                const auto& clip=b.clips[e.first];
                                if(probe->range(clip.file,clip.begin,clip.end,true)==Sound::Ok){
                                    probe->render(samples,128);
                                    if(!probe->bad&&probe->position>ULONGLONG(clip.begin)){s.entry=row;break;}
                                }
                                s.skipped=true;
                            }
                            row+=direction;
                        }
                        if(s.entry<0)throw daisy::Error();
                    }
                    s.book=std::move(b);return;
                }catch(const std::bad_alloc&){throw;}
                catch(const std::exception&){if(mode==Direct&&!direction)throw;s.skipped=true;}
            }
            throw daisy::Error();
        });
    }
    void openFolder(){
        stop();cue(CueFolder);
        BROWSEINFOW b{};b.hwndOwner=owner();b.lpszTitle=L"选择一期教材的文件夹，或包含多期教材的总目录";
        b.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE|BIF_EDITBOX;
        auto id=SHBrowseForFolderW(&b);
        if(!id)return;
        wchar_t path[MAX_PATH]{};
        bool ok=SHGetPathFromIDListW(id,path);CoTaskMemFree(id);
        if(ok)request(Scan,path);
    }
    void cycle(){
        if(paths.empty()){choose();return;}
        if(paths.size()==1){say(L"当前只有一本教材。",CueOnly);return;}
        request(Rotate);
    }
    void lost(){
        deviceLost=true;
        if(retry.schedule(GetTickCount64()))say(L"声音中断，正在重新打开声卡。");
        else say(L"请检查耳机或声卡。可从播放菜单恢复声音。");
    }
    void reopen(bool manual){
        if(!dynamic())return;
        int row=pendingSection>=0?pendingSection:current;
        int part=pendingSection>=0?pendingPart:segment;
        auto attempts=retry.attempts;
        bool full=playing;
        if(part<0){select(row);return;}
        if(publication.loose&&pendingSection<0&&(playback.process||deviceLost)){
            auto frame=playback.position;
            stop();playing=full;
            playRange(publication.clips[part].file,frame>44100?frame-44100:0,0);
        }else select(row,full,part);
        if(!manual)retry.attempts=attempts;
    }
    void playRange(const W& path,ma_uint64 begin,ma_uint64 end){
        started=GetTickCount64();seekingCue=true;
        if(!playback.start(path,begin,end)){playback.position=begin;lost();}
    }
    void announce(int row,int part,bool full){
        if(publication.loose&&publication.announcement.empty()){select(row,true,part);return;}
        // Use the publisher recording first. In old NCC issues the second heading
        // distinguishes volumes whose first recording is identical.
        int heading=publication.legacy&&size()>1&&publication.entries[1].first>=0?1:0;
        if(publication.announcement.empty()&&row==heading&&part==publication.entries[heading].first){
            select(row,full,part);return;
        }
        if(!publication.announcement.empty()){
            syncing=true;current=row;segment=part;
            TreeView_SelectItem(list,nodes[row]);TreeView_EnsureVisible(list,nodes[row]);syncing=false;
            showText();
            stop();playRange(publication.announcement,0,0);
        }else if(publication.entries[heading].first>=0){
            select(heading);
        }else{select(row,full,part);return;}
        pendingSection=row;pendingPart=part;pendingFull=full;
    }
    void afterTitle(){
        int row=pendingSection,part=pendingPart;
        bool welcome=welcomePending,full=pendingFull;
        if(row>=0){select(row,full,part);welcomePending=welcome;}
    }
    void pollBackground(){
        Shelf next;
        int state=books.take(next);
        if(state){
            prompt.reset();
            loadingCue=false;
            if(state<0){say(L"没有找到可播放的教材。请检查文件夹或打开其他教材。",CueEmpty);return;}
            bool first=!dynamic();
            if(next.refresh||paths!=next.files)index.reset();
            if(first)greeting=std::move(next.greeting);
            bool greet=first&&prompts&&!greeting.empty()&&!next.skipped&&!next.limited;
            install(next.book,next.entry,next.pick,greet);
            if(!initialScan)present();
            paths=std::move(next.files);external=std::move(next.external);
            storeText(L"External",external);refreshMenu();
            welcomePending=first&&prompts&&!greet;
            if(next.limited)say(L"部分目录未能读取，请检查配书报告。",CueLimit);
            else if(next.skipped)say(L"已跳过损坏的教材。",CueSkip);
        }else if(books.busy()&&loadingCue&&GetTickCount64()-started>=600){
            loadingCue=false;cue(CueLoading);
        }
    }
