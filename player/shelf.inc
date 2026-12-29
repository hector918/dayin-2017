    // Internal nodes group folders. Only leaves refer to the sorted library.
    struct Folder {
        W label;
        std::vector<Folder> children;
        std::vector<int> books;
    };
    Folder treeRoot;
    static W caption(W s){
        for(size_t p=0;(p=s.find(L'&',p))!=W::npos;p+=2)s.insert(p,1,L'&');
        return s;
    }
    void groupBooks(){
        treeRoot={};
        for(int i=0;i<int(paths.size());++i){
            W dir=daisy::folder(paths[i]);
            std::vector<W> levels;
            while(!dir.empty()&&dir!=root&&dir!=external){
                dir.pop_back();
                auto cut=dir.find_last_of(L"\\/");
                if(cut==W::npos)break;
                W name=dir.substr(cut+1);
                if(!_wcsicmp(name.c_str(),L"data"))break;
                W title=library::spokenFolder(name);
                if(title.empty())title=name;
                if(!title.empty()&&(levels.empty()||levels.back()!=title))levels.push_back(title);
                dir.resize(cut+1);
            }
            if(levels.empty())levels.push_back(bookLabel(paths[i]));
            Folder* node=&treeRoot;
            for(auto it=levels.rbegin();it!=levels.rend();++it){
                auto& v=node->children;
                auto found=std::find_if(v.begin(),v.end(),[&](const Folder& f){return f.label==*it;});
                if(found!=v.end())node=&*found;
                else{v.push_back({*it,{},{}});node=&v.back();}
            }
            node->books.push_back(i);
        }
    }
    using Popup=std::unique_ptr<std::remove_pointer_t<HMENU>,decltype(&DestroyMenu)>;
    Popup branch(const Folder& node){
        Popup menu(CreatePopupMenu(),DestroyMenu);
        if(!menu)throw std::bad_alloc();
        for(auto& sub:node.children){
            auto name=caption(sub.label);
            if(sub.children.empty()&&sub.books.size()==1)
                AppendMenuW(menu.get(),MF_STRING,ShelfBase+sub.books.front(),name.c_str());
            else{
                auto child=branch(sub);
                if(AppendMenuW(menu.get(),MF_POPUP,(UINT_PTR)child.get(),name.c_str()))child.release();
            }
        }
        for(int index:node.books){
            W name=node.books.size()>1?displayPath(paths[index],root):node.label;
            AppendMenuW(menu.get(),MF_STRING,ShelfBase+index,caption(name).c_str());
        }
        return menu;
    }
    void chooseGroup(size_t index){
        if(index>=treeRoot.children.size())return;
        auto& node=treeRoot.children[index];
        if(node.children.empty()&&node.books.size()==1){
            request(Direct,paths[node.books.front()],0,true);return;
        }
        auto menu=branch(node);
        POINT p{unit(strip),unit(int(index)*37)};ClientToScreen(home,&p);
        int id=TrackPopupMenu(menu.get(),TPM_RETURNCMD,p.x,p.y,0,home,nullptr);
        if(id)PostMessageW(home,WM_COMMAND,id,0);
    }
    void trackList(){
        if(!publication.loose||!dynamic())return;
        Popup menu(CreatePopupMenu(),DestroyMenu);
        if(!menu)return;
        HMENU page=menu.get();
        for(int i=0;i<size();++i){
            if(size()>30&&i%30==0){
                Popup child(CreatePopupMenu(),DestroyMenu);
                W label=std::to_wstring(i+1)+L" 至 "+std::to_wstring(std::min(size(),i+30));
                if(!child||!AppendMenuW(menu.get(),MF_POPUP,(UINT_PTR)child.get(),label.c_str()))return;
                page=child.release();
            }
            AppendMenuW(page,MF_STRING|(i==current?MF_CHECKED:0),i+1,caption(publication.entries[i].title).c_str());
        }
        POINT p{};GetCursorPos(&p);
        auto path=publication.source;
        int id=TrackPopupMenu(menu.get(),TPM_RETURNCMD,p.x,p.y,0,home,nullptr);
        prompt.reset();
        if(id>0&&id<=size()&&path==publication.source)select(id-1,true);
    }
    void refreshHome(){
        groupBooks();
        if(!home)return;
        for(int i:{FileOptions,Overflow})if(auto b=GetDlgItem(home,i))DestroyWindow(b);
        for(int i=0;i<12;++i)if(auto b=GetDlgItem(home,ShelfBase+i))DestroyWindow(b);
        strip=106;
        auto& top=treeRoot.children;
        size_t count=std::min<size_t>(12,top.size());
        for(size_t i=0;i<count;++i)strip=std::max(strip,std::min(280,30+19*int(top[i].label.size())));
        if(top.empty())button(FileOptions,L"打开教材",0,0,strip,37);
        for(size_t i=0;i<count;++i)button(ShelfBase+i,top[i].label.c_str(),0,37*i,strip,37);
        if(top.size()>12)button(Overflow,L"全部教材",0,444,strip,37);
        InvalidateRect(home,nullptr,TRUE);
    }
