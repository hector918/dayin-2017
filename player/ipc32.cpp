#define _WIN32_WINNT 0x0601
#define NOMINMAX
#include "worker.hpp"
#include "arch.hpp"
#include "catalog.hpp"
#include "audio.h"
#include <cstdio>
int main(){
    if(useWorker64()||sizeof(void*)!=4)return 1;
    if(CreateDirectoryW(L"write-probe",nullptr)){
        RemoveDirectoryW(L"write-probe");
        return 2;
    }
    if(GetLastError()!=ERROR_ACCESS_DENIED && GetLastError()!=ERROR_WRITE_PROTECT)return 3;
    puts("read-only directory confirmed");
    auto pcm=std::make_unique<int16_t[]>(48000);
    auto d=std::make_unique<ma_decoder>();
    auto config=ma_decoder_config_init(ma_format_s16,1,16000);
    if(ma_decoder_init_file("title-tests/aud005.wav",&config,d.get())!=MA_SUCCESS)return 4;
    ma_uint64 got=0;
    auto rc=ma_decoder_read_pcm_frames(d.get(),pcm.get(),48000,&got);
    ma_decoder_uninit(d.get());
    if(rc!=MA_SUCCESS||got!=48000)return 5;
    Worker worker;
    for(auto mode:{L"base",L"small"}){
        auto exe=workerFile(mode,useWorker64());
        if(!worker.launch(exe,pcm.get(),48000,mode[0]=='b'?256:512))return 6;
        std::wstring text;
        Worker::State state;
        do{Sleep(10);state=worker.poll(text);}while(state==Worker::Running);
        printf("worker32 %s state=%d code=%lu selected=%d\n",mode[0]=='b'?"Base":"Small",state,worker.lastCode,findTitle(text));
        if(state!=Worker::Done||findTitle(text)!=1)return 7;
    }
}
