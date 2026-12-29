#define NOMINMAX
#define UNICODE
#include <windows.h>
#include <commctrl.h>
#include <psapi.h>
#include <cstdio>
#include <cassert>
int main(){
    setbuf(stdout,nullptr);
    SetEnvironmentVariableW(L"DAYIN_UI_TEST",L"1");
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    assert(CreateProcessW(L"Dayin.exe",nullptr,nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi));
    HWND w=nullptr;
    for(int i=0;i<200;++i){
        Sleep(50);w=FindWindowW(L"DayinReader",nullptr);DWORD pid=0;
        if(w&&GetWindowThreadProcessId(w,&pid)&&pid==pi.dwProcessId&&TreeView_GetCount(GetDlgItem(w,201)))break;
        w=nullptr;
    }
    assert(w);
    auto start=GetTickCount64();
    unsigned step=0;
    while(GetTickCount64()-start<180000){
        int actions[]={VK_LEFT,VK_RIGHT,VK_DOWN,VK_UP,VK_SPACE,VK_RIGHT,VK_LEFT,VK_RIGHT};
        auto k=actions[step%8];
        PostMessageW(w,WM_KEYDOWN,k,0);
        PostMessageW(w,WM_KEYUP,k,3UL<<30);
        Sleep(350);
        DWORD_PTR speed=0;
        assert(SendMessageTimeoutW(w,WM_APP+21,0,0,SMTO_ABORTIFHUNG,3000,&speed));
        assert(speed>=2&&speed<=4);
        if(step++%50==0){
            DWORD handles=0;assert(GetProcessHandleCount(pi.hProcess,&handles));
            PROCESS_MEMORY_COUNTERS pm{};assert(GetProcessMemoryInfo(pi.hProcess,&pm,sizeof(pm)));
            printf("step=%u handles=%lu GDI=%lu commit=%lu\n",step,handles,GetGuiResources(pi.hProcess,GR_GDIOBJECTS),pm.PagefileUsage);
        }
    }
    PostMessageW(w,WM_CLOSE,0,0);assert(WaitForSingleObject(pi.hProcess,5000)==WAIT_OBJECT_0);
    DWORD code=1;assert(GetExitCodeProcess(pi.hProcess,&code)&&!code);
    CloseHandle(pi.hProcess);CloseHandle(pi.hThread);
    printf("OK %u actions %llu ms\n",step,GetTickCount64()-start);
}
