    struct Resume {
        int row=-1,part=-1;
        bool full=false;
        ULONGLONG frame=0;
    } interrupted;
    struct Result {
        std::shared_ptr<library::Index> index;
        library::Hit hit;
        daisy::Book book;
    };
    Background<Result> lookup;
    ULONGLONG queryStart=0;
    std::shared_ptr<library::Index> index;
    bool resumeWhenQuiet=false;
    void failed(const wchar_t* reason,int id){
        recording=false;mic.reset();
        say(reason,id);
        resumeWhenQuiet=interrupted.row>=0;
    }
    void begin(){
        worker.refresh();info();
        if(worker.active==Recognition::None){
            say(L"未安装识别模型，请用左右键。",CueFail);return;
        }
        Resume resume=interrupted;
        if(playback.process||deviceLost){
            if(pendingSection>=0)resume={pendingSection,pendingPart,true,0};
            else if(segment>=0)resume={current,segment,playing,playback.position};
        }
        stop();interrupted=resume;
        if(!mic.start()){failed(L"麦克风不可用。",CueNoMic);return;}
        recording=true;
        say(L"请说书名、目录名或音频名，松开空格结束。最长 8 秒。");
    }
    void end(){if(recording)mic.finish();}
    void search(W speech){
        queryStart=GetTickCount64();
        auto shelf=paths;
        auto cached=index;
        lookup.submit([speech=std::move(speech),shelf=std::move(shelf),cached](Result& result,const std::atomic<bool>& cancel){
            result.index=cached;
            if(!cached){
                result.index=std::make_shared<library::Index>();
                result.index->build(shelf,cancel);
            }
            if(cancel)return;
            result.hit=result.index->find(speech);
            if(result.hit.book<0)return;
            // Verify the exact alias after reopening a possibly swapped disc.
            result.book=daisy::load(shelf.at(result.hit.book),&cancel);
            daisy::studentView(result.book);
            library::Index fresh;
            fresh.addBook(result.book,result.hit.book,cancel);
            auto found=fresh.find(speech);
            if(found.row!=result.hit.row||found.key!=result.hit.key)throw daisy::Error();
        });
    }
    void speechTick(){
        auto now=GetTickCount64();
        auto state=prompt.poll(now);
        if(state==Device::Done||state==Device::Failed)prompt.reset();
        if(resumeWhenQuiet&&!prompt.process){
            auto r=interrupted;
            resumeWhenQuiet=false;
            if(r.row>=0&&r.row<size())select(r.row,r.full,r.part,r.frame);
        }
        state=mic.poll(now);
        if(state==Device::Ready&&!mic.released)cue(CueRecord);
        if(state==Device::Failed)failed(L"麦克风不可用。",CueNoMic);
        if(state==Device::Done){
            recording=false;
            auto& data=*mic.view;
            bool brief=data.count<4000;
            bool ok=!brief&&worker.launch(data.pcm,data.count);
            info();
            SecureZeroMemory(data.pcm,sizeof(data.pcm));mic.reset();
            if(brief)failed(L"说话时间太短。",CueShort);
            else if(!ok)failed(L"语音不可用。",CueFail);
            else say(L"正在识别。",CueThinking);
        }
        W text;
        auto before=worker.active;
        auto result=worker.poll(text);
        if(before!=worker.active)info();
        if(result==Worker::Timeout||result==Worker::Failed)failed(L"本次识别失败。",CueFail);
        if(result==Worker::Done)search(std::move(text));
        Result found;
        int done=lookup.take(found);
        if(!done&&lookup.busy()&&GetTickCount64()-queryStart>45000){
            lookup.cancel();failed(L"读取教材超时。",CueFail);
        }
        if(done<0){index.reset();failed(L"教材已变化或无法读取，请重新扫描。",CueProblem);}
        if(done>0){
            index=std::move(found.index);
            if(found.hit.book==-2)failed(L"有同名内容，请加上期数或上级目录名。",CueAmbiguous);
            else if(found.hit.book<0){
                if(index->incomplete)failed(L"部分教材无法查找。",CueLimit);
                else failed(L"没听清，请重试。",CueAgain);
            }else{
                install(found.book,found.hit.row);present();
                refreshMenu();
            }
        }
    }
