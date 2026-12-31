// Isolated firing trials. Use the actual weapon code, including reloads,
// deterministic misses, missile flight and splash falloff. No return fire.
#include "battle.hpp"
#include <algorithm>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace tc {
struct BattleFixture {
    static constexpr int seconds=30;
    static float trial(Battle& b,Role role,Design design,Structure site,Role target,float distance,bool deployed) {
        const bool battery=site!=Structure::Count;
        b.units.clear();
        b.effects.clear();
        b.mines.clear();
        b.nextId=501;
        b.deploy(role,0,{},design);
        b.deploy(target,1,{});
        auto& gun=b.units.front();
        auto& victim=b.units.back();
        // A flat test range above scenery keeps a bank or roof from
        // selecting which barrel can fire. Aircraft retain their altitude.
        gun.pos={0,80,0};
        victim.pos={0,80,-distance};
        if(mobility(gun)==Mobility::Air) gun.pos.y+=24;
        if(mobility(victim)==Mobility::Air) victim.pos.y+=24;
        victim.hp=victim.maxHp=100000;
        gun.deployment=deployed?1.f:0.f;
        Building turret{};
        turret.id=500;
        turret.team=0;
        turret.pos=gun.pos;
        turret.type=site;
        const bool mine=role==Role::Minelayer;
        if(mine) {
            if(target==Role::Helicopter) return 0;
            b.mines.push_back({victim.pos,0,gun.id,1});
        } else if(!battery) {
            if(gun.range<=0 || distance>b.unitRange(gun) || (target==Role::Helicopter && !canAttackAir(gun)) ||
               (role==Role::AtlasLauncher && distance<atlasMinimum) ||
               (deployed && role==Role::Bastion && distance<siegeMinimum)) return 0;
        }
        float loss=0;
        for(int i=1;i<=(seconds+4)*tickRate;++i) {
            b.ticks=i;
            b.time=float(i)/tickRate;
            b.updateEffects();
            if(i<=seconds*tickRate) {
                if(mine) b.updateMines();
                else if(battery) b.guard(turret);
                else {
                    if(gun.rearmTicks>0) --gun.rearmTicks;
                    b.fire(gun,centerOfUnit(victim),victim.id,distance);
                }
            }
            loss+=victim.incoming;
            victim.incoming=0;
            b.damageClaims.clear();
        }
        return loss;
    }
};
} // namespace tc

int main() {
    using namespace tc;
    auto world=std::make_unique<Battle>();
    auto& b=*world;
    b.reset(Arena::Pier);
    b.buildings.clear();
    b.wildlife.clear();
    b.power[0]=1000;
    std::fill(b.sight.begin(),b.sight.end(),static_cast<unsigned char>(3));
    std::cout<<"group,name,platform,drive,hull,left,right,roof,cost,hp,speed,range,"
                "near_m,armor_close,armor_48,armor_90,infantry_close,air_38,ship_38,close_dps_per_100\n";
    auto row=[&](const char* group,Role r,Design d={},Structure site=Structure::Count,bool deployed=false) {
        const auto bp=orderType(r,d);
        const bool battery=site!=Structure::Count;
        const auto cost=battery?spec(site).cost:bp.cost;
        const auto name=battery?spec(site).name:bp.name;
        const float reach=battery?spec(site).range:deployed && r==Role::Bastion?siegeRange:bp.range;
        const float near=r==Role::AtlasLauncher?50.f:deployed?38.f:std::min(22.f,reach);
        auto fire=[&](Role target,float distance) {
            return BattleFixture::trial(b,r,d,site,target,distance,deployed);
        };
        const auto close=fire(Role::Tank,near);
        const auto parts=bp.design;
        const bool armed=battery || r==Role::Minelayer || reach>0;
        if(armed && close<=0) throw std::runtime_error(name);
        std::cout<<group<<','<<name<<','<<parts.platform<<','<<parts.drive<<','<<parts.hull<<','
                 <<parts.left<<','<<parts.right<<','<<parts.roof<<','<<cost<<','
                 <<(battery?spec(site).hp:bp.hp)<<','<<(battery?0:bp.speed)<<','<<reach<<','<<near<<','<<close<<','
                 <<(r==Role::Minelayer?0:fire(Role::Tank,48))<<','
                 <<(r==Role::Minelayer?0:fire(Role::Tank,90))<<','<<fire(Role::Rifleman,near)<<','
                 <<fire(Role::Helicopter,38)<<','<<(r==Role::Minelayer?0:fire(Role::Gunboat,38))<<','
                 <<close*100/(cost*BattleFixture::seconds)<<'\n';
    };
    for(int i=0;i<int(Role::Custom);++i) {
        const auto r=Role(i);
        if(spec(r).range<=0 && r!=Role::Minelayer) continue;
        row("unit",r,{},Structure::Count,r==Role::AtlasLauncher);
        if(r==Role::Bastion) row("deployed",r,{},Structure::Count,true);
    }
    for(int i=0;i<int(Structure::Count);++i)
        if(spec(Structure(i)).range>0) row("defense",Role::Rifleman,{},Structure(i));
    for(int drive=0;drive<7;++drive) for(int hull:{0,1}) for(int left:{0,1})
        for(int right:{0,1}) for(int roof=0;roof<6;++roof) {
            Design d{drive,hull,left,right,roof};
            if(validDesign(d)) row("workshop",Role::Custom,d);
        }
    for(int platform:{1,2}) for(int drive:{0,1}) for(int weapon=0;weapon<5;++weapon) {
        Design d{drive,0,weapon,0,0,false,platform};
        if(validDesign(d)) row("workshop",platform==1?Role::Gunboat:Role::Helicopter,d);
    }
}
