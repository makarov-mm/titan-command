#pragma once
#include "arena/terrain.hpp"

namespace tc {
using namespace titan;

// Constant scale in all three world axes. The eye is on a cube diagonal.
struct Camera {
    Vec3 focus{0,0,71};
    int turn = 0;
    float span = 126, width = 1600, height = 900, sidebar = 0;
    Vec2 origin() const { return {(width-sidebar)*.5f,height*.5f}; }

    Vec3 eyeDir() const {
        constexpr Vec3 directions[] = {{1,1,1},{1,1,-1},{-1,1,-1},{-1,1,1}};
        return normalize(directions[turn & 3]);
    }
    Vec3 right() const { return normalize(cross(Vec3{0,1,0}, eyeDir())); }
    Vec3 down() const { return -cross(eyeDir(), right()); }
    float ppm() const { return width / span; }
    Mat4 matrix() const {
        auto proj=orthographicReversed(span/2, span*height/(2*width), 1.f, 1450.f);
        proj.col[3].x=-sidebar/width;
        return proj * viewMatrix(focus+eyeDir()*700.f, -eyeDir(), {0,1,0});
    }
    Vec2 screen(Vec3 p) const {
        Vec3 d = p - focus;
        return origin()+Vec2{dot(right(), d)*ppm(),dot(down(), d)*ppm()};
    }
    Vec3 atHeight(Vec2 screenPoint, float y) const {
        Vec2 at=screenPoint-origin();
        Vec3 p = focus + (right()*at.x + down()*at.y)/ppm();
        return p + eyeDir()*((y-p.y)/eyeDir().y);
    }
    Vec3 pick(Vec2 screenPoint, Arena arena) const {
        if (!hasTerrain(arena)) return atHeight(screenPoint,0);
        // Follow the ray through the exact triangular heightfield. Near a
        // steep riverbank a fixed vertical step can skip the visible slope.
        const auto base=atHeight(screenPoint,0);
        const auto direction=eyeDir()/eyeDir().y;
        auto at=[&](float y){return base+direction*y;};
        auto nextBoundary=[](float pos,float speed) {
            if(std::abs(speed)<.0001f) return 1.e6f;
            float cell=pos/Terrain::step;
            float edge=speed>0?std::ceil(cell-.00001f)-1:std::floor(cell+.00001f)+1;
            return (pos-edge*Terrain::step)/speed;
        };
        float hi=terrainFor(arena).peak+.1f;
        float above=hi-groundHeight(arena,at(hi));
        while(hi>0) {
            Vec3 p=at(hi);
            float step=std::min({nextBoundary(p.x,direction.x),nextBoundary(p.z,direction.z),
                nextBoundary(p.x+p.z,direction.x+direction.z)});
            const float lo=std::max(0.f,hi-std::max(step,.0001f));
            const float below=lo-groundHeight(arena,at(lo));
            // Height is linear between successive triangle boundaries.
            if(below<=.00005f) return at(below>0?lo:lerp(hi,lo,above/(above-below)));
            hi=lo;
            above=below;
        }
        return base;
    }
    void center(Vec3 p) {
        // Store the intersection of the central ray with the zero-height plane.
        p -= eyeDir()*(p.y/eyeDir().y);
        focus = {std::clamp(p.x,-kLimit,kLimit), 0, std::clamp(p.z,-kLimit,kLimit)};
    }
    void pan(Vec2 pixels) { center(atHeight(origin()+pixels,0)); }
    void zoom(Vec2 cursor, float steps, Arena arena) {
        auto p = pick(cursor,arena);
        span = std::clamp(span*std::pow(.84f,steps), 38.f, 380.f);
        center(focus+p-atHeight(cursor,p.y));
    }
};
} // namespace tc
