#define _WIN32_WINNT 0x0601
#define NOMINMAX
#include "worker.hpp"
#include "arch.hpp"
#include "catalog.hpp"
#include "sound.hpp"
#include <psapi.h>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <stdexcept>

static void require(bool ok){if(!ok)throw std::runtime_error("check failed");}
static size_t rss(){
    PROCESS_MEMORY_COUNTERS_EX m{};
    require(GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&m,sizeof(m)));
    return m.PrivateUsage/1024;
}
static DWORD handles(){
    DWORD n=0;require(GetProcessHandleCount(GetCurrentProcess(),&n));return n;
}
int main(int argc,char**){
    bool modern=useWorker64() && argc==1;
    std::cout<<"host="<<sizeof(void*)*8<<" worker="<<(modern?64:32)<<std::endl;
    auto sound=std::make_unique<Sound>();
    for(auto& t:book){
        require(sound->play(std::wstring(L"audio\\")+t.file,t.ms,true)==Sound::Ok);
        int16_t block[2048];
        for(int i=0;i<450&&!sound->finished;i++)sound->render(block,1024);
        require(sound->finished&&!sound->bad);
        require(findTitle(std::wstring(L"我要听")+t.name+L"的声音")==int(&t-book));
    }
    std::cout<<"60 MP3 headings decoded and 60 exact names located\n";
    require(sound->play(L"absent.mp3",0,true)==Sound::Missing);
    require(findTitle(L"")<0&&findTitle(L"我不知道")<0);
    for(auto mode:{"base","small"}){
        std::ifstream in(std::string(mode)+"-titles.txt");
        int n=0,correct=0,wrong=0,exact=0;
        for(std::string s;std::getline(in,s);++n){
            wchar_t text[256]={};
            require(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.c_str(),-1,text,256)>0);
            int id=findTitle(text);
            exact+=findTitle(text,false)==n;
            correct+=id==n;wrong+=id>=0&&id!=n;
        }
        require(n==60);
        std::cout<<mode<<" titles exact="<<exact<<" with homophones="<<correct<<" wrong="<<wrong<<" missed="<<60-correct-wrong<<std::endl;
    }
    Worker w;
    std::array<int16_t,MIC_LIMIT> samples{};
    std::wstring text;
    auto test=[&](std::wstring exe,unsigned limit,DWORD timeout,Worker::State expect){
        require(w.launch(exe,samples.data(),48000,limit,timeout));
        Worker::State s;
        do{Sleep(10);s=w.poll(text);}while(s==Worker::Running);
        if(s!=expect)std::cout<<"code "<<w.lastCode<<" "<<(int)limit<<"MiB "<<"worker result "<<s<<" expected "<<expect<<std::endl;
        require(s==expect&&!w.process&&!w.message);
        require(findTitle(L"二胡")==7);
    };
    require(!w.launch(L"missing.exe",samples.data(),48000,128));
    require(!w.launch(L"fault.exe",samples.data(),MIC_LIMIT+1,128));
    std::cout<<"missing audio and worker, oversize input OK"<<std::endl;
    const DWORD before=handles(); DWORD warm=0;
    size_t first=0;
    for(int i=0;i<30;i++){
        SetEnvironmentVariableW(L"DAYIN_TEST",L"M");
        test(L"fault.exe",32,3000,Worker::Failed);
        SetEnvironmentVariableW(L"DAYIN_TEST",L"T");
        test(L"fault.exe",32,60,Worker::Timeout);
        SetEnvironmentVariableW(L"DAYIN_TEST",L"C");
        test(L"fault.exe",32,3000,Worker::Failed);
        if(i==0){ first=rss(); warm=handles(); } if(i%5==0) std::cout<<"round "<<i+1<<" handles "<<handles()<<std::endl;
    }
    std::cout<<"90 failures: private KiB "<<first<<" -> "<<rss()<<" handles "<<before<<" -> "<<handles()<<std::endl;
    require(handles()<=warm);
    for(auto mode:{L"base",L"small"}){
        auto path=workerFile(mode,modern);
        require(sound->play(L"audio\\aud005.mp3",3689,true)==Sound::Ok);
        ma_decoder_config config=ma_decoder_config_init(ma_format_s16,1,16000);
        ma_decoder d{};
        require(ma_decoder_init_file("title-tests/aud005.wav",&config,&d)==MA_SUCCESS);
        ma_uint64 got=0;
        require(ma_decoder_read_pcm_frames(&d,samples.data(),48000,&got)==MA_SUCCESS&&got==48000);
        ma_decoder_uninit(&d);
        test(path,mode[0]=='b'?256:512,15000,Worker::Done);
        std::cout<<"recognition after failure, selection="<<findTitle(text)<<std::endl;
        require(findTitle(text)==1);
    }
    std::cout<<"OK"<<std::endl;
}
