#pragma once
#include "water.hpp"
#include "core/random.hpp"

namespace titan {
// Sector plans use the same metre coordinates as the simulation. The sign of
// the coastal axis flips on western shores. Z always increases to the south.
inline float bankAt(Arena arena,float z) {
    const auto& c=coasts[std::size_t(arena)];
    for(std::size_t i=1;i<c.bank.size();++i) {
        const auto a=c.bank[i-1],b=c.bank[i];
        if(z<=b.y) return lerp(a.x,b.x,saturate((z-a.y)/(b.y-a.y)));
    }
    return c.bank.back().x;
}

inline std::array<Vec3,2> foundrySites(Arena arena) {
    const auto side=coasts[std::size_t(arena)].side;
    auto hq=[&](float z) {
        float x=std::round((bankAt(arena,z)-72)/2)*2;
        return Vec3{side*x,0,z};
    };
    return {hq(464),hq(-464)};
}

// Each end has an outer and inner row, each with a coastal and an inland
// yard. Every receiving bay is set 13 m south of the HQ's cross street.
// Align the inner rows with the sector's asphalt, including western coasts.
inline std::array<Vec3,8> deploymentSites(Arena arena) {
    const auto shore=coasts[std::size_t(arena)].side;
    const auto outer=foundrySites(arena);
    std::array<Vec3,8> sites{};
    for (int end:{0,1}) {
        const float dz=end?-1.f:1.f;
        const float z=10.f*std::round((dz*160.f+9.f*int(arena)-13.f)/10.f);
        const int row=end*4;
        sites[row]=outer[end];
        sites[row+1]={-430*shore,0,dz*460};
        // Keep the seaward factory corners dry even beside a steep inlet.
        const float coast=std::min({bankAt(arena,z-15),bankAt(arena,z),bankAt(arena,z+15)});
        sites[row+2]={shore*std::min(bankAt(arena,z)-72,coast-65),0,z};
        sites[row+3]={-430*shore,0,z};
    }
    return sites;
}

inline std::array<Vec3,5> drillSites(Arena arena) {
    const auto side=coasts[std::size_t(arena)].side;
    // The inland objective and the two intermediate oilfields reward a
    // flanking march. Only the outer coastal well is in reach of naval guns.
    constexpr float coastalZ[]={-26,-20,24,44,8,-20};
    const auto z=coastalZ[int(arena)];
    std::array<Vec3,5> sites{{
        {-444*side,0,20}, {-205*side,0,258}, {-72*side,0,-12},
        {62*side,0,-246}, {(bankAt(arena,z)-34)*side,0,z}
    }};
    if(side<0) std::reverse(sites.begin(),sites.end());
    return sites;
}

inline std::array<Vec3,24> mineralSites(Arena arena) {
    const auto side=coasts[std::size_t(arena)].side;
    const auto bases=foundrySites(arena);
    std::array<Vec3,24> sites{};
    for(int t=0;t<2;++t) {
        const auto home=bases[t];
        const float dz=t?-1.f:1.f;
        // The two receiving bays face +Z. Both starting seams lie inland
        // on the same side of the bay, giving a short, open first haul.
        sites[t]=home+Vec3{-84*side,0,10};
        sites[2+t]=home+Vec3{-118*side,0,81*dz};
        sites[4+t]=home+Vec3{20*side,0,96*dz};
        sites[6+t]=home+Vec3{-55*side,0,-140*dz};
        sites[8+t]={-112*side,0,408*dz};
        sites[10+t]={-362*side,0,486*dz};
        sites[12+t]={-519*side,0,312*dz};
        sites[14+t]={-390*side,0,115*dz};
        sites[16+t]={-254*side,0,191*dz};
        sites[18+t]={-103*side,0,103*dz};
        sites[20+t]={70*side,0,151*dz};
        sites[22+t]={(bankAt(arena,96*dz)-60)*side,0,96*dz};
    }
    return sites;
}

// Asphalt extends 9 m from its axis. Keep the aggregate, curb and shoulder
// free as well, including the rail heads beside the central freight route.
inline bool touchesRoad(Arena arena,Vec3 center,Vec3 half={}) {
    const float x=center.x-13.f*int(arena);
    if(std::abs(x)<half.x+16.5f || std::abs(std::remainder(x,200.f))<half.x+12.5f) return true;
    for(int row=-3;row<=3;++row) {
        const float z=row==-3?-447.f:row==3?473.f:row*160.f+9.f*int(arena);
        if(std::abs(center.z-z)<half.z+12.5f) return true;
    }
    return false;
}

// Place normal-sized buildings and natural cover in groups. The same layout
// feeds mesh generation, fire tests, radar and routing. Every map uses a
// fixed seed and leaves room around ports, base aprons and income sources.
inline Layout makeLayout(Arena arena) {
    const auto& coast=coasts[std::size_t(arena)];
    const float s=coast.side;
    const auto homes=foundrySites(arena);
    const auto yards=deploymentSites(arena);
    const auto rigs=drillSites(arena);
    const auto fields=mineralSites(arena);
    Layout out{};
    std::size_t n=0;
    unsigned seed=73u+unsigned(arena)*7417u;
    auto random=[&](int a,int b) {
        seed=1664525u*seed+1013904223u;
        return a+int((seed>>8)%unsigned(1+b-a));
    };
    auto fits=[&](const Cover& c,std::size_t lot) {
        auto overlaps=[&](Vec3 p,float w,float d){
            return std::abs(c.center.x-p.x)<c.half.x+w &&
                   std::abs(c.center.z-p.z)<c.half.z+d;
        };
        if(touchesRoad(arena,c.center,c.half) || std::abs(c.center.x)+c.half.x>kLimit-13 ||
           std::abs(c.center.z)+c.half.z>kLimit-13) return false;
        if(detail::shoreDistance(coast,c.center.x,c.center.z)>-length(Vec2{c.half.x,c.half.z})-7) return false;
        for(auto p:yards) if(overlaps(p,76,80)) return false;
        for(auto p:rigs) if(overlaps(p,29,29)) return false;
        // Preserve the long southern firing lane at the canyon switchbacks.
        if(arena==Arena::Canyon && (overlaps(rigs[1]+Vec3{20,0,44},12,60) ||
            overlaps(rigs[1]+Vec3{32,0,0},42,12))) return false;
        for(auto p:fields) if(overlaps(p,20,20)) return false;
        // Protect the quay and island transit used by shipping and hovercraft.
        if(arena==Arena::Pier && overlaps({360,0,-205},15,148)) return false;
        if(arena==Arena::Pier && n && overlaps({-20,0,49},52,46)) return false;
        for(std::size_t i=0;i<n;++i)
            if(i!=lot && overlaps(out[i].center,out[i].half.x+15,out[i].half.z+15)) return false;
        return true;
    };
    auto place=[&](Cover c) {
        if(n==out.size() || !fits(c,n)) return false;
        out[n++]=c;
        return true;
    };
    const bool canyon=arena==Arena::Canyon;
    const bool low=arena==Arena::Wind;
    const bool urban=arena==Arena::Pier || arena==Arena::Polar;
    // The island landmark and the two approach gates make a fixed frame
    // around the randomized districts and keep the starting view legible.
    if(arena==Arena::Pier) place(block(-38,55,14,9,12));
    for(const auto island:coast.islands) if(island.y>0)
        place(block(s*island.x,island.z,14,12,low?8.f:15.f));
    for(auto h:homes) {
        const float f=h.z>0?-1.f:1.f;
        place(block(h.x-105*s,h.z+12*f,14,10,12));
        place(block(h.x+9*s,h.z+102*f,15,10,low?6.f:10.f));
        place(block(h.x-114*s,h.z+122*f,16,10,11));
    }
    // Reserve opposing abutments together. The destroyed central span leaves
    // the whole road open to traffic, projectiles and construction.
    const std::size_t endOfGates=n;
    for (int row:{0,-1,1,-2,2,-3}) {
        for(int lane:{1,-1,0,2,-2}) {
            if (n>=endOfGates+8) break;
            const float x=13.f*int(arena)+lane*200.f;
            const float z=9.f*int(arena)+row*160.f+(row%2?67.f:86.f);
            const auto prior=n;
            for(float way:{-1.f,1.f}) {
                auto c=block(x+way*34.f,z,17.f,9.f,11.f);
                c.kind=way<0?CoverKind::WestApproach:CoverKind::EastApproach;
                if(!place(c)) { n=prior; break; }
            }
            if (prior<n) break;
        }
    }
    // Long ridgelines in canyon sectors, orthogonal warehouse districts
    // in the port, and low battery banks facing alternate approaches.
    for(int attempt=0;n<out.size() && attempt<24000;++attempt) {
        float x=float(random(-550,340));
        float z=float(random(-550,550));
        const int group=attempt<110?random(2,4):1;
        const bool along=bool(random(0,1));
        for(int i=0;i<group;++i) {
            float w=float(random(9,urban?18:16));
            float d=float(random(8,canyon?24:14));
            if(low) {w+=6;d=7;}
            if((along&&canyon) || (!along&&urban)) std::swap(w,d);
            const float height=float(low?random(5,9):canyon?random(12,23):random(7,17));
            auto c=block(s*x,z,w,d,height);
            // Keep each sector's local landmarks between groups of apartments.
            const int density=low?69:urban?44:canyon?24:29;
            const int district=(int(n/4)*47+int(n)*17+23*int(arena))%100;
            if(district<density) {
                c.kind=CoverKind::Tenement;
                c.half.x=std::max(c.half.x,9.f);
                c.half.z=std::max(c.half.z,9.f);
                c.center.y=c.half.y=6.f+float((int(n)*7+int(arena))%8);
            }
            place(c);
            float offset=float(random(50,72));
            if(along) x+=offset; else z+=offset;
        }
    }
    if(n!=out.size()) throw std::runtime_error("Incomplete sector layout");
    // Fit housing rows to the available frontage after reserving every lot.
    // This leaves the same streets, lot centres and landmark positions on
    // each map. A row can turn the corner or shorten to retain a clear alley.
    for(std::size_t i=0;i<n;++i) {
        auto& lot=out[i];
        if(lot.kind!=CoverKind::Tenement) continue;
        Rng plan(hash32(int(i),int(arena),2953));
        auto height=[&](int floors) {lot.center.y=lot.half.y=floors*2.f;};
        if(plan.chance(.21f)) {
            lot.half.x=std::min(lot.half.x,12.f);
            lot.half.z=std::min(lot.half.z,12.f);
            height(8+plan.index(3));
            continue;
        }
        if(!plan.chance(.62f)) continue;
        const int axis=plan.index(2)*2;
        const float span=25.f+plan.index(6),depth=8.f+plan.index(3);
        for(float length=span;length>=20;--length) {
            auto row=lot;
            row.half[axis]=length;
            row.half[2-axis]=depth;
            if(!fits(row,i)) {
                std::swap(row.half.x,row.half.z);
                if(!fits(row,i)) continue;
            }
            lot=row;
            height(3+plan.index(3));
            break;
        }
    }
    return out;
}

inline const auto layouts=[] {
    std::array<Layout,arenaCount> result;
    for(int i=0;i<arenaCount;++i) result[i]=makeLayout(Arena(i));
    return result;
}();
} // namespace titan
