#define UNICODE
#include <windows.h>
#include <cassert>
#include <cstdio>
#include <psapi.h>
int main(){
    STARTUPINFOW si{};si.cb=sizeof(si);
    PROCESS_INFORMATION child{};
    wchar_t cmd[]=L"Dayin.exe";
    if(!CreateProcessW(L"Dayin.exe",cmd,nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&child))return 10;
    HWND window=nullptr;
    for(int i=0;i<100;++i){
        Sleep(100);window=FindWindowW(L"DayinReader",nullptr);
        DWORD pid=0;
        if(window&&GetWindowThreadProcessId(window,&pid)&&pid==child.dwProcessId)break;
        window=nullptr;
    }
    int result=1;
    if(window){
        HWND list=FindWindowExW(window,nullptr,L"LISTBOX",nullptr);
        int n=int(SendMessageW(list,LB_GETCOUNT,0,0));
        printf("items=%d\n",n);
        for(int i=0;i<10;i++){
            PostMessageW(list,WM_KEYDOWN,VK_DOWN,0);
            if(i==2){PostMessageW(list,WM_KEYDOWN,VK_SPACE,0);PostMessageW(list,WM_KEYUP,VK_SPACE,0);}
            if(i==5)PostMessageW(list,WM_KEYDOWN,VK_RETURN,0);
        }
        Sleep(500);
        int at=int(SendMessageW(list,LB_GETCURSEL,0,0));
        printf("after navigation, space and return selected=%d\n",at);
        if(n==60&&at==10) result=0;
        PostMessageW(window,WM_CLOSE,0,0);
    }
    if(WaitForSingleObject(child.hProcess,5000)!=WAIT_OBJECT_0){
        TerminateProcess(child.hProcess,1);result=2;
    }
    DWORD code=0;
    GetExitCodeProcess(child.hProcess,&code);printf("exit=%lu\n",code);
    CloseHandle(child.hProcess);CloseHandle(child.hThread);
    return code?3:result;
}
