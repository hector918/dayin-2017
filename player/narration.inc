    // A single cancellable sequence owns its completion action. An explicit
    // navigation/record command invalidates both the audio and the pending book.
    std::deque<W> phrases;
    std::unique_ptr<daisy::Book> pendingBook;
    int pendingRow=-1,firstFallback=0;
    bool sequencing=false;
    void cancelSpeech(){
        phrases.clear();pendingBook.reset();pendingRow=-1;sequencing=false;
    }
    void enqueue(const W& s){
        // Bound the total spoken characters as well as the number of entries.
        for(size_t pos=0;pos<s.size()&&phrases.size()<2048;){
            size_t end=std::min(s.size(),pos+160);
            auto br=s.find_first_of(L"\n\r",pos);
            if(br<end)end=br;
            if(end>pos&&end<s.size()&&IS_HIGH_SURROGATE(s[end-1]))--end;
            auto piece=daisy::trim(s.substr(pos,end-pos));
            if(!piece.empty())phrases.push_back(std::move(piece));
            pos=end+(end==br);
        }
    }
    void pumpSpeech(){
        if(!sequencing||prompt.process)return;
        if(!phrases.empty()){
            auto text=std::move(phrases.front());phrases.pop_front();
            say(text.c_str());sendText(text);
            if(prompt.speak(text,voiceRate,voiceVolume,firstFallback)){
                firstFallback=0;return;
            }
            phrases.clear();
        }
        sequencing=false;
        if(pendingBook){
            auto book=std::move(pendingBook);int row=pendingRow;pendingRow=-1;
            install(*book,row);present();refreshMenu();
        }
    }
    void queueText(const W& s,int fallback){
        prompt.reset();firstFallback=fallback;enqueue(s);sequencing=true;pumpSpeech();
    }
    void readNames(const W& label,const std::vector<W>& names,bool ambiguous=false){
        prompt.reset();phrases.clear();firstFallback=ambiguous?CueAmbiguous:CueNoVoice;
        enqueue(label+L"共"+std::to_wstring(names.size())+L"项。");
        for(size_t i=0;i<std::min<size_t>(names.size(),1024);++i)
            enqueue(names[i].substr(0,120)+L"。");
        if(names.size()>1024)enqueue(L"还有更多，请缩小范围。");
        enqueue(ambiguous?L"想听哪一个？请加上期数或上级名称再说。":L"您想听哪一个？");
        sequencing=true;pumpSpeech();
    }
    void readDirectory(){
        int parent=publication.entries[current].parent;
        if(current+1<size()&&publication.entries[current+1].parent==current)parent=current;
        std::vector<W> items;
        for(auto& e:publication.entries)if(e.parent==parent)items.push_back(e.title);
        stop();readNames(parent<0?L"目录。":publication.entries[parent].title+L"包含。",items);
    }
    bool speakFolder(const W& speech){
        W key=library::clean(speech);
        if(key.rfind(L"播放",0)==0||key.rfind(L"请播放",0)==0)return false;
        for(auto p:{L"我想听",L"我要听",L"搜索",L"查找",L"听一下",L"听"})
            if(key.rfind(p,0)==0){key.erase(0,wcslen(p));break;}
        if(key.empty()||key.rfind(L"曲目",0)==0)return false;
        std::vector<W> items;
        std::set<W> seen;
        std::function<void(const Folder&,W)> visit=[&](const Folder& node,W parent){
            for(auto& child:node.children){
                W name=library::clean(child.label);
                if(name==key||parent+name==key){
                    for(auto& sub:child.children)
                        if(seen.insert(sub.label).second)items.push_back(sub.label);
                }
                visit(child,name);
            }
        };
        visit(treeRoot,L"");
        if(items.empty())return false;
        stop();readNames(key+L"包含。",items);return true;
    }
    Device menuVoice;
    void menuSpeech(WPARAM wp,LPARAM lp){
        auto flags=HIWORD(wp);
        menuVoice.reset();
        if(!lp){if(displayMode==2&&dynamic())follow();return;}
        if(!prompts||recording||(flags&MF_SEPARATOR))return;
        wchar_t text[256]{};
        if(!GetMenuStringW(HMENU(lp),LOWORD(wp),text,256,(flags&MF_POPUP)?MF_BYPOSITION:MF_BYCOMMAND))return;
        W label=text;
        label=label.substr(0,label.find_first_of(L"\t("));
        label.erase(std::remove(label.begin(),label.end(),L'&'),label.end());
        if(!label.empty()){
            // Keep the active page while the user operates the display menu.
            if(displayMode==2)sendText(label);
            if(!sequencing)menuVoice.speak(label,voiceRate,voiceVolume,0);
        }
    }
