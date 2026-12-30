#pragma once

#include "portrait_raster.hpp"
#include <stdexcept>
#include <string>
#ifdef _WIN32
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#else
#import <Cocoa/Cocoa.h>
#endif

namespace tc::catalog {
#ifdef _WIN32
struct Imaging {
    Imaging() {
        if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))) throw std::runtime_error("COM initialization");
    }
    ~Imaging() { CoUninitialize(); }
};

inline std::string jpeg(std::vector<unsigned char>& rgb,unsigned width) {
    using Microsoft::WRL::ComPtr;
    const auto ok=[](HRESULT hr) {
        if(FAILED(hr)) throw std::runtime_error("WIC could not encode a catalog image");
    };
    ComPtr<IWICImagingFactory> factory;
    ok(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
    ComPtr<IStream> stream;
    ok(CreateStreamOnHGlobal(nullptr,TRUE,&stream));
    ComPtr<IWICBitmapEncoder> encoder;
    ok(factory->CreateEncoder(GUID_ContainerFormatJpeg,nullptr,&encoder));
    ok(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> options;
    ok(encoder->CreateNewFrame(&frame,&options));
    wchar_t key[]=L"ImageQuality";
    PROPBAG2 prop{};
    prop.pstrName=key;
    VARIANT value{};
    value.vt=VT_R4;
    value.fltVal=.92f;
    ok(options->Write(1,&prop,&value));
    ok(frame->Initialize(options.Get()));
    ok(frame->SetSize(width,width));
    auto format=GUID_WICPixelFormat24bppBGR;
    ok(frame->SetPixelFormat(&format));
    if(format!=GUID_WICPixelFormat24bppBGR) throw std::runtime_error("Unexpected JPEG input format");
    for(size_t i=0;i<rgb.size();i+=3) std::swap(rgb[i],rgb[i+2]);
    ok(frame->WritePixels(width,width*3,UINT(rgb.size()),rgb.data()));
    ok(frame->Commit());
    ok(encoder->Commit());
    STATSTG info{};
    ok(stream->Stat(&info,STATFLAG_NONAME));
    ok(stream->Seek({},STREAM_SEEK_SET,nullptr));
    std::string result(info.cbSize.LowPart,0);
    ULONG n{};
    ok(stream->Read(result.data(),ULONG(result.size()),&n));
    if(n!=result.size()) throw std::runtime_error("Truncated JPEG");
    return result;
}
#else
struct Imaging {};
inline std::string jpeg(std::vector<unsigned char>& rgb,unsigned width) {
    @autoreleasepool {
        unsigned char* planes[]={rgb.data(),nullptr,nullptr,nullptr,nullptr};
        auto bitmap=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:planes pixelsWide:width
            pixelsHigh:width bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO
            colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:width*3 bitsPerPixel:24];
        auto data=[bitmap representationUsingType:NSBitmapImageFileTypeJPEG
                  properties:@{NSImageCompressionFactor:@0.92}];
        if(!data.length) throw std::runtime_error("Could not encode a catalog image");
        return {static_cast<const char*>(data.bytes),data.length};
    }
}
#endif

inline std::string base64(const std::string& bytes) {
    constexpr char digits[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string result;
    result.reserve((bytes.size()+2)/3*4);
    unsigned bits=0,available=0;
    for(unsigned char c:bytes) {
        bits=(bits<<8)|c;
        available+=8;
        while(available>=6) {
            available-=6;
            result+=digits[(bits>>available)&63];
        }
    }
    if(available) result+=digits[(bits<<(6-available))&63];
    while(result.size()%4) result+='=';
    return result;
}

template<int side>
std::string capture(const WorldData& world,const Frame& frame,bool building) {
    if(frame.draws.empty()) throw std::runtime_error("Missing portrait geometry");
    thread_local portraits::Sheet<side> sheet;
    thread_local std::vector<uint32_t> pixels(side*side);
    sheet.render(pixels.data(),side,world,frame,building,false);
    std::vector<unsigned char> rgb;
    rgb.reserve(pixels.size()*3);
    for(auto color:pixels)
        for(unsigned shift:{0u,8u,16u}) rgb.push_back(static_cast<unsigned char>(color>>shift));
    return base64(jpeg(rgb,side));
}
} // namespace tc::catalog
