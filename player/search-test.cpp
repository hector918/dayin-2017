#define _WIN32_WINNT 0x0601
#define NOMINMAX
#include "search.hpp"
#include "worker.hpp"
#include "arch.hpp"
#include "sound.hpp"
#include <cstdio>
#include <cassert>
int main(){
    using namespace daisy;
    setbuf(stdout,nullptr);
    auto paths=discover(L"Release\\data\\");
    auto legacy=discover(L"data\\");
    paths.insert(paths.end(),legacy.begin(),legacy.end());
    library::Index idx;
    std::atomic<bool> cancel{false};
    idx.build(paths,cancel);
    printf("%u books, %u aliases, %u bytes\n",unsigned(paths.size()),unsigned(idx.names.size()),unsigned(idx.bytes));
    assert(paths.size()==6&&!idx.incomplete);
    for(W title:{L"吹奏乐器",L"拉弦乐器",L"打击乐器"}){
        auto a=idx.find(title),b=idx.find(L"中国乐器"+title),c=idx.find(L"外国乐器"+title);
        printf("ambiguous=%d qualified=%d,%d\n",a.book,b.row,c.row);
        assert(a.book==-2&&b.book==0&&c.book==0&&b.row!=c.row);
    }
    for(W name:{L"天气",L"昆虫",L"鸟类",L"自然环境",L"自然灾难"}){
        auto hit=idx.find(name);
        assert(hit.book>0&&hit.row==1);
        printf("%s book=%d row=%d\n",pugi::as_utf8(name).c_str(),hit.book,hit.row);
    }
    auto pcm=std::make_unique<Sound>();
    auto cfg=ma_decoder_config_init(ma_format_s16,1,16000);
    ma_decoder decoder{};
    assert(ma_decoder_init_file("bamboo.wav",&cfg,&decoder)==MA_SUCCESS);
    ma_uint64 got=0;ma_decoder_read_pcm_frames(&decoder,pcm->samples.data(),MIC_LIMIT,&got);ma_decoder_uninit(&decoder);
    for(bool small:{false,true}){
        Worker worker;
        auto exe=workerFile(small?L"..\\small":L"..\\base",useWorker64());
        assert(worker.launch(exe,pcm->samples.data(),got,small?512:256));
        W text;Worker::State state;
        do{Sleep(25);state=worker.poll(text);}while(state==Worker::Running);
        auto hit=idx.find(text);
        printf("model=%s state=%d text=%s book=%d row=%d\n",small?"small":"base",state,pugi::as_utf8(text).c_str(),hit.book,hit.row);
        assert(state==Worker::Done&&hit.book==0&&hit.row==5);
    }
}
