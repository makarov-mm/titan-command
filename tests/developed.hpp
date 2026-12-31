#pragma once

#include "battle.hpp"

namespace tc {
// A built-up logistics yard for tests that exercise production, refitting,
// mining and combined forces in isolation. The game has no alternate start.
struct BattleFixture {
    static void rebuildObstacles(Battle& b) { b.buildGraph(); }
    static void refreshPower(Battle& b) { b.refresh(); }
    // Reference broad phase for comparing line tests against a full scan.
    static void allObstacles(Battle& b) {
        std::vector<int> all;
        for(int i=0;i<int(b.obstacles.size());++i) all.push_back(i);
        for(auto& bin:b.movementBins) bin=all;
    }
    static void settleCityDamage(Battle& b) { b.updateCity(); }
    static float obstacleRoof(const Battle& b,int i) {
        const auto& box=b.obstacles.at(i);
        return box.center.y+box.half.y;
    }
    static void spotterShot(Battle& b) {
        const auto& v=b.units[1];
        Unit howitzer;
        howitzer.pos=b.units[0].pos;
        howitzer.role=Role::Artillery;
        b.lob(howitzer,centerOfUnit(b.units[0]),centerOfUnit(v),v.id);
    }
    static void blockedShot(Battle& b) {
        b.fire(b.units[0],b.units[1].pos+Vec3{0,2,0},b.units[1].id,50);
    }
    static bool clearFire(const Battle& b,const Unit& from,const Unit& to) {
        return b.clearFire(centerOfUnit(from),centerOfUnit(to),from.id,to.id);
    }
    static bool connected(const Battle& b,Vec3 from,Vec3 to,Mobility mode=Mobility::Land) { return !b.route(from,to,mode).empty(); }
    static float routeLength(const Battle& b,Vec3 from,Vec3 to) {
        float distance=0;
        for(auto point:b.route(from,to)) {
            distance+=length(point-from);
            from=point;
        }
        return distance;
    }
    static Vec3 slot(const Battle& b,Vec3 wanted) { return b.slot(wanted,{}); }
    static void siegeTick(Battle& b,Unit& u) { b.updateSiege(u); }
    static bool firingLine(const Battle& b,const Unit& u,const Unit& enemy) {
        return b.fireLines(u,centerOfUnit(enemy),enemy.id,length(u.pos-enemy.pos),true).any();
    }
    static void effectsTick(Battle& b) { b.updateEffects(); }
    static void impact(Battle& b,Vec3 point,Role role) {
        b.effects.push_back({Fx::Shell,point,point,0,0,.001f,role});
        b.updateEffects();
    }
    static void develop(Battle& b) {
        const auto shore=titan::coasts[int(b.arena)].side;
        const int players=b.settings.players;
        b.units.clear();
        for(int t=0;t<players;++t) {
            b.place(Structure::Refinery,t,b.bases[t]+Vec3{-40*shore,0,0},true);
            b.place(Structure::Factory,t,b.bases[t]+Vec3{40*shore,0,0},true);
            b.place(Structure::Power,t,b.bases[t]+Vec3{15*shore,0,b.bases[t].z<0?-25.f:25.f},true);
        }
        b.buildGraph();
        b.refresh();
        b.fields.clear();
        b.seedMinerals(stockMap(b.arena));
        std::vector<Vec3> taken;
        constexpr Role squad[]={Role::Brawler,Role::Flanker,Role::Brawler,
                                Role::Marksman,Role::Artillery,Role::Marksman};
        for(int t=0;t<players;++t) {
            const float dir=b.bases[t].z<0?1.f:-1.f;
            auto spawn=[&](Role role,Vec3 p) {
                const auto point=b.slot(p,taken);
                b.deploy(role,t,point);
                taken.push_back(point);
            };
            for(int i=0;i<6;++i)
                spawn(squad[i],b.bases[t]+Vec3{(i%3-1)*15.f,0,dir*(i<3?38.f:23.f)});
            for(const auto& site:b.buildings)
                if(site.team==t && site.type==Structure::Refinery)
                    spawn(Role::Harvester,unloadPoint(site));
        }
        b.effects.clear();
        b.sight.clear();
        b.lastSeen.clear();
        b.updateSight();
    }
};
inline void developed(Battle& b,Arena arena=Arena::Pier,Skirmish options={}) {
    b.reset(arena,options);
    BattleFixture::develop(b);
}
} // namespace tc
