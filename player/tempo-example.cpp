#define NOMINMAX
#define _WIN32_WINNT 0x0601
#include "sound.hpp"
#include <cassert>
#include <cstdio>
int main(){
    auto sound=std::make_unique<Sound>();
    FILE* f=fopen("tempo.wav","wb");assert(f);
    auto put=[&](unsigned n,int bytes=4){while(bytes--){fputc(n&255,f);n>>=8;}};
    fwrite("RIFF",1,4,f);put(0);fwrite("WAVEfmt ",1,8,f);put(16);put(1,2);put(1,2);
    put(44100);put(88200);put(2,2);put(16,2);fwrite("data",1,4,f);put(0);
    int16_t dst[1764];
    for(int rate:{2,3,4}){
        sound->halves=rate;
        assert(sound->range(L"voice.wav",0,0,true)==Sound::Ok);
        while(!sound->finished){
            sound->render(dst,882);
            for(int n=0;n<882;++n)put(uint16_t(dst[n*2]),2);
        }
        assert(!sound->bad);
        for(int n=0;n<22050;++n)put(0,2);
    }
    auto bytes=ftell(f);
    fseek(f,4,SEEK_SET);put(bytes-8);fseek(f,40,SEEK_SET);put(bytes-44);
    fclose(f);
}
