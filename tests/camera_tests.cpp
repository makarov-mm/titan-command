#include "camera.hpp"
#include <iostream>

using namespace tc;
int main() {
    Camera c;
    int checked=0;
    for (c.turn=0;c.turn<4;++c.turn) for (float span : {38.f,138.f,380.f}) {
        c.span=span;
        c.center({0,0,0});
        for (int a=0;a<arenaCount;++a) for (int z=-96;z<=96;z+=12) for (int x=-96;x<=96;x+=12) {
            auto arena = Arena(a);
            auto p = onGround(arena,{float(x),0,float(z)});
            Vec2 screen = c.screen(p);
            auto ndc = transformPoint(c.matrix(),p);
            if (length(screen-Vec2{(1+ndc.x)*c.width/2,(1+ndc.y)*c.height/2})>.01f) return 1;
            auto hit = c.pick(screen,arena);
            if (length(c.screen(hit)-screen)>.01f || std::abs(hit.y-groundHeight(arena,hit))>.003f
                || hit.y < p.y-.01f) return 2;
            ++checked;
        }
    }
    std::cout << checked << " camera rays checked.\n";
}
