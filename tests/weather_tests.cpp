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
    if(arena==Arena::Wind || arena==Arena::Polar || arena==Arena::Icebreaker) {
        check(peak.snowfall>.99f && peak.snow>.82f && peak.rain==0,"snow front");
        check(wet.snow<peak.snow && wet.water>.8f && wet.sun>.95f,"sunlit thaw");
    } else if(arena!=Arena::Desert && arena!=Arena::Giza) {
        check(peak.rain>.5f && peak.water>.4f && peak.snow==0,"rain front");
    } else check(peak.water==0 && peak.snow==0 && peak.rain==0,"wet desert");

    const auto second=weatherAt(arena,179*tickRate);
    const bool shower=arena==Arena::Autumn || arena==Arena::Flooded || arena==Arena::Archipelago ||
                      arena==Arena::Timberland || arena==Arena::Pripyat;
    check((second.rain>.3f)==shower,"second regional rain band");
    for(int tick=0;tick<600*tickRate;tick+=31) {
        const auto clear=weatherAt(arena,tick,WeatherMode::Clear);
        const auto rain=weatherAt(arena,tick,WeatherMode::Rain);
        const auto snow=weatherAt(arena,tick,WeatherMode::Snow);
        check(clear.sun==1 && clear.rain==0 && clear.water==0 && clear.snowfall==0 && clear.snow==0,
              "clear preset changed to precipitation");
        check(rain.rain>=.6f && rain.rain<=1 && rain.water>=.7f && rain.water<=1 &&
              rain.snow==0 && rain.snowfall==0,"rain preset dried out or froze");
        check(snow.snowfall>=.6f && snow.snowfall<=1 && snow.snow>=.7f && snow.snow<=1 &&
              snow.rain==0 && snow.water==0,"snow preset thawed");
    }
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

