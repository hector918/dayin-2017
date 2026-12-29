#pragma once
#include <windows.h>
#include <string>
inline bool useWorker64(){
    SYSTEM_INFO info{};
    GetNativeSystemInfo(&info);
    // Without a manifest Windows may report 6.2 for newer releases.
    DWORD v=GetVersion();
    unsigned major=LOBYTE(LOWORD(v)),minor=HIBYTE(LOWORD(v));
    return info.wProcessorArchitecture==PROCESSOR_ARCHITECTURE_AMD64 &&
           (major>6||(major==6&&minor>=2));
}
inline std::wstring workerFile(const std::wstring& folder,bool modern){
    return folder+(modern?L"\\worker.exe":L"\\worker32.exe");
}
