#pragma once
#include "cover_slot.hpp"
#include "hud.hpp"
#include "portrait_raster.hpp"
#include "core/random.hpp"

namespace tc::coverArt {
// A relief print made from the same articulated Brawler as the skirmish.
// Use the portrait depth rasterizer, viewed from the street instead of above.
using Plate=portraits::Sheet<width>;
inline void walker(Plate& plate,const Models& models,const WorldData& world) {
    Unit u;
    u.role=Role::Brawler;
    u.design=spec(u.role).design;
    u.kit=spec(u.role).kit;
    u.phase=.54f;
    u.elevation=.74f;
    u.baseYaw=.28f;
    Frame f;
    models.drawUnit(f,world,u,Arena::Pier,.57f,true,Doctrine::Standard);
    const auto eye=normalize(Vec3{-.79f,-.21f,-1});
    const auto right=normalize(cross(Vec3{0,1,0},eye)), down=cross(right,eye);
    const auto light=normalize(-right+Vec3{0,.92f,0}+eye*.31f);
    Aabb bounds;
    for(const auto& item:f.draws) {
        for(unsigned k=0;k<item.mesh.indexCount;++k) {
            const auto& v=world.mesh.vertices[world.mesh.indices[item.mesh.firstIndex+k]];
            const auto p=transformPoint(item.model,v.position);
            const auto n=surfaceNormal(item.model,unpackNormal(v));
            const Vec3 position{dot(right,p),dot(down,p),dot(eye,p)};
            bounds.add(position);
            const float key=dot(n,light);
            const bool stripe=v.color.a==art::Stripe;
            const bool lamp=v.color.a==art::Visor || v.color.a==art::Lamp || v.color.a==uint8_t(Material::Neon);
            const float paint=(v.color.r+v.color.g+v.color.b)/765.f;
            const float shade=lamp?1.f:.18f+key*.55f+(stripe?.4f:paint*.28f);
            plate.vertices.push_back({position,{shade,float(lamp),0},0});
        }
    }
    // Crop below the hip joint, clearing the lettering on the upper left.
    const float scale=2*513.f/std::max(.01f,bounds.hi.y-bounds.lo.y);
    for(auto& v:plate.vertices) v.pos=(v.pos-bounds.center())*scale+Vec3{928,705,0};
    plate.depth.assign(Plate::size*Plate::size,-1.e6f);
    plate.pixels.resize(plate.depth.size());
    const auto& v=plate.vertices;
    for(size_t j=0;j+2<v.size();j+=3) plate.triangle(v[j],v[j+1],v[j+2],false);
}

constexpr Ink skyInk=rgb(0x141c24), smoke=rgb(0x445867), stone=rgb(0x2d3e4b);
constexpr Ink shadow=rgb(0x080e14), steel=rgb(0x8ba7ba), highlight=rgb(0xe4edf0);
inline Ink skyline(float x,float y) {
    Ink sky=skyInk;
    if(y<216) return sky;
    // The tram wires sag between two gantries above the rolling mill.
    for(float level:{0.f,7.f,26.f}) {
        const float u=(x-63)/207;
        const float sag=u<0?-u*62:u*(1-u)*106+u*52;
        if(std::abs(y-255-level-sag)<.75f) sky=stone;
    }
    for(float offset:{0.f,207.f}) {
        const float a=std::abs(x-63-offset), b=y-231-offset*.25f;
        const float leg=3+b*.068f;
        if(b<0) continue;
        if(std::abs(a-leg)<1.9f || (a<leg && std::abs(a-leg*std::abs(std::fmod(b,24.f)-12)/12)<1.1f)) sky=stone;
        if((a<30 && (std::abs(b-20)<2 || std::abs(b-46)<2)) ||
           (std::abs(a-26)<2 && b>15 && b<54)) sky=stone;
    }
    for(float stack:{155.f,180.f,200.f}) {
        const auto v=y-264-(stack-155)*1.17f;
        if(v>0 && std::abs(x-stack)<5+.027f*v) sky=v<4 || (v>13 && v<21)?stone:smoke;
    }
    const auto plot=int(x/29);
    const float roof=355.f-(titan::hash32(plot)%40);
    if(y>roof) sky=(int(x)%7<2 && int(y-roof)%9<4)?skyInk:smoke;
    const auto mill=std::fmod(x,46.f);
    if(y>383-mill*.47f) sky=(mill>6 && int(x)%8<5 && y>390 && y<405)?smoke:stone;
    if(y>419+(titan::hash32(int(x)/16)%9)) sky=shadow;
    return sky;
}

inline Ink printed(const Plate& plate,int x,int y) {
    const int i=y*Plate::size+x;
    const float z=plate.depth[i];
    if(z< -1.e5f) return skyline(.5f*x,.5f*y);
    if(plate.pixels[i].y>.5f) return rgb(0x66daf6);
    // Pick out the silhouette against the night sky.
    if(x>=3 && y>=3 && (plate.depth[i-3]<-1.e5f || plate.depth[i-3*Plate::size]<-1.e5f))
        return steel;
    // Black edges where one armour plate occludes another, with diagonal
    // hatching in the half tones. The four subpixels soften the cut edges.
    if((x>=3 && z-plate.depth[i-3]>12) ||
       (x+3<Plate::size && z-plate.depth[i+3]>12) ||
       (y>=3 && z-plate.depth[i-3*Plate::size]>12) ||
       (y+3<Plate::size && z-plate.depth[i+3*Plate::size]>12)) return shadow;
    const float value=plate.pixels[i].x-plate.shade(x,y)*.66f;
    if(value<.23f) return shadow;
    if(value<.43f) return (x+y)%8<3?smoke:shadow;
    if(value<.59f) return (x+y)%9<3?shadow:steel;
    if(value<.74f) return (x+y)%10<2?stone:highlight;
    return highlight;
}

inline void bake(Atlas& atlas,const Models& models,const WorldData& world) {
    Plate plate;
    walker(plate,models,world);
    for(int y=0;y<height;++y) for(int x=0;x<width;++x) {
        unsigned sum=0;
        for(int j:{0,1}) for(int k:{0,1}) {
            const Ink c=printed(plate,x*2+k,y*2+j);
            sum+=(c&0xfcfcfcu)>>2;
        }
        const unsigned noise=titan::hash32(x,y);
        const int amount=int(noise%9)-4;
        auto mix=[&](int bit){return uint32_t(std::clamp(int((sum>>bit)&255)+amount,0,255))<<bit;};
        atlas.pixels[(top+y)*Atlas::width+left+x]=mix(0)|mix(8)|mix(16)|0xff000000u;
    }
}
} // namespace tc::coverArt
