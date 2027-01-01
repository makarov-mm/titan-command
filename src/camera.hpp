#pragma once
#include "arena/terrain.hpp"

namespace tc {
using namespace titan;

// Keep the center ray on a cube diagonal and measure span at the focus.
struct Camera {
    Vec3 focus{};
    int turn = 0;
    static constexpr float fieldHeight=184.f;
    float width=1600, height=900, sidebar=0;
    Vec2 scrollSpeed{};
    Vec2 origin() const { return {(width-sidebar)*.5f,height*.5f}; }

    Vec3 eyeDir() const {
        constexpr Vec3 directions[] = {{1,1,1},{1,1,-1},{-1,1,-1},{-1,1,1}};
        return normalize(directions[turn & 3]);
    }
    Vec3 right() const { return normalize(cross(Vec3{0,1,0}, eyeDir())); }
    Vec3 down() const { return -cross(eyeDir(), right()); }
    // The battle always spans 184 m vertically at the focus plane. A
    // wider window reveals more ground without changing the map scale.
    float span() const { return studioWidth>0 ? studioWidth : fieldHeight*width/height; }
    float ppm() const { return width/span(); }
    float inverseDistance() const {
        if(studioWidth>0) return 0.f;
        // Keep the original long lens, with less edge distortion on ultrawide displays.
        // Lens falloff belongs to the aspect ratio. Keep all rays at the
        // same screen positions parallel to their original 208 m view.
        const float aspect=width/height;
        return std::min(.47f,.265f*aspect)*(1-smoothstep(360.f,900.f,208.f*aspect))/span();
    }
    float clipW(Vec3 p) const { return 1-inverseDistance()*dot(p-focus,eyeDir()); }
    // Keep off-screen markers finite and on their own side of the screen
    // even for distant units behind the eye.
    static constexpr float minW=.25f;
    float ppm(Vec3 p) const { return ppm()/std::max(minW,clipW(p)); }
    Vec3 towardEye(Vec3 p) const { return normalize(eyeDir()-(p-focus)*inverseDistance()); }
    void resize(float w,float h) {
        if(w<=0 || h<=0) return;
        width=w;
        height=h;
    }
    // The map browser frames a fixed area in a small window. Its orthographic
    // view also supplies the matching footprint on the deployment chart.
    static Camera landscape(Vec3 target,float w,float h,float limit) {
        Camera view;
        view.turn=1;
        view.mapLimit=limit;
        view.resize(w,h);
        view.studioWidth=146.f;
        view.center(target);
        return view;
    }
    Camera backdrop(float w,float h,Vec2 windowCenter) const {
        Camera view=*this;
        view.studioWidth=w/ppm();
        view.resize(w,h);
        view.focus+=focus-view.atHeight(windowCenter,0);
        return view;
    }
    Camera workshop(bool truck,bool walker,float panelWidth,bool presets=false) const {
        // A separate orthographic projection fits the model in the design studio.
        Camera studio=*this;
        studio.turn=1;
        studio.sidebar=panelWidth;
        studio.focus={0,truck?(walker?4.f:2.6f):5.f,0};
        studio.studioWidth=std::max(32.f,(truck?24.f:22.f)*width/height);
        if(presets) {
            // Reserve a strip under the turntable for the three starter rigs.
            studio.studioWidth*=1.13f;
            studio.focus.y-=1.4f;
        }
        return studio;
    }
    Mat4 matrix() const {
        // View-space Z is positive toward the eye. Homogeneous W = 1 - kZ
        // preserves the scale at Z=0, including the parallel limit k=0.
        const float k=inverseDistance();
        constexpr float reach=3.f*kLimit;
        const float front=k>0?std::min(reach,(1-minW)/k):reach;
        const float depth=(1-k*front)/(reach+front);
        const float shift=sidebar/width;
        Mat4 proj;
        proj.col[0].x=2/span();
        proj.col[1].y=-2*ppm()/height;
        // Reversed Vulkan depth and a sidebar offset proportional to W.
        proj.col[2]={shift*k,0,depth,-k};
        proj.col[3]={-shift,0,reach*depth,1};
        return proj*viewMatrix(focus,-eyeDir(),{0,1,0});
    }
    Vec2 screen(Vec3 p) const {
        const Vec3 d=p-focus;
        return origin()+Vec2{dot(right(),d),dot(down(),d)}*ppm(p);
    }
    // Clip long route segments before perspective division. A waypoint on
    // the other side of the eye must never mirror a route across the map.
    bool segment(Vec3 a,Vec3 b,Vec2& start,Vec2& end) const {
        const float wa=clipW(a),wb=clipW(b);
        if(wa<minW && wb<minW) return false;
        if(wa<minW) a=lerp(a,b,(minW-wa)/(wb-wa));
        else if(wb<minW) b=lerp(a,b,(minW-wa)/(wb-wa));
        start=screen(a);
        end=screen(b);
        return true;
    }
    struct Ray {
        Vec3 point, slope; // Intersection with the focus plane and change per meter of elevation.
        Vec3 at(float y) const { return point+slope*(y-point.y); }
    };
    Ray ray(Vec2 screenPoint) const {
        const Vec2 at=(screenPoint-origin())/ppm();
        const Vec3 offset=right()*at.x+down()*at.y;
        const Vec3 dir=eyeDir()-offset*inverseDistance();
        return {focus+offset,dir/dir.y};
    }
    Vec3 atHeight(Vec2 screenPoint,float y) const { return ray(screenPoint).at(y); }
    Vec3 pick(Vec2 screenPoint, titan::Ground arena) const {
        const auto sight=ray(screenPoint);
        const auto base=sight.at(0);
        if (!hasTerrain(arena)) return base;
        // Follow the ray through the exact triangular heightfield. Near a
        // steep riverbank a fixed vertical step can skip the visible slope.
        const auto direction=sight.slope;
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
    float mapLimit=kLimit;
    void center(Vec3 p) {
        scrollSpeed={};
        // Store the intersection of the central ray with the zero-height plane.
        p -= eyeDir()*(p.y/eyeDir().y);
        focus = {std::clamp(p.x,-mapLimit,mapLimit), 0, std::clamp(p.z,-mapLimit,mapLimit)};
    }
    void drag(Vec2 from,Vec2 to,float elevation) {
        if(dot(to-from,to-from)<.00001f) return;
        center(focus+(atHeight(from,elevation)-atHeight(to,elevation)));
    }
    void scroll(Vec2 direction,float elapsed,bool fast) {
        // Express speed as visible screen lengths per second, independent of
        // the world scale. Integrate the smoothed velocity analytically.
        const float magnitude=length(direction);
        if(magnitude>1) direction=direction/magnitude;
        const float speed=std::min(width-sidebar,height*1.6f)*(fast?1.32f:.68f);
        const auto target=direction*speed;
        const auto next=lerp(scrollSpeed,target,damp(23.f,elapsed));
        // Keyboard pan uses the local scale at the center, so integrating
        // many small steps travels the same distance as one large step.
        const Vec2 pixels=target*elapsed+(scrollSpeed-next)/23.f;
        if(dot(pixels,pixels)>.00001f) {
            const Vec3 delta=(right()*pixels.x+down()*pixels.y)/ppm();
            center(focus+delta);
        }
        scrollSpeed=dot(next,next)<.1f?Vec2{}:next;
    }
private:
    float studioWidth{};
};
} // namespace tc
