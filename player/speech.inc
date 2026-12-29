    struct Resume {
        int row=-1,part=-1;
        bool full=false;
        ULONGLONG frame=0;
        bool paused=false;
    } interrupted;
    struct Result {
        std::shared_ptr<library::Index> index;
        library::Hit hit;
        daisy::Book book;
        std::vector<W> alternatives;
    };
    Background<Result> lookup;
    ULONGLONG queryStart=0;
    std::shared_ptr<library::Index> index;
    bool resumeWhenQuiet=false;
    void failed(const wchar_t* reason,int id){
        recording=false;mic.reset();
        say(reason,id);
        if(interrupted.paused){paused=true;pausedAt=interrupted.frame;pausedFull=interrupted.full;interrupted={};}
        resumeWhenQuiet=interrupted.row>=0;
    }
    void begin(){
        worker.refresh();info();
        if(worker.active==Recognition::None){
            say(L"未安装识别模型，请用左右键。",CueFail);return;
        }
        Resume resume=interrupted;
        if(paused)resume={current,segment,pausedFull,pausedAt,true};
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
    bool voiceCommand(const W& input){
        W cmd=library::clean(input);
        auto r=interrupted;
        if(cmd==L"书架"||cmd==L"教材目录"){
            std::vector<W> names;
            for(auto& group:treeRoot.children)names.push_back(group.label);
            stop();readNames(L"书架。",names);
        }else if(cmd==L"目录"||cmd==L"朗读目录"||cmd==L"听目录"){
            readDirectory();
        }else if(cmd==L"暂停"){
            stop();
            if(r.row>=0){current=r.row;segment=r.part;paused=true;pausedAt=r.frame;pausedFull=r.full;showText();}
            say(L"已暂停。",CuePause);
        }else if(cmd==L"上一首"||cmd==L"下一首"){
            interrupted={};changeTrack(cmd==L"上一首"?-1:1);
        }else if(cmd==L"播放"||cmd==L"开始"||cmd==L"继续"){
            if(r.row>=0)select(r.row,cmd==L"继续"?r.full:true,r.part,r.frame);
            else select(current,true,segment,pausedAt);
        }else return false;
        return true;
    }
    void search(W speech){
        if(dynamic()&&voiceCommand(speech))return;
        cancelSpeech();prompt.reset();
        if(speakFolder(speech))return;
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
            if(result.hit.book==-2){
                std::map<std::pair<int,int>,W> choices;
                for(auto& n:result.index->names){
                    if(cancel)return;
                    if(matchTitle(speech,1,[&](int)->const W&{return n.text;},true)<0)continue;
                    auto dest=std::make_pair(n.book,n.row);
                    if(choices.count(dest))continue;
                    W path=daisy::folder(shelf.at(n.book)),label=n.text;
                    for(int depth=0;depth<3&&!path.empty();++depth){
                        path.pop_back();
                        W dir=path.substr(path.find_last_of(L"\\")+1);
                        if(!_wcsicmp(dir.c_str(),L"data"))break;
                        auto name=library::spokenFolder(dir);
                        if(!name.empty()&&label.find(name)==W::npos)label=name+label;
                        path=daisy::folder(path);
                    }
                    choices.emplace(dest,label.substr(0,120));
                }
                for(auto& item:choices)result.alternatives.push_back(std::move(item.second));
            }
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
        if(state==Device::Done||state==Device::Failed){
            if(sequencing&&(state==Device::Failed||(prompt.view&&prompt.view->fallbackUsed)))phrases.clear();
            prompt.reset();
        }
        auto m=menuVoice.poll(now);
        if(m==Device::Done||m==Device::Failed)menuVoice.reset();
        pumpSpeech();
        if(sequencing&&greetingWait)return;
        if(greetingWait&&!prompt.process){
            greetingWait=false;announce(current,segment,greetingFull);
        }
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
            if(found.hit.book==-2){
                failed(L"有同名内容，请加上期数或上级目录名。",found.alternatives.empty()?CueAmbiguous:0);
                if(prompts&&!found.alternatives.empty())readNames(L"有同名内容。",found.alternatives,true);
            }
            else if(found.hit.book<0){
                if(index->incomplete)failed(L"部分教材无法查找。",CueLimit);
                else failed(L"没听清，请重试。",CueAgain);
            }else{
                auto title=found.book.entries.at(found.hit.row).title;
                stop();
                pendingBook=std::make_unique<daisy::Book>(std::move(found.book));pendingRow=found.hit.row;
                queueText(prompts?L"准备播放"+title:W{},CueNoVoice);
            }
        }
    }
