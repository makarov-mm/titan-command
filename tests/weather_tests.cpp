#include "client.hpp"
#include "developed.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace tc;

void check(bool pass,const char* why) {
    if(!pass) throw std::runtime_error(why);
}

void fronts(Arena arena) {
    auto old=weatherAt(arena,0);
    for(int tick=1;tick<=10*60*tickRate;++tick) {
        const auto w=weatherAt(arena,tick);
        for(float f:{w.clouds,w.sun,w.snow,w.water,w.rain,w.snowfall})
            check(f>=0 && f<=1,"weather outside normalized range");
        check(length(w.drift-old.drift)<.22f && std::abs(w.clouds-old.clouds)<.002f &&
              std::abs(w.water-old.water)<.002f && std::abs(w.snow-old.snow)<.002f,
              "front jumped on a continuous clock");
        check(length(w.drift-old.drift-w.wind/float(tickRate))<.002f,"wind and cloud travel disagree");
        if(tick<=60*tickRate) check(w.water==0,"opening traction changed");
        old=w;
    }
    const auto wet=weatherAt(arena,152*tickRate);
    const auto dry=weatherAt(arena,235*tickRate);
    const auto peak=weatherAt(arena,82*tickRate);
    check(dry.sun>peak.sun && dry.water==0,"sun or drainage did not recover");
    if(arena==Arena::Wind || arena==Arena::Polar) {
        check(peak.snowfall>.99f && peak.snow>.82f && peak.rain==0,"snow front");
        check(wet.snow<peak.snow && wet.water>.8f && wet.sun>.95f,"sunlit thaw");
    } else if(arena!=Arena::Desert) {
        check(peak.rain>.5f && peak.water>.4f && peak.snow==0,"rain front");
    } else check(peak.water==0 && peak.snow==0 && peak.rain==0,"wet desert");
}

void drainage() {
    Battle b;
    b.arena=Arena::Wind;
    b.weather=weatherAt(b.arena,152*tickRate);
    int paved=0,mud=0,sea=0;
    Unit truck{};
    truck.role=Role::Harvester;
    for(int x=-594;x<=594;x+=9) for(int z=-594;z<=594;z+=9) {
        const Vec3 point{float(x),0,float(z)};
        const auto before=surfaceAt(b.arena,point);
        const auto after=b.currentSurface(point);
        if(before==Surface::Road || before==Surface::Water) {
            check(before==after,"weather turned roads or water into mud");
            if(before==Surface::Road) ++paved;
            else ++sea;
        }
        if(before==Surface::Soil && after==Surface::Mud) {
            check(speedFactor(truck,after)<speedFactor(truck,before),"wet soil has no effect on wheels");
            ++mud;
        }
    }
    check(paved>100 && sea>100 && mud>100,"insufficient surface coverage");
}

void prints(Client& c) {
    auto& b=c.battle;
    developed(b,Arena::Wind);
    b.autoplay={};
    b.ticks=87*tickRate;
    Unit tank=b.units[1],foot=b.units[0];
    foot.role=Role::Rifleman;
    foot.design={};
    foot.kit=spec(foot.role).kit;
    foot.range=0;
    foot.speed=spec(foot.role).speed;
    b.units={tank,foot};
    b.move({tank.id,foot.id},b.relays[2].pos);
    for(int tick=0;tick<2*tickRate;++tick) c.stepWorld();
    for(int drive:{1,3}) check(std::any_of(c.trails.begin(),c.trails.end(),[&](const auto& m){
        return m.drive==drive && m.snow>.8f;
    }),"snow is missing a track or footprint");
    b.units.clear();
    for(int tick=0;tick<10*tickRate;++tick) c.stepWorld();
    check(!c.trails.empty(),"snow prints vanished as fast as dry marks");
    for(int tick=0;tick<15*tickRate;++tick) c.stepWorld();
    check(c.trails.empty(),"old snow prints leaked");
}

void particles(Client& c) {
    auto& b=c.battle;
    c.camera.resize(1920,1080);
    c.camera.focus={};
    c.hud.vertices=&c.frame.overlay;
    const auto draw=[&](Arena arena,int second) {
        b.arena=arena;
        b.time=float(second);
        b.weather=weatherAt(arena,second*tickRate);
        c.frame.overlay.clear();
        c.drawWeather(b,c.camera);
        check(c.frame.overlay.size()<=2800*6+80*12,"weather vertex budget");
    };
    std::fill(b.sight.begin(),b.sight.end(),static_cast<unsigned char>(1));
    draw(Arena::Wind,76);
    auto vertices=c.frame.overlay;
    check(vertices.size()>1200,"no snowfall");
    draw(Arena::Wind,76);
    check(c.frame.overlay.size()==vertices.size(),"frozen snow changed vertex count");
    for(size_t i=0;i<vertices.size();++i)
        check(length(c.frame.overlay[i].position-vertices[i].position)<.001f,"weather advanced on pause");
    draw(Arena::Jungle,76);
    check(c.frame.overlay.size()>1200,"no rain");
    bool litter=false;
    for(int sec=0;sec<40 && !litter;++sec) {
        draw(Arena::Desert,sec);
        litter=!c.frame.overlay.empty();
    }
    check(litter,"no wind-blown debris");
    std::fill(b.sight.begin(),b.sight.end(),static_cast<unsigned char>(0));
    draw(Arena::Wind,76);
    check(c.frame.overlay.empty(),"weather revealed a hidden area");
}
}

int main() try {
    for(int i=0;i<titan::arenaCount;++i) fronts(titan::Arena(i));
    drainage();
    auto client=std::make_unique<tc::Client>();
    prints(*client);
    particles(*client);
    std::cout<<"Six weather cycles, snow and thaw, traction, footprints, debris and fog verified.\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
