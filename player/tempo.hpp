#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <cstring>

// WSOLA: keep the source clock independent of the waveform alignment.
// 20 ms synthesis hop, up to 10 ms overlap. No heap work on the device thread.
struct TempoBlock {
    static constexpr int frames=882, overlap=441, history=441;
    int16_t pcm[frames*4]{}, previous[history*2]{}, tail[overlap*2]{};
    int offset=0,count=0,source=0,available=0,keep=0;
    void reset(){offset=count=available=keep=0;}
    void prepare(int n,int halves){
        source=n;offset=0;count=(2*n+halves-1)/halves;
        int fade=std::min({keep,count,overlap});
        int start=0;
        auto sample=[&](int i){return i<0?previous[2*history+i]:pcm[i];};
        if(fade&&halves>2&&n>=count+overlap){
            int64_t best=std::numeric_limits<int64_t>::max();
            int top=std::min(220,n-count-overlap);
            auto check=[&](int pos){
                int64_t cost=0;
                for(int j=0;j<fade;j+=11){
                    for(int ch=0;ch<2;++ch){
                        int64_t d=tail[2*j+ch]-sample(2*(pos+j)+ch);
                        cost+=d*d;
                    }
                    if(cost>=best)return;
                }
                if(cost<best){best=cost;start=pos;}
            };
            check(0);
            for(int pos=-available;pos<=top;++pos)check(pos);
        }
        int16_t next[history*2];
        int used=std::min(history,n);
        std::copy_n(pcm+2*(n-used),2*used,next);
        int16_t following[overlap*2];
        keep=std::min(overlap,n-start-count);
        std::copy_n(pcm+2*(start+count),2*keep,following);
        if(start<0){
            int lead=-start;
            std::memmove(pcm+2*lead,pcm,2*(count-lead)*sizeof(int16_t));
            std::copy_n(previous+2*(history-lead),2*lead,pcm);
        }else if(start>0)std::memmove(pcm,pcm+2*start,2*count*sizeof(int16_t));
        for(int i=0;i<fade;++i)for(int ch=0;ch<2;++ch){
            int k=2*i+ch;
            pcm[k]=int16_t((tail[k]*(fade-i)+pcm[k]*i)/fade);
        }
        std::copy_n(following,2*keep,tail);
        available=used;
        std::copy_n(next,2*used,previous+2*(history-used));
    }
};
