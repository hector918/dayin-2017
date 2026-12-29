#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <thread>

// Each lane owns at most one running task and the latest pending request.
// A detached task owns only its input and result, never a Reader or HWND.
template<class T> class Background {
    struct Task {
        std::atomic<bool> cancelled{false},done{false};
        bool ok=false;
        T result{};
    };
    using Work=std::function<void(T&,const std::atomic<bool>&)>;
    std::shared_ptr<Task> task;
    Work pending;
    void pump(){
        if(task||!pending)return;
        auto local=std::make_shared<Task>();
        std::thread([local,fn=std::move(pending)]{
            try{fn(local->result,local->cancelled);local->ok=true;}catch(...){}
            local->done=true;
        }).detach();
        pending=nullptr;
        task=std::move(local);
    }
public:
    ~Background(){cancel();}
    void cancel(){pending=nullptr;if(task)task->cancelled=true;}
    void submit(Work job){cancel();pending=std::move(job);pump();}
    bool busy() const{return pending||(task&&!task->cancelled);}
    int take(T& value){
        if(!task||!task->done)return 0;
        auto prior=std::move(task);
        pump();
        if(prior->cancelled)return 0;
        if(!prior->ok)return -1;
        value=std::move(prior->result);return 1;
    }
};
