#pragma once
#include "daisy.hpp"
#include "catalog.hpp"
#include <set>

namespace library {
using daisy::W;
inline W clean(W s){
    s=daisy::alias(daisy::trim(s));
    s.erase(std::remove_if(s.begin(),s.end(),[](wchar_t c){
        return std::wstring_view(L" ，。？！、,.?!\t\r\n").find(c)!=W::npos;
    }),s.end());
    return s;
}
inline W spokenFolder(W s){
    for(auto tag:{L"book",L"music",L"daisy"})if(daisy::suffix(s,tag))s.resize(s.size()-wcslen(tag));
    auto first=s.find_first_not_of(L"0123456789 ");
    if(first!=W::npos)s.erase(0,first);
    return clean(s);
}
struct Hit {int book=-1,row=-1; W key;};
struct Index {
    struct Name {W text;int book,row;};
    std::vector<Name> names,tracks;
    static W trackQuery(const W& speech){
        auto q=clean(speech);
        for(auto p:{L"我要听",L"我想听",L"请播放",L"播放",L"听一下",L"搜索",L"查找",L"听"})
            if(q.rfind(p,0)==0){q.erase(0,wcslen(p));break;}
        return q.size()>2&&q.rfind(L"曲目",0)==0?q.substr(2):W{};
    }
    bool incomplete=false;
    size_t bytes=0;
    void addBook(const daisy::Book& b,int book,const std::atomic<bool>& cancel){
        std::vector<W> folders;
        W path=daisy::folder(b.source);
        while(!path.empty()){
            path.pop_back();
            auto cut=path.find_last_of(L'\\');
            if(cut==W::npos)break;
            W name=path.substr(cut+1);
            if(!_wcsicmp(name.c_str(),L"data"))break;
            name=spokenFolder(name);
            if(!name.empty())folders.push_back(name);
            path.resize(cut+1);
        }
        auto add=[&](const W& text,int row){
            if(text.empty()||text.size()>256)return;
            size_t cost=80+text.size()*2;
            if(bytes+cost>16*1024*1024)throw daisy::Error();
            names.push_back({text,book,row});bytes+=cost;
        };
        int first=-1;
        std::set<W> entryNames;
        std::set<W> files;
        for(int i=0;i<int(b.entries.size())&&!cancel;++i){
            auto& e=b.entries[i];
            if(e.first<0)continue;
            if(first<0)first=i;
            W title=clean(e.key);
            add(title,i);entryNames.insert(title);
            if(b.loose&&!title.empty()&&title.size()<=256){
                if(bytes+80+2*title.size()>16*1024*1024)throw daisy::Error();
                tracks.push_back({title,book,i});bytes+=80+2*title.size();
            }
            if(!title.empty()){
                if(e.parent>=0)add(clean(b.entries[e.parent].key)+title,i);
                for(auto& f:folders)add(f+title,i);
                if(!b.title.empty())add(clean(b.title)+title,i);
            }
            if(!b.loose)for(int c=e.first;c<e.last;++c){
                auto& file=b.clips[c].file;
                if(file.empty()||!files.insert(file).second)continue;
                W stem=file.substr(file.find_last_of(L'\\')+1);
                add(clean(stem.substr(0,stem.find_last_of(L'.'))),i);
            }
        }
        if(first>=0){
            // A folder named after a heading is the same spoken destination.
            // Prefer the actual heading over a manufactured "first row" alias.
            int heading=b.legacy&&b.entries.size()>1&&b.entries[1].first>=0?1:first;
            std::set<W> keys;
            for(auto& f:folders){
                if(!entryNames.count(f))keys.insert(f);
                if(!b.loose)for(auto& g:folders)if(f!=g&&!entryNames.count(f+g))keys.insert(f+g);
            }
            for(auto& key:keys)add(key,heading);
            W title=clean(b.title);
            if(!entryNames.count(title))add(title,first);
        }
    }
    void build(const std::vector<W>& paths,const std::atomic<bool>& cancel){
        for(int i=0;i<int(paths.size())&&!cancel;++i){
            try{
                auto b=daisy::load(paths[i],&cancel);
                daisy::studentView(b);
                addBook(b,i,cancel);
            }catch(const std::bad_alloc&){throw;}
            catch(const std::exception&){incomplete=true;if(bytes>16*1024*1024-600)break;}
        }
        std::sort(names.begin(),names.end(),[](const Name& a,const Name& b){
            return std::tie(a.text,a.book,a.row)<std::tie(b.text,b.book,b.row);
        });
        names.erase(std::unique(names.begin(),names.end(),[](const Name& a,const Name& b){
            return a.text==b.text&&a.book==b.book&&a.row==b.row;
        }),names.end());
    }
    Hit find(const W& speech)const{
        auto q=trackQuery(speech);
        if(!q.empty()){
            for(auto& t:tracks)if(t.text.find(q)!=W::npos)return {t.book,t.row,t.text};
        }
        bool tied=false;
        int pos=matchTitle(speech,int(names.size()),[&](int i)->const W&{return names[i].text;},true,&tied);
        if(pos<0)return {tied?-2:-1,-1,{}};
        auto& match=names[pos];
        return {match.book,match.row,match.text};
    }
};
}
