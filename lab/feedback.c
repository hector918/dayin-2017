// Publisher feedback helper. Keep independent of Dayin, ASR DLLs and .NET.
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <shlobj.h>
#include <mmsystem.h>
#include <cpuid.h>
#include <stdio.h>
#include <wchar.h>
#include <stdarg.h>

typedef LONG (WINAPI *VersionFn)(OSVERSIONINFOW *);
static HANDLE file;
static BOOL failed;
static void line(const wchar_t *fmt, ...) {
    wchar_t buf[1024];
    va_list args;
    va_start(args,fmt);
    int n=__mingw_vsnwprintf(buf,1021,fmt,args);
    va_end(args);
    if(n<0||n>=1021){failed=TRUE;return;}
    buf[n++]=L'\r';buf[n++]=L'\n';
    DWORD count=0;
    if(!WriteFile(file,buf,n*2,&count,NULL)||count!=(DWORD)n*2)failed=TRUE;
}

static BOOL createReport(const wchar_t *folder,wchar_t *path,SYSTEMTIME t) {
    for(int i=0;i<100;i++){
        int n=__mingw_snwprintf(path,MAX_PATH,L"%ls\\Dayin-R28-P1-%04u%02u%02u-%02u%02u%02u-%02d.txt",
            folder,t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,i);
        if(n<0||n>=MAX_PATH)return FALSE;
        file=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if(file!=INVALID_HANDLE_VALUE)return TRUE;
        if(GetLastError()!=ERROR_FILE_EXISTS)return FALSE;
    }
    return FALSE;
}

