#pragma once
#include "arch.hpp"
#include "worker.hpp"

struct Recognition {
    enum Model {None,Small,Base};
    Model active=None;
    bool modern=useWorker64();
    std::wstring root;
    Worker engine;
    struct RetryAudio {
        int16_t data[MIC_LIMIT];
        size_t count=0;
        ~RetryAudio(){SecureZeroMemory(data,sizeof(data));}
    };
    std::unique_ptr<RetryAudio> pending;
    std::wstring folder(Model m)const{return root+(m==Small?L"small":L"base");}
    static Model other(Model m){return m==Small?Base:Small;}
    static bool file(const std::wstring& path){
        WIN32_FILE_ATTRIBUTE_DATA a{};
        return GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a)&&
            !(a.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&(a.nFileSizeLow||a.nFileSizeHigh);
    }
    bool present(Model m)const{
        if(m==None)return false;
        auto dir=folder(m);
        return file(dir+L"\\int8.bin")&&file(dir+L"\\int8.onnx")&&file(dir+L"\\units.txt")&&
               file(workerFile(dir,modern))&&file(dir+(modern?L"\\onnxruntime.dll":L"\\ort32.dll"));
    }
    void init(const std::wstring& dir){
        cancel();root=dir;active=None;refresh();
    }
    void refresh(){
        if(!present(active))active=present(Small)?Small:present(Base)?Base:None;
    }
    const wchar_t* label()const{return active==Small?L"Small":active==Base?L"Base":L"无模型";}
    bool change(){
        refresh();
        auto next=other(active);
        if(!present(next))return false;
        active=next;return true;
    }
    void cancel(){engine.cancel();pending.reset();}
    bool run(Model m,const int16_t* pcm,size_t count){
        if(!present(m)||!engine.launch(workerFile(folder(m),modern),pcm,count,m==Small?512:256))return false;
        active=m;return true;
    }
    bool launch(const int16_t* pcm,size_t count){
        cancel();refresh();
        if(active==None||!pcm||count<1360||count>MIC_LIMIT)return false;
        const auto fallback=other(active);
        if(!run(active,pcm,count))return run(fallback,pcm,count);
        if(present(fallback)){
            pending=std::make_unique<RetryAudio>();
            pending->count=count;
            std::copy_n(pcm,count,pending->data);
        }
        return true;
    }
    Worker::State poll(std::wstring& text){
        auto state=engine.poll(text);
        if(state==Worker::Running||state==Worker::Idle)return state;
        auto retry=std::move(pending);
        // Only retry a failed engine. An empty or ambiguous transcript is a
        // successful inference, not a reason to silently change models.
        if(retry&&(state==Worker::Failed||state==Worker::Timeout)&&
           run(other(active),retry->data,retry->count))return Worker::Running;
        return state;
    }
};
