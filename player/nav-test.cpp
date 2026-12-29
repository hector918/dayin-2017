#define UNICODE
#include <windows.h>
#include <commctrl.h>
#include <cstdio>
#include <string>
int main(){
    SetEnvironmentVariableW(L"DAYIN_UI_TEST",L"1");
    RegDeleteKeyW(HKEY_CURRENT_USER,L"Software\\Dayin\\ReaderTest");
    for(int pass=0;pass<2;pass++){
        STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_SHOWNORMAL;
        PROCESS_INFORMATION pi{};
        if(!CreateProcessW(L"Dayin.exe",nullptr,nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return 1;
        HWND w=nullptr;
        for(int i=0;i<120;++i){
            Sleep(100);auto candidate=FindWindowW(L"DayinReader",nullptr);
            DWORD pid=0;
            if(candidate&&GetWindowThreadProcessId(candidate,&pid)&&pid==pi.dwProcessId){w=candidate;break;}
        }
        if(!w){TerminateProcess(pi.hProcess,1);return 2;}
        HWND home=nullptr;
        for(int i=0;i<80;++i){home=FindWindowW(L"DayinHome",nullptr);if(home&&GetDlgItem(home,704)){ShowWindowAsync(home,SW_SHOW);Sleep(250);break;}Sleep(50);}
        printf("home=%p visible=%d reader=%d toggle=%p\n",home,(GetWindowLongW(home,GWL_STYLE)&WS_VISIBLE),(GetWindowLongW(w,GWL_STYLE)&WS_VISIBLE),GetDlgItem(home,704));
        if(!home||!(GetWindowLongW(home,GWL_STYLE)&WS_VISIBLE)||(GetWindowLongW(w,GWL_STYLE)&WS_VISIBLE)||!GetDlgItem(home,704)){TerminateProcess(pi.hProcess,1);return 15;}
        auto list=GetDlgItem(w,201),body=GetDlgItem(w,202);
        int rc=(!list||!body||GetMenuItemCount(GetMenu(w))!=7)?3:0;
        auto check=[&](int key,int count,const wchar_t* label,int selection=0,bool cover=false){
            if(rc)return;
            if(key){
                PostMessageW(cover?home:list,WM_KEYDOWN,key,0);
                PostMessageW(cover?home:list,WM_KEYDOWN,key,1L<<30);
                PostMessageW(cover?home:list,WM_KEYUP,key,3UL<<30);
            }
            for(int i=0;i<60;++i){
                Sleep(60);list=GetDlgItem(w,201);
                wchar_t txt[1024]{};
                SendMessageW(body,WM_GETTEXT,1024,(LPARAM)txt);
                LRESULT sel=SendMessageW(body,EM_GETSEL,0,0);
                if(TreeView_GetCount(list)==unsigned(count)&&wcsstr(txt,label)&&
                    (!selection||(selection==1?LOWORD(sel)!=HIWORD(sel):sel==0))){
                    printf("pass=%d key=%d count=%d selection=%ld OK\n",pass,key,count,long(sel));return;
                }
            }
            printf("FAILED key=%d count=%d\n",key,int(TreeView_GetCount(list)));rc=4;
        };
        auto file=GetSubMenu(GetMenu(w),0);
        auto shelf=GetSubMenu(file,4);
        auto checked=[&](int id){return (GetMenuState(GetMenu(w),id,MF_BYCOMMAND)&MF_CHECKED)!=0;};
        auto menu=[&](int id){PostMessageW(w,WM_COMMAND,id,0);};
        if(!pass){
            check(0,74,L"乐器声音");
            if(GetMenuItemCount(shelf)!=6)rc=10;
            SendMessageW(GetDlgItem(home,1000),BM_CLICK,0,0);
            for(int i=0;i<100&&!(GetWindowLongW(w,GWL_STYLE)&WS_VISIBLE);++i)Sleep(50);
            if(!(GetWindowLongW(w,GWL_STYLE)&WS_VISIBLE))rc=14;
            check(0,74,L"乐器声音");
            menu(103);Sleep(80);menu(102);check(0,74,L"乐器声音",1);
            check(VK_RIGHT,74,L"乐器声音",1);
            check(VK_LEFT,74,L"乐器声音",1);
            check(VK_DOWN,74,L"中国乐器");check(VK_DOWN,74,L"吹奏乐器");check(VK_DOWN,74,L"巴乌");
            menu(103);Sleep(100);
            int expected=2;
            for(auto key:{VK_DOWN,VK_DOWN,VK_DOWN,VK_UP,VK_UP,VK_UP}){
                check(key,74,L"巴乌",0,true);
                expected+=key==VK_DOWN?1:-1;
                if(expected>4)expected=4;
                if(expected<2)expected=2;
                int speed=int(SendMessageW(w,WM_APP+21,0,0));
                printf("speed=%.1fx expected=%.1fx\n",speed*.5,expected*.5);
                if(speed!=expected)rc=13;
            }
            for(auto key:{VK_F1,VK_F2,VK_F3,VK_F4,VK_F5,VK_F6,VK_F7,VK_F8,VK_F9,VK_NEXT,VK_PRIOR,VK_HOME,VK_END,VK_ESCAPE,VK_RETURN,VK_TAB})
                check(key,74,L"巴乌");
            if(checked(110)||!checked(114)||checked(111))rc=11;
            menu(105);check(0,74,L"巴乌",1);menu(112);Sleep(100);
            menu(104);check(0,74,L"巴乌",1);check(VK_UP,74,L"吹奏乐器");
            menu(113);check(0,74,L"巴乌",1);
            menu(110);menu(114);check(0,74,L"巴乌");
            if(!checked(110)||checked(114))rc=12;
        }else{
            check(0,74,L"巴乌",1);
            menu(116);check(0,3,L"天气");check(VK_DOWN,3,L"冰雹");check(VK_UP,3,L"天气");
            for(auto label:{L"自然环境",L"自然灾难",L"昆虫",L"鸟类"}){menu(116);check(0,3,label);}
            menu(1000);check(0,74,L"巴乌",1);
            check(VK_SPACE,74,L"巴乌");
        }
        if((GetWindowLongW(w,GWL_STYLE)&WS_VISIBLE)){
            SendMessageW(w,WM_CLOSE,0,0);
            if((GetWindowLongW(w,GWL_STYLE)&WS_VISIBLE)||!(GetWindowLongW(home,GWL_STYLE)&WS_VISIBLE))rc=16;
        }
        PostMessageW(home,WM_CLOSE,0,0);
        if(WaitForSingleObject(pi.hProcess,5000)!=WAIT_OBJECT_0){TerminateProcess(pi.hProcess,1);rc=8;}
        DWORD code=0;GetExitCodeProcess(pi.hProcess,&code);
        CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        if(rc||code){printf("rc=%d exit=%lu\n",rc,code);return 9;}
    }
    RegDeleteKeyW(HKEY_CURRENT_USER,L"Software\\Dayin\\ReaderTest");
}
