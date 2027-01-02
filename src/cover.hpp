#pragma once
#include "cover_slot.hpp"
#include "hud.hpp"
#include "core/random.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace tc::coverArt {
inline Ink pigment(float r,float g,float b,int alpha=255) {
    auto byte=[](float v){return unsigned(std::clamp(v,0.f,255.f));};
    return rgb((byte(r)<<16)|(byte(g)<<8)|byte(b),alpha);
}
inline float brush(int x,int y) {
    auto noise=[](int u,int v){return float(titan::hash32(u,v)&255)/255.f-.5f;};
    return 17*noise(x,y)+9*noise(x/43,y)+6*noise(x/11,y/2)+4*noise(x/72,y/19);
}
// Etch fine dark grooves with a narrow polished lip. No per-frame randomness.
inline void score(Atlas& a,int ox,int oy,int w,int h,int count) {
    titan::Rng rng(titan::hash32(ox,oy));
    for(int i=0;i<count;++i) {
        const float x=rng.unit()*w,y=rng.unit()*h,slope=rng.range(-.68f,.57f);
        const int run=int(rng.range(4,58));
        for(int j=0;j<run;++j) {
            const int u=int(x+j),v=int(y+j*slope);
            if(u>=w || v<=0 || v>=h-1) continue;
            const float depth=(1-std::abs(2.f*j/run-1))*rng.range(.1f,1);
            for(int k=0;k<2;++k) {
                auto& pixel=a.pixels[(oy+v+k)*Atlas::width+ox+u];
                if((pixel>>24)!=255) continue;
                float light=depth*(k?32.f:-26.f);
                pixel=pigment(float(pixel&255)+light,float((pixel>>8)&255)+light,float((pixel>>16)&255)+light);
            }
        }
    }
}
inline void bakeKey(Atlas& a,int finish) {
    const bool lit=finish==Lit || finish==LightHot, sunken=finish==Down || finish==LightDown;
    const bool pale=finish>=Light, locked=finish==Locked, selected=finish==Latched;
    const int ox=left+(finish%2)*keyW,oy=top+titleH+(finish/2)*keyH;
    for(int y=0;y<keyH;++y) for(int x=0;x<keyW;++x) {
        const int i=std::min(x,keyW-1-x),j=std::min(y,keyH-1-y);
        // A single hairline bevel keeps even the smallest keys legible.
        // Reverse the edge lighting on contact, keeping the outer frame fixed.
        const int edge=std::min({i,j,(i+j-4)*2/3});
        const bool upper=j<=i?y<keyH/2:x<keyW/2;
        const float t=float(y)/(keyH-1);
        const float grain=brush(x,y)*.49f;
        const float glint=std::max(0.f,1.f-std::abs(x-63.f-y*.49f)/45);
        float l=grain+glint*3+(sunken?t:1-t)*12;
        if(edge==1) l+=(upper!=sunken?34.f:-12.f)*(locked?.4f:1.f);
        if(sunken && upper) l-=14*saturate(1-edge/6.f);
        Ink value{};
        if(i+j<4) value=0;
        else if(edge==0) value=rgb(0x0b0f12);
        else if(pale) {
            const float base=(sunken?151.f:lit?221.f:197.f)+l;
            value=pigment(base+20,base+6,base-23);
        } else if(locked) value=pigment(25+l*.48f,28+l*.48f,30+l*.48f);
        else if(lit || selected || sunken) {
            const float base=l+(sunken?42.f:lit?88.f:61.f);
            value=pigment(base+22,base*.74f+10,base*.42f+5);
        } else value=pigment(35+l,45+l,51+l);
        a.pixels[(oy+y)*Atlas::width+ox+x]=value;
    }
    score(a,ox,oy,keyW,keyH,17);
}

