    // MSIDE stores five fixed-size records. Never follow the recorded paths:
    // only match a unique SMIL reference and text ID in the already-open book.
    int importRecords(const std::vector<char>& data){
        if(!dynamic()||publication.loose||data.size()!=15464)return 0;
        auto field=[&](size_t pos){
            const char* start=data.data()+pos;
            auto end=std::find(start,start+1025,'\0');
            if(end==start+1025||end==start)return W{};
            wchar_t buf[1025]{};
            int n=MultiByteToWideChar(936,MB_ERR_INVALID_CHARS,start,int(end-start),buf,1025);
            W text(buf,n);return text.substr(text.find_last_of(L"\\/")+1);
        };
        int done=0,slot=markSlot;
        for(int j=0;j<5;++j){
            size_t pos=20+3092*j;
            W name=field(pos),smil=field(pos+1025),text=field(pos+2050);
            W source=publication.source.substr(publication.source.find_last_of(L"\\/")+1);
            if(_wcsicmp(name.c_str(),source.c_str())||text.empty()||smil.find(L'#')==W::npos)continue;
            W key;bool ambiguous=false;size_t group=0;
            for(int i=0;i<size()&&!ambiguous;++i){
                auto& e=publication.entries[i];
                for(int k=e.first;k>=0&&k<e.last;++k){
                    auto& c=publication.clips[k];
                    if(c.file.empty()||c.textId!=text)continue;
                    auto anchor=c.anchor.substr(0,c.anchor.rfind(L'/'));
                    anchor=anchor.substr(anchor.find_last_of(L"\\/")+1);
                    if(_wcsicmp(anchor.c_str(),smil.c_str()))continue;
                    if(group&&group==c.par)continue;
                    group=c.par;
                    if(!key.empty()){ambiguous=true;break;}
                    key=locationKey(i,k);
                }
            }
            if(ambiguous||key.empty())continue;
            markSlot=j+1;
            auto dest=place(true);
            if(prefText(dest.c_str()).empty()){
                storeText(dest.c_str(),key);
                if(prefText(dest.c_str())==key)++done;
            }
        }
        markSlot=slot;
        return done;
    }
    void importBookmarks(){
        if(publication.loose){say(L"请先打开对应的 DAISY 教材。");return;}
        stop();
        wchar_t path[MAX_PATH]{};
        OPENFILENAMEW d{};d.lStructSize=sizeof d;d.hwndOwner=window;
        d.lpstrFilter=L"原版书签\0*.bm\0\0";d.lpstrFile=path;d.nMaxFile=MAX_PATH;
        d.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR;
        if(!GetOpenFileNameW(&d))return;
        int n=0;
        Handle f(CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
        if(f.get()==INVALID_HANDLE_VALUE)f.release();
        LARGE_INTEGER length{};DWORD read=0;
        std::vector<char> buf(15464);
        if(f&&GetFileSizeEx(f.get(),&length)&&length.QuadPart==15464&&
           ReadFile(f.get(),buf.data(),15464,&read,nullptr)&&read==15464)n=importRecords(buf);
        W message=L"导入了"+std::to_wstring(n)+L"个书签。已有书签和未能匹配的位置已跳过。";
        narrate(message,n?CueMark:CueNoMark);
        MessageBoxW(window,message.c_str(),L"旧版书签",MB_OK);
    }
