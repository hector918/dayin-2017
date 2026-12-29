#pragma once
#include <wincodec.h>
#include "background.hpp"

namespace illustrations {
template<class T> struct Ref {
    T* ptr=nullptr;
    Ref()=default;
    Ref(const Ref&)=delete;
    ~Ref(){if(ptr)ptr->Release();}
    T* operator->()const{return ptr;}
};
struct Image {
    int width=0,height=0;
    std::vector<BYTE> pixels;
    std::wstring path;
    void draw(HDC dc,RECT r,bool night)const{
        FillRect(dc,&r,night?(HBRUSH)GetStockObject(BLACK_BRUSH):GetSysColorBrush(COLOR_WINDOW));
        if(pixels.empty())return;
        int w=r.right-r.left,h=r.bottom-r.top;
        if(w<1||h<1)return;
        double k=std::min(double(w)/width,double(h)/height);
        int x=int(width*k),y=int(height*k);
        BITMAPINFO info{};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=width;
        info.bmiHeader.biHeight=-height;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
        auto prev=SetStretchBltMode(dc,HALFTONE);
        StretchDIBits(dc,r.left+(w-x)/2,r.top+(h-y)/2,x,y,0,0,width,height,pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);
        SetStretchBltMode(dc,prev);
    }
};
// Decode local bitmap files on the worker. Bound both compressed and expanded sizes.
inline void decode(Image& out,const std::wstring& path,const std::atomic<bool>& cancel){
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a)||a.nFileSizeHigh||
       a.nFileSizeLow>8*1024*1024||a.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))return;
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return;
    struct Quit {~Quit(){CoUninitialize();}} quit;
    Ref<IWICImagingFactory> factory;Ref<IWICBitmapDecoder> decoder;Ref<IWICBitmapFrameDecode> frame;
    Ref<IWICBitmapScaler> scaler;Ref<IWICFormatConverter> convert;
    UINT w=0,h=0;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_IWICImagingFactory,(void**)&factory.ptr))||
       FAILED(factory->CreateDecoderFromFilename(path.c_str(),&GUID_VendorMicrosoft,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder.ptr))||
       FAILED(decoder->GetFrame(0,&frame.ptr))||FAILED(frame->GetSize(&w,&h))||!w||!h||
       w>8192||h>8192||uint64_t(w)*h>16000000||cancel)return;
    double scale=std::min({1.,1280./w,720./h});
    w=std::max(1u,UINT(w*scale));h=std::max(1u,UINT(h*scale));
    if(FAILED(factory->CreateBitmapScaler(&scaler.ptr))||
       FAILED(scaler->Initialize(frame.ptr,w,h,WICBitmapInterpolationModeLinear))||
       FAILED(factory->CreateFormatConverter(&convert.ptr))||
       FAILED(convert->Initialize(scaler.ptr,GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))||cancel)return;
    std::vector<BYTE> data(w*h*4);
    if(FAILED(convert->CopyPixels(nullptr,w*4,UINT(data.size()),data.data()))||cancel)return;
    for(size_t i=0;i<data.size();i+=4)
        for(int j=0;j<3;++j)data[i+j]=BYTE(255-(255-data[i+j])*data[i+3]/255);
    out={int(w),int(h),std::move(data),path};
}
}
