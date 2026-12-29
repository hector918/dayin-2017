#pragma once
#include <windows.h>
#include "audio.h"
#include "tempo.hpp"
#include <atomic>
#include <memory>
#include <string>
#include <array>
#include "../prototype/native/message.h"

// One active device. Stop and join its callback before touching the decoder or captured data.
class Sound {
    ma_device device{};
    ma_decoder decoder{};
    bool opened=false,decoding=false;
    ma_uint64 remaining=0;
    bool bounded=false;
    ma_uint64 firstFrame=0;
    static void callback(ma_device* d,void* out,const void* in,ma_uint32 frames){
        auto& self=*static_cast<Sound*>(d->pUserData);
        if(out)self.render(static_cast<ma_int16*>(out),frames);
        else if(in)self.capture(static_cast<const int16_t*>(in),frames);
    }
    void capture(const int16_t* input,ma_uint32 n){
        const auto count=std::min<size_t>(n,samples.size()-used);
        std::copy_n(input,count,samples.begin()+used);
        used+=count;
        if(used==samples.size())finished=true;
    }
public:
    ma_uint64 duration=0;
    std::array<int16_t,MIC_LIMIT> samples{};
    size_t used=0;
    std::atomic<bool> finished{false},bad{false};
    std::atomic<int> halves{2},gain{100};
    TempoBlock block;
    bool exhausted=false;
    Sound()=default;
    Sound(const Sound&)=delete;
    Sound& operator=(const Sound&)=delete;
    ~Sound(){close();}
    void close(){
        if(opened)ma_device_uninit(&device);
        if(decoding)ma_decoder_uninit(&decoder);
        decoding=opened=false;
        finished=false;bad=false;
    }
    void wipe(){SecureZeroMemory(samples.data(),sizeof(samples));used=0;}
    bool record(){
        close();wipe();
        auto c=ma_device_config_init(ma_device_type_capture);
        c.capture.channels=1;c.capture.format=ma_format_s16;c.sampleRate=16000;
        c.dataCallback=callback;c.pUserData=this;
        opened=ma_device_init(nullptr,&c,&device)==MA_SUCCESS;
        if(opened&&ma_device_start(&device)==MA_SUCCESS)return true;
        close();return false;
    }
    enum Result {Ok,Missing,Device};
    std::atomic<ma_uint64> position{0};
    Result play(const std::wstring& path,int ms,bool test=false){
        return range(path,0,ms?ma_uint64(ms)*44100/1000:0,test);
    }
    Result range(const std::wstring& path,ma_uint64 start,ma_uint64 end,bool test=false){
        close();
        auto config=ma_decoder_config_init(ma_format_s16,2,44100);
        decoding=ma_decoder_init_file_w(path.c_str(),&config,&decoder)==MA_SUCCESS;
        if(!decoding)return Missing;
        duration=end;
        if(!end)ma_decoder_get_length_in_pcm_frames(&decoder,&duration);
        if((end&&end<=start)||(start&&ma_decoder_seek_to_pcm_frame(&decoder,start)!=MA_SUCCESS)){
            close();return Missing;
        }
        position=start;firstFrame=start;exhausted=false;block.reset();
        bounded=end!=0;remaining=bounded?end-start:~ma_uint64(0);
        if(test)return Ok;
        return startPlayback();
    }
    Result startPlayback(){
        if(!decoding)return Missing;
        auto c=ma_device_config_init(ma_device_type_playback);
        c.playback.channels=2;c.playback.format=ma_format_s16;c.sampleRate=44100;
        c.dataCallback=callback;c.pUserData=this;
        opened=ma_device_init(nullptr,&c,&device)==MA_SUCCESS;
        if(opened&&ma_device_start(&device)==MA_SUCCESS)return Ok;
        close();return Device;
    }
    void render(int16_t* dst,ma_uint32 n){
        std::fill_n(dst,size_t(n)*2,0);
        while(n&&!finished){
            if(block.offset==block.count){
                const auto speed=std::clamp(halves.load(),2,4);
                const auto want=std::min<ma_uint64>(remaining,TempoBlock::frames*speed/2);
                ma_uint64 got=0;
                auto rc=ma_decoder_read_pcm_frames(&decoder,block.pcm,want,&got);
                if(rc!=MA_SUCCESS&&rc!=MA_AT_END)bad=true;
                remaining-=got;
                if((got<want||rc==MA_AT_END)&&bounded&&remaining>4410)bad=true;
                if(!got&&position.load()==firstFrame)bad=true;
                exhausted=!remaining||got<want||rc!=MA_SUCCESS;
                if(!got){finished=true;return;}
                block.prepare(int(got),speed);
            }
            int take=std::min<int>(n,block.count-block.offset);
            auto src=block.pcm+block.offset*2;
            int volume=std::clamp(gain.load(),0,100);
            for(int i=0;i<take*2;++i)dst[i]=int16_t(int(src[i])*volume/100);
            int before=block.offset*block.source/block.count;
            block.offset+=take;
            position+=block.offset*block.source/block.count-before;
            dst+=2*take;n-=take;
            if(exhausted&&block.offset==block.count)finished=true;
        }
    }
};
