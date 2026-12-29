#define _WIN32_WINNT 0x0601
#define NOMINMAX
#include "models.hpp"
#include "sound.hpp"
#include <psapi.h>
#include <cstdio>
#include <cassert>
#include <commctrl.h>

double cpu(HANDLE process){
    FILETIME a,b,k,u;
    assert(GetProcessTimes(process,&a,&b,&k,&u));
    auto ms=[](FILETIME f){return (double(f.dwHighDateTime)*4294967296.+f.dwLowDateTime)/10000.;};
    return ms(k)+ms(u);
}
void report(HANDLE p,const char* name,ULONGLONG elapsed,double prior=0){
    PROCESS_MEMORY_COUNTERS_EX mem{};mem.cb=sizeof(mem);
    assert(GetProcessMemoryInfo(p,(PROCESS_MEMORY_COUNTERS*)&mem,sizeof(mem)));
    printf("%s elapsed=%llu ms cpu=%.1f ms rss=%.1f peakRSS=%.1f private=%.1f peakCommit=%.1f MiB\n",name,elapsed,cpu(p)-prior,
        mem.WorkingSetSize/1048576.,mem.PeakWorkingSetSize/1048576.,mem.PrivateUsage/1048576.,mem.PeakPagefileUsage/1048576.);
}
int main(){
    setbuf(stdout,nullptr);
    SetEnvironmentVariableW(L"DAYIN_UI_TEST",L"1");
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    auto ts=GetTickCount64();
    assert(CreateProcessW(L"Dayin.exe",nullptr,nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi));
    HWND w=nullptr;
    for(int i=0;i<400;++i){
        Sleep(25);w=FindWindowW(L"DayinReader",nullptr);DWORD pid=0;
        if(w&&GetWindowThreadProcessId(w,&pid)&&pid==pi.dwProcessId&&TreeView_GetCount(GetDlgItem(w,201)))break;
        w=nullptr;
    }
    assert(w);
    printf("books=%d entries=%d load_ms=%llu\n",GetMenuItemCount(GetSubMenu(GetSubMenu(GetMenu(w),0),4)),int(TreeView_GetCount(GetDlgItem(w,201))),GetTickCount64()-ts);
    PostMessageW(w,WM_COMMAND,103,0);
    Sleep(1000);ts=GetTickCount64();auto before=cpu(pi.hProcess);
    Sleep(5000);report(pi.hProcess,"GUI idle",GetTickCount64()-ts,before);
    PostMessageW(w,WM_CLOSE,0,0);assert(WaitForSingleObject(pi.hProcess,4000)==WAIT_OBJECT_0);
    CloseHandle(pi.hProcess);CloseHandle(pi.hThread);
    auto pcm=std::make_unique<Sound>();
    auto cfg=ma_decoder_config_init(ma_format_s16,1,16000);
    ma_decoder decoder{};
    assert(ma_decoder_init_file("bamboo.wav",&cfg,&decoder)==MA_SUCCESS);
    ma_uint64 got=0;ma_decoder_read_pcm_frames(&decoder,pcm->samples.data(),MIC_LIMIT,&got);ma_decoder_uninit(&decoder);
    printf("clip length %.3fs\n",got/16000.);
    Recognition r;
    auto recognize=[&](const char* name){
        ts=GetTickCount64();
        assert(r.launch(pcm->samples.data(),got));
        std::wstring text;
        for(;;){
            auto handle=r.engine.process.get();
            if(WaitForSingleObject(handle,15100)==WAIT_OBJECT_0)
                report(handle,name,GetTickCount64()-ts);
            auto state=r.poll(text);
            if(state==Worker::Running)continue;
            assert(state==Worker::Done&&!text.empty());break;
        }
        assert(!r.pending);printf("active=%s\n",r.active==Recognition::Small?"Small":"Base");
    };
    for(bool modern:{true,false}){
        r.modern=modern;r.init(L".\\");assert(r.active==Recognition::Small);
        for(int i=0;i<3;i++)recognize(modern?"Small64":"Small32");
        assert(r.change()&&r.active==Recognition::Base);
        for(int i=0;i<3;i++)recognize(modern?"Base64":"Base32");
    }
    r.modern=true;
    if(GetFileAttributesW(L"isolated-profile-fixture") == INVALID_FILE_ATTRIBUTES)return 0;
    r.init(L"case\\");assert(r.active==Recognition::None);
    assert(!r.launch(pcm->samples.data(),got));
    assert(CreateDirectoryW(L"case",nullptr)||GetLastError()==ERROR_ALREADY_EXISTS);
    assert(MoveFileW(L"base",L"case\\base"));r.init(L"case\\");assert(r.active==Recognition::Base);
    assert(!r.change()&&r.active==Recognition::Base);
    r.init(L".\\");assert(r.active==Recognition::Small);
    assert(MoveFileW(L"case\\base",L"base"));
    assert(MoveFileW(L"small",L"small.off"));r.refresh();assert(r.active==Recognition::Base);
    assert(MoveFileW(L"small.off",L"small"));
    assert(MoveFileW(L"small\\int8.onnx",L"small\\int8.off"));
    r.init(L".\\");assert(r.active==Recognition::Base);
    FILE* bad=_wfopen(L"small\\int8.onnx",L"wb");assert(bad);fputs("invalid",bad);fclose(bad);
    r.init(L".\\");assert(r.active==Recognition::Small);
    recognize("bad-model-fallback");assert(r.active==Recognition::Base);
    assert(DeleteFileW(L"small\\int8.onnx"));assert(MoveFileW(L"small\\int8.off",L"small\\int8.onnx"));
    r.init(L".\\");assert(r.active==Recognition::Small);
    puts("PASS all model selection cases");
}
