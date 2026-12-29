// Offline Dolphin CTC smoke test, Windows x64. Input: PCM16 mono 16 kHz WAV.
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <math.h>
#include <float.h>
#include <stdint.h>
#include <string.h>
#include "onnxruntime_c_api.h"
#include "message.h"

#define CHECK(x) check(api->x)
#define LIMIT (30*16000)
static const OrtApi *api;
static OrtEnv *env;
static OrtSession *model;
static OrtMemoryInfo *cpu;
static char tokens[18173][64];
static double weights[257][80], window[400], cs[256], sn[256];
static int16_t samples[LIMIT];
#ifdef DAYIN_BASE
enum {LAYERS=6, HEADS=8, CHANNELS=1024};
#else
enum {LAYERS=12, HEADS=12, CHANNELS=1536};
#endif
static float initial[LAYERS*CHANNELS*30];

static void fatal(const char *s) {fprintf(stderr,"%s\n",s);exit(2);}
static void check(OrtStatus *s) {
    if(s){fprintf(stderr,"%s\n",api->GetErrorMessage(s));api->ReleaseStatus(s);exit(3);}
}
static double now(void){
    LARGE_INTEGER f,t; QueryPerformanceFrequency(&f);QueryPerformanceCounter(&t);
    return t.QuadPart/(double)f.QuadPart;
}
static void memory(void) {
    PROCESS_MEMORY_COUNTERS_EX p={0};
    if(GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&p,sizeof(p)))
        fprintf(stderr,"rss=%.2f peak=%.2f private=%.2f MiB\n",p.WorkingSetSize/1048576.,p.PeakWorkingSetSize/1048576.,p.PrivateUsage/1048576.);
}
static void setup(void) {
    HMODULE lib=LoadLibraryExW(L"onnxruntime.dll",NULL,LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!lib)fatal("Cannot load the local onnxruntime.dll");
    const OrtApiBase* (ORT_API_CALL *base)(void)=(void*)GetProcAddress(lib,"OrtGetApiBase");
    if(!base || !(api=base()->GetApi(ORT_API_VERSION)))fatal("Wrong ONNX Runtime version");
    CHECK(CreateEnv(ORT_LOGGING_LEVEL_WARNING,"dayin",&env));
    CHECK(DisableTelemetryEvents(env));
    OrtSessionOptions *opts;
    CHECK(CreateSessionOptions(&opts));
    CHECK(SetIntraOpNumThreads(opts,2));
    CHECK(DisableCpuMemArena(opts));
    CHECK(CreateSession(env,L"int8.onnx",opts,&model));
    api->ReleaseSessionOptions(opts);
    CHECK(CreateCpuMemoryInfo(OrtArenaAllocator,OrtMemTypeDefault,&cpu));
    FILE *fp=fopen("units.txt","rb");
    if(!fp)fatal("Missing units.txt");
    char word[64];int id;
    for(int i=0;i<18173;i++){
        if(fscanf(fp,"%63s %d",word,&id)!=2||id!=i)fatal("Invalid units.txt");
        strcpy(tokens[i],word);
    }
    fclose(fp);
    double pi=acos(-1.);
    for(int i=0;i<400;i++)window[i]=pow(.5-.5*cos(2*pi*i/399.),.85);
    for(int i=0;i<256;i++){cs[i]=cos(pi*i/256.);sn[i]=-sin(pi*i/256.);}
    for(int i=0;i<=256;i++) {
        double pos=81*log((700.+16000.*i/512.)/720.)/log(8700./720.);
        for(int j=0;j<80;j++)weights[i][j]=fmax(0,1-fabs(pos-j-1));
    }
}
static void fbank(const int16_t *x,float *out) {
    double r[512]={0},im[512]={0},sum[80]={0},mean=0;
    for(int i=0;i<400;i++)mean+=x[i];
    mean/=400;
    for(int i=0;i<400;i++)r[i]=window[i]*((x[i]-mean)-.97*(x[i?i-1:0]-mean));
    for(int i=1,j=0;i<512;i++){
        int bit=256;
        while(j&bit){j^=bit;bit>>=1;}
        j^=bit;
        if(i<j){double tmp=r[i];r[i]=r[j];r[j]=tmp;}
    }
    for(int n=2;n<=512;n*=2)
        for(int k=0;k<512;k+=n)
            for(int j=0;j<n/2;j++){
                int a=k+j,b=a+n/2,p=j*512/n;
                double re=r[b]*cs[p]-im[b]*sn[p],iv=r[b]*sn[p]+im[b]*cs[p];
                r[b]=r[a]-re; im[b]=im[a]-iv; r[a]+=re; im[a]+=iv;
            }
    for(int i=0;i<=256;i++){
        double power=r[i]*r[i]+im[i]*im[i];
        for(int j=0;j<80;j++)sum[j]+=power*weights[i][j];
    }
    for(int j=0;j<80;j++)out[j]=(float)log(fmax(FLT_EPSILON,sum[j]));
}
static int loadwav(const wchar_t *file){
    FILE *f=_wfopen(file,L"rb");if(!f)return 0;
    char hdr[12]; int len=0,valid=0;
    if(fread(hdr,1,12,f)==12&&!memcmp(hdr,"RIFF",4)&&!memcmp(hdr+8,"WAVE",4)){
        uint32_t n;
        while(fread(hdr,1,4,f)==4&&fread(&n,4,1,f)==1&&n<16777216){
            if(!memcmp(hdr,"fmt ",4)){
                uint16_t v[8];
                if(n<16||fread(v,2,8,f)!=8)break;
                valid=v[0]==1&&v[1]==1&&v[2]==16000&&!v[3]&&v[6]==2&&v[7]==16;
                n-=16;
            }else if(!memcmp(hdr,"data",4)){
                if(valid&&n<=2*LIMIT&&!(n%2)&&fread(samples,1,n,f)==n)len=n/2;
                break;
            }
            if(fseek(f,n+(n&1),SEEK_CUR))break;
        }
    }
    fclose(f);return len;
}
static OrtValue *tensor(float *p,size_t bytes,int64_t *shape,int dims){
    OrtValue *val;
    CHECK(CreateTensorWithDataAsOrtValue(cpu,p,bytes,shape,dims,ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,&val));
    return val;
}
static void recognize(int len, DayinMessage *reply) {
    size_t used=0;
    const char *inputs[]={"mel","history","conv"},*outputs[]={"ids","keys","memory"};
    OrtValue *hist=tensor(initial,0,(int64_t[]){LAYERS,HEADS,0,128},4);
    OrtValue *conv=tensor(initial,sizeof(initial),(int64_t[]){LAYERS,1,CHANNELS,30},4);
    int prev=0;
    for(int pos=0;pos+1360<=len;pos+=64*160){
        float feats[67][80];int frames=1+(len-pos-400)/160;
        if(frames>67)frames=67;
        for(int i=0;i<frames;i++)fbank(samples+pos+160*i,feats[i]);
        OrtValue *mel=tensor(&feats[0][0],sizeof(feats),(int64_t[]){1,frames,80},3);
        const OrtValue *args[]={mel,hist,conv};
        OrtValue *res[3]={NULL};
        CHECK(Run(model,NULL,inputs,args,3,outputs,3,res));
        api->ReleaseValue(mel);api->ReleaseValue(hist);api->ReleaseValue(conv);
        hist=res[1];conv=res[2];
        OrtTensorTypeAndShapeInfo *shape;
        size_t available;
        ONNXTensorElementDataType kind;
        CHECK(GetTensorTypeAndShape(res[0],&shape));
        CHECK(GetTensorShapeElementCount(shape,&available));
        CHECK(GetTensorElementType(shape,&kind));
        api->ReleaseTensorTypeAndShapeInfo(shape);
        if(kind!=ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64 || available!=(size_t)(1+(frames-7)/4))
            fatal("Unexpected model output");
        int64_t *ids;
        CHECK(GetTensorMutableData(res[0],(void**)&ids));
        for(int j=0;j<1+(frames-7)/4;j++){
            if(ids[j]<0||ids[j]>=18173)fatal("Invalid token");
            int id=(int)ids[j];
            if(id&&prev!=id&&tokens[id][0]!='<'){
                if(!reply)fputs(tokens[id],stdout);
                else {
                    size_t n=strlen(tokens[id]);
                    if(n>=sizeof(reply->result)-used)fatal("Transcript too long");
                    memcpy(reply->result+used,tokens[id],n+1);
                    used+=n;
                }
            }
            prev=id;
        }
        api->ReleaseValue(res[0]);
    }
    api->ReleaseValue(hist);api->ReleaseValue(conv);
}
static void enter_executable_directory(void){
    wchar_t exe[MAX_PATH]={0};
    DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if(!n||n>=MAX_PATH||!wcsrchr(exe,L'\\'))fatal("Path too long");
    *wcsrchr(exe,L'\\')=0;
    if(!SetCurrentDirectoryW(exe))fatal("Cannot enter application folder");
}
int wmain(int argc,wchar_t **argv) {
    double t=now();
    SetConsoleOutputCP(CP_UTF8);
    if(argc<2)fatal("Usage: dayin.exe sample.wav [...]");
    if(argc==3 && !wcscmp(argv[1],L"--mapping")){
        SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
        HANDLE handle=(HANDLE)(uintptr_t)_wcstoui64(argv[2],NULL,10);
        DayinMessage *msg=MapViewOfFile(handle,FILE_MAP_WRITE,0,0,sizeof(DayinMessage));
        if(!msg)return 4;
        uint32_t count=msg->count;
        if(count<1360||count>MIC_LIMIT)return 5;
        memcpy(samples,msg->pcm,count*sizeof(samples[0]));
        enter_executable_directory();
        setup();
        recognize((int)count,msg);
        UnmapViewOfFile(msg);
        CloseHandle(handle);
        api->ReleaseMemoryInfo(cpu);api->ReleaseSession(model);api->ReleaseEnv(env);
        return 0;
    }
    // Resolve input paths before switching to the executable directory.
    wchar_t **paths=calloc(argc,sizeof(*paths));
    if(!paths)fatal("Out of memory");
    for(int i=1;i<argc;i++)paths[i]=_wfullpath(NULL,argv[i],0);
    enter_executable_directory();
    setup();fprintf(stderr,"load=%.4f ",now()-t);memory();
    int rc=0;
    for(int i=1;i<argc;i++){
        int len=paths[i]?loadwav(paths[i]):0;
        free(paths[i]);
        if(len<1360){fprintf(stderr,"Invalid input %d: need mono PCM16 WAV, 16 kHz, 85 ms to 30 s\n",i);rc=1;continue;}
        t=now();recognize(len,NULL);puts("");fflush(stdout);
        fprintf(stderr,"file=%d elapsed=%.4f ",i,now()-t);memory();
    }
    free(paths);api->ReleaseMemoryInfo(cpu);api->ReleaseSession(model);api->ReleaseEnv(env);
    return rc;
}
