#include "camera.hpp"
#include <iostream>

using namespace tc;
int main() {
    int checked=0;
    Camera c;
    for(Vec2 size:{Vec2{1600,900},Vec2{960,540},Vec2{2560,1080},Vec2{3440,1369},Vec2{1920,1080}}) {
        c.resize(size.x,size.y);
        if(std::abs(c.span()*c.height/c.width-184.f)>.001f || std::abs(c.height/c.ppm()-184.f)>.001f) return 2;
        const float oldSpan=208.f*size.x/size.y;
        const float lens=std::min(.47f,.265f*size.x/size.y)*(1-smoothstep(360.f,900.f,oldSpan));
        if(std::abs(c.inverseDistance()*c.span()-lens)>.00001f ||
           std::abs(c.eyeDir().y-1.f/std::sqrt(3.f))>.00001f) return 11;
        const auto preview=c.workshop(true,false,493.f);
        if(c.inverseDistance()<=0 || preview.inverseDistance()!=0 || preview.span()>=c.span()) return 3;
        c.sidebar=330*std::min(c.width/1390,c.height/820);
        for (c.turn=0;c.turn<4;++c.turn) {
            c.center({248,0,464});
            const Vec2 cursor=c.origin()+Vec2{.21f*(size.x-c.sidebar),.26f*size.y};
            const auto upper=c.atHeight({cursor.x,.1f*size.y},0);
            const auto lower=c.atHeight({cursor.x,.9f*size.y},0);
            if(!(c.ppm(lower)>c.ppm(upper)*1.07f && c.ppm(lower)<c.ppm(upper)*1.38f)) return 5;
            if(length(c.screen(c.atHeight(cursor,24))-cursor)>.02f) return 6;
            const auto anchor=c.pick(cursor,Arena::Pier);
            if(length(c.screen(anchor)-cursor)>.02f) return 7;
            c.center({});
            // A long ground path can continue behind the eye.
            auto behind=c.eyeDir()*(2.f/c.inverseDistance());
            behind.y=0.f;
            Vec2 start,end;
            if(c.clipW(behind)>=0 || c.segment(behind,behind*.8f,start,end) ||
               !c.segment({},behind,start,end) || !(end.y>c.height)) return 9;
            for(int a=0;a<arenaCount;++a) for(int z=-592;z<=592;z+=37) for(int x=-592;x<=592;x+=37) {
                auto arena=Arena(a);
                auto p=onGround(arena,{float(x),0,float(z)});
                // Track the grid at the fixed height and sample all four screen quadrants.
                const Vec2 offset{(x%113)/113.f*.34f*(size.x-c.sidebar),(z%107)/107.f*.35f*size.y};
                c.focus={};
                c.center(p-c.atHeight(c.origin()+offset,p.y));
                Vec2 screen=c.screen(p);
                auto clip=c.matrix()*Vec4{p,1};
                if(!(clip.w>=Camera::minW)) return 10;
                auto ndc=clip.xyz()/clip.w;
                const auto projectionError=length(screen-Vec2{(1+ndc.x)*c.width/2,(1+ndc.y)*c.height/2});
                auto hit=c.pick(screen,arena);
                if(!std::isfinite(projectionError+length(hit)) || projectionError>.03f || std::abs(ndc.z)>1 || ndc.z<0 ||
                   length(c.screen(hit)-screen)>.03f || std::abs(hit.y-groundHeight(arena,hit))>.003f ||
                   hit.y<p.y-.01f) {
                    std::cerr<<arenaCodes[a]<<" "<<x<<" "<<z<<" turn "<<c.turn<<" width "<<c.width
                             <<" projection "<<projectionError<<" depth "<<ndc.z<<" hit "<<hit.y<<" vs "<<p.y<<'\n';
                    return 1;
                }
                ++checked;
            }
        }
    }
    std::cout << checked << " camera rays checked.\n";
}
