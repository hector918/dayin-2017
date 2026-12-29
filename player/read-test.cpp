#define _WIN32_WINNT 0x0601
#define NOMINMAX
#include "daisy.hpp"
#include "sound.hpp"
#include "catalog.hpp"
#include <cstdio>
#include <cassert>
int main(){
    using namespace daisy;
    auto paths=discover(L"Release\\data\\");
    assert(paths.size()==1);
    auto b=load(paths[0]);
    printf("NCX %u SMIL %u\n",unsigned(b.entries.size()),unsigned(b.clips.size()));
    assert(b.entries.size()==74&&b.clips.size()==357);
    assert(b.entries[3].parent==2&&b.entries[3].key==L"巴乌");
    auto match=[&](std::wstring s){return matchTitle(s,int(b.entries.size()),[&](int i)->const W&{return b.entries[i].key;});};
    assert(match(L"乐器声音")==0&&match(L"听中国乐器")==1&&match(L"吹奏乐器")==-1&&match(L"二葫芦斯")==4);
    for(const auto& item:book){
        int i=match(W(L"我要听")+item.name+L"的声音");
        assert(i>=0&&b.entries[i].key==item.name);
    }
    assert(timecode(L"npt=1.5s")==66150&&timecode(L"00:00:01.500")==66150);
    for(W ref:{L"../out.wav",L"https://host/audio.mp3",L"%2e%2e%2fabc",L"C:\\abc",L"//server/file"}){
        bool rejected=false;
        try{resolve(L"book\\",L"book\\a.smil",ref);}catch(const Error&){rejected=true;}
        assert(rejected);
    }
    unsigned words=0,valid=0;
    for(auto& c:b.clips){words+=!c.text.empty();valid+=!c.file.empty();}
    printf("text %u valid %u\n",words,valid);
    assert(valid==357&&words==357);
    auto sound=std::make_unique<Sound>();
    int16_t block[2048];int seeks=0;
    for(auto& e:b.entries){assert(e.first>=0&&e.last>e.first);}
    for(auto& c:b.clips){
        assert(sound->range(c.file,c.begin,c.end,true)==Sound::Ok);
        sound->render(block,1024);
        assert(!sound->bad&&sound->position>static_cast<ma_uint64>(c.begin)&&sound->position<=static_cast<ma_uint64>(c.end));
        seeks+=c.begin>0;
    }
    printf("nonzero seeks %d\n",seeks);
    auto first=b.clips.front();
    for(int rate:{2,3,4}){
        sound->halves=rate;
        assert(sound->range(first.file,0,44100,true)==Sound::Ok);
        int frames=0;
        while(!sound->finished&&frames<=44100){sound->render(block,1);++frames;}
        printf("speed %.1fx frames %d\n",rate*0.5,frames);
        assert(!sound->bad&&frames==88200/rate&&sound->position==44100);
    }
    assert(sound->range(first.file,0,44100,true)==Sound::Ok);
    for(int rate:{2,3,4,3,2}){
        auto pos=sound->position.load();sound->halves=rate;sound->render(block,882);
        assert(sound->position==pos+441*rate);
    }
    puts("Live speed changes OK");

    assert(sound->range(first.file,0,44100*3600,true)==Sound::Ok);
    for(int i=0;i<5000&&!sound->finished;++i)sound->render(block,1024);
    assert(sound->finished&&sound->bad);
    assert(sound->range(first.file,0,first.end,true)==Sound::Ok);
    while(!sound->finished)sound->render(block,1024);
    assert(!sound->bad);
    puts("Truncation and normal end OK");
    int links=0,ok=0;
    auto oldPaths=discover(L"legacy\\");
    if(oldPaths.empty())oldPaths=discover(L"data\\");
    for(auto& p:oldPaths){
        auto old=load(p);
        for(auto& e:old.entries){++links;if(e.first>=0&&!old.clips[e.first].file.empty()){
            ++ok;auto& c=old.clips[e.first];assert(sound->range(c.file,c.begin,c.end,true)==Sound::Ok);
            sound->render(block,1024);assert(!sound->bad&&sound->position>0);
        }}
        studentView(old);assert(old.entries.size()==3&&old.legacy&&old.skipped>0);
    }
    printf("NCC %d usable %d\n",links,ok);
    assert(links==686&&ok==15);
}