void forecast() {
    Skirmish rules;
    check(rules.weatherMode==WeatherMode::Dynamic,"forecast default");
    rules.weatherMode=WeatherMode::Count;
    check(!rules.valid(),"invalid forecast accepted");
    Battle b;
    for(auto mode:{WeatherMode::Rain,WeatherMode::Snow,WeatherMode::Clear}) {
        rules.weatherMode=mode;
        b.reset(Arena::Pier,rules);
        for(int tick=0;tick<5;++tick) {
            const auto w=weatherAt(Arena::Pier,tick,mode);
            check(b.ticks==tick && b.weather.snow==w.snow && b.weather.rain==w.rain &&
                  b.weather.water==w.water && b.weather.clouds==w.clouds,"match ignored forecast");
            b.step();
        }
    }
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

void localWeather(Client& c) {
    auto& b=c.battle;
    c.camera.focus={};
    std::fill(b.sight.begin(),b.sight.end(),static_cast<unsigned char>(1));
    const auto draw=[&](Arena arena,int tick,WeatherMode mode) {
        b.arena=arena;
        b.ticks=tick;
        b.time=float(tick)/tickRate;
        b.weather=weatherAt(arena,tick,mode);
        c.frame.scene={};
        c.frame.sprites.clear();
        // Start with a full combat light list on the balanced preset.
        c.frame.scene.limits.x=lampCount;
        c.drawWeather(b,c.camera,true);
        return c.frame.scene.lamps[int(reducedLamps)-1].place;
    };
    bool strike=false,cloud=false;
    for(int tick=65*tickRate;tick<78*tickRate;++tick) {
        const auto lamp=draw(Arena::Concrete,tick,WeatherMode::Rain);
        if(lamp.w==0) continue;
        check(c.frame.scene.limits.x==reducedLamps,"weather exceeded the light budget");
        strike|=lamp.y<50;
        cloud|=lamp.y>60;
        const auto vertices=c.frame.sprites;
        const auto again=draw(Arena::Concrete,tick,WeatherMode::Rain);
        check(lamp.xyz()==again.xyz() && vertices.size()==c.frame.sprites.size(),"paused storm changed");
        for(size_t i=0;i<vertices.size();++i)
            check(vertices[i].position==c.frame.sprites[i].position,"paused bolt moved");
        check(draw(Arena::Concrete,tick,WeatherMode::Clear).w==0,"lightning in clear skies");
        std::fill(b.sight.begin(),b.sight.end(),static_cast<unsigned char>(0));
        check(draw(Arena::Concrete,tick,WeatherMode::Rain).w==0 && c.frame.sprites.empty(),
              "storm exposed terrain under fog of war");
        std::fill(b.sight.begin(),b.sight.end(),static_cast<unsigned char>(1));
        if(strike && cloud) break;
    }
    check(strike && cloud,"missing ground or cloud illumination");
    c.world.crowns.clear();
    for(int i=-12;i<=12;++i) c.world.crowns.push_back({float(i*2),12,3});
    draw(Arena::Autumn,43*tickRate,WeatherMode::Clear);
    check(std::any_of(c.frame.sprites.begin(),c.frame.sprites.end(),[](auto v) {
        return int(v.kind)==int(Sprite::Chip);
    }),"balanced preset did not shed leaves from crowns");
    c.world.crowns.clear();
    bool dust=false;
    for(int second=0;second<90 && !dust;++second) {
        draw(Arena::Giza,second*tickRate,WeatherMode::Dynamic);
        // Background mist alone is capped at sixteen quads in this preset.
        dust=c.frame.sprites.size()>16*6;
    }
    check(dust,"missing wind-driven sand columns");
}

void particles(Client& c) {
    auto& b=c.battle;
    c.camera.resize(1920,1080);
    c.camera.focus={};
    const auto draw=[&](Arena arena,int second,WeatherMode mode=WeatherMode::Dynamic) {
        b.arena=arena;
        b.time=float(second);
        b.weather=weatherAt(arena,second*tickRate,mode);
        c.frame.sprites.clear();
        c.drawWeather(b,c.camera);
        check(c.frame.sprites.size()<=(2480+240+48+160)*6,"weather vertex budget");
    };
    const auto has=[&](Sprite kind) {
        return std::any_of(c.frame.sprites.begin(),c.frame.sprites.end(),
            [&](const auto& v){ return int(v.kind)==int(kind); });
    };
    std::fill(b.sight.begin(),b.sight.end(),static_cast<unsigned char>(1));
    draw(Arena::Wind,76);
    auto vertices=c.frame.sprites;
    check(vertices.size()>1200,"no snowfall");
    draw(Arena::Wind,76);
    check(c.frame.sprites.size()==vertices.size(),"frozen snow changed vertex count");
    for(size_t i=0;i<vertices.size();++i)
        check(length(c.frame.sprites[i].position-vertices[i].position)<.001f,"weather advanced on pause");
    draw(Arena::Jungle,76);
    check(c.frame.sprites.size()>1200,"no rain");
    draw(Arena::Autumn,0);
    check(has(Sprite::Chip) && has(Sprite::Gas),"missing autumn leaf litter or low mist");
    draw(Arena::Blossom,12);
    const auto loose=c.frame.sprites.size();
    c.world.blossoms={{1,8,2},{2,10,3},{8,14,2},{-14,11,8},{-7,13,16}};
    draw(Arena::Blossom,12);
    check(c.frame.sprites.size()>loose,"visible cherry trees do not shed petals");
    const auto petals=c.frame.sprites;
    draw(Arena::Blossom,12);
    check(petals.size()==c.frame.sprites.size(),"paused petals changed count");
    for(size_t i=0;i<petals.size();++i)
        check(petals[i].position==c.frame.sprites[i].position,"paused petals moved");
    c.camera.resize(3440,1440);
    c.camera.focus={530,0,0};
    draw(Arena::Pier,0,WeatherMode::Rain);
    check(has(Sprite::Streak) && has(Sprite::Ring),"missing rain impacts at sea");
    draw(Arena::Pier,0,WeatherMode::Clear);
    check(!has(Sprite::Streak) && !has(Sprite::Ring),"rain persisted under clear skies");
    c.camera.focus={};
    c.camera.resize(1920,1080);
    bool litter=false;
    for(int sec=0;sec<40 && !litter;++sec) {
        draw(Arena::Desert,sec);
        litter=has(Sprite::Chip);
    }
    check(litter,"no wind-blown debris");
    std::fill(b.sight.begin(),b.sight.end(),static_cast<unsigned char>(0));
    draw(Arena::Wind,76);
    check(c.frame.sprites.empty(),"weather revealed a hidden area");
    draw(Arena::Flooded,77);
    check(c.frame.sprites.empty(),"rain or mist revealed a hidden area");
    draw(Arena::Blossom,12);
    check(c.frame.sprites.empty(),"falling petals revealed an unseen grove");
}
}

int main() try {
    for(int i=0;i<titan::arenaCount;++i) fronts(titan::Arena(i));
    drainage();
    forecast();
    auto client=std::make_unique<tc::Client>();
    prints(*client);
    particles(*client);
    localWeather(*client);
    std::cout<<"Regional weather cycles, presets, runoff, traction, prints, spray and fog verified.\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
