#define _WIN32_WINNT 0x0601
#define NOMINMAX
#include "braille.hpp"

// Mini Core must run alongside its dictionaries. Keep its DLLs, threads and
// process-wide state out of Dayin. Do not start the system screen-reader mode.
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR args,int){
    constexpr wchar_t prefix[]=L"--dayin-braille ";
    if(wcsncmp(args,prefix,std::size(prefix)-1))return 1;
    return brl::child(reinterpret_cast<HANDLE>(static_cast<uintptr_t>(
        _wcstoui64(args+std::size(prefix)-1,nullptr,10))),true);
}
