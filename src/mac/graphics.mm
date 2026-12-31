#import <Cocoa/Cocoa.h>
#include "graphics.hpp"
#include <fstream>
#include <iostream>

namespace tc {
namespace {
bool presented=false;
std::ofstream logFile;
}
bool hasFrame() {return presented;}
void startLog(const std::filesystem::path&,const std::filesystem::path& local,bool interactive) {
    // Finder launches have no terminal. Keep diagnostics outside the signed bundle.
    if(!interactive || local.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(local,ec);
    if(!ec) logFile.open(local/"TitanCommand.log",std::ios::trunc);
}
void gpuLog(std::string_view message) {
    std::cerr<<message<<'\n';
    if(logFile.is_open()) logFile<<message<<std::endl;
}

void savePng(const std::filesystem::path& path,unsigned w,unsigned h,unsigned char* bgra) {
    @autoreleasepool {
        // Both backends return top-down BGRA with a potentially non-opaque alpha.
        auto rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:w pixelsHigh:h
            bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
            bytesPerRow:w*3 bitsPerPixel:24];
        auto dst=rep.bitmapData;
        if(!dst) throw std::runtime_error("Cannot allocate the screenshot");
        for(size_t i=0;i<size_t(w)*h;++i) {
            dst[i*3]=bgra[i*4+2];
            dst[i*3+1]=bgra[i*4+1];
            dst[i*3+2]=bgra[i*4];
        }
        auto png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        if(![png writeToFile:[NSString stringWithUTF8String:path.c_str()] atomically:YES])
            throw std::runtime_error("Cannot save "+path.string());
    }
}

Renderer::Renderer(NativeWindow window,const std::filesystem::path& root,const Atlas& atlas,Graphics cfg) {
    presented=false;
    const DeviceRequest request{window,root,-1,false,cfg.lite,0,0,cfg.rt,cfg.fullRT,cfg.measureDisplay};
    backend=cfg.api==Api::OpenGL?makeGL(request,atlas):makeMetal(request,atlas);
    compactSprites=cfg.api!=Api::OpenGL;
}
Renderer::~Renderer()=default;
void Renderer::upload(const MeshData& mesh) {backend->upload(mesh);}
DrawResult Renderer::draw(const Frame& f,const std::filesystem::path& path) {
    auto result=backend->draw(f,path);
    if(first && result==DrawResult::Presented) {
        first=false;
        presented=true;
        gpuLog("First frame: "+gpuName());
    }
    return result;
}
bool Renderer::rayTracing() const {return backend->rayTracing();}
std::string Renderer::gpuName() const {return backend->gpuName();}
}
