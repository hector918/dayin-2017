#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <cpuid.h>

typedef LONG (WINAPI *VersionFn)(OSVERSIONINFOW *);
int main(void) {
    HMODULE nt = GetModuleHandleW(L"ntdll.dll");
    VersionFn version = (VersionFn)GetProcAddress(nt,"RtlGetVersion");
    OSVERSIONINFOW v = {0};
    v.dwOSVersionInfoSize = sizeof(v);
    if (!version || version(&v)) return 2;
    SYSTEM_INFO info;
    GetNativeSystemInfo(&info);
    MEMORYSTATUSEX mem = {0};
    mem.dwLength = sizeof(mem);
    if (!GlobalMemoryStatusEx(&mem)) return 3;
    unsigned a=0,b=0,c=0,d=0;
    __get_cpuid(1,&a,&b,&c,&d);
    int avx = !!(c & bit_AVX);
    int sse2 = !!(d & bit_SSE2);
    int avx2 = __get_cpuid_count(7,0,&a,&b,&c,&d) && (b & bit_AVX2);
    printf("Windows=%lu.%lu.%lu process=%u native_arch=%u\n",
        v.dwMajorVersion,v.dwMinorVersion,v.dwBuildNumber,(unsigned)sizeof(void*)*8,info.wProcessorArchitecture);
    printf("threads=%lu RAM_MiB=%llu available_MiB=%llu CPU_flags SSE2=%d AVX=%d AVX2=%d\n",
        info.dwNumberOfProcessors,mem.ullTotalPhys>>20,mem.ullAvailPhys>>20,sse2,avx,avx2);
    DWORD release=0,len=sizeof(release);
    LONG status=RegGetValueA(HKEY_LOCAL_MACHINE,"SOFTWARE\\Microsoft\\NET Framework Setup\\NDP\\v4\\Full",
        "Release",RRF_RT_REG_DWORD,NULL,&release,&len);
    if (status==ERROR_SUCCESS) printf("NET4_release=%lu\n",release);
    else printf("NET4_release=unknown\n");
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,1,16000,32000,2,16,0};
    printf("input_devices=%u output_devices=%u input_16k_mono_query=%u output_16k_mono_query=%u\n",
       waveInGetNumDevs(),waveOutGetNumDevs(),
       waveInOpen(NULL,WAVE_MAPPER,&fmt,0,0,WAVE_FORMAT_QUERY),
       waveOutOpen(NULL,WAVE_MAPPER,&fmt,0,0,WAVE_FORMAT_QUERY));
    printf("wine=%d\n",GetProcAddress(nt,"wine_get_version")!=NULL);
    return 0;
}
