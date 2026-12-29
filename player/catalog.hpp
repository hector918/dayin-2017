#pragma once
#include <string>
#include <algorithm>
struct Item {const wchar_t *name,*group,*file;int ms;};
inline constexpr Item book[]={
#include "catalog.inc"
};
constexpr int countItems=int(std::size(book));
struct Phone {unsigned short ch,id;};
constexpr Phone phones[]={
#include "phones.inc"
};
inline int soundOf(wchar_t c){
    auto i=std::lower_bound(std::begin(phones),std::end(phones),c,[](Phone p,wchar_t x){return p.ch<x;});
    return i!=std::end(phones)&&i->ch==c ? i->id : -int(c)-1;
}
template<class Name> int matchTitle(std::wstring s,int count,Name item,bool allowPinyin=true,bool* tied=nullptr){
    if(tied)*tied=false;
    s.erase(std::remove_if(s.begin(),s.end(),[](wchar_t x){
        return std::wstring_view(L" ，。？！、,.?!\t\r\n").find(x)!=std::wstring_view::npos;
    }),s.end());
    for(auto prefix:{L"我想听",L"我要听",L"请播放",L"播放",L"听一下",L"搜索",L"查找",L"听"})
        if(s.rfind(prefix,0)==0){s.erase(0,wcslen(prefix));break;}
    if(s.size()>2&&s.rfind(L"曲目",0)==0)s.erase(0,2);
    int literal=-1;
    for(int i=0;i<count;i++)if(!s.empty()&&s==item(i)){
        if(literal>=0){if(tied)*tied=true;return -1;}
        literal=i;
    }
    if(literal>=0)return literal;
    for(auto suffix:{L"的声音",L"的介绍",L"的音乐",L"声音"}){
        size_t n=wcslen(suffix);
        if(s.size()>n&&s.compare(s.size()-n,n,suffix)==0){s.resize(s.size()-n);break;}
    }
    int result=-1,top=0;
    for(int i=0;i<count;i++){
        std::wstring_view name(item(i));
        if(name.empty())continue;
        if(name.size()>s.size())continue;
        size_t k=s.size()-name.size();
        if(s.find_first_not_of(L"一二三四五六七八九十零〇0123456789")<k)continue;
        bool exact=s.compare(k,name.size(),name)==0;
        if(!exact&&(!allowPinyin||!std::equal(name.begin(),name.end(),s.begin()+k,
            [](wchar_t a,wchar_t b){return soundOf(a)==soundOf(b);})))continue;
        int score=int(name.size())*2+int(exact);
        if(score>top){top=score;result=i;}
        else if(score==top)result=-1;
    }
    if(tied)*tied=top>0&&result<0;
    return result;
}
inline int findTitle(std::wstring s,bool allowPinyin=true){
    return matchTitle(s,countItems,[](int i){return book[i].name;},allowPinyin);
}
