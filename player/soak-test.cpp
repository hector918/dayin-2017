#define NOMINMAX
#define _WIN32_WINNT 0x0601
#include "sound.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <psapi.h>
static void tone(int rate,double hz){
    TempoBlock b;
    int n=441*rate,frames=0;
    double re=0,im=0,energy=0;
    for(int i=0;i<200;i++){
        for(int j=0;j<n;j++)b.pcm[2*j]=b.pcm[2*j+1]=int16_t(16000*sin((i*n+j)*6.283185307179586*hz/44100));
        b.prepare(n,rate);
        for(int j=0;j<b.count;++j,++frames){
            double angle=frames*6.283185307179586*hz/44100,v=b.pcm[2*j];
            re+=v*cos(angle);im+=v*sin(angle);energy+=v*v;
        }
    }
    double ratio=2*(re*re+im*im)/energy/frames;
    printf("%.1fx %.0f Hz original-frequency power %.3f\n",rate*.5,hz,ratio);
    assert(frames==176400&&ratio>.90);
}
int main(){
    setbuf(stdout,nullptr);
    for(int k:{2,3,4})for(double hz:{125.,193.,440.,997.})tone(k,hz);
    auto s=std::make_unique<Sound>();
    int16_t buffer[2048];
    auto start=GetTickCount64();
    unsigned long long total=0;
    DWORD baseline=0;
    for(int i=0;i<20000;++i){
        assert(s->range(L"voice.wav",0,0,true)==Sound::Ok);
        int loops=0;
        while(!s->finished){
            s->halves=2+(i+loops/10)%3;
            s->render(buffer,1024);
            assert(++loops<5000);
        }
        assert(!s->bad&&s->position>0);
        total+=s->position.load();s->close();
        if(i%1000==0||i==19999){
            DWORD handles=0;GetProcessHandleCount(GetCurrentProcess(),&handles);
            PROCESS_MEMORY_COUNTERS pm{};GetProcessMemoryInfo(GetCurrentProcess(),&pm,sizeof(pm));
            if(i==0)baseline=handles;
            printf("%d passes source=%.1fs elapsed=%.1fs handles=%lu privateCommit=%lu\n",i+1,total/44100.,(GetTickCount64()-start)*.001,handles,pm.PagefileUsage);
            assert(handles<=baseline+4);
        }
    }
}
