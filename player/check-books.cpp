#define NOMINMAX
#define _WIN32_WINNT 0x0601
#include "search.hpp"
#include "sound.hpp"
#include <shellapi.h>
#include <cstdio>
#include <memory>

// No output device required. Decode each referenced recording once, checking
// every clip's furthest required frame, including non-heading SMIL clips.
int wmain(int argc,wchar_t** argv)try{
    using namespace daisy;
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    wchar_t exe[MAX_PATH]{},tmp[MAX_PATH]{},name[MAX_PATH]{};
    if(!GetModuleFileNameW(nullptr,exe,MAX_PATH)||!GetTempPathW(MAX_PATH,tmp))return 2;
    W base=argc>1?argv[1]:folder(exe);
    if(base.empty())return 2;
    if(base.back()!=L'\\')base+=L'\\';
    if(!GetTempFileNameW(tmp,L"DYN",0,name))return 2;
    W report=W(name)+L".txt";
    if(!MoveFileW(name,report.c_str()))return 2;
    Issues issues;
    std::vector<W> shelf;
    auto scan=[&](const W& dir){
        for(auto& file:discover(dir,nullptr,&issues)){
            if(shelf.size()>=1024){issues.report(L"合并书架超过 1024 册",file);break;}
            shelf.push_back(file);
        }
    };
    if(argc>1)scan(base);
    else{scan(base+L"Release\\data\\");scan(base+L"data\\");}
    if(shelf.empty())issues.report(L"没有发现教材",base);
    size_t valid=0,audio=0,broken=0,duplicates=0,skipped=0,missing=0;
    std::map<W,W> seen;
    size_t indexBytes=0;
    auto sound=std::make_unique<Sound>();
    int16_t buf[4096];
    for(const auto& path:shelf){
        printf("Checking %u / %u\n",unsigned(++valid),unsigned(shelf.size()));fflush(stdout);
        try{
            auto b=load(path,nullptr,&issues);
            std::map<W,Frame> files;
            if(!b.announcement.empty())files[b.announcement]=1;
            if(!b.loose&&!b.legacy){
                pugi::xml_document opf;readXml(opf,path);
                for(auto node:child(opf.document_element(),L"manifest").children()){
                    W href=attr(node,L"href");
                    if(!suffix(href,L".mp3")&&!suffix(href,L".wav"))continue;
                    W asset=resolve(folder(path),path,href);
                    if(!plainFile(asset))issues.report(L"清单录音缺失",asset);
                    else files[asset]=1;
                }
            }
            for(auto& clip:b.clips){
                if(clip.file.empty()){++missing;continue;}
                auto& end=files[clip.file];
                end=std::max(end,clip.end?clip.end:clip.begin+1);
                if(clip.file.size()>=MAX_PATH)issues.report(L"音频路径过长",clip.file);
            }
            for(auto& item:files){
                ++audio;
                bool ok=sound->range(item.first,0,0,true)==Sound::Ok;
                if(ok){
                    while(!sound->finished)sound->render(buf,2048);
                    ok=!sound->bad&&sound->position.load()+4410>=ma_uint64(item.second);
                }
                if(!ok){++broken;issues.report(L"无法解码或录音不足",item.first);}
            }
            for(auto& e:b.entries)if(e.first<0)issues.report(L"目录无对应片段",path+L"  "+e.title);
            studentView(b);
            skipped+=b.skipped;
            for(auto& e:b.entries)if(e.first>=0){
                auto key=library::clean(e.key);
                if(key.empty())continue;
                if(seen.size()>=100000)throw Error();
                W location=path+L"  →  ";
                if(e.parent>=0)location+=b.entries[e.parent].title+L" / ";
                location+=e.title;
                auto pair=seen.emplace(key,location);
                if(pair.second){
                    indexBytes+=128+2*(location.size()+key.size());
                    if(indexBytes>24*1024*1024)throw std::bad_alloc();
                }else{
                    ++duplicates;
                    issues.report(L"同名目录 "+key,pair.first->second+L" ； "+location);
                }
            }
        }catch(const std::bad_alloc&){throw;}
        catch(const std::exception&){++broken;issues.report(L"教材无法打开或超出限制",path);}
    }
    W text=L"大音出版物检查报告\r\n检查位置  "+base+L"\r\n";
    auto line=[&](W label,size_t v){text+=label+L"  "+std::to_wstring(v)+L"\r\n";};
    line(L"发现教材",shelf.size());line(L"检查录音文件",audio);line(L"教材或音频读取失败",broken);
    line(L"缺录音或无效的片段",missing);line(L"重复目录名称",duplicates);line(L"略过的缺录音目录",skipped);line(L"待核对项目",issues.total);
    text+=issues.total?L"请核对以下项目。同名内容可能需要补充期数来查找。\r\n":L"未发现上述问题。请继续试听。\r\n";
    for(auto& msg:issues.details)text+=msg+L"\r\n";
    if(issues.total>issues.details.size())text+=L"仅列出前 2000 项。\r\n";
    auto utf8=pugi::as_utf8(text);
    FILE* f=_wfopen(report.c_str(),L"wb");
    if(!f)return 2;
    bool ok=fwrite("\xef\xbb\xbf",1,3,f)==3&&fwrite(utf8.data(),1,utf8.size(),f)==utf8.size();
    if(fclose(f)||!ok)return 2;
    printf("books=%u files=%u broken=%u duplicates=%u issues=%u\n",unsigned(shelf.size()),unsigned(audio),unsigned(broken),unsigned(duplicates),unsigned(issues.total));
    printf("report=%s\n",pugi::as_utf8(report).c_str());
    if(argc==1)ShellExecuteW(nullptr,L"open",report.c_str(),nullptr,nullptr,SW_SHOW);
    return issues.total?1:0;
}catch(...){fputs("Cannot complete publication check.\n",stderr);return 2;}