static BOOL present(const wchar_t *name){
    WIN32_FILE_ATTRIBUTE_DATA data;
    return GetFileAttributesExW(name,GetFileExInfoStandard,&data)&&
        !(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&(data.nFileSizeLow||data.nFileSizeHigh);
}

static BOOL check(const wchar_t *name){
    if(present(name))return TRUE;
    line(L"  缺失、空文件或无法访问  %ls",name);
    return FALSE;
}

static BOOL model(const wchar_t *dir,BOOL x64){
    const wchar_t *items[]={L"int8.onnx",L"int8.bin",L"units.txt",
        x64?L"worker.exe":L"worker32.exe",x64?L"onnxruntime.dll":L"ort32.dll"};
    if(GetFileAttributesW(dir)==INVALID_FILE_ATTRIBUTES){
        line(L"%ls  未找到目录（可按配书方案移除）",dir);return FALSE;
    }
    BOOL ok=TRUE;
    for(unsigned i=0;i<ARRAYSIZE(items);i++){
        wchar_t name[80];
        __mingw_snwprintf(name,80,L"%ls\\%ls",dir,items[i]);
        if(!check(name))ok=FALSE;
    }
    line(L"%ls  %ls",dir,ok?L"当前架构所需文件存在":L"文件不完整");
    return ok;
}

static void report(SYSTEMTIME t){
    line(L"\xfeff大音 R2.8 · 出版方测试 P1 · %ls",present(L"support\\03.tag")?L"03 含教材":
        present(L"support\\02.tag")?L"02 离线语音":present(L"support\\01.tag")?L"01 净程序":L"未知包型");
    line(L"本机时间  %04u-%02u-%02u %02u:%02u:%02u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
    line(L"请在记事本填写下列内容，按 Ctrl+S 保存后手动发回。不要填写学生姓名或附上录音。");
    line(L"各项请填  通过 / 失败 / 未测 / 不适用");
    line(L"启动、首次操作提示、打开教材  ____");
    line(L"扬声器播放、暂停、变速、恢复声音  ____");
    line(L"目录、换句、换段、高亮、书签、重启续读  ____");
    line(L"语音查找（注明 Small 或 Base）  ____");
    line(L"读屏、点显器或原配阅读器（如有）  ____");
    line(L"问题发生前的操作、预期、实际现象及错误代码  ____");
    line(L"测试介质（本地、光盘或 U 盘）、教材期次及其他说明  ____");
    line(L"\r\n自动检查（只读，不代表以上功能已通过）");
    OSVERSIONINFOEXW v={0};v.dwOSVersionInfoSize=sizeof(v);
    FARPROC raw=GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion");
    VersionFn version=NULL;memcpy(&version,&raw,sizeof(version));
    if(version&&!version((OSVERSIONINFOW*)&v)){
        const wchar_t *label=v.wProductType!=VER_NT_WORKSTATION?L"服务器":
            v.dwMajorVersion==6&&v.dwMinorVersion==1?L"7":
            v.dwMajorVersion==10?(v.dwBuildNumber>=22000?L"11":L"10"):L"其他";
        line(L"Windows %ls  %lu.%lu.%lu  SP%u",label,v.dwMajorVersion,v.dwMinorVersion,v.dwBuildNumber,v.wServicePackMajor);
    }else line(L"系统版本未知");
    SYSTEM_INFO sys;GetNativeSystemInfo(&sys);
    line(L"系统架构  %ls  逻辑处理器 %lu  检查程序 x86",sys.wProcessorArchitecture==9?L"x64":
        sys.wProcessorArchitecture==0?L"x86":sys.wProcessorArchitecture==12?L"ARM64":L"其他",sys.dwNumberOfProcessors);
    MEMORYSTATUSEX mem={0};mem.dwLength=sizeof(mem);
    if(GlobalMemoryStatusEx(&mem))line(L"内存 MiB  总计 %lu  当前可用 %lu",(DWORD)(mem.ullTotalPhys>>20),(DWORD)(mem.ullAvailPhys>>20));
    unsigned a=0,b=0,c=0,d=0;
    __get_cpuid(1,&a,&b,&c,&d);
    int avx=!!(c&bit_AVX),sse=!!(d&bit_SSE2);
    int avx2=__get_cpuid_count(7,0,&a,&b,&c,&d)&&(b&bit_AVX2);
    line(L"CPU 硬件标志  SSE2=%d  AVX=%d  AVX2=%d",sse,avx,avx2);
    // Match player/arch.hpp, including compatibility mode.
    DWORD ver=GetVersion();
    BOOL x64=sys.wProcessorArchitecture==PROCESSOR_ARCHITECTURE_AMD64&&
        (LOBYTE(ver)>6||(LOBYTE(ver)==6&&HIBYTE(ver)>=2));
    line(L"按默认规则预计使用 %ls 识别进程",x64?L"x64":L"x86");
    if(check(L"Dayin.exe"))line(L"主程序文件存在");
    check(L"CheckBooks.exe");check(L"braille\\liblouis.dll");check(L"braille\\zhcn-cbs.ctb");check(L"braille\\StarLibDriver.dll");
    BOOL small=model(L"small",x64),base=model(L"base",x64);
    line(L"预计首选模型  %ls",small?L"Small":base?L"Base":L"无（01 包正常）");
    if(present(L"support\\02.tag")||present(L"support\\03.tag")){
        check(L"legacy\\DayinPlugins.exe");check(L"legacy\\Core.dll");check(L"legacy\\SSNAPI.dll");
        check(L"legacy\\con_rule.dat");check(L"daisy\\MSIDE.exe");check(L"daisy\\ViewFrm.dll");check(L"daisy\\xmlPerse.dll");
    }
    line(L"音频格式查询（只查询，不录音、不播放，返回 0 表示系统接受该格式）");
    FlushFileBuffers(file);
    WAVEFORMATEX in={WAVE_FORMAT_PCM,1,16000,32000,2,16,0},out={WAVE_FORMAT_PCM,2,44100,176400,4,16,0};
    line(L"输入设备 %u  默认输入 16 kHz 单声道返回 %u",waveInGetNumDevs(),waveInOpen(NULL,WAVE_MAPPER,&in,0,0,WAVE_FORMAT_QUERY));
    line(L"输出设备 %u  默认输出 44.1 kHz 立体声返回 %u",waveOutGetNumDevs(),waveOutOpen(NULL,WAVE_MAPPER,&out,0,0,WAVE_FORMAT_QUERY));
    line(L"自动检查结束。此报告仅保存在本机。");
}

int wmain(int argc,wchar_t **argv){
    BOOL quiet=argc==2&&!wcscmp(argv[1],L"--quiet");
    wchar_t folder[MAX_PATH],path[MAX_PATH],message[512];
    SYSTEMTIME t;GetLocalTime(&t);
    DWORD n=GetModuleFileNameW(NULL,folder,MAX_PATH);
    if(!n||n>=MAX_PATH||!wcsrchr(folder,L'\\'))goto error;
    wcsrchr(folder,L'\\')[1]=0;
    if(!SetCurrentDirectoryW(folder))goto error;
    if(quiet||FAILED(SHGetFolderPathW(NULL,CSIDL_DESKTOPDIRECTORY,NULL,0,folder))||!createReport(folder,path,t)){
        n=GetTempPathW(MAX_PATH,folder);
        if(!n||n>=MAX_PATH||!createReport(folder,path,t))goto error;
    }
    report(t);
    if(!CloseHandle(file)||failed)goto error;
    if(!quiet){
        wchar_t exe[MAX_PATH],cmd[MAX_PATH*2+16];
        n=GetSystemDirectoryW(exe,MAX_PATH);
        if(n&&n+14<MAX_PATH){
            wcscat(exe,L"\\notepad.exe");
            __mingw_snwprintf(cmd,ARRAYSIZE(cmd),L"\"%ls\" \"%ls\"",exe,path);
            STARTUPINFOW si={0};si.cb=sizeof(si);PROCESS_INFORMATION pi;
            if(CreateProcessW(exe,cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi)){
                CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return 0;
            }
        }
        __mingw_snwprintf(message,512,L"请用记事本打开以下文件填写反馈。\n%ls",path);
        MessageBoxW(NULL,message,L"大音测试反馈",MB_OK);
    }
    return 0;
error:
    if(!quiet)MessageBoxW(NULL,L"报告未完成，请检查桌面及临时目录是否可写。也可使用 Check.cmd 和测试说明。",L"大音测试反馈",MB_ICONERROR);
    return 1;
}
