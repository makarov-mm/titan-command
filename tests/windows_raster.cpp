// Compare the native Windows raster paths in pairs. Direct3D has a different
// reflection pass, so compare it separately from Vulkan and OpenGL.
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <iostream>
#include <vector>

namespace {
using Microsoft::WRL::ComPtr;
constexpr UINT width=960,height=540,area=width*height;

bool read(IWICImagingFactory* factory,const wchar_t* path,std::vector<BYTE>& image) {
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> rgb;
    UINT w=0,h=0;
    image.resize(3*area);
    return SUCCEEDED(factory->CreateDecoderFromFilename(path,nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder))
        && SUCCEEDED(decoder->GetFrame(0,&frame)) && SUCCEEDED(frame->GetSize(&w,&h)) && w==width && h==height
        && SUCCEEDED(factory->CreateFormatConverter(&rgb))
        && SUCCEEDED(rgb->Initialize(frame.Get(),GUID_WICPixelFormat24bppRGB,WICBitmapDitherTypeNone,
                                    nullptr,0,WICBitmapPaletteTypeCustom))
        && SUCCEEDED(rgb->CopyPixels(nullptr,3*width,3*area,image.data()));
}

int compare(const wchar_t* first,const wchar_t* second) {
    ComPtr<IWICImagingFactory> factory;
    std::vector<BYTE> a,b;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory))) ||
       !read(factory.Get(),first,a) || !read(factory.Get(),second,b)) {
        std::cerr<<"Missing or invalid raster capture\n";
        return 1;
    }
    double error=0;
    for(size_t i=0;i<a.size();++i) error+=std::abs(int(a[i])-int(b[i]));
    error/=3*area;
    std::cout<<"Mean RGB difference "<<error<<"/255\n";
    for(const auto* image:{&a,&b}) {
        UINT bright=0,dark=0;
        // Exclude the sidebar and the top HUD. A black scene with a working
        // interface must not pass just because both drivers rendered it.
        for(UINT y=64;y<height-32;++y) for(UINT x=0;x<width*2/3;++x) {
            const auto* p=image->data()+3*(y*width+x);
            const auto peak=std::max({p[0],p[1],p[2]});
            bright+=peak>150;
            dark+=peak<60;
        }
        std::cout<<"Bright "<<bright<<", dark "<<dark<<'\n';
        if(bright<area/200 || dark<area/200) return 1;
    }
    return error>4;
}
}

int wmain(int argc,wchar_t** argv) {
    if(argc!=3 || FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) return 1;
    int result=compare(argv[1],argv[2]);
    CoUninitialize();
    return result;
}