// Hand-cut display lettering. A chamfer distance field gives each edge its
// own normal for the bevel, then a second, lower silhouette forms the casting.
inline void bakeTitle(Atlas& atlas) {
    const int n=width*titleH;
    std::vector<unsigned char> mask(n);
    auto poly=[&](int ox,int oy,std::initializer_list<Vec2> path,bool fill=true) {
        int xmax=0,ymax=0;
        for(auto p:path) {xmax=std::max(xmax,int(p.x));ymax=std::max(ymax,int(p.y));}
        for(int y=0;y<ymax;++y) for(int x=0;x<xmax;++x) {
            const float px=x+.5f,py=y+.5f;
            bool inside=false;
            auto prev=*(path.end()-1);
            for(auto p:path) {
                if((p.y>py)!=(prev.y>py) && px<p.x+(prev.x-p.x)*(py-p.y)/(prev.y-p.y)) inside=!inside;
                prev=p;
            }
            if(inside) mask[(oy+y)*width+ox+x]=fill;
        }
    };
    // The two T's share chamfered shoulders. The A tucks under the second
    // crossbar. Shear only the top line to keep the subtitle square.
    for(int x:{24,209})
        poly(x,12,{{0,15},{15,0},{125,0},{125,18},{114,29},{84,29},{84,104},
                   {74,114},{42,114},{42,29},{0,29}});
    poly(159,12,{{0,10},{10,0},{40,0},{40,104},{30,114},{0,114}});
    poly(311,12,{{0,114},{46,9},{56,0},{99,0},{146,114},{105,114},
                 {97,94},{48,94},{40,114}});
    poly(311,12,{{57,68},{72,26},{87,68}},false);
    poly(465,12,{{0,114},{0,10},{10,0},{39,0},{93,63},{93,0},{130,0},{130,100},
                 {116,114},{91,114},{37,52},{37,114}});
    // Squared, widely spaced subtitle capitals with small clipped corners.
    int x=117;
    for(char c:std::string_view("COMMANDER")) {
        const auto bar=[&](int a,int b,int w,int h) {
            const float l=float(a),r=l+w,t=float(b),bottom=t+h;
            poly(x,151,{{l,t},{r,t},{r,bottom},{l,bottom}});
        };
        if(c=='C' || c=='O' || c=='D' || c=='R') {
            poly(x,151,{{0,6},{6,0},{28,0},{34,6},{34,24},{28,30},{6,30},{0,24}});
            poly(x,151,{{8,8},{10,6},{24,6},{26,8},{26,22},{24,24},{10,24},{8,22}},false);
            if(c=='C') poly(x,151,{{25,10},{34,10},{34,20},{25,20}},false);
            if(c=='D' || c=='R') bar(0,0,8,30);
            if(c=='R') {
                poly(x,151,{{8,17},{34,17},{34,30},{8,30}},false);
                bar(7,13,24,6);
                poly(x,151,{{14,17},{24,17},{35,30},{25,30}});
            }
        }
        if(c=='M' || c=='N') {
            bar(0,0,8,30);bar(26,0,8,30);
            if(c=='N') poly(x,151,{{2,0},{11,0},{32,30},{23,30}});
            else poly(x,151,{{1,0},{10,0},{17,14},{24,0},{33,0},{20,24},{14,24}});
        }
        if(c=='A') {
            poly(x,151,{{0,30},{11,0},{23,0},{34,30},{25,30},{17,6},{9,30}});
            bar(8,18,18,6);
        }
        if(c=='E') {bar(0,0,8,30);bar(0,0,33,6);bar(0,12,28,6);bar(0,24,33,6);}
        x+=44;
    }
    std::vector<float> dist(n,32.f);
    for(int k=width+1;k<n-width-1;++k)
        if(mask[k]!=mask[k-1] || mask[k]!=mask[k+1] || mask[k]!=mask[k-width] || mask[k]!=mask[k+width]) dist[k]=.5f;
    for(int s:{1,-1}) for(int i=width+1;i<n-width-1;++i) {
        const int k=s>0?i:n-1-i;
        dist[k]=std::min({dist[k],dist[k-s]+1,dist[k-s*width]+1,
                          dist[k-s*width-1]+1.414f,dist[k-s*width+1]+1.414f});
    }
    for(int i=0;i<n;++i) if(!mask[i]) dist[i]=-dist[i];
    for(int y=1;y<titleH-1;++y) for(int u=1;u<width-1;++u) {
        const int i=y*width+u;
        const bool sub=y>=143;
        const float d=dist[i],bevel=sub?1.8f:3.2f;
        Ink ink=0;
        float offset=-99;
        for(int j=0;j<=(sub?3:5) && y>=j;++j) offset=std::max(offset,dist[i-j*width]);
        if(d>0) {
            const float light=(dist[i+width]-dist[i-width])*.42f+(dist[i+1]-dist[i-1])*.24f;
            const float shine=std::max(0.f,1-std::abs(u+y*.76f-285.f)/85.f);
            if(sub) {
                const float v=(d<bevel?160+light*126:215.f-(y-151)*1.8f)+brush(u,y)+shine*34;
                ink=pigment(1.34f*v,v*.93f,v*.4f);
            } else {
                // Satin steel with a shallow, cool reflection on the lower face.
                const float h=y-71.f+.026f*(u-310);
                const float band=saturate(.5f+h*.18f);
                const float face=(228.f-.56f*(y-12))*(1-band)+(110.f+1.62f*h)*band;
                const float polish=std::max(0.f,1-std::abs(u+y*.62f-496.f)/76.f);
                const float v=(d<bevel?154+light*119:face)+brush(u,y)*.68f+shine*26+polish*31;
                ink=pigment(v-8-7*band,v,v+7+6*band);
            }
        } else if(d> -1.5f) ink=rgb(0x343737);
        else if(offset>0) ink=rgb(0x454b4d);
        else if(offset>-(sub?3.f:5.f)) ink=rgb(0x080b0c);
        else if(!sub && offset> -6.5f) ink=rgb(0xac8950);
        else ink=rgb(0x040608,int(195*saturate((offset+(sub?10:17))*.1f)));
        atlas.pixels[(top+y)*Atlas::width+left+u]=ink;
    }
    // Apply the lean after lighting. Interpolate the polished edges across
    // columns so that nearly vertical stems don't pick up staircase artifacts.
    for(int y=1;y<143;++y) {
        auto row=atlas.pixels.data()+(top+y)*Atlas::width+left;
        const float shift=(69-y)*.12f;
        const int dx=int(std::floor(shift));
        const float f=shift-dx;
        std::array<Ink,width> out{};
        for(int x=1;x<width-1;++x) {
            const int i=x-dx;
            if(i<1 || i>=width) continue;
            for(int bit=0;bit<32;bit+=8) {
                const float a=(row[i]>>bit)&255,b=(row[i-1]>>bit)&255;
                out[x]|=unsigned(a+(b-a)*f+.5f)<<bit;
            }
        }
        std::copy(out.begin(),out.end(),row);
    }
    score(atlas,left,top,width,138,178);
}
inline void bake(Atlas& atlas) {
    bakeTitle(atlas);
    for(int i=Steel;i<=LightDown;++i) bakeKey(atlas,i);
}
} // namespace tc::coverArt
