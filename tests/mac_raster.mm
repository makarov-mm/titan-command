#import <Cocoa/Cocoa.h>
#include <algorithm>
#include <cmath>
#include <iostream>

// Compare two independent raster paths at the same tick and camera position.
// Allow driver differences in MSAA coverage, shadow comparisons and noise.
int main(int argc,char** argv) {
    @autoreleasepool {
        if(argc!=3) return 1;
        const auto read=[](const char* path) {
            auto data=[NSData dataWithContentsOfFile:[NSString stringWithUTF8String:path]];
            return [NSBitmapImageRep imageRepWithData:data];
        };
        auto metal=read(argv[1]),gl=read(argv[2]);
        constexpr int width=960,height=540;
        for(NSBitmapImageRep* frame : {metal,gl}) {
            if(frame.pixelsWide!=width || frame.pixelsHigh!=height ||
               frame.bitsPerSample!=8 || frame.samplesPerPixel!=3) {
                std::cerr<<"Missing or invalid raster capture\n";
                return 1;
            }
        }
        double error=0;
        int bright=0,dark=0;
        for(int y=0;y<height;++y) for(int x=0;x<width;++x) {
            NSUInteger a[8]{},b[8]{};
            [metal getPixel:a atX:x y:y];
            [gl getPixel:b atX:x y:y];
            for(int i=0;i<3;++i) error+=std::abs(int(a[i])-int(b[i]));
            const auto peak=std::max({a[0],a[1],a[2]});
            bright+=peak>150;
            dark+=peak<60;
        }
        const int area=width*height;
        error/=3*area;
        std::cout<<"Mean RGB difference "<<error<<"/255, bright "<<bright<<", dark "<<dark<<'\n';
        return error>4 || bright<area/100 || dark<area/100;
    }
}
