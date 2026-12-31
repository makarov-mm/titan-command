#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tc {
// A seamless pressed-metal texture shared by all graphics backends.
// RG encodes a tangent normal, B grain and A the depth of machining marks.
struct FinishMap {
    static constexpr int size=128;
    std::array<uint8_t,size*size*4> pixels{};
    FinishMap() {
        std::vector<float> height(size*size);
        uint32_t seed=1789;
        auto noise=[&] {
            seed=1664525u*seed+1013904223u;
            return float(seed>>24)/255.f;
        };
        auto index=[](int x,int y) { return ((y+size)%size)*size+(x+size)%size; };
        for(int i=0;i<size*size;++i) {
            float grain=noise();
            height[i]=grain*.19f;
            pixels[i*4+2]=uint8_t(grain*255);
        }
        for(int k=0;k<88;++k) {
            int x=int(noise()*size), y=int(noise()*size);
            float slope=noise()*.6f-.3f;
            int length=6+int(37*noise());
            for(int j=0;j<length;++j) {
                int i=index(x+j,y+int(j*slope));
                float depth=std::min(1.f,.24f*std::min(j,length-j));
                height[i]-=.32f*depth;
                pixels[i*4+3]=uint8_t(255*depth);
            }
        }
        for(int y=0;y<size;++y) for(int x=0;x<size;++x) {
            float dx=height[index(x-1,y)]-height[index(x+1,y)];
            float dy=height[index(x,y-1)]-height[index(x,y+1)];
            float scale=127.5f/std::sqrt(1+dx*dx+dy*dy);
            auto pixel=pixels.data()+4*index(x,y);
            pixel[0]=uint8_t(128+dx*scale);
            pixel[1]=uint8_t(128+dy*scale);
        }
    }
};

// Supply an identical complete mip chain even on drivers without filtered
// image blits. The signed normal components use a linear encoding.
inline std::vector<uint8_t> finishLevels() {
    const FinishMap finish;
    std::vector<uint8_t> chain;
    chain.reserve(finish.pixels.size()*4/3);
    chain.assign(finish.pixels.begin(),finish.pixels.end());
    size_t base=0;
    for(int width=FinishMap::size;width>1;width/=2) {
        for(int y=0;y<width;y+=2) for(int x=0;x<width;x+=2) {
            for(int c=0;c<4;++c) {
                const auto i=base+4*(y*width+x)+c;
                const auto j=i+4*width;
                chain.push_back(uint8_t((chain[i]+chain[i+4]+chain[j]+chain[j+4]+2)/4));
            }
        }
        base+=4*width*width;
    }
    return chain;
}
} // namespace tc
