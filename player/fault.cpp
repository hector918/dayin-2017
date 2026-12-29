// Only used by the regression suite. Never distributed with the player.
#include <windows.h>
int main(){
    wchar_t mode[32]={};
    GetEnvironmentVariableW(L"DAYIN_TEST",mode,32);
    if(mode[0]=='T')Sleep(60000);
    if(mode[0]=='M'){
        auto p=VirtualAlloc(nullptr,128*1024*1024,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
        if(p)return 0;
        return 31;
    }
    SetErrorMode(SEM_NOGPFAULTERRORBOX);
    RaiseException(0xe0000001,EXCEPTION_NONCONTINUABLE,0,nullptr);
    return 0;
}
