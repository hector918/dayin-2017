#pragma once
#include "device.hpp"
#include <vector>

namespace brl {
using W=std::wstring;
using Page=std::array<BYTE,40>;
struct Display {
    std::vector<BYTE> cells;
    size_t width=40,offset=0,cursor=SIZE_MAX;
    bool key(int code){
        if(code==42&&offset>=width)offset-=width;
        else if(code==45&&offset+width<cells.size())offset+=width;
        else if(code>=1&&size_t(code)<=width&&offset+code<=cells.size())cursor=offset+code-1;
        else return false;
        return true;
    }
    Page page(BYTE mask=0)const{
        Page p{};
        for(size_t i=0;i<width&&i<p.size()&&offset+i<cells.size();++i)
            p[i]=cells[offset+i]|(cursor==offset+i?mask:0);
        return p;
    }
};
// MSIDE's six-dot ASCII encoding; private-use blank occurs in old books.
inline BYTE ascii(wchar_t c){
    static constexpr BYTE table[]={
        0,46,16,60,43,41,47,4,55,62,33,44,32,36,40,12,
        52,2,6,18,50,34,22,54,38,20,49,48,35,63,28,57,
        8,1,3,9,25,17,11,27,19,10,26,5,7,13,29,21,
        15,31,23,14,30,37,39,58,45,61,53,42,51,59,24,56};
    return c>=32&&c<=95?table[c-32]:0;
}
template<class F> F symbol(HMODULE dll,const char* name){
    auto address=dll?GetProcAddress(dll,name):nullptr;
    F fn=nullptr;static_assert(sizeof fn==sizeof address);
    std::memcpy(&fn,&address,sizeof fn);return fn;
}
// Original x86 SSNAPI. Only the isolated host enters this path. The old
// uninitialiser resets the global screen-reader flag even in mini mode, so
// leave process-wide shutdown to Windows when this disposable host exits.
struct MiniCore {
    HANDLE (__cdecl* translate)(wchar_t*,int,int,void*)=nullptr;
    int (__cdecl* result)(HANDLE,WORD*,int)=nullptr;
    int (__cdecl* release)(HANDLE)=nullptr;
    int translator[8]{};
    bool init(const W& dir,DWORD& plugins){
        if(!SetDllDirectoryW(dir.c_str()))return false;
        auto dll=LoadLibraryW((dir+L"SSNAPI.dll").c_str());
        auto start=symbol<int(__cdecl*)(int)>(dll,"SsnCoreInit");
        auto info=symbol<int(__cdecl*)(int,void*)>(dll,"SsnGetPlugInInfo");
        auto get=symbol<int(__cdecl*)(int,int,int*)>(dll,"SsnGetTranslater");
        translate=symbol<decltype(translate)>(dll,"SsnTranslate");
        result=symbol<decltype(result)>(dll,"SsnGetTranslateResult");
        release=symbol<decltype(release)>(dll,"SsnTranslateRelease");
        if(!start||!info||!get||!translate||!result||!release)return false;
        if(start(1)!=0)return false;
        DWORD bit=1;
        for(int id:{1,2,3,15,29,35,46,49}){
            int data[4096]{};
            if(!info(id,data)&&data[0]==id)plugins|=bit;
            bit<<=1;
        }
        return !get(0x804,-1,translator)&&translator[0]>0;
    }
    bool convert(W text,Display& out){
        auto h=translate(text.data(),translator[0],translator[1],nullptr);
        if(!h||h==INVALID_HANDLE_VALUE)return false;
        int n=result(h,nullptr,0);
        if(n<=0||n>200000){release(h);return false;}
        std::vector<WORD> cells(n+10);
        int used=result(h,cells.data(),int(cells.size()));
        release(h);
        if(used<=0||used>int(cells.size()))return false;
        for(int i=0;i<used;++i)out.cells.push_back(BYTE(cells[i]));
        return true;
    }
};
struct Translator {
    MiniCore core;
    using Translate=int(WINAPI*)(const char*,const wchar_t*,int*,wchar_t*,int*,void*,char*,int*,int*,int*,int);
    Translate convert=nullptr;
    bool init(const W& dir){
        HMODULE dll=LoadLibraryExW((dir+L"liblouis.dll").c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
        auto size=symbol<int(WINAPI*)()>(dll,"lou_charSize");
        convert=symbol<Translate>(dll,"lou_translate");
        return convert&&size&&size()==2;
    }
    bool translate(const W& s,Display& out,bool encoded=false){
        out.cells.clear();out.offset=0;out.cursor=SIZE_MAX;
        if(s.empty())return true;
        if(encoded||s.find_first_not_of(L" \xf8f5")==W::npos||
            std::all_of(s.begin(),s.end(),[](wchar_t c){return c==32||c==0xf8f5||(c>=0x2800&&c<=0x28ff);})){
            for(auto c:s)out.cells.push_back(c>=0x2800&&c<=0x28ff?BYTE(c-0x2800):ascii(c));
            return true;
        }
        if(core.translate)return core.convert(s,out);
        if(!convert||s.size()>8192)return false;
        int n=int(s.size()),len=n*16+64;
        std::vector<wchar_t> buf(len);
        if(!convert("./zhcn-cbs.ctb",s.c_str(),&n,buf.data(),&len,nullptr,nullptr,nullptr,nullptr,nullptr,4)
           ||n!=int(s.size())||len<=0||len>int(buf.size()))return false;
        for(int i=0;i<len;++i)out.cells.push_back(BYTE(buf[i]&255));
        return true;
    }
};
struct Link {
    volatile LONG stop,beat,input,command,output,ready,error,mask,period;
    int width;
    bool hardware,encoded;
    wchar_t text[8193];
    BYTE page[40];
    DWORD offset,total,plugins;
};
struct Driver {
    void (__cdecl* show)(const BYTE*)=nullptr;
    int (__cdecl* button)()=nullptr;
    void (__cdecl* close)()=nullptr;
    bool open(const W& dir){
        auto dll=LoadLibraryExW((dir+L"StarLibDriver.dll").c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
        auto init=symbol<int(__cdecl*)()>(dll,"OpenBrailleDisplay");
        show=symbol<decltype(show)>(dll,"ShowBraille");
        button=symbol<decltype(button)>(dll,"GetBtn");
        auto finish=symbol<decltype(close)>(dll,"CloseBrailleDisplay");
        if(!init||!show||!button||!finish||!init())return false;
        close=finish;return true;
    }
    ~Driver(){if(close){Page clear{};show(clear.data());close();}}
};
// Driver calls and translation stay in the child. The parent can kill a
// stalled USB read without waiting for it in the window procedure.
inline int child(HANDLE handle,bool original=false)try{
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    std::unique_ptr<Link,DeviceProcess<Link>::UnmapView> v(
        static_cast<Link*>(MapViewOfFile(handle,FILE_MAP_WRITE,0,0,sizeof(Link))));
    if(!v)return 1;
    wchar_t file[MAX_PATH]{};
    DWORD n=GetModuleFileNameW(nullptr,file,MAX_PATH);
    if(!n||n>=MAX_PATH)return 1;
    W dir=W(file).substr(0,W(file).find_last_of(L"\\")+1);
    W base=dir;
    dir+=original?L"..\\braille\\":L"braille\\";
    if(!SetCurrentDirectoryW(original?base.c_str():dir.c_str()))return 2;
    Translator trans;
    if(original?!trans.core.init(base,v->plugins):!trans.init(dir))return 2;
    Driver driver;
    if(v->hardware&&!driver.open(dir))return 3;
    Display display;
    display.width=(!v->hardware&&v->width==20)?20:40;
    InterlockedExchange(&v->ready,1);
    int held=0;
    Page last{};bool changed=true,publish=false;
    while(!InterlockedCompareExchange(&v->stop,0,0)){
        InterlockedIncrement(&v->beat);
        if(InterlockedCompareExchange(&v->input,0,0)){
            W s(v->text,std::find(v->text,v->text+8192,L'\0'));
            bool encoded=v->encoded;
            InterlockedExchange(&v->input,0);
            if(!trans.translate(s,display,encoded)){
                if(original)return 5;
                InterlockedExchange(&v->error,1);
            }
            changed=true;
        }
        int key=InterlockedExchange(&v->command,0);
        if(driver.button){
            int press=driver.button();
            if(press>0&&press!=held)key=press;
            held=press;
        }
        if(key&&display.key(key))changed=true;
        LONG period=std::clamp<LONG>(LONG(v->period),100,2000);
        auto p=display.page((GetTickCount64()/period)%2?BYTE(v->mask):0);
        if(changed||last!=p){
            last=p;changed=false;publish=true;
            if(driver.show)driver.show(p.data());
        }
        if(publish&&!InterlockedCompareExchange(&v->output,0,0)){
            std::copy(p.begin(),p.end(),v->page);
            v->offset=DWORD(display.offset);v->total=DWORD(display.cells.size());
            InterlockedExchange(&v->output,1);publish=false;
        }
        Sleep(40);
    }
    return 0;
}catch(...){return 4;}
struct Session:DeviceProcess<Link>{
    W next;bool dirty=false,encoded=false;
    LONG beat=0;
    void close(){
        if(view&&process){InterlockedExchange(&view->stop,1);WaitForSingleObject(process.get(),700);}
        reset();dirty=false;next.clear();beat=0;
    }
    ~Session(){close();}
    bool open(int mode,int mask,int period,const W& host={}){
        close();
        return spawn(L"--dayin-braille",[=](Link& v){
            v.width=mode==20?20:40;v.hardware=mode==1;v.mask=mask;v.period=period;
        },host);
    }
    void set(const W& text,bool raw=false){
        next=text.substr(0,8192);encoded=raw;dirty=true;
    }
    bool tick(){
        if(!process)return true;
        auto now=GetTickCount64();
        auto b=InterlockedCompareExchange(&view->beat,0,0);
        if(beat!=b){beat=b;launched=now;}
        if(now-launched>5000||WaitForSingleObject(process.get(),0)!=WAIT_TIMEOUT){reset();return false;}
        if(dirty&&!InterlockedCompareExchange(&view->input,0,0)){
            std::copy(next.begin(),next.end(),view->text);view->text[next.size()]=0;
            view->encoded=encoded;InterlockedExchange(&view->input,1);dirty=false;
        }
        return true;
    }
};
}
