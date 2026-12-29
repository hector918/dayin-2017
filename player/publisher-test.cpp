#define UNICODE
#include <windows.h>
#include <commctrl.h>
#include <cstdio>
#include <string>
int main(){
    SetEnvironmentVariableW(L"DAYIN_UI_TEST",L"1");
    RegDeleteKeyW(HKEY_CURRENT_USER,L"Software\\Dayin\\ReaderTest");
    for(int step=0;step<3;step++){
        STARTUPINFOW si{};si.cb=sizeof(si);
        PROCESS_INFORMATION pi{};
        std::wstring cmd=step==1?L"Dayin.exe \"issues\"":L"Dayin.exe";
        if(!CreateProcessW(L"Dayin.exe",cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return 1;
        HWND w=nullptr;
        for(int i=0;i<100&&!w;i++){
            Sleep(50);HWND h=FindWindowW(L"DayinReader",nullptr);
            DWORD id=0;if(h&&GetWindowThreadProcessId(h,&id)&&id==pi.dwProcessId)w=h;
        }
        if(!w){TerminateProcess(pi.hProcess,1);return 2;}
        int rc=0;
        auto check=[&](int books,const wchar_t* expected){
            for(int i=0;i<60;i++){
                Sleep(60);
                wchar_t title[512]{};
                auto menu=GetSubMenu(GetSubMenu(GetMenu(w),0),4);
                SendMessageW(GetDlgItem(w,202),WM_GETTEXT,512,(LPARAM)title);
                if(books==GetMenuItemCount(menu)&&wcsstr(title,expected)){
                    printf("pass=%d books=%d OK\n",step,books);return;
                }
            }
            rc=3;
        };
        if(step==0){
            Sleep(400);check(1,L"");
            if(TreeView_GetCount(GetDlgItem(w,201))!=0)rc=4;
        }else{
            if(step==1){
                check(3,L"One");
                PostMessageW(w,WM_COMMAND,1001,0);check(3,L"Two");
                PostMessageW(w,WM_KEYDOWN,VK_RIGHT,0);PostMessageW(w,WM_KEYUP,VK_RIGHT,0);check(3,L"Three");
                PostMessageW(w,WM_COMMAND,126,0);Sleep(200);check(3,L"Three");
                CreateDirectoryW(L"issues\\04",nullptr);
                CopyFileW(L"issues\\01\\One.wav",L"issues\\04\\Four.wav",FALSE);
                PostMessageW(w,WM_COMMAND,GetMenuItemID(GetSubMenu(GetMenu(w),0),3),0);check(4,L"Three");
                PostMessageW(w,WM_KEYDOWN,VK_RIGHT,0);PostMessageW(w,WM_KEYUP,VK_RIGHT,0);check(4,L"Four");
            }else check(4,L"Four");
        }
        PostMessageW(w,WM_CLOSE,0,0);
        if(WaitForSingleObject(pi.hProcess,5000)!=WAIT_OBJECT_0){TerminateProcess(pi.hProcess,1);rc=5;}
        DWORD code=0;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        if(rc||code){printf("failure=%d exit=%lu\n",rc,code);return 6;}
    }
    RegDeleteKeyW(HKEY_CURRENT_USER,L"Software\\Dayin\\ReaderTest");
}
