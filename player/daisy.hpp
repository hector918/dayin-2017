#pragma once
#include "pugixml.hpp"
#include <windows.h>
#include <map>
#include <atomic>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <functional>

namespace daisy {
using W=std::wstring;
using Node=pugi::xml_node;
using Frame=long long;
struct Clip { W file,text; Frame begin,end; W anchor; W image{},alt{},textId{};size_t par=0; bool hasBegin=false; int sharedWith=-1; };
inline bool contiguous(const Clip& a,const Clip& b){
    return !a.file.empty()&&a.file==b.file&&a.end>0&&a.end==b.begin&&b.sharedWith<0;
}
struct Entry { W title,key; int parent; unsigned depth; int first=-1,last=-1; };
struct Book { W source, title,uid,announcement; bool loose=false,legacy=false; int skipped=0; std::vector<Entry> entries; std::vector<Clip> clips; };
struct Error:std::runtime_error { Error():runtime_error("Invalid publication"){} };
inline W folder(const W& path){return path.substr(0,path.find_last_of(L"\\")+1);}
inline W local(W name){return name.substr(name.find_last_of(L':')+1);}
inline W attr(Node n,const wchar_t* a){return n.attribute(a).value();}
inline W trim(W s){
    auto first=s.find_first_not_of(L" \t\r\n　");
    return first==W::npos?W():s.substr(first,s.find_last_not_of(L" \t\r\n　")-first+1);
}
inline W alias(W s){
    size_t pos=s.find_first_not_of(L"0123456789一二三四五六七八九十");
    if(pos!=W::npos&&pos&&W(L" 　、.．").find(s[pos])!=W::npos)s=trim(s.substr(pos+1));
    return s;
}
inline W decode(const W& s){
    auto b=pugi::as_utf8(s);std::string out;
    for(size_t i=0;i<b.size();i++){
        if(b[i]!='%'){out+=b[i];continue;}
        if(i+2>=b.size()||!isxdigit((unsigned char)b[i+1])||!isxdigit((unsigned char)b[i+2]))throw Error();
        auto c=std::stoi(b.substr(i+1,2),nullptr,16);
        if(!c)throw Error();
        out+=char(c);i+=2;
    }
    return pugi::as_wide(out);
}
inline W resolve(const W& root,const W& file,const W& ref){
    W part=decode(ref.substr(0,ref.find(L'#')));
    if(part.empty())return file;
    std::replace(part.begin(),part.end(),L'/',L'\\');
    if(part.front()==L'\\'||part.find_first_of(L":?*<>|\"")!=W::npos)throw Error();
    W dest=folder(file);
    for(size_t at=0;at<part.size();){
        size_t end=part.find(L'\\',at);
        W name=part.substr(at,end-at);
        if(name==L".."){
            if(dest.size()<=root.size())throw Error();
            dest=folder(dest.substr(0,dest.size()-1));
        }else if(!name.empty()&&name!=L"."){
            if(name.back()==L'.'||name.back()==L' ')throw Error();
            dest+=name;
            if(dest.size()>=MAX_PATH)throw Error();
            auto flags=GetFileAttributesW(dest.c_str());
            if(flags!=INVALID_FILE_ATTRIBUTES&&(flags&FILE_ATTRIBUTE_REPARSE_POINT))throw Error();
            if(end!=W::npos)dest+=L'\\';
        }
        if(end==W::npos)break;
        at=end+1;
    }
    if(dest.compare(0,root.size(),root)!=0)throw Error();
    return dest;
}
inline W fragment(const W& s){auto n=s.find(L'#');return n==W::npos?W():decode(s.substr(n+1));}
inline Frame timecode(W s){
    s=trim(s);
    if(s.rfind(L"npt=",0)==0)s.erase(0,4);
    double factor=1;
    if(s.size()>=2&&s.substr(s.size()-2)==L"ms"){factor=.001;s.resize(s.size()-2);}
    else if(!s.empty()&&s.back()==L's')s.pop_back();
    double t=0;int count=0;
    for(;;){
        auto split=s.find(L':'); W field=s.substr(0,split);
        if(++count>3||field.empty()||field.find_first_not_of(L"0123456789.")!=W::npos)throw Error();
        wchar_t* tail=nullptr;
        double value=wcstod(field.c_str(),&tail);
        if(*tail||!std::isfinite(value)||(count>1&&value>=60))throw Error();
        t=t*60+value;
        if(split==W::npos)break;
        s.erase(0,split+1);
    }
    if(t*factor>86400)throw Error();
    return std::llround(t*factor*44100);
}
inline void walk(Node n,const std::function<void(Node)>& visit){
    for(Node a=n.first_child();a;){
        visit(a);
        if(a.first_child()){a=a.first_child();continue;}
        while(a!=n&&!a.next_sibling())a=a.parent();
        if(a==n)break;
        a=a.next_sibling();
    }
}
inline W text(Node n){
    W s;
    walk(n,[&](Node c){if((c.type()==pugi::node_pcdata||c.type()==pugi::node_cdata)&&s.size()<4096)s+=W(c.value()).substr(0,4096);});
    return trim(s);
}
inline Node child(Node n,const W& tag){for(auto c:n.children())if(local(c.name())==tag)return c;return {};}
inline bool plainFile(const W& path){
    DWORD a=GetFileAttributesW(path.c_str());
    return a!=INVALID_FILE_ATTRIBUTES&&!(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));
}
inline void readXml(pugi::xml_document& doc,const W& path){
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if(!plainFile(path)||!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a)||a.nFileSizeHigh||
       a.nFileSizeLow>8*1024*1024||!doc.load_file(path.c_str()))throw Error();
}
inline bool suffix(const W& s,const wchar_t* tail){
    return s.size()>=wcslen(tail)&&!_wcsicmp(s.c_str()+s.size()-wcslen(tail),tail);
}
inline bool track(const W& name){
    return _wcsicmp(name.c_str(),L"book-title.wav")&&(suffix(name,L".wav")||suffix(name,L".mp3"));
}
struct Issues {
    size_t total=0;
    std::vector<W> details;
    void report(const W& reason,const W& path){
        ++total;
        if(details.size()<2000)details.push_back(reason+L"  "+path.substr(0,512));
    }
};
struct FindGuard{HANDLE h;~FindGuard(){if(h!=INVALID_HANDLE_VALUE)FindClose(h);}};
inline std::vector<W> discover(const W& root,const std::atomic<bool>* cancel=nullptr,Issues* issues=nullptr){

    std::vector<W> found;
    int budget=4096;
    std::function<void(W,int,bool)> scan=[&](W dir,int depth,bool inside){
        if(cancel&&*cancel)return;
        auto issue=[&](const W& reason){if(issues)issues->report(reason,dir);};
        if(depth>12){issue(L"目录超过 12 层");return;}
        if(--budget<0){issue(L"扫描超过 4096 个目录");return;}
        if(dir.size()>MAX_PATH-5){issue(L"目录路径过长");return;}
        auto flags=GetFileAttributesW(dir.substr(0,dir.size()-1).c_str());
        if(flags==INVALID_FILE_ATTRIBUTES){
            auto code=GetLastError();
            if(depth||!(code==ERROR_FILE_NOT_FOUND||code==ERROR_PATH_NOT_FOUND))issue(L"目录不可读");
            return;
        }
        if(flags&FILE_ATTRIBUTE_REPARSE_POINT){issue(L"已跳过链接目录");return;}
        WIN32_FIND_DATAW item{};
        HANDLE h=FindFirstFileW((dir+L"*").c_str(),&item);
        if(h==INVALID_HANDLE_VALUE){if(GetLastError()!=ERROR_FILE_NOT_FOUND)issue(L"目录无法枚举");return;}
        FindGuard close{h};
        bool music=false,structured=false;
        std::vector<W> dirs;
        do{
            if(cancel&&*cancel)return;
            W name=item.cFileName;
            if(name==L"."||name==L"..")continue;
            if(item.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT){if(issues)issues->report(L"已跳过链接",dir+name);continue;}
            if(dir.size()+name.size()>=MAX_PATH){if(issues)issues->report(L"文件路径过长",dir+name);continue;}
            if(item.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
                if(dirs.size()<4096)dirs.push_back(dir+name+L"\\");else issue(L"子目录过多");
            }
            else if(!_wcsicmp(name.c_str(),L"ncc.html")||suffix(name,L".opf")){
                if(found.size()>=1024){issue(L"超过 1024 册");return;}
                structured=true;found.push_back(dir+name);
            }else if(track(name))music=true;
        }while(FindNextFileW(h,&item));
        if(GetLastError()!=ERROR_NO_MORE_FILES)issue(L"目录枚举中断");
        if(!structured&&!inside&&music){if(found.size()>=1024){issue(L"超过 1024 册");return;}found.push_back(dir);}
        for(auto& d:dirs)scan(d,depth+1,inside||structured);
    };
    scan(root,0,false);std::sort(found.begin(),found.end());return found;
}
inline Book load(const W& path,const std::atomic<bool>* cancel=nullptr,Issues* issues=nullptr){
    Book book;book.source=path;
    W root=folder(path),nav=path;
    size_t remaining=24*1024*1024;
    auto charge=[&](size_t bytes){if(bytes>remaining)throw Error();remaining-=bytes;};
    if(plainFile(root+L"book-title.wav"))book.announcement=root+L"book-title.wav";
    if(path==root){
        book.loose=true;
        WIN32_FIND_DATAW f{};FindGuard guard{FindFirstFileW((root+L"*").c_str(),&f)};
        if(guard.h==INVALID_HANDLE_VALUE)throw Error();
        std::vector<W> names;
        do{
            if(cancel&&*cancel)throw Error();
            if(!(f.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&track(f.cFileName)){
                if(root.size()+wcslen(f.cFileName)>=MAX_PATH)continue;
                if(names.size()>=10000)throw Error();
                names.push_back(f.cFileName);
            }
        }while(FindNextFileW(guard.h,&f));
        if(names.empty())throw Error();
        std::sort(names.begin(),names.end());
        for(auto& name:names){
            W title=name.substr(0,name.find_last_of(L'.'));
            int i=int(book.clips.size());
            book.entries.push_back({title,alias(title),-1,1,i,i+1});
            book.clips.push_back({root+name,title,0,0,name});
        }
        return book;
    }
    pugi::xml_document package,contents;
    readXml(package,path);
    auto doc=package.document_element();
    walk(child(doc,local(doc.name())==L"html"?L"head":L"metadata"),[&](Node n){
        if(local(n.name())==L"Identifier"&&book.uid.empty())book.uid=text(n);
        if(attr(n,L"name")==L"dc:identifier")book.uid=attr(n,L"content");
    });
    std::vector<W> spine;
    std::map<W,std::vector<std::pair<int,W>>> targets;
    std::vector<int> stack;
    auto add=[&](W title,W ref,unsigned level){
        charge(512+4*title.size()+2*ref.size());
        if(!level||level>32||book.entries.size()>=20000)throw Error();
        while(!stack.empty()&&book.entries[stack.back()].depth>=level)stack.pop_back();
        int index=int(book.entries.size());
        book.entries.push_back({title,alias(title),stack.empty()?-1:stack.back(),level});
        stack.push_back(index);
        try{
            W file=resolve(root,nav,ref);
            if(!targets.count(file)&&nav==path)spine.push_back(file);
            targets[file].push_back({index,fragment(ref)});
        }catch(const Error&){}
    };
    if(local(doc.name())==L"package"){
        std::map<W,W> files;
        Node order=child(doc,L"spine");
        for(auto n:child(doc,L"manifest").children()){
            files[attr(n,L"id")]=attr(n,L"href");
            if(attr(n,L"media-type")==L"application/x-dtbncx+xml")nav=resolve(root,path,attr(n,L"href"));
        }
        if(order.attribute(L"toc"))nav=resolve(root,path,files.at(attr(order,L"toc")));
        if(nav==path)throw Error();
        for(auto n:order.children())if(local(n.name())==L"itemref"){
            try{spine.push_back(resolve(root,path,files.at(attr(n,L"idref"))));}
            catch(const std::exception&){if(issues)issues->report(L"无效 spine 引用",path+L"#"+attr(n,L"idref"));}
        }
        readXml(contents,nav);
        std::function<void(Node,unsigned)> points=[&](Node parent,unsigned level){
            for(auto n:parent.children())if(local(n.name())==L"navPoint"){
                add(text(child(child(n,L"navLabel"),L"text")),attr(child(n,L"content"),L"src"),level);
                points(n,level+1);
            }
        };
        book.title=text(child(child(contents.document_element(),L"docTitle"),L"text"));
        points(child(contents.document_element(),L"navMap"),1);
    }else if(local(doc.name())==L"html"){
        book.legacy=true;
        walk(child(doc,L"body"),[&](Node n){
            W tag=local(n.name());
            if(tag.size()==2&&tag[0]=='h'&&tag[1]>='1'&&tag[1]<='6'){
                auto a=child(n,L"a");
                if(a)add(text(a),attr(a,L"href"),tag[1]-'0');
            }
        });
    }
    if(book.entries.empty()||spine.size()>20000)throw Error();
    W lastDoc;
    size_t nextPar=0;
    pugi::xml_document body;
    std::map<W,Node> ids;
    auto wording=[&](const W& file,const W& ref,Clip& clip){
        if(ref.empty())return W();
        W target=resolve(root,file,ref);
        if(target!=lastDoc){
            ids.clear();lastDoc.clear();
            Node base;
            if(target==path)base=doc;
            else {readXml(body,target);base=body.document_element();}
            walk(base,[&](Node n){if(n.attribute(L"id"))ids[attr(n,L"id")]=n;});
            lastDoc=target;
        }
        clip.textId=fragment(ref);
        auto i=ids.find(clip.textId);
        if(i==ids.end())return W();
        auto element=i->second;
        auto image=[&](Node n){
            if(!clip.image.empty()||local(n.name())!=L"img")return;
            auto name=attr(n,L"src");
            clip.alt=attr(n,L"alt").substr(0,512);
            if(!suffix(name,L".png")&&!suffix(name,L".jpg")&&!suffix(name,L".jpeg")&&
               !suffix(name,L".gif")&&!suffix(name,L".bmp"))return;
            try{clip.image=resolve(root,target,name);}catch(const Error&){}
        };
        image(element);walk(element,image);
        auto next=element.next_sibling();
        if(next&&clip.image.empty())image(next);
        auto label=text(element);
        if(label.empty()&&(!clip.image.empty()||!clip.alt.empty()))label=clip.alt.empty()?L"插图":clip.alt;
        return label;
    };
    for(auto& file:spine){
        if(cancel&&*cancel)throw Error();
        pugi::xml_document smil;
        try{readXml(smil,file);}catch(const Error&){if(issues)issues->report(L"缺少或损坏 SMIL",file);continue;}
        int start=int(book.clips.size());
        std::map<W,int> offsets;
        std::map<size_t,size_t> groups;
        walk(child(smil.document_element(),L"body"),[&](Node n){
            if(n.attribute(L"id"))offsets[attr(n,L"id")]=int(book.clips.size());
            if(local(n.name())!=L"audio")return;
            if(book.clips.size()>=50000)throw Error();
            Node par=n.parent();
            while(par&&local(par.name())!=L"par")par=par.parent();
            Clip clip{};
            auto& group=groups[(par?par:n).hash_value()];
            if(!group)group=++nextPar;
            clip.par=group;
            clip.anchor=file.substr(root.size())+L"#"+attr(par,L"id")+L"/"+attr(n,L"id");
            try{clip.text=wording(file,attr(child(par,L"text"),L"src"),clip);}catch(const Error&){}
            try{
                auto begin=attr(n,L"clipBegin"),end=attr(n,L"clipEnd");
                if(begin.empty())begin=attr(n,L"clip-begin");
                if(end.empty())end=attr(n,L"clip-end");
                clip.hasBegin=!begin.empty();
                clip.begin=begin.empty()?0:timecode(begin);
                clip.end=end.empty()?0:timecode(end);
                W src=attr(n,L"src");
                if(!src.empty()&&(end.empty()||clip.end>clip.begin)){
                    W audio=resolve(root,file,src);
                    if(plainFile(audio))clip.file=audio;
                    else if(issues)issues->report(L"缺少音频",audio);
                }else if(issues)issues->report(L"音频引用或时间无效",clip.anchor);
            }catch(const Error&){if(issues)issues->report(L"音频路径或时间无效",clip.anchor);}
            charge(384+2*(clip.textId.size()+clip.image.size()+clip.alt.size()+clip.text.size()+clip.file.size()+clip.anchor.size()));
            book.clips.push_back(std::move(clip));
        });
        // Infer only shared boundaries within this SMIL. Zero end means EOF.
        // Keep the original indices for nav points, highlights and bookmarks.
        int last=-1,sharedStart=-1;
        for(int i=start;i<int(book.clips.size());++i){
            auto& c=book.clips[i];
            if(c.file.empty()){last=sharedStart=-1;continue;}
            if(last<0||book.clips[last].file!=c.file){last=sharedStart=i;continue;}
            auto& prev=book.clips[last];
            // A shared reference can start at zero for manual replay. Validate
            // an inferred end against the original start of the entire group.
            Frame groupBegin=book.clips[sharedStart].begin;
            if(!c.hasBegin&&!prev.end&&(!c.end||c.end>groupBegin)){
                // Each par keeps its own text, bookmark and selectable audio.
                // Only automatic playback skips already covered references.
                if(issues)issues->report(L"同一录音缺少分界时间，按共享录音播放",c.anchor);
                c.sharedWith=sharedStart;
                if(c.end){
                    for(int j=sharedStart;j<i;++j)book.clips[j].end=c.end;
                    sharedStart=i;
                }
            }else{
                if(!c.hasBegin){
                    if(prev.end&&(!c.end||c.end>prev.end))c.begin=prev.end;
                    else if(issues)issues->report(L"相邻录音时间冲突，按文件开头播放",c.anchor);
                }else if(!prev.end){
                    if(c.begin>groupBegin){
                        for(int j=sharedStart;j<i;++j)book.clips[j].end=c.begin;
                    }else if(issues&&c.begin<groupBegin){
                        issues->report(L"相邻录音时间倒序，保留原始起点",c.anchor);
                    }
                }
                sharedStart=i;
            }
            last=i;
        }
        for(auto& [index,id]:targets[file]){
            auto& e=book.entries[index];
            if(!id.empty()&&!offsets.count(id))continue;
            int at=id.empty()?start:offsets.at(id);
            if(at<int(book.clips.size()))e.first=at;
        }
    }
    std::vector<int> cuts{int(book.clips.size())};
    for(auto& e:book.entries)if(e.first>=0)cuts.push_back(e.first);
    std::sort(cuts.begin(),cuts.end());
    for(auto& e:book.entries)if(e.first>=0)e.last=*std::upper_bound(cuts.begin(),cuts.end(),e.first);
    return book;
}
// Retain structural parents even when their own heading has no recording.
inline void studentView(Book& b){
    std::vector<int> remap(b.entries.size(),-1);
    std::vector<bool> keep(b.entries.size());
    for(int i=int(b.entries.size())-1;i>=0;--i){
        auto& e=b.entries[i];
        while(e.first>=0&&e.first<e.last&&b.clips[e.first].file.empty())++e.first;
        if(e.first>=e.last)e.first=e.last=-1;
        if(e.first>=0)keep[i]=true;
        if(keep[i]&&e.parent>=0)keep[e.parent]=true;
    }
    std::vector<Entry> items;
    for(size_t i=0;i<keep.size();++i)if(keep[i]){
        auto& e=b.entries[i];
        if(e.parent>=0)e.parent=remap[e.parent];
        remap[i]=int(items.size());items.push_back(std::move(e));
    }
    if(items.empty())throw Error();
    b.skipped=int(b.entries.size()-items.size());b.entries=std::move(items);
}
}
