#include "battle.hpp"
#include "convoy.hpp"
#include "core/random.hpp"
#include "obstacle_grid.hpp"
#include "battery.hpp"
#include "gunboat.hpp"
#include "mech/rig.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

namespace tc {
namespace {
constexpr float dt = 1.f / tickRate;
constexpr float backupRate=.35f;
constexpr float grenadeArc=23.f;
constexpr int arcSteps=24;
constexpr float tau = 2.f * titan::kPi<float>;
constexpr Vec3 up{0,1,0};
Vec3 flat(Vec3 v) { return {v.x,0,v.z}; }
float range(Vec3 a, Vec3 b) { return length(flat(b-a)); }
float heading(Vec3 v) { return titan::syncmath::atan2(v.x,-v.z); }
Vec3 forward(float a) { return {titan::syncmath::sin(a),0,-titan::syncmath::cos(a)}; }
Vec3 productionExit(const Building& b) {
    const float gap=footprint(b.type)*buildCell*.5f+6.f;
    return b.pos+Vec3{0,0,b.yaw>tau*.25f?gap:-gap};
}
void turn(float& angle, float goal, float rate) {
    angle += std::clamp(titan::wrapAngle(goal-angle), -rate*dt, rate*dt);
}

// Clip the segment against XZ for pathfinding and against XYZ for gunfire.
bool intersects(Vec3 a, Vec3 b, const titan::Cover& box, float clearance) {
    float enter = 0, leave = 1;
    for (int i : {0,2,1}) {
        if (i == 1 && clearance > 0) break;
        const float h = box.half[i] + clearance;
        const float q = a[i] - box.center[i], d = b[i] - a[i];
        if (std::abs(d) < 1.e-6f) {
            if (std::abs(q) > h) return false;
        } else {
            const float s = std::copysign(h, d);
            enter = std::max(enter, (-s-q)/d);
            leave = std::min(leave, (s-q)/d);
            if (enter > leave) return false;
        }
    }
    return true;
}

// Titan's ground is piecewise linear. X, Z and X+Z are its triangle boundaries.
bool terrainClear(titan::Ground arena, Vec3 a, Vec3 b) {
    if (!titan::hasTerrain(arena)) return std::min(a.y,b.y) > 0;
    const auto& terrain = titan::terrainFor(arena);
    if (std::min(a.y,b.y) > terrain.peak) return true;
    if (a.y <= terrain.height(a) || b.y <= terrain.height(b)) return false;
    const Vec3 delta = b-a;
    auto clear = [&](float offset, float travel) {
        if (std::abs(travel) < .0001f) return true;
        const float cell = titan::Terrain::step;
        const float origin = (travel > 0 ? offset : -offset) / cell;
        const float gap = cell / std::abs(travel);
        for (float t=(std::floor(origin)+1-origin)*gap; t<1; t+=gap) {
            const Vec3 p = a+delta*t;
            if (p.y <= terrain.height(p)) return false;
        }
        return true;
    };
    return clear(a.x,delta.x) && clear(a.z,delta.z) && clear(a.x+a.z,delta.x+delta.z);
}

bool air(const Unit& u) { return mobility(u)==Mobility::Air; }
bool online(const Battle& battle,int team,Structure type) {
    return std::any_of(battle.buildings.begin(),battle.buildings.end(),[&](const Building& b) {
        return b.team==team && b.type==type && b.hp>0 && b.progress==1 && !b.disabled;
    });
}
const char* needRadar(const Battle& b,int team) {
    return online(b,team,Structure::Radar)?nullptr:"Requires radar";
}
const char* needTech(const Battle& b,int team) {
    if(const auto* issue=needRadar(b,team)) return issue;
    return online(b,team,Structure::Tech)?nullptr:"Requires technology center";
}
void cancelSortie(Unit& u) {
    u.returnTarget=-1;
    u.recall=false;
    if(u.role!=Role::AtlasLauncher) u.rearmTicks=0;
}
constexpr int magazine=3;
float sideReach(int lasers) {
    return lasers==2?69.f:lasers==1?48.f:40.f;
}
Vec3 surface(titan::Ground arena,const Unit& u,Vec3 p) {
    if (air(u)) return {p.x,24.f,p.z};
    return onGround(arena,p);
}
Vec3 center(const Building& b) { return b.pos+up*spec(b.type).half.y; }
float distanceTo(Vec3 p,const Building& b) {
    const Vec3 h=spec(b.type).half;
    return length(Vec3{std::max(0.f,std::abs(p.x-b.pos.x)-h.x),0,
                       std::max(0.f,std::abs(p.z-b.pos.z)-h.z)});
}
Vec3 approach(Vec3 p,const Building& b) {
    const auto box=foundation(b);
    Vec3 d=flat(p-box.center);
    const Vec3 h=box.half;
    const float k=std::max(std::abs(d.x)/(h.x+6.f),std::abs(d.z)/(h.z+6.f));
    return k<.001f ? box.center+Vec3{0,0,h.z+6.f} : box.center+d/k;
}
bool selected(const std::vector<int>& ids, const Unit& u,int owner=0) {
    return u.team==owner && u.role!=Role::Carrier && std::find(ids.begin(),ids.end(),u.id)!=ids.end();
}
void abandonService(Unit& u) {
    u.boarding=-1;
    u.crossing=-1;
    u.repairId=-1;
    u.servicing=u.capturing=false;
    u.serviceTicks=0;
    u.serviceProgress=0;
}
} // namespace

bool validDesign(Design d) {
    if(d.platform) {
        return (d.platform==1 || d.platform==2) && !d.harvester && d.drive>=0 && d.drive<=1 &&
               d.left>=0 && d.left<=(d.platform==1?4:2) && !d.hull && !d.right && !d.roof;
    }
    if(d.drive>=4 && d.roof>=3 && d.drive-4!=d.roof-3) return false;
    return (!d.harvester || (d.drive<=3 && !(d.left || d.right || d.roof))) && d.drive>=0 && d.drive<=6 &&
           d.hull>=0 && d.hull<=1 && d.left>=0 && d.left<=1 && d.right>=0 && d.right<=1 &&
           d.roof>=0 && d.roof<=5;
}

Blueprint orderType(Role r,Design d) {
    if(r==Role::Harvester) d.harvester=true;
    if(r==Role::Custom || r==Role::Harvester ||
       ((r==Role::Gunboat || r==Role::Helicopter) && d.platform)) return spec(d);
    return spec(r);
}

const StructureSpec& spec(Structure type) {
    // Cost, net power, construction seconds, HP, half extents, weapon range.
    static constexpr StructureSpec catalog[] = {
        {"Headquarters",       850,  20,22,13000,{14,6,9}, 0},
        {"Power plant",        220, 100, 8,3600,{ 6,6,5}, 0},
        {"Refinery",           400, -25,12,5400,{ 9,6,7}, 0},
        {"Barracks",           180, -10, 7,3200,{ 6,4,5}, 0},
        {"Factory",            480, -30,14,6200,{ 9,5,7}, 0},
        {"Silo",               100,   0, 5,2500,{ 4,5,4}, 0},
        {"Radar",              210, -15, 8,2600,{ 5,7,5}, 0},
        {"Repair pad",         230, -15, 8,3500,{ 7,2,6}, 0},
        {"Shipyard",           360, -20,11,4900,{ 9,5,9}, 0},
        {"Helipad",            360, -20,11,3800,{ 7,2,7}, 0},
        {"Technology center",  500, -30,16,4600,{13,7,13},0},
        {"Reactor",            760, 410,21,7100,{13,9,13},0},
        {"Jammer",             360, -40,12,3500,{ 6,8,6}, 0},
        {"Machine gun turret", 140, -10, 6,1350,{ 3,3,3},46},
        {"Cannon",             230, -15, 9,1750,{ 4,3,4},63},
        // A radar-guided Corvette can hit the nearest corner from 86 m.
        // The battery shoots from its center, another 5.66 m inland.
        {"Missile battery",    310, -20,11,1500,{ 4,4,4},92},
        {"Flame turret",       190, -15, 8,1450,{ 4,3,4},32},
        {"Wall",                36,   0, 3,1800,{ 4,2,4}, 0},
        {"Bunker",             260,   0,10,4200,{4.5f,2.7f,4.5f}, 0},
        {"Field bunker",       230,   0, 0,2600,{ 4.5f,2.7f,4.5f}, 0},
        {"Signal station",     290, -15,10,2900,{ 9,9,9}, 0},
        {"Walker forge",       390, -25,14,4700,{ 9,8,9}, 0},
        {"Reclamation yard",   320, -15,11,3700,{ 9,7,9}, 0},
        {"Rotary battery",     340, -20,11,2100,{4,3.7f,4},82},
        {"Flak battery",       145, -10, 7,1150,{4,3,4},86},
        {"Laser tower",        395, -35,13,1700,{4,5,4},84},
        {"Wire wall",           18,   0, 2, 900,{4,2,4},0},
        {"Steel bunker",       390,   0,15,6300,{4.5f,2.9f,4.5f},0},
        {"Sandbag bunker",     130,   0, 5,2100,{4.5f,2.3f,4.5f},0},
        {"Counter-battery station",275,-20,10,1550,{4,6,4},0}
    };
    static_assert(std::size(catalog)==int(Structure::Count));
    return catalog[int(type)];
}
const Blueprint& spec(Role role) {
    static constexpr Blueprint catalog[] = {
        {"Brawler",   120,  8,  8.5f, 1500, 40, {1,0,0,0}, {2,1,0,0,0}},
        {"Flanker",   115,  6, 15.f,  1000, 48, {2,1,0,0}, {1,0,1,0,0}},
        {"Marksman",  140,  9, 11.f,  1150, 69, {0,1,1,0}, {2,0,1,1,0}},
        {"Artillery", 170, 11, 15.f,  1000, 94, {2,0,0,1}, {1,0,0,0,1}},
        {"Rifleman",   35,  3, 10.f,   410, 36, {}},
        {"Rocketeer",  60,  4,  9.f,   570, 58, {}},
        {"Engineer",   60,  5, 10.f,   510,  0, {}},
        {"Harvester", 180,  9, 12.f,  1400,  0, {2,0,0,0}, {0,0,0,0,0,true}},
        {"Gunboat",   160,  9, 17.f,  1100, 58, {2,0,0,0}, {0,0,0,0,0,false,1}},
        {"Warden",    310,  9, 23.f,   670, 50, {}, {0,0,0,0,0,false,2}},
        {"Repair truck",150, 8, 17.f,  950,  0, {2,0,0,0}},
        {"Flame tank",160, 10, 13.f,  1550, 30, {2,0,0,0}, {1,1,0,0,0}},
        {"Corvette",  300, 16, 13.f,  1850, 78, {2,0,0,0}, {1,0,1,0,0,false,1}},
        {"Bomber",    600, 16, 18.f,  1060, 13, {}, {1,0,2,0,0,false,2}},
        {"Strider",   430, 24,  7.f,  3100, 94, {1,1,1,1}, {2,1,1,1,1}},
        {"Carrier",   520, 15, 62.f,   750,  0, {}},
        {"APC",       145,  9, 17.f,  1650,  0, {2,0,0,0}, {1,1,0,0,0}},
        {"Dropship",  460, 14, 29.f,  1040,  0, {}},
        {"Landing craft",200,12,16.f, 1950,  0, {}},
        {"Submarine", 285, 16, 21.f,  1200, 72, {}},
        {"Bastion",   480, 23, 13.f,  3450, 64, {2,0,0,1}, {1,1,0,0,1}},
        {"Line tank", 130,  8, 14.f,  1250, 54, {2,0,0,0}, {1,0,0,0,0}},
        {"Medic",      55,  4, 10.f,   470,  0, {}},
        {"Gunner bot", 85,  6,  7.f,   900, 55, {}},
        {"Minelayer", 195, 11, 12.f,  1350,  0, {2,0,0,0}, {1,0,0,0,0}},
        {"HQ crawler",1050,28,  5.f,  4200,  0, {2,0,0,0}, {1,1,0,0,0}},
        {"Flame bot",  90,  6,  9.f,   810, 24, {}},
        {"Laser bot", 110,  7,  8.f,   880, 62, {}},
        {"Bunker truck",230,12,10.f,  1750,  0, {2,0,0,0}},
        {"Grenadier",   40,  3, 10.f,   450, 50, {}},
        {"Atlas launcher",520,26,10.f, 3300,atlasRange,{2,0,0,1},{1,1,0,0,1}},
        {"Surveyor",   175,  9, 17.f,  1050,  0, {2,0,0,0}},
        {"Gatling boat",320,16,13.f,  1850, 72, {2,0,0,0}, {1,0,3,0,0,false,1}},
        {"Flak boat",  175, 10, 17.f,  1100, 78, {2,0,0,0}, {0,0,4,0,0,false,1}},
        {"Rotorcraft", 310,  9, 23.f,   670, 50, {}, {0,0,0,0,0,false,2}},
        {"Listener",  160,  8, 17.f,   930,  0, {2,0,0,0}},
        {"Resonator", 320, 18, 11.f,  1800, 68, {2,0,0,0}, {1,1,0,0,0}},
        {"Crucible",  350, 19, 10.f,  2050, 83, {2,0,0,1}, {1,1,0,0,1}},
        {"Tempest",   275, 14, 17.f,  1280, 57, {2,0,0,0}, {1,0,0,0,0}},
        {"Custom",     80,  6, 19.f,   820, 40, {2,0,0,0}}
    };
    static_assert(std::size(catalog)==int(Role::Custom)+1);
    return catalog[int(role)];
}
Blueprint spec(Design d) {
    if (!validDesign(d)) d={};
    if(d.platform) {
        // Both models of a family share a production line and movement rules.
        const bool ship=d.platform==1;
        auto bp=spec(ship?Role::Gunboat:Role::Helicopter);
        bp.design=d;
        if(d.drive) {
            bp.hp+=ship?750.f:390.f;
            bp.speed-=ship?4.f:5.f;
            bp.cost+=ship?85:130;
            bp.buildTime+=4;
        }
        if(d.left==1) {
            bp.range=ship?78.f:66.f;
            bp.cost+=ship?55:90;
            bp.buildTime+=3;
        } else if(d.left==2) {
            bp.range=ship?0.f:13.f;
            bp.cost+=ship?100:160;
            bp.buildTime+=3;
        }
        else if(ship && d.left>=3) {
            const bool rotary=d.left==3;
            bp.range=spec(rotary?Role::GatlingBoat:Role::FlakBoat).range;
            bp.cost+=rotary?75:15;
            bp.buildTime+=rotary?3:1;
            if(d.drive==int(rotary)) bp.name=spec(rotary?Role::GatlingBoat:Role::FlakBoat).name;
        }
        if(d.drive && d.left==(ship?1:2)) bp.name=ship?"Corvette":"Bomber";
        return bp;
    }
    constexpr int chassisCost[]{0,15,20,45,65,215,95};
    constexpr float speed[]{19,15,11,18,22,9,16}, armor[]{820,1000,1150,940,870,2700,1550};
    if(d.harvester) {
        auto type=spec(Role::Harvester);
        type.design=d;
        type.kit.drive=d.drive==2 ? d.hull : 2;
        type.cost+=chassisCost[d.drive]+40*d.hull;
        type.buildTime+=float((type.cost-180+14)/15);
        type.speed*=speed[d.drive]/speed[0]*(d.hull?.82f:1.f);
        type.hp+=armor[d.drive]-armor[0]+400*d.hull;
        return type;
    }
    const int lasers=d.left+d.right;
    const int cost=80+chassisCost[d.drive]+40*d.hull+20*lasers+roofCost[d.roof];
    const bool mortar=d.roof==1 || d.roof==4;
    titan::Loadout kit{baseDrive(d.drive)==2 ? d.hull : 2,d.left,d.right,mortar?1:0};
    const auto name=!factionPreset(d)?"Custom":d.drive==4?"Kestrel":d.drive==5?"Rampart":"Wayfarer";
    const float reach=d.roof==4?103.f:d.roof==3?107.f:mortar?94.f:sideReach(lasers);
    return {name,cost,float((cost+14)/15),speed[d.drive]*(d.hull?.78f:1.f),
            armor[d.drive]+400*d.hull,reach,kit,d};
}
Structure producer(Role role) {
    if (infantry(role)) return Structure::Barracks;
    if (role==Role::Helicopter || role==Role::Rotorcraft || role==Role::Bomber || role==Role::Carrier || role==Role::Dropship) return Structure::Helipad;
    if (role==Role::Gunboat || escort(role) || role==Role::Submarine || role==Role::LandingCraft) return Structure::Shipyard;
    return Structure::Factory;
}
float unitSize(const Unit& u) {
    if (infantry(u.role)) return 1.5f;
    if (mobility(u)==Mobility::Water) return 5.8f;
    if (air(u)) return 4.f;
    return unitRadius;
}
Vec3 centerOfUnit(const Unit& u) {
    float height = u.kit.drive==2 ? 5.84f : u.kit.drive==1 ? 8.55f : 8.86f;
    if (!isVehicle(u.role)) height = u.role==Role::Harvester ? 3.5f : 2.2f;
    if (specialistTank(u.role)) height=4.8f;
    if (u.role==Role::FlameTank) height=5.2f;
    if (u.role==Role::Crawler) height=4.8f;
    if (u.role==Role::Tank || u.role==Role::Minelayer) height=3.35f;
    if (u.role==Role::Bastion) height=4.2f;
    if (u.role==Role::Submarine) height=1.3f;
    if (u.role==Role::Harvester && u.design.drive==2) height=7.5f;
    if (u.role==Role::RepairTruck || u.role==Role::BunkerTruck) height=3.5f;
    return u.pos+up*(height*modelScale(u));
}

void Battle::deploy(Role role,int team,Vec3 position,Design d,std::string planName) {
    Unit& u=units.emplace_back();
    auto type=orderType(role,d);
    u.id=nextId++;
    u.team=team;
    u.role=escort(role)?Role::Gunboat:(role==Role::Bomber || role==Role::Rotorcraft)?Role::Helicopter:role;
    u.pos=surface(ground(),u,position);
    u.kit=type.kit;
    u.design=type.design;
    if(bomber(u)) u.bombs=magazine;
    u.planName=std::move(planName);
    u.range=type.range;
    u.speed=type.speed;
    u.hp=u.maxHp=type.hp;
    // The two line tank variants trade road speed for armor at the same price.
    if(role==Role::Tank && settings.doctrine[team]!=Doctrine::Standard) {
        const bool heavy=settings.doctrine[team]==Doctrine::Union;
        u.hp=u.maxHp=lineTankHealth(settings.doctrine[team]);
        u.speed=heavy?12.5f:16.f;
    }
    u.baseYaw=u.yaw=bases[team].z<0 ? tau*.5f : 0;
    u.gathering=role==Role::Harvester;
    u.elevation=u.kit.secondary ? .7f : 0.f;
    effects.push_back({Fx::Spawn,u.pos,u.pos,team,0,.8f,role,Structure::Count,u.design});
}

// A rescue Carrier can lift an APC with its squad still aboard.
template<class F> void visitUnitAndPassengers(const Unit& u,const F& visit) {
    visit(u);
    for(const auto& passenger:u.passengers)
        if(passenger.hp>0) visitUnitAndPassengers(passenger,visit);
}

int Battle::count(int team) const {
    int total=0;
    const auto tally=[&](const Unit& u) { if(u.team==team) ++total; };
    for(const auto& u:units) if(u.hp>0) visitUnitAndPassengers(u,tally);
    for(const auto& [id,crew]:garrisons)
        for(const auto& u:crew) if(u.hp>0) visitUnitAndPassengers(u,tally);
    return total;
}
template<class T> const T* lookup(const std::vector<T>& items,int id) {
    auto it=std::lower_bound(items.begin(),items.end(),id,[](const T& obj,int key){return obj.id<key;});
    return it!=items.end() && it->id==id && it->hp>0 ? &*it : nullptr;
}
const Unit* Battle::find(int id) const { return lookup(units,id); }
const Building* Battle::building(int id) const { return lookup(buildings,id); }

bool Battle::visible(Vec3 a,Vec3 b) const { return clearFire(a,b,-1,-1); }
bool Battle::clearFire(Vec3 a,Vec3 b,int source,int target) const {
    const size_t countStatic=obstacles.size()-buildings.size();
    // Reject distant lots and ridge sections before running the exact slab
    // intersection. Pad the bounds to retain grazing shots at map scale.
    const Vec3 mid=(a+b)*.5f;
    const float spanX=.5f*std::abs(a.x-b.x)+.001f,spanZ=.5f*std::abs(a.z-b.z)+.001f;
    const bool clear=obstacle_grid::clear(movementBins,a,b,[&](size_t i) {
        if(i>=size_t(slopeFirst) && i<size_t(slopeEnd)) return false;
        auto box=obstacles[i];
        if(i>=countStatic) {
            const auto& site=buildings[i-countStatic];
            if(site.id==source || site.id==target) return false;
            // Paved aprons obstruct navigation. Only solid walls stop shots.
            box={center(site),spec(site.type).half};
            if(site.type==Structure::WireWall) {
                box.half.y=1.3f;
                box.center.y=site.pos.y+box.half.y;
            }
        }
        if(std::abs(mid.x-box.center.x)>spanX+box.half.x ||
           std::abs(mid.z-box.center.z)>spanZ+box.half.z) return false;
        if(i<citySiteCount && (target==cityTargetBase+int(i) || source==cityTargetBase+int(i) ||
                              !coverActive(int(i)))) return false;
        return intersects(a,b,box,0);
    });
    if(!clear) return false;
    return terrainClear(ground(),a,b);
}
bool Battle::formation(std::vector<Unit*> squad,Vec3 dest,bool engage,Formation shape,March command) {
    if (squad.empty()) return false;
    const bool ships=std::any_of(squad.begin(),squad.end(),[](const Unit* u) {
        return mobility(*u)==Mobility::Water;
    });
    bool assigned=false;
    const int size = int(squad.size());
    const int columns=shape==Formation::Line?size:shape==Formation::Column?1:
        int(std::ceil(std::sqrt(float(size))));
    const int rows = (size+columns-1)/columns;
    // Orient queued formations from the end of the last leg, even when
    // the first leg has barely started.
    const auto from=[&](const Unit* u) {
        if(command==March::Queue && !u->pursuing) {
            for(auto it=u->orders.rbegin();it!=u->orders.rend();++it) if(it->target<0) return it->point;
            if(!u->path.empty()) return u->path.back();
        }
        return u->pos;
    };
    Vec3 origin{};
    for (const auto* u : squad) origin += from(u);
    Vec3 face = normalize(flat(dest-origin/float(size)),{0,0,-1});
    Vec3 side{-face.z,0,face.x};
    // Keep the leaders in front, then preserve left-to-right order within
    // each rank. Greedy assignment to the nearest vacant slot made units
    // swap sides on the way to a distant line. IDs break geometric ties.
    if(columns<size) std::sort(squad.begin(),squad.end(),[&](const Unit* a,const Unit* b) {
        const float x=dot(from(a),face),y=dot(from(b),face);
        return x==y?a->id<b->id:x>y;
    });
    for(int first=0;first<size;) {
        const int count=shape==Formation::Wedge?(first?2:1):columns;
        const int end=std::min(first+count,size);
        if(end>first+1) std::sort(squad.begin()+first,squad.begin()+end,[&](const Unit* a,const Unit* b) {
            const float x=dot(from(a),side),y=dot(from(b),side);
            return x==y?a->id<b->id:x<y;
        });
        first=end;
    }
    std::vector<Vec3> taken;
    taken.reserve(squad.size());
    for (int i=0; i<size; ++i) {
        const int row = i/columns, width = std::min(columns,size-row*columns);
        Vec3 offset=(i%columns-(width-1)*.5f)*side+((rows-1)*.5f-row)*face;
        if(shape==Formation::Wedge) {
            const int rank=(i+1)/2;
            offset=side*float(i%2?-rank:rank)+face*(float(size/2)*.5f-rank);
        }
        const Vec3 aim=dest+offset*(ships?13.f:11.f);
        Unit& u=*squad[i];
        // Share formation spacing across mixed drives, but solve each
        // destination and route with that vehicle's own shore clearance.
        const auto m=mobility(u);
        const Vec3 p=slot(aim,taken,m);
        if(command==March::Queue && !u.pursuing && (u.busy() || !u.orders.empty())) {
            if(u.orders.size()>=fieldOrderLimit || route(from(&u),p,m).empty()) continue;
            taken.push_back(p);
            u.orders.push_back({p,-1,engage});
            u.patrolling=false;
            assigned=true;
            continue;
        }
        auto path=route(repairExit(u),p,m);
        if(path.empty()) continue;
        if(command==March::Patrol && range(u.pos,p)<4) continue;
        // Reissuing the same move (including an AI refresh) is not
        // progress. Compare the active leg, never a later queued point.
        const bool repeat=!u.path.empty() && range(u.path.back(),p)<1.f &&
            u.attackMove==engage && u.patrolling==(command==March::Patrol) &&
            !u.pursuing && u.focus<0 && u.boarding<0 && u.crossing<0 && u.repairId<0 &&
            u.repairPad<0 && u.refitPad<0 && !u.recall && u.returnTarget<0 &&
            (u.role!=Role::Harvester || u.manualTravel);
        taken.push_back(p);
        assigned=true;
        cancelRepair(u);
        u.clearOrders();
        if(command==March::Patrol) {
            u.patrolling=true;
            u.patrolStart=u.pos;
            u.patrolEnd=p;
        }
        u.deploying=false;
        // Keep a live sidestep or bridge lane when its endpoints remain
        // valid. Otherwise use the new route without losing the stall clock.
        if(repeat && u.detourUntil>ticks && u.path.size()>1 &&
           traversable(u.pos,u.path.front(),m) && traversable(u.path[u.path.size()-2],p,m))
            u.path.back()=p;
        else {
            u.path=std::move(path);
            u.detourUntil=0;
        }
        if(!repeat) {
            u.detours=0;
            u.waypoint=u.pos;
            u.stalledAt=ticks;
        }
        abandonService(u);
        cancelRefit(u);
        cancelSortie(u);
        if (u.role==Role::Harvester) {
            u.gathering=true; u.manualTravel=true; u.retry=ticks;
            u.field=u.dock=-1;
            u.extraction=0;
        }
        u.focus = u.target = -1;
        u.attackMove = engage;
        u.nextScan = ticks;
    }
    return assigned;
}

void Battle::trainingRaid() {
    if(settings.mission!=trainingMission) return;
    std::vector<Unit*> squad;
    for(auto& u:units) if(u.team==1 && u.role==Role::Rifleman) squad.push_back(&u);
    formation(std::move(squad),slot(bases[0],{}),true);
}

const char* Battle::move(const std::vector<int>& ids,Vec3 dest,bool attackMove,Formation shape,March command) {
    if(winner>=0 || !std::isfinite(dest.x) || !std::isfinite(dest.z)) return "Invalid order";
    if(!attackMove && command==March::Replace) for(const auto& site:buildings)
        if(!site.team && site.type==Structure::Repair && range(site.pos,dest)<1 &&
           !queueRepair(ids,site.id)) return nullptr;
    // Hovercraft share the surface with tanks on land and ships at sea.
    // Only aircraft can take the same horizontal slot as a surface unit.
    std::array<std::vector<Unit*>,2> groups;
    const float depth=waterDepth(ground(),dest);
    const bool wet=depth>0;
    bool accepted=false,compatible=false;
    for(auto& u:units) if(selected(ids,u)) {
        if(command==March::Patrol && u.role==Role::Harvester) continue;
        const auto m=mobility(u);
        if((m==Mobility::Water && !wet) || (isLand(m) && wet && depth>bankLimit(arena,m))) continue;
        compatible=true;
        groups[m==Mobility::Air?1:0].push_back(&u);
    }
    if(!compatible) return command==March::Patrol?"Invalid order":wet?"Land route only":"Water route only";
    for(auto& group:groups) if(!group.empty() && formation(std::move(group),dest,attackMove || command==March::Patrol,shape,command))
        accepted=true;
    return accepted?nullptr:"No route";
}
void Battle::stop(const std::vector<int>& ids) {
    if (winner>=0) return;
    for (Unit& u : units) if (selected(ids,u)) stopUnit(u);
}
void Battle::stopUnit(Unit& u) {
    u.clearOrders();
    cancelRepair(u);
    u.path.clear();
    u.focus = u.target = -1;
    u.attackMove = false;
    abandonService(u);
    cancelRefit(u);
    cancelSortie(u);
    u.extraction=0;
    u.dock=-1;
    u.gathering=false;
    u.velocity = {};
}
bool Battle::attack(const std::vector<int>& ids,int target,bool append) {
    return attackFor(0,ids,target,append);
}
bool Battle::attackFor(int owner,const std::vector<int>& ids,int target,bool append) {
    const Unit* foe=find(target);
    const Building* base=building(target);
    if(winner>=0 || !((foe && !allied(owner,foe->team)) || (base && !allied(owner,base->team)) ||
                      cityHostile(owner,target))) return false;
    const auto* wild=animal(target);
    const Vec3 seen=foe?foe->pos:base?base->pos:wild?wild->pos:target>=streetTargetBase?
        street[target-streetTargetBase].prop.pos:titan::coverFor(ground())[target-cityTargetBase].center;
    if(foe ? !canSeeUnit(owner,*foe) : base ? !canSee(owner,seen) : !cityContact(owner,target)) return false;
    bool ordered=false;
    for(Unit& u:units) if(selected(ids,u,owner) && u.range>0 && (!foe || !air(*foe) || canAttackAir(u))) {
        if(u.role==Role::Tempest && !validArcTarget(foe,ticks)) continue;
        if(siegeVehicle(u.role) && (u.deploying || u.role==Role::AtlasLauncher)) {
            const float distance=base?distanceTo(u.pos,*base):range(u.pos,foe?seen:cityAim(target-cityTargetBase,u.pos));
            if(distance<(u.role==Role::AtlasLauncher?atlasMinimum:siegeMinimum) ||
               (u.deploying && distance>(u.role==Role::AtlasLauncher?atlasRange:siegeRange)+sensorBonus(u.team))) continue;
        }
        if(append && !u.pursuing && (u.busy() || !u.orders.empty())) {
            if(u.orders.size()>=fieldOrderLimit) continue;
            u.orders.push_back({seen,target,true});
            u.patrolling=false;
            ordered=true;
            continue;
        }
        if(u.stance==Stance::Hold && !u.deploying &&
           (base?distanceTo(u.pos,*base):range(u.pos,foe?seen:cityAim(target-cityTargetBase,u.pos)))>unitRange(u))
            continue;
        ordered=true;
        u.clearOrders();
        u.boarding=-1;
        cancelRepair(u);
        cancelRefit(u);
        u.path.clear();
        u.attackMove=false;
        if(bomber(u) && !u.bombs) {
            u.recall=true;
            u.returnTarget=target;
            u.lastContact=seen;
            u.focus=u.target=-1;
            continue;
        }
        cancelSortie(u);
        u.focus=u.target=target;
        u.nextPath=ticks;
    }
    return ordered;
}
bool Battle::harvest(const std::vector<int>& ids,Vec3 p) {
    if (winner>=0) return false;
    int index=-1;
    float best=1.e6f;
    for (int i=0;i<int(fields.size());++i) if (fields[i].amount>0 && range(fields[i].pos,p)<best) {
        index=i;
        best=range(fields[i].pos,p);
    }
    if (index<0) return false;
    bool ok=false;
    for (auto& u:units) if (selected(ids,u) && u.role==Role::Harvester) {
        u.clearOrders();
        cancelRepair(u);
        u.path.clear();
        u.field=index;
        u.dock=-1;
        u.returning=u.cargo==cargoCapacity;
        u.gathering=true;
        u.manualTravel=false;
        u.retry=ticks;
        u.extraction=0;
        ok=true;
    }
    return ok;
}
const char* Battle::canBuild(Structure type,Vec3 p,int team) const {
    return canPlace(type,p,team,false,-1);
}
const char* Battle::canPlace(Structure type,Vec3 p,int team,bool remote,int crawler) const {
    if (winner>=0) return "Game over";
    if (int(type)<0 || type>=Structure::Count || team<0 || team>=settings.players || defeated[team] ||
        !std::isfinite(p.x) || !std::isfinite(p.z)) return "Invalid order";
    if(type==Structure::FieldBunker && crawler<0) return "Invalid order";
    // A deployed vehicle already paid for its structure at the factory.
    // Remote wall extensions are still construction orders.
    if(crawler<0) {
        if(const auto* issue=techIssue(type,team)) return issue;
    }
    p=snapBuild(type,p);
    const auto& bp=spec(type);
    const float extent=.5f*buildCell*footprint(type);
    const Vec3 h{extent,bp.half.y,extent};
    if (crawler<0 && credits[team]<bp.cost) return "Insufficient credits";
    const auto limit=sectorLimit(settings.compact);
    if (std::abs(p.x)+h.x>limit-1 || std::abs(p.z)+h.z>limit-1) return "Outside map";
    if(!canSee(team,p)) return "Build near your base or a held drill";
    if(type==Structure::Shipyard) {
        if(std::abs(waterDepth(ground(),p))>5.1f) return "Place on the shoreline";
        const Vec3 f=forward(shipyardYaw(p)),side{-f.z,0,f.x};
        // Both outer corners of the back platform need solid ground and
        // both ends of the seaward face must be over water.
        for(float offset:{-6.f,0.f,6.f}) {
            if(waterDepth(ground(),p+side*offset-f*8)<-1.f &&
               waterDepth(ground(),p+side*offset+f*8)>1.f) continue;
            return "Place on the shoreline";
        }
        auto exit=launchPoint(p);
        if(!passable(exit,Mobility::Water)) return "Keep the launch channel clear";
        // A refusal must not give away an undetected submarine. The finished
        // yard holds its vessels until the channel is empty.
        for(const auto& u:units) if(!air(u) && canSeeUnit(team,u) && range(u.pos,exit)<5.8f+unitSize(u))
            return "Keep the launch channel clear";
    } else {
        // Check the whole footprint, including narrow cuts and curved banks.
        if(type==Structure::Refinery && !passable(p+Vec3{0,0,13.f}))
            return "Site blocked";
        const float reach=length(Vec3{h.x,0,h.z});
        if(waterDepth(ground(),p)>=-reach-2) {
            for(float x=-h.x;x<=h.x;x+=1) for(float z=-h.z;z<=h.z;z+=1)
                if(waterDepth(ground(),p+Vec3{x,0,z})>=-.5f) return "Build on land";
        }
    }
    auto overlap=[&](Vec3 center,Vec3 half,float gap) {
        return std::abs(center.x-p.x)<h.x+half.x+gap && std::abs(center.z-p.z)<h.z+half.z+gap;
    };
    bool nearby=remote;
    for (const auto& b:buildings) {
        if (b.team==team && !wallType(b.type) && b.type!=Structure::FieldBunker &&
            b.progress==1 && range(b.pos,p)<=buildRadius) nearby=true;
        const float other=.5f*buildCell*footprint(b.type);
        if (overlap(b.pos,{},other)) return "Site blocked";
        if (b.type==Structure::Refinery && overlap(unloadPoint(b),{},unitRadius)) return "Site blocked";
        if (type==Structure::Refinery && std::abs(b.pos.x-p.x)<other+unitRadius &&
            std::abs(b.pos.z-p.z-13.f)<other+unitRadius) return "Site blocked";
        if (b.type==Structure::Shipyard && overlap(launchPoint(b.pos),{},6.f))
            return "Keep the launch channel clear";
    }
    // A held drill gives a foothold for forward production on a long front.
    // Once built, a completed outpost can anchor the base on its own.
    if(!nearby && !bunker(type)) for(const auto& r:relays)
        if(r.owner==team && !r.contested && range(r.pos,p)<=buildRadius) nearby=true;
    if (!nearby) return bunker(type)?"Build near your base":"Build near your base or a held drill";
    for(int i=0;i<2;++i) if(works[i].active) {
        const auto lot=worksLot(works[i],i);
        if(overlap(lot.center,lot.half,1.f)) return "Site blocked";
    }
    for(int i=slopeFirst;i<slopeEnd;++i)
        if(overlap(obstacles[i].center,obstacles[i].half,1.f)) return "Site blocked";
    for (const auto& f:fields) if (f.amount && overlap(f.pos,{},buildCell*.5f)) return "Mineral field";
    for (const auto& r:relays) if (overlap(r.pos,{},5.f)) return "Drill site";
    if(titan::touchesCliff(ground(),p,h+Vec3{1,0,1})) return "Site blocked";
    const auto& plots=titan::coverFor(ground());
    if(titan::crossing::overlaps(plots,p,h+Vec3{1,0,1})) return "Site blocked";
    for (int i=0;i<citySiteCount;++i) if ((city[i].bridge || coverActive(i)) &&
        overlap(plots[i].center,plots[i].half,1.f)) return "Site blocked";
    for (const auto& u:units)
        if (u.id!=crawler && !air(u) && overlap(u.pos,{},std::max(unitRadius,unitSize(u))+.1f)) return "Site blocked";
    return nullptr;
}
void Battle::place(Structure type,int team,Vec3 p,bool complete) {
    p=snapBuild(type,p);
    Building& b=buildings.emplace_back();
    b.id=nextId++;
    b.team=b.builder=team;
    b.type=type;
    b.pos=onGround(ground(),p);
    b.maxHp=spec(type).hp;
    b.hp=complete ? b.maxHp : .2f*b.maxHp;
    b.progress=complete ? 1.f : 0.f;
    b.harvesterPending=!complete && type==Structure::Refinery;
    b.yaw=type==Structure::Shipyard?shipyardYaw(p):(bases[team].z<0?tau*.5f:0);
    b.pitch=batteryRestPitch(type);
    const auto lot=foundation(b);
    for(auto& s:street) if(std::abs(s.prop.pos.x-lot.center.x)<s.prop.half.x+lot.half.x &&
                            std::abs(s.prop.pos.z-lot.center.z)<s.prop.half.z+lot.half.z)
        s.hp=0; // A builder clears its own lot without an explosion.
}
bool Battle::build(Structure type,Vec3 p,int team) {
    if (canBuild(type,p,team)) return false;
    spend(team,spec(type).cost);
    place(type,team,p,false);
    buildGraph();
    return true;
}
const char* Battle::techIssue(Structure type,int team) const {
    if(type<Structure::HQ || type>=Structure::Count || team<0 || team>=settings.players ||
       defeated[team]) return "Invalid order";
    if(!online(*this,team,Structure::HQ)) return "Requires headquarters";
    if(!availableTo(settings.doctrine[team],type)) return "Other faction";
    if(factionSite(type)) {
        if(type!=factionBuilding(settings.doctrine[team])) return "Other faction";
        if(!online(*this,team,Structure::Factory)) return "Requires factory";
    }
    if(type==Structure::LaserTower && !online(*this,team,Structure::RelayPost)) return "Requires signal station";
    if(type==Structure::Tech || type==Structure::Missile || type==Structure::RotaryBattery ||
       type==Structure::CounterBattery) return needRadar(*this,team);
    if(type==Structure::Reactor || type==Structure::Jammer) return needTech(*this,team);
    return nullptr;
}

const char* Battle::partIssue(Design d,int team) const {
    if(!validDesign(d) || team<0 || team>=settings.players || defeated[team]) return "Invalid order";
    if(d.platform==1 && d.left!=0 && d.left!=2 && d.left!=navalWeapon(settings.doctrine[team])) return "Other faction";
    if(!d.platform && partFaction(d)>=0) {
        const auto side=settings.doctrine[team];
        if(partFaction(d)!=int(side)) return "Other faction";
        if(!online(*this,team,factionBuilding(side))) {
            if(side==Doctrine::Standard) return "Requires signal station";
            if(side==Doctrine::Union) return "Requires walker forge";
            return "Requires reclamation yard";
        }
    }
    if(d.platform) {
        if(d.left==2 || (d.platform==2 && d.drive)) return needTech(*this,team);
        if(d.left==1 || d.left==3 || d.drive) return needRadar(*this,team);
    } else {
        if(d.roof==2) return needTech(*this,team);
        if(d.roof==1 || (d.left && d.right)) return needRadar(*this,team);
    }
    return nullptr;
}

const char* Battle::techIssue(Role role,int team,Design design) const {
    if(role<Role::Brawler || role>Role::Custom || team<0 || team>=settings.players ||
       defeated[team]) return "Invalid order";
    if(role==Role::Harvester) design.harvester=true;
    if(!availableTo(settings.doctrine[team],role) && !(role==Role::Helicopter && design.platform==2)) return "Other faction";
    if(role==Role::Custom && (design.harvester || design.platform)) return "Invalid order";
    if(design.platform && (design.harvester ||
       (design.platform==1 && role!=Role::Gunboat && !escort(role)) ||
       (design.platform==2 && role!=Role::Helicopter && role!=Role::Rotorcraft && role!=Role::Bomber))) return "Invalid order";
    if(!validDesign(design)) return "Invalid order";
    if(role==Role::Crucible && !online(*this,team,factionBuilding(Doctrine::Union))) return "Requires walker forge";
    if(role==Role::Tempest && !online(*this,team,Structure::SalvageYard)) return "Requires reclamation yard";
    if(role==Role::Resonator && !online(*this,team,Structure::RelayPost)) return "Requires signal station";
    if(role==Role::Carrier && !online(*this,team,Structure::Repair)) return "Requires repair pad";
    if(counterTruck(role) && !online(*this,team,Structure::Radar)) return "Requires radar";
    if(role==Role::Strider || siegeVehicle(role)) {
        if(const auto* issue=needTech(*this,team)) return issue;
    }
    if(const auto* issue=partIssue(orderType(role,design).design,team)) return issue;
    const auto source=producer(role);
    if(online(*this,team,source)) return nullptr;
    switch(source) {
    case Structure::Barracks: return "Requires barracks";
    case Structure::Shipyard: return "Requires shipyard";
    case Structure::Helipad: return "Requires helipad";
    default: return "Requires factory";
    }
}

int Battle::orderCount(Role role,int team,bool saved) const {
    // All named plans share the Designs tab, even across different production buildings.
    const bool stock=!saved;
    int count=0;
    for(const auto& site:buildings) {
        if(site.team!=team || (stock && site.type!=producer(role))) continue;
        for(const auto& job:site.queue) if(job.planName.empty()==stock) ++count;
    }
    return count;
}

const char* Battle::canProduce(Role role,int team,Design design,std::string_view planName) const {
    if(winner>=0) return "Game over";
    if(const auto* issue=techIssue(role,team,design)) return issue;
    if(orderCount(role,team,!planName.empty())>=orderLimit) return "Order limit reached";
    return credits[team]>=orderType(role,design).cost?nullptr:"Insufficient credits";
}
bool Battle::produce(Role role,int team,Design design,std::string planName) {
    if (canProduce(role,team,design,planName)) return false;
    Building* factory=nullptr;
    for (auto& b:buildings) if (b.team==team && b.type==producer(role) && b.hp>0 && b.progress==1 && !b.disabled) {
        if (!factory || b.queue.size()<factory->queue.size()) factory=&b;
    }
    const auto type=orderType(role,design);
    spend(team,type.cost);
    factory->queue.push_back({role,type.design,0,std::move(planName),nextOrder++,type.cost});
    refresh();
    return true;
}
bool Battle::cancel(int id) {
    if (winner>=0) return false;
    for (auto& b:buildings) if (!b.team && b.id==id && !b.queue.empty()) {
        const auto& job=b.queue.back();
        spend(0,-job.paid);
        b.queue.pop_back();
        refresh();
        return true;
    }
    return false;
}

float Battle::buildProgress(int team) const {
    for (const auto& b:buildings) if (b.team==team && !b.queue.empty()) return b.queue.front().progress;
    return 0.f;
}

void Battle::refresh() {
    power={};
    demand={};
    radar={};
    capacity.fill(3000);
    balanceLines();
    for (auto& jobs:queue) jobs.clear();
    std::array<int,maxPlayers> homePriority{};
    for (const auto& b:buildings) {
        const int t=b.team;
        // Home and the AI's local construction search follow the oldest
        // remaining base until a replacement headquarters is commissioned.
        if(victoryTarget(b,settings.victory)) {
            const int priority=b.progress<1?1:b.type==Structure::HQ?3:2;
            if(priority>homePriority[t]) {
                homePriority[t]=priority;
                bases[t]=b.pos;
            }
        }
        if(b.progress<1) continue;
        for (const auto& job:b.queue) queue[t].push_back(job.role);
        if (b.disabled) {
            if(b.type==Structure::Factory && settings.doctrine[t]==Doctrine::Union)
                power[t]+=45;
            continue;
        }
        const int net=spec(b.type).power;
        if (net>0) power[t]+=net;
        else demand[t]-=net;
        if (b.type==Structure::Silo) capacity[t]+=2500;
        if (b.type==Structure::Radar) radar[t]=true;
    }
    for (int t=0;t<settings.players;++t) if (lowPower(t)) radar[t]=false;
}

const char* Battle::setRally(int id,Vec3 point) {
    if(winner>=0 || defeated[0]) return "Game over";
    const auto* site=building(id);
    if(!site || site->team || autoplay[0] || !canRally(*site) ||
       !std::isfinite(point.x) || !std::isfinite(point.z)) return "Invalid order";
    // Factory flags must accept tracked vehicles as well as amphibious ones.
    // The Refinery uses its flag for the included wheeled Harvester.
    const auto mode=site->type==Structure::Shipyard?Mobility::Water:
                    site->type==Structure::Helipad?Mobility::Air:Mobility::Land;
    const auto edge=sectorLimit(settings.compact)-unitRadius;
    if(std::abs(point.x)>edge || std::abs(point.z)>edge) return "Outside map";
    if(mode==Mobility::Water && waterDepth(ground(),point)<=0) return "Water route only";
    if(mode==Mobility::Land && waterDepth(ground(),point)>0) return "Land route only";
    if(!passable(point,mode)) return "Site blocked";
    const auto start=mode==Mobility::Water?launchPoint(site->pos):slot(productionExit(*site),{},mode);
    if(mode==Mobility::Water && range(start,point)<12.f) return "Keep the launch channel clear";
    if(route(start,point,mode).empty()) return "No route";
    if(site->type==Structure::Refinery && route(unloadPoint(*site),point,mode).empty()) return "No route";
    auto& owner=buildings[site-buildings.data()];
    owner.rally=onGround(ground(),point);
    owner.rallySet=true;
    owner.rallyBlocked=false;
    return nullptr;
}

bool Battle::clearRally(int id) {
    const auto* site=building(id);
    if(winner>=0 || defeated[0] || autoplay[0] || !site || site->team ||
       !canRally(*site) || !site->rallySet) return false;
    auto& owner=buildings[site-buildings.data()];
    owner.rallySet=owner.rallyBlocked=false;
    owner.rally={};
    return true;
}

bool Battle::dispatchToRally(Building& site,Unit& u) {
    if(!site.rallySet) return false;
    const auto mode=mobility(u);
    // Read the launching site's current flag, even for a job transferred
    // to an idle line. Reserve space around it for consecutive arrivals.
    std::vector<Vec3> taken;
    for(const auto& v:units) {
        if(v.id==u.id || !allied(u.team,v.team) || air(u)!=air(v)) continue;
        const auto dest=v.path.empty()?v.pos:v.path.back();
        if(range(dest,site.rally)<48.f) taken.push_back(dest);
    }
    if(mode==Mobility::Water) taken.push_back(launchPoint(site.pos));
    const auto dest=slot(site.rally,taken,mode);
    // A new blockade must not send a unit to a remote substitute or
    // silently cancel a completed order. Fall back to the usual exit.
    if(range(dest,site.rally)<=32.f) u.path=route(u.pos,dest,mode);
    if(u.path.empty() && passable(site.rally,mode)) u.path=route(u.pos,site.rally,mode);
    site.rallyBlocked=u.path.empty();
    if(site.rallyBlocked) return false;
    if(u.role==Role::Harvester) u.manualTravel=true;
    return true;
}

bool Battle::launch(Building& b,Job& job) {
    if(job.role==Role::Carrier) {
        ++reserveCarriers[b.team];
        return true;
    }
    const bool boat=b.type==Structure::Shipyard;
    Vec3 dest{};
    if(boat) {
        dest=launchPoint(b.pos);
        if(!passable(dest,Mobility::Water)) return false;
        for(const auto& u:units)
            if(!air(u) && range(dest,u.pos)<5.8f+unitSize(u)) return false;
    } else {
        std::vector<Vec3> taken;
        for(const auto& u:units) if(air(u)==(b.type==Structure::Helipad)) taken.push_back(u.pos);
        const auto m=b.type==Structure::Helipad?Mobility::Air:
            (job.role==Role::Custom || job.role==Role::Harvester) && job.design.drive==3?Mobility::Hover:Mobility::Land;
        if(b.type==Structure::Factory) {
            if(!launchSlot(productionExit(b),taken,m,dest)) return false;
        } else {
            dest=slot(productionExit(b),taken,m);
            if(!passable(dest,m)) return false;
        }
    }
    deploy(job.role,b.team,dest,job.design,std::move(job.planName));
    auto& u=units.back();
    if(boat) u.baseYaw=u.yaw=b.yaw;
    if(dispatchToRally(b,u)) return true;
    if(b.type==Structure::Factory && u.role!=Role::Harvester && !counterTruck(u.role) &&
       (b.queue.size()>1 || range(dest,productionExit(b))>1.f)) {
        // Keep the doorway open for this batch. Move only the vehicle that
        // just rolled out, leaving previous orders and parked guards alone.
        const auto exit=productionExit(b);
        const auto mode=mobility(u);
        const auto free=[&](Vec3 p) {
            for(const auto& site:buildings)
                if(site.type==Structure::Factory && allied(site.team,b.team) &&
                   range(productionExit(site),p)<18.f) return false;
            for(const auto& v:units) {
                if(v.id==u.id || air(v) || !allied(u.team,v.team)) continue;
                if(range(v.pos,p)<10.f || (!v.path.empty() && range(v.path.back(),p)<10.f)) return false;
            }
            return true;
        };
        // A short, straight run into the yard. Never route around a wall
        // into another block just to make space at the gate.
        for(int ring=2;ring<=5;++ring) for(int i=0;i<=4*ring;++i) {
            const int column=(i%2?-1:1)*((i+1)/2);
            const auto p=exit+forward(b.yaw+column*tau/(8*ring))*(11.f*ring);
            if(!traversable(dest,p,mode) || !free(p)) continue;
            u.path={surface(ground(),u,p)};
            return true;
        }
    }
    if(boat) {
        for(float turnBy:{0.f,1.57f,-1.57f,.78f,-.78f}) {
            Vec3 beyond=dest+forward(b.yaw+turnBy)*13.f;
            if(traversable(dest,beyond,Mobility::Water)) {u.path={beyond}; break;}
        }
    }
    return true;
}

void Battle::positionSensor(Unit& u) {
    // Stay mobile in a factory launch lane, even if the first route is blocked.
    for(const auto& site:buildings) {
        if(site.team!=u.team || site.type!=Structure::Factory || site.hp<=0) continue;
        const auto exit=productionExit(site);
        if(range(exit,u.pos)>=18.f) continue;
        u.deploying=false;
        if(ticks<u.retry) return;
        u.retry=ticks+tickRate;
        for(float angle:{0.f,1.57f,-1.57f,.78f,-.78f}) {
            const auto dest=slot(exit+forward(site.yaw+angle)*30.f,{});
            if(range(dest,exit)<20.f) continue;
            u.path=route(u.pos,dest);
            if(!u.path.empty()) return;
        }
        return;
    }
    u.deploying=true;
}

void Battle::economy() {
    bool changed=false;
    for (auto& b:buildings) {
        const auto t=b.team;
        const bool offline=lowPower(t);
        b.recoil=std::max(0.f,b.recoil-3.f*dt);
        if (b.progress<1) {
            if(techIssue(b.type,t)) continue;
            const float previous=b.progress;
            b.progress+=dt/spec(b.type).buildTime;
            if (b.progress>.99998f) { b.progress=1; b.completedAt=ticks; ++stats[t].built; changed=true; }
            b.hp=std::min(b.maxHp,b.hp+.8f*b.maxHp*(b.progress-previous));
            // Avoid offering to consume an engineer on rounding error alone.
            if (b.progress==1.f && b.maxHp-b.hp<.5f) b.hp=b.maxHp;
            continue;
        }
        // Civil repair spends up to five credits every six ticks. Keep
        // an unfunded order pending until the next mineral delivery.
        if (b.repairing && ticks%6==0) {
            const int bill=std::min({5,credits[t],int(std::ceil((b.maxHp-b.hp)*.5f))});
            spend(t,bill);
            b.hp=std::min(b.maxHp,b.hp+2*bill);
            if (b.hp>=b.maxHp) b.repairing=false;
        }
        if (b.disabled) continue;
        if (!b.queue.empty()) {
            auto& job=b.queue.front();
            // A paid job waits on its own producer until the prerequisite is restored.
            if(techIssue(job.role,t,job.design)) continue;
            const auto bp=orderType(job.role,job.design);
            job.progress+=(offline?backupRate:1.f)*dt/bp.buildTime;
            if (job.progress>.99998f) {
                job.progress=1.f;
                if(!launch(b,job)) continue;
                b.queue.pop_front();
                changed=true;
            }
        }
        if (spec(b.type).range>0) guard(b);
    }
    if (changed) refresh();
}

int Battle::firstRaid(int team) const {
    const auto tactic=settings.tactic[team];
    const auto level=settings.difficulty[team];
    if(level==Difficulty::Easy)
        return (tactic==Tactic::Rush?240:tactic==Tactic::Fortress?420:tactic==Tactic::Economy?360:300)*tickRate;
    const int base=tactic==Tactic::Rush?18:tactic==Tactic::Fortress?180:tactic==Tactic::Economy?120:75;
    return (base+(level==Difficulty::Normal?35:level==Difficulty::VeryHard?-10:0))*tickRate;
}

namespace {
constexpr int decisionTicks(Difficulty level) {
    constexpr int seconds[]{8,4,2,1};
    static_assert(std::size(seconds)==int(Difficulty::Count));
    return seconds[int(level)]*tickRate;
}

// Negative lanes survive a save or a handover. Non-negative lanes still
// identify drill assignments. Waiting and outbound transports must never
// be mistaken for an inherited convoy waiting for its ramp to open.
constexpr int scoutLane=-5, flankLane=-6, loadingLane=-7, landingLane=-8;

struct Contacts {
    int aircraft{}, infantry{}, armour{}, batteries{}, ships{};
    bool flak{}, indirect{};

    Role response(Role fallback,Doctrine doctrine,int escorts,int guns) const {
        if(aircraft>=2 && escorts<2*aircraft)
            return doctrine==Doctrine::Caravan?Role::Flanker:Role::Rocketeer;
        if(infantry>=3 && infantry>armour)
            return doctrine==Doctrine::Caravan?Role::FlameBot:Role::FlameTank;
        if((batteries>=2 || armour>=3 || ships>=2) && guns<1+(batteries+armour+ships)/3)
            return Role::Artillery;
        if(indirect && !batteries) return doctrine==Doctrine::Union?Role::Tank:Role::Flanker;
        return fallback;
    }
};

// The grid is public terrain. The only history consulted is the same
// explored mask the player sees. Revisit old ground on every third sweep
// so a relocated HQ in a previously scouted sector can still be found.
Vec3 searchSector(const Battle& b,int team,Vec3 from,int wave) {
    const float limit=sectorLimit(b.settings.compact);
    const int side=int(std::ceil(limit/60.f));
    const int count=side*side;
    const float width=2*limit/side;
    Vec3 goal=from;
    float best=1.e6f;
    for(int n=0;n<count;++n) {
        const int index=(wave*37+team*19+n)%count;
        const Vec3 point{(index%side+.5f)*width-limit,0,(index/side+.5f)*width-limit};
        if(b.canSee(team,point) || waterDepth(b.ground(),point)>0.f) continue;
        float cost=float(n);
        if(wave%3) cost+=range(from,point)*.4f+(b.explored(team,point)?800.f:0.f);
        if(cost<best) {goal=point;best=cost;}
    }
    return goal;
}

// Touching foundations form a wall. Leave one open cell around each site so
// that a computer base never seals a factory door or traps its own patrol.
bool clearLane(const std::vector<Building>& sites,Structure type,Vec3 p) {
    p=snapBuild(type,p);
    return std::none_of(sites.begin(),sites.end(),[&](const Building& b) {
        const float gap=.5f*buildCell*(footprint(type)+footprint(b.type))+buildCell-.5f;
        return std::abs(b.pos.x-p.x)<gap && std::abs(b.pos.z-p.z)<gap;
    });
}
// The strip in front of a production bay has to stay open even on a plot
// too cramped for lanes on every side.
bool clearDoors(const std::vector<Building>& sites,Structure type,Vec3 p) {
    p=snapBuild(type,p);
    const float half=.5f*buildCell*footprint(type)+unitRadius;
    return std::none_of(sites.begin(),sites.end(),[&](const Building& b) {
        if(b.type!=Structure::Factory && b.type!=Structure::Barracks) return false;
        const Vec3 door=productionExit(b);
        const Vec3 yard=door+(door-b.pos)*.45f;
        return std::abs(yard.x-p.x)<half+4 && std::abs(yard.z-p.z)<half+8;
    });
}
// Nearest cell first, with a stable tie break for lockstep matches.
const std::vector<Vec3>& plotOffsets() {
    static const auto offsets=[] {
        constexpr int reach=11;
        std::vector<Vec3> cells;
        for(int z=-reach;z<=reach;++z) for(int x=-reach;x<=reach;++x)
            if(x*x+z*z<=reach*reach) cells.push_back({x*buildCell,0,z*buildCell});
        std::stable_sort(cells.begin(),cells.end(),[](Vec3 a,Vec3 b){return lengthSq(a)<lengthSq(b);});
        return cells;
    }();
    return offsets;
}
} // namespace

// Work outwards over the same lattice as the player's placement cursor.
bool Battle::erect(Structure type,int team,Vec3 wanted) {
    if(techIssue(type,team)) return false;
    const Vec3 origin=snapBuild(type,wanted);
    for(const bool roomy:{true,false}) for(const auto offset:plotOffsets()) {
        const Vec3 p=origin+offset;
        if(!(roomy?clearLane(buildings,type,p):clearDoors(buildings,type,p))) continue;
        if(build(type,p,team)) return true;
    }
    return false;
}

// A committed crawler may be in production, on the road or slung under a Carrier.
// Derive this from the live roster so losing a vehicle or a factory permits a retry.
bool Battle::recoverHQ(int team) {
    bool inService=false;
    for(auto& u:units) {
        if(u.team!=team || u.hp<=0) continue;
        if(u.role==Role::Carrier && !u.passengers.empty() && u.passengers.front().role==Role::Crawler)
            inService=true;
        if(u.role!=Role::Crawler) continue;
        if(u.onPad || u.leavingPad || u.repairPad>=0 || u.refitPad>=0) {
            inService=true;
            continue;
        }
        // Never teleport to the plot or block the exit of the surviving factory.
        const auto origin=snapBuild(Structure::HQ,u.pos);
        for(bool roomy:{true,false}) for(const auto offset:plotOffsets()) {
            const auto p=origin+offset;
            if(!clearDoors(buildings,Structure::HQ,p) ||
               (roomy && !clearLane(buildings,Structure::HQ,p)) ||
               canPlace(Structure::HQ,p,team,true,u.id)) continue;
            if(offset.x==0 && offset.z==0) {
                deployVehicleFor(team,u.id);
                return true; // Deployment removes the unit.
            }
            if((!u.path.empty() && range(u.path.back(),p)<1.f) || formation({&u},p,false)) return true;
        }
        return true; // The site may clear before the next decision.
    }
    if(inService) return true;
    const auto& jobs=queue[team];
    if(std::find(jobs.begin(),jobs.end(),Role::Crawler)==jobs.end() && !produce(Role::Crawler,team))
        return false;
    // A previous order may be waiting indefinitely for a lost technology.
    // Keep its payment and progress intact while the crawler goes first.
    for(auto& b:buildings) if(b.team==team && b.type==Structure::Factory) {
        auto it=std::find_if(b.queue.begin(),b.queue.end(),[](const Job& j){return j.role==Role::Crawler;});
        if(it==b.queue.end()) continue;
        if(it!=b.queue.begin()) {
            std::rotate(b.queue.begin(),it,it+1);
            refresh();
        }
        break;
    }
    return true;
}

void Battle::think(int team) {
    // A landing uses the normal ramp and free-space checks. unloadFor
    // merges passengers back into units, so keep IDs only across this call.
    std::vector<int> loaded, landed;
    for(const auto& u:units) if(u.team==team && transportCapacity(u.role) &&
        !u.passengers.empty() && u.path.empty() && u.lane!=loadingLane) {
        loaded.push_back(u.id);
        if(u.lane==landingLane)
            for(const auto& soldier:u.passengers) landed.push_back(soldier.id);
    }
    if(!loaded.empty()) unloadFor(team,loaded);
    redeployGarrisons(team);
    // All styles spend mined credits, observe the same fog, and use the same
    // weapons. Difficulty changes reaction time, support and order planning.
    const auto tactic=settings.tactic[team];
    const bool turtle=tactic==Tactic::Fortress;
    const bool economyFirst=tactic==Tactic::Economy;
    const bool rush=tactic==Tactic::Rush;
    const auto level=settings.difficulty[team];
    const bool normal=level==Difficulty::Normal;
    const bool veryHard=level==Difficulty::VeryHard;
    const auto buildup=time-(normal?7.f:0.f);
    const auto& orders=queue[team];
    int trucks=int(std::count(orders.begin(),orders.end(),Role::Harvester));
    for (const auto& u:units) if (u.team==team && (u.role==Role::Harvester ||
        (u.role==Role::Carrier && !u.passengers.empty() && u.passengers.front().role==Role::Harvester))) ++trucks;
    for (const auto& b:buildings) if (b.team==team && b.harvesterPending) ++trucks;
    // A human may have left production and unloading suspended before
    // handing over command. The AI balances demand by building generators.
    const auto restartLoad=[&](Structure type) {
        // A disabled Union factory also stops supplying its backup power.
        return -spec(type).power+(type==Structure::Factory && settings.doctrine[team]==Doctrine::Union?45:0);
    };
    bool restored=false;
    int spare=power[team]-demand[team];
    for (auto& site:buildings) if (site.team==team && site.disabled) {
        const int load=restartLoad(site.type);
        if(site.builder<0 && spare<load) continue;
        spare-=load;
        site.disabled=false;
        restored=true;
    }
    if (restored) refresh();
    auto has=[&](Structure target) {
        return std::any_of(buildings.begin(),buildings.end(),[&](const Building& b){
            return b.team==team && b.type==target;
        });
    };
    bool canConstruct=!techIssue(Structure::HQ,team);
    bool savingForHQ=false;
    if(!canConstruct) {
        const bool committed=recoverHQ(team);
        canConstruct=!techIssue(Structure::HQ,team);
        if(!canConstruct && committed) {
            // Keep enough to restart mining once the crawler unfolds.
            savingForHQ=!has(Structure::Refinery);
        } else if(!committed && online(*this,team,Structure::Factory)) {
            // With no remaining income, spend stranded funds on the defense.
            savingForHQ=online(*this,team,Structure::Refinery) ||
                std::any_of(relays.begin(),relays.end(),[&](const Relay& r){return r.owner==team;});
        }
    }
    // Reserve the paved flanks before the starting patrol marches across
    // them. All three are normal, paid construction sites. The foundry on
    // the seaward side extends a coastal commander's reach to a shipyard.
    const float shore=titan::coasts[int(arena)].side;
    const auto home=bases[team];
    const bool easy=level==Difficulty::Easy;
    // Higher levels also search alternate plots in the development pass below.
    const auto atHome=[&](Structure type,Vec3 offset) {
        if(!canConstruct || credits[team]<spec(type).cost) return false;
        return build(type,home+offset,team) || (easy && erect(type,team,home));
    };
    const Vec3 factoryPlot{40*shore,0,0};
    if(!has(Structure::Refinery) && atHome(Structure::Refinery,{-40*shore,0,0})) ++trucks;
    if(trucks && has(Structure::Refinery) && !has(Structure::Power) && !has(Structure::Reactor))
        atHome(Structure::Power,{5*shore,0,home.z<0?-35.f:35.f});
    if(trucks && has(Structure::Refinery) && (has(Structure::Power) || has(Structure::Reactor)) &&
       !has(Structure::Factory)) atHome(Structure::Factory,factoryPlot);
    // Only the starting coordinates are public. A focused attack on a
    // building requires scouting it first.
    int victim=-1;
    Vec3 objective{};
    for(int p=0;p<settings.players;++p) if(!allied(team,p) && !defeated[p]) {
        const auto location=startingPoint(p);
        if(victim<0 || range(home,location)<range(home,objective)) {
            victim=p;
            objective=location;
        }
    }
    if(easy) {
        // Leave the drills open for exploration. At home the same paid
        // opening supports a small guard and a single mining truck.
        if(!trucks && has(Structure::Refinery)) {
            if(has(Structure::Factory)) {
                if(produce(Role::Harvester,team)) ++trucks;
            } else {
                // A new Refinery includes its own truck. Use it when the
                // reserve cannot cover both a Factory and its first order.
                const int restart=spec(Structure::Factory).cost+spec(Role::Harvester).cost;
                if((credits[team]<restart || !atHome(Structure::Factory,factoryPlot)) &&
                   credits[team]>=spec(Structure::Refinery).cost)
                    erect(Structure::Refinery,team,home);
            }
        }
        if(trucks && time>=48 && !has(Structure::Barracks))
            erect(Structure::Barracks,team,home);
        if(trucks && economyFirst && time>=80 && !has(Structure::Silo)) erect(Structure::Silo,team,home);
        if(trucks && turtle && time>=120 && !has(Structure::Turret))
            erect(Structure::Turret,team,home+Vec3{0,0,home.z<0?40.f:-40.f});
        // One reinforcement opportunity every six decisions, including
        // staggered decision ticks in larger matches.
        if(!savingForHQ && trucks && orders.empty() && time>=96 && (ticks/decisionTicks(level))%6==0) {
            const auto fighters=std::count_if(units.begin(),units.end(),[&](const Unit& u){
                return u.team==team && u.range>0;
            });
            const Role recruits[]{Role::Rifleman,heavyInfantry(settings.doctrine[team]),Role::Tank};
            if(fighters<6 && produce(recruits[productionCycle[team]%std::size(recruits)],team))
                ++productionCycle[team];
        }
        if(victim>=0 && ticks>=nextRaid[team]) {
            nextRaid[team]=ticks+120*tickRate;
            // Send at most one foot soldier and one tank per wave.
            for(bool foot:{true,false}) for(auto& u:units) {
                if(u.team!=team || u.range<=0 || u.lane==-2 || !u.path.empty() || u.target>=0 ||
                   u.repairPad>=0 || u.refitPad>=0 || !(foot?infantry(u.role):u.role==Role::Tank)) continue;
                if(formation({&u},objective,true)) {u.lane=-2;break;}
            }
        }
        return;
    }
    // Prioritize restarting extraction before spending the last credits
    // on reinforcements. A queued or included truck already counts above.
    // A Union rush keeps the first ground raid but funds the heavy escort
    // on the regular schedule. Other rushes defer extraction and shipbuilding.
    const bool landRush=rush && settings.doctrine[team]!=Doctrine::Union;
    const int targetTrucks=economyFirst ? 3 : buildup>=(landRush?48:turtle?32:12) ? 2 : 1;
    const bool rebuild=!has(Structure::Refinery) || !has(Structure::Factory);
    if(!rebuild && (!savingForHQ || !trucks) && trucks<targetTrucks && produce(Role::Harvester,team)) ++trucks;
    bool saving=savingForHQ || (!rebuild && trucks<targetTrucks && online(*this,team,Structure::Factory));
    // Keep the first truck affordable while a replacement Factory goes up.
    // An unfinished line must not freeze unrelated projects with money to spare.
    const int truckReserve=!trucks && !rebuild ? spec(Role::Harvester).cost : 0;
    // Surviving producers can still reinforce the army when rebuilding is impossible.
    const bool canReinforce=!canConstruct || (!rebuild && trucks);
    const std::size_t queueDepth=normal?1:veryHard?3:2;
    // Answer a visible gunship or bomber over the base with the two nearest
    // local missile teams. Do not recall the entire assault column.
    constexpr float airPerimeter=120.f;
    Contacts seen;
    int escorts=0,guns=0;
    const Unit* raider=nullptr;
    float nearest=airPerimeter;
    for(const auto& u:units) {
        if(u.team==team && u.repairPad<0 && u.refitPad<0) {
            if(canAttackAir(u)) ++escorts;
            if(u.kit.secondary) ++guns;
        }
        if(allied(team,u.team) || !canSeeUnit(team,u) || u.range<=0) continue;
        if(!air(u)) {
            if(u.kit.secondary) seen.indirect=true;
            if(infantry(u.role)) ++seen.infantry;
            else if(mobility(u)==Mobility::Water) ++seen.ships;
            else ++seen.armour;
            continue;
        }
        ++seen.aircraft;
        const float gap=range(home,u.pos);
        if(gap<nearest) {nearest=gap;raider=&u;}
    }
    for(const auto& b:buildings) {
        if(allied(team,b.team) || !canSee(team,b.pos) || b.hp<=0 || b.progress<1 || b.disabled ||
           lowPower(b.team)) continue;
        if(spec(b.type).range>0) ++seen.batteries;
        if(antiAir(b.type)) seen.flak=true;
    }
    const Unit* lead=nullptr;
    const Unit* wing=nullptr;
    if(raider) {
        for(const auto& u:units) {
            if(u.team!=team || !canAttackAir(u) || (u.role!=Role::Rocketeer && !isVehicle(u.role)) ||
               u.boarding>=0 || u.repairPad>=0 || u.refitPad>=0 || range(u.pos,home)>airPerimeter) continue;
            const float distance=range(u.pos,raider->pos);
            if(!lead || distance<range(lead->pos,raider->pos)) {
                wing=lead;
                lead=&u;
            } else if(!wing || distance<range(wing->pos,raider->pos)) wing=&u;
        }
        // A base without a screen can train a Rocketeer or a rocket-equipped
        // combat vehicle. Keep existing paid orders and the mining reserve.
        if(!lead && !saving && canReinforce && orders.size()<queueDepth &&
           std::none_of(orders.begin(),orders.end(),[](Role r){
               return r==Role::Rocketeer || r==Role::Flanker || r==Role::Marksman || r==Role::Brawler;
           })) {
            if(!produce(Role::Rocketeer,team) && !produce(Role::Marksman,team)) produce(Role::Flanker,team);
        }
    }
    // Let a coastal commander save for a real berth instead of spending
    // every partial ore delivery on another cheap infantry order.
    const bool waterfront=canConstruct && std::any_of(buildings.begin(),buildings.end(),[&](const Building& site){
        return site.team==team && site.progress==1 && !wallType(site.type) &&
               waterDepth(ground(),site.pos)>=-buildRadius-6.f;
    });
    if(!saving && !rebuild && trucks && waterfront && !has(Structure::Shipyard) &&
       buildup>=(landRush?55:turtle?42:economyFirst?46:12)) {
        if(credits[team]<spec(Structure::Shipyard).cost) saving=true;
        else {
            const auto sites=berths(team);
            const auto open=std::find_if(sites.begin(),sites.end(),[&](Vec3 p){
                return clearLane(buildings,Structure::Shipyard,p);
            });
            if(!sites.empty()) build(Structure::Shipyard,open==sites.end()?sites.front():*open,team);
        }
    }
    if(!saving && canReinforce && online(*this,team,Structure::Shipyard) &&
       std::none_of(orders.begin(),orders.end(),[](Role r){return producer(r)==Structure::Shipyard;}) &&
       std::none_of(units.begin(),units.end(),[&](const Unit& u){return u.team==team && u.role==Role::Gunboat;})) {
        // Prefer a heavy flak deck for contested coasts once Radar and funds allow it.
        constexpr Design heavyDeck{1,0,4,0,0,false,1};
        const bool heavyFlak=settings.doctrine[team]==Doctrine::Caravan && produce(Role::Gunboat,team,heavyDeck);
        if(!heavyFlak && !produce(escortFor(settings.doctrine[team]),team) && !produce(Role::Gunboat,team)) saving=true;
    }
    if(!savingForHQ && veryHard && trucks && credits[team]>=350) {
        for(auto& site:buildings) {
            if(site.team!=team || site.progress<1 || site.hp>=site.maxHp*.72f) continue;
            site.repairing=true;
            break;
        }
    }
    if (canConstruct && !saving && credits[team]>=100) {
        // Plan against the net supply after current construction finishes.
        // Gameplay still uses actual power until the generators come online.
        int reserve=power[team]-demand[team];
        for (const auto& b:buildings) if(b.team==team) {
            if(b.progress<1) reserve+=spec(b.type).power;
            // Budget for captured production lines currently waiting for power.
            else if(b.builder<0 && b.disabled) reserve-=restartLoad(b.type);
        }
        const auto battery=defenseFor(settings.doctrine[team]);
        Structure order=Structure::Count;
        // After a raid a blocked factory plot must not strand the AI
        // waiting for an order it cannot place. A second refinery also
        // replaces a lost truck if the factory itself is gone.
        if (!has(Structure::Refinery) || (!trucks && !has(Structure::Factory))) order=Structure::Refinery;
        else if (reserve<15) order=credits[team]>=spec(Structure::Reactor).cost &&
            !techIssue(Structure::Reactor,team)?Structure::Reactor:Structure::Power;
        else if (!has(Structure::Factory)) order=Structure::Factory;
        else if (turtle && !has(Structure::Turret)) order=Structure::Turret;
        else if (turtle && buildup>=6 && !has(Structure::Cannon)) order=Structure::Cannon;
        else if (turtle && buildup>=16 && !has(Structure::Repair)) order=Structure::Repair;
        else if (turtle && buildup>=36 && !has(battery) && !techIssue(battery,team))
            order=battery;
        else if (turtle && !normal && buildup>=96 && has(Structure::Barracks) &&
                 !has(fortFor(settings.doctrine[team])) &&
                 credits[team]>=spec(fortFor(settings.doctrine[team])).cost+450 &&
                 !techIssue(fortFor(settings.doctrine[team]),team))
            order=fortFor(settings.doctrine[team]);
        else if (economyFirst && !has(Structure::Silo)) order=Structure::Silo;
        else if (economyFirst && buildup>=6 && !has(Structure::Radar)) order=Structure::Radar;
        else if (economyFirst && buildup>=30 && !has(Structure::Tech) && !techIssue(Structure::Tech,team))
            order=Structure::Tech;
        else if (economyFirst && buildup>=54 && !has(Structure::Reactor) && !techIssue(Structure::Reactor,team))
            order=Structure::Reactor;
        else if ((rush || buildup>=8) && !has(Structure::Barracks)) order=Structure::Barracks;
        else if (buildup>=(rush?70:18) && !has(Structure::Turret)) order=Structure::Turret;
        else if (time>=30 && !has(Structure::Radar)) order=Structure::Radar;
        else if (buildup>=(rush?90:44) && !has(Structure::Cannon)) order=Structure::Cannon;
        else if (time>=65 && !has(Structure::Repair)) order=Structure::Repair;
        else if (seen.indirect && turtle && !has(Structure::CounterBattery) && reserve>=20 &&
                 !techIssue(Structure::CounterBattery,team)) order=Structure::CounterBattery;
        else if (time>=125 && !has(Structure::LaserTower) && !techIssue(Structure::LaserTower,team) &&
                 credits[team]>=spec(Structure::LaserTower).cost+400) order=Structure::LaserTower;
        else if (time>=80 && !has(factionBuilding(settings.doctrine[team])) &&
                 !techIssue(factionBuilding(settings.doctrine[team]),team) &&
                 credits[team]>=spec(factionBuilding(settings.doctrine[team])).cost+200)
            order=factionBuilding(settings.doctrine[team]);
        else if (time>=88 && !has(Structure::FlameTurret)) order=Structure::FlameTurret;
        else if (time>=98 && !has(Structure::Tech) && !techIssue(Structure::Tech,team)) order=Structure::Tech;
        else if (time>=110 && !has(Structure::Helipad)) order=Structure::Helipad;
        else if (time>=130 && !has(Structure::Jammer) && !techIssue(Structure::Jammer,team)) order=Structure::Jammer;
        // Use surplus income to shorten a busy Factory's queue. Include
        // foundations in the count so the commander only adds one line.
        else if (!normal && credits[team]>=2000 && reserve>=-spec(Structure::Factory).power &&
                 std::count_if(buildings.begin(),buildings.end(),[&](const Building& site){
                     return site.team==team && site.type==Structure::Factory;
                 })==1 &&
                 std::count_if(orders.begin(),orders.end(),[](Role r){return producer(r)==Structure::Factory;})>=2)
            order=Structure::Factory;
        if(order!=Structure::Count && credits[team]<spec(order).cost &&
           (turtle || economyFirst || reserve<15 || rebuild)) saving=true;
        if (order!=Structure::Count && credits[team]>=spec(order).cost+truckReserve) {
            const float distance=bunker(order)?62.f:spec(order).range>0 ? 39.f : 26.f;
            erect(order,team,bases[team]+Vec3{0,0,bases[team].z<0 ? distance : -distance});
        }
    }
    if(!saving && canReinforce && !normal && time>=120 && credits[team]>=700 && has(Structure::Shipyard) &&
       std::none_of(orders.begin(),orders.end(),[](Role r){return producer(r)==Structure::Shipyard;}) &&
       std::none_of(units.begin(),units.end(),[&](const Unit& u){return u.team==team && u.role==Role::Submarine;}))
        produce(Role::Submarine,team);
    // Fund one shuttle only after the economy and the first assault are
    // established. Ground transport is cheaper and avoids known flak.
    const bool transportPlan=!normal && victim>=0 && ticks>=firstRaid(team) && time>=120 && !saving &&
        canReinforce && online(*this,team,Structure::Barracks);
    if(transportPlan && !raider && credits[team]>=600 && orders.size()<queueDepth &&
       std::none_of(orders.begin(),orders.end(),[](Role r){return transportCapacity(r)>0;}) &&
       std::none_of(units.begin(),units.end(),[&](const Unit& u){
           return u.team==team && transportCapacity(u.role)>0;
       })) {
        if(seen.flak || credits[team]<900 || !produce(Role::Dropship,team)) produce(Role::APC,team);
    }
    // Reserve the barracks slot before the general rotation can fill it.
    if(transportPlan && credits[team]>=150 && orders.size()<queueDepth &&
       std::none_of(orders.begin(),orders.end(),[](Role r){return infantry(r);}) &&
       std::any_of(units.begin(),units.end(),[&](const Unit& u) {
           if(u.team!=team || u.lane!=loadingLane || passengerCount(u)>=3) return false;
           return passengerCount(u)+std::count_if(units.begin(),units.end(),[&](const Unit& p){
               return p.boarding==u.id;
           })<3;
       })) produce(Role::Rifleman,team);
    if (!saving && canReinforce && (rush || buildup>=(turtle?14:economyFirst?12:8)) && orders.size()<queueDepth) {
        constexpr Role order[]={Role::Flanker, Role::Rocketeer, Role::Brawler, Role::Marksman,
                                Role::Rifleman, Role::Artillery, Role::Marksman, Role::FlameTank};
        const auto cycle=productionCycle[team]%std::size(order);
        constexpr Role attack[]={Role::Flanker, Role::Rocketeer, Role::FlameTank, Role::FlameBot,
                                 Role::Flanker, Role::Rocketeer, Role::FlameTank, Role::Artillery};
        constexpr Role guard[]={Role::Brawler, Role::Rocketeer, Role::Marksman, Role::Artillery,
                                Role::Rifleman, Role::FlameTank, Role::LaserBot, Role::Rocketeer};
        Role r=rush?attack[cycle]:turtle?guard[cycle]:order[cycle];
        if(economyFirst && cycle==6) r=Role::GunnerBot;
        if(time>=115 && cycle==2 && !techIssue(Role::Strider,team)) r=Role::Strider;
        const auto doctrine=settings.doctrine[team];
        const auto siege=deployableFor(doctrine);
        // Keep a faction-specific backbone even before signature rigs unlock.
        if(!normal && cycle==2 && r!=Role::Strider) {
            if(doctrine==Doctrine::Union) r=Role::Tank;
            if(doctrine==Doctrine::Caravan && !turtle) r=Role::Flanker;
        }
        if(time>=135 && cycle==5 && !techIssue(siege,team) &&
           (siege!=Role::Surveyor || std::none_of(units.begin(),units.end(),[&](const Unit& u){
               return u.team==team && u.role==Role::Surveyor;
           }))) r=siege;
        // The Surveyor is unarmed. Once its crew is present, give the
        // next siege slot to a combat walker when the budget allows it.
        if(doctrine==Doctrine::Caravan && time>=135 && cycle==5 && r!=Role::Surveyor &&
           !canProduce(Role::Strider,team)) r=Role::Strider;
        if(seen.indirect && !turtle && cycle==4 && time>=100 && !canProduce(Role::Listener,team) &&
           std::find(orders.begin(),orders.end(),Role::Listener)==orders.end() &&
           std::none_of(units.begin(),units.end(),[&](const Unit& u){return u.team==team && counterTruck(u.role);}))
            r=Role::Listener;
        // A single specialist complements the escort. An arc needs mechanical contacts.
        const Role specialist=specialistTank(doctrine);
        if(cycle==4 && r!=Role::Listener && time>=120 &&
           (specialist==Role::Tempest?seen.armour>=2:seen.armour+seen.infantry>=5) &&
           !canProduce(specialist,team) && std::find(orders.begin(),orders.end(),specialist)==orders.end() &&
           std::none_of(units.begin(),units.end(),[&](const Unit& u){return u.team==team && u.role==specialist;}))
            r=specialist;
        if(robotInfantry(r)) r=specialistBot(doctrine);
        if(r==Role::Rocketeer) r=heavyInfantry(doctrine);
        if(time>=115 && cycle==7 && !techIssue(Role::Bomber,team)) {
            // Do not stall the combat line saving for one sortie. Use a
            // tracked howitzer against scouted anti-air emplacements.
            const bool missiles=seen.flak;
            if(missiles && !canProduce(Role::Artillery,team)) r=Role::Artillery;
            else if(!missiles && !canProduce(Role::Bomber,team)) r=Role::Bomber;
        }
        const auto rig=signature(doctrine);
        if(cycle==6 && !canProduce(Role::Custom,team,rig) &&
           std::count_if(units.begin(),units.end(),[&](const Unit& unit) {
               return unit.team==team && unit.role==Role::Custom && unit.design==rig;
           })<2 && produce(Role::Custom,team,rig)) {
            ++productionCycle[team];
        } else {
            // Adapt two orders, plus an emergency anti-air slot. Keep the
            // faction rig, siege, mining and technology budgets intact.
            const auto response=seen.response(r,doctrine,escorts,guns);
            if(!normal && (cycle==0 || cycle==3 || (cycle==1 && seen.aircraft>=2)) && response!=r &&
               !canProduce(response,team)) r=response;
            const bool skim=cycle==4 && r!=Role::Listener && !specialistTank(r);
            if ((skim && produce(Role::Custom,team,{3,0,1,0,0})) ||
                produce(r,team) || (techIssue(r,team) && (produce(Role::Flanker,team) ||
                (producer(r)==Structure::Factory && produce(heavyInfantry(doctrine),team))))) ++productionCycle[team];
        }
    }
    const Building* targetBase=nullptr;
    float targetCost=1.e6f;
    // Allied attack orders are useful for concentrating a second wave,
    // but an order alone never provides sight of an enemy building.
    for(const auto& b:buildings) {
        if(allied(b.team,team) || !canSee(team,b.pos) || !victoryTarget(b,settings.victory)) continue;
        float cost=range(home,b.pos);
        if(b.type==Structure::HQ) cost-=4000.f;
        if(std::any_of(units.begin(),units.end(),[&](const Unit& u) {
            return u.team!=team && allied(team,u.team) && u.focus==b.id && u.hp>0;
        })) cost-=1800.f;
        if(cost<targetCost) {targetBase=&b;targetCost=cost;}
    }
    const bool raid=victim>=0 && ticks>=nextRaid[team];
    const int opening=firstRaid(team);
    const int wave=ticks/(15*tickRate);
    const bool sweeping=victim>=0 && !targetBase && ticks>=opening &&
        (canSee(team,objective) || (explored(team,objective) && ticks>=opening+80*tickRate));
    if(raid) {
        const int interval=(rush?13:turtle?42:economyFirst?28:24)+(normal?12:veryHard?-4:0);
        nextRaid[team]=ticks+interval*tickRate;
        if(sweeping) {
            // Search beyond the drills. When another start is still dark,
            // check it before sending the whole army across open country.
            objective=searchSector(*this,team,objective,wave);
            for(int p=0;p<settings.players;++p)
                if(!allied(team,p) && !defeated[p] && !explored(team,startingPoint(p))) {
                    objective=startingPoint(p);
                    break;
                }
        }
    }
    const Vec3 goal=targetBase?targetBase->pos:objective;
    const Vec3 front=normalize(flat(goal-home),{0,0,-1});
    const Vec3 side=Vec3{-front.z,0,front.x}*((team+wave)%2?1.f:-1.f);
    const auto doctrine=settings.doctrine[team];
    // Collect pointers only after the last construction order. A dark gun
    // cannot fire, and losing sight of a battery removes it from this plan.
    std::vector<const Building*> batteries;
    if(!normal && seen.batteries) for(const auto& site:buildings) {
        if(allied(team,site.team) || site.hp<=0 || site.progress<1 || site.disabled ||
           !spec(site.type).range || !canSee(team,site.pos) || lowPower(site.team)) continue;
        batteries.push_back(&site);
    }
    // Score the approach as well as the destination. An exposed flight
    // across a missile battery is dangerous even if the ramp is in cover.
    const auto exposure=[&](Vec3 start,Vec3 finish,bool airborne) {
        const auto axis=flat(finish-start);
        const float span=std::max(1.f,lengthSq(axis));
        float score=0.f;
        const auto risk=[&](Vec3 p,float reach,bool enRoute) {
            const float t=std::clamp(dot(p-start,axis)/span,0.f,1.f);
            if(enRoute) score+=std::max(0.f,reach+6.f-range(start+axis*t,p));
            score+=2.f*std::max(0.f,reach+12.f-range(finish,p));
        };
        for(const auto* site:batteries)
            risk(site->pos,spec(site->type).range,!airborne || antiAir(site->type));
        for(const auto& v:units) {
            if(allied(v.team,team) || v.range<=0 || !canSeeUnit(team,v)) continue;
            risk(v.pos,v.range,!airborne || canAttackAir(v));
        }
        return score;
    };
    for(auto& shuttle:units) {
        if(shuttle.team!=team || (shuttle.role!=Role::Dropship && shuttle.role!=Role::APC) ||
           shuttle.repairPad>=0 || shuttle.refitPad>=0 || shuttle.onPad || !shuttle.path.empty()) continue;
        if(!shuttle.passengers.empty() && shuttle.lane!=loadingLane) {
            // The first landing was blocked. Shift the ramp a short way
            // and let the next normal unload pass try again.
            formation({&shuttle},slot(shuttle.pos+side*14.f,{}),false);
            continue;
        }
        if(shuttle.lane!=loadingLane) {
            shuttle.lane=-1;
            if(!transportPlan || sweeping || raider || shuttle.hp<shuttle.maxHp*.5f) continue;
            if(range(home,shuttle.pos)>82.f) {
                formation({&shuttle},slot(home+front*36.f,{}),false);
                continue;
            }
            shuttle.lane=loadingLane;
            shuttle.nextPath=ticks+18*tickRate;
        }
        const int aboard=passengerCount(shuttle);
        int walking=0;
        for(const auto& u:units) if(u.boarding==shuttle.id) ++walking;
        const bool timeUp=ticks>=shuttle.nextPath;
        if(!timeUp && aboard+walking<3) {
            // Reserve real seats. updateBoarding checks the ramp, cancels
            // broken routes and removes the infantry only on arrival.
            std::vector<Unit*> squad;
            for(auto& u:units) {
                if(u.team!=team || !infantry(u.role) || u.range<=0 || u.hp<u.maxHp*.5f ||
                   u.boarding>=0 || u.focus>=0 || u.target>=0 || &u==lead || &u==wing ||
                   u.lane==-4 || range(u.pos,shuttle.pos)>95.f) continue;
                squad.push_back(&u);
            }
            // Nearby soldiers board first. Leave a distant patrol in place
            // rather than making an entire squad wait for a lower unit ID.
            std::sort(squad.begin(),squad.end(),[&](const Unit* a,const Unit* b) {
                const float da=range(a->pos,shuttle.pos),db=range(b->pos,shuttle.pos);
                return da!=db?da<db:a->id<b->id;
            });
            for(auto* candidate:squad) {
                auto& u=*candidate;
                auto path=boardingRoute(u,shuttle);
                if(path.empty()) continue;
                u.clearOrders();
                abandonService(u);
                u.lane=-1;
                u.attackMove=false;
                u.boarding=shuttle.id;
                u.boardingBlockedUntil=0;
                u.path=std::move(path);
                u.nextPath=ticks+tickRate/2;
                if(aboard+(++walking)>=3) break;
            }
        }
        if(!timeUp && (walking || aboard<2)) continue;
        for(auto& u:units) if(u.boarding==shuttle.id) {u.boarding=-1;u.path.clear();}
        shuttle.lane=-1;
        if(!aboard || victim<0) continue;
        // A Dropship still needs a ground tile with room at the ramp.
        // Prefer a flank. Keep a deeper fallback if both are guarded.
        const Vec3 beach[]{
            slot(goal+side*74.f-front*26.f,{}),slot(goal-side*74.f-front*26.f,{}),
            slot(goal+side*108.f-front*72.f,{}),slot(goal-side*108.f-front*72.f,{})
        };
        std::array<std::pair<float,int>,std::size(beach)> choices;
        for(int i=0;i<int(choices.size());++i)
            choices[i]={exposure(shuttle.pos,beach[i],air(shuttle))+(i>=2?28.f:0.f),i};
        std::sort(choices.begin(),choices.end());
        for(const auto& choice:choices) if(formation({&shuttle},beach[choice.second],false)) {
            shuttle.lane=landingLane;
            break;
        }
    }
    if(!landed.empty() && victim>=0)
        for(auto& u:units) if(std::find(landed.begin(),landed.end(),u.id)!=landed.end() &&
            formation({&u},goal,true)) u.lane=-2;
    std::array<int,drillCount> strength{};
    // Aircraft escort a column but cannot claim or hold a drill.
    for(const Unit& u:units) if(allied(team,u.team) && u.lane>=0 && !air(u)) ++strength[u.lane];
    // Select the closest visible raider threatening the base. Defenders
    // never receive a target from the unexplored part of the battlefield.
    const Unit* threat=nullptr;
    float perimeter=turtle?155.f:108.f;
    if(turtle || veryHard || economyFirst) for(const auto& v:units) {
        if(air(v) || allied(v.team,team) || v.range<=0 || !canSeeUnit(team,v)) continue;
        const float gap=range(bases[team],v.pos);
        if(gap<perimeter) {threat=&v; perimeter=gap;}
    }
    // When the start is visibly cleared and no defenders remain in
    // sight, finish the outlying structures before returning to drills.
    const bool clearOutposts=targetBase && targetBase->type!=Structure::HQ && targetBase->team==victim &&
        ticks>=firstRaid(team) && canSee(team,startingPoint(victim)) &&
        std::none_of(units.begin(),units.end(),[&](const Unit& other) {
            return !allied(team,other.team) && other.range>0 && canSeeUnit(team,other);
        });
    // Never strip a fortress before its build-up or send an extra early
    // rush. A second scout splits off only during the search for survivors.
    int scouts=0;
    for(const auto& u:units)
        if(u.team==team && u.lane==scoutLane && !u.path.empty()) ++scouts;
    if(victim>=0 && !targetBase && !threat && scouts<(sweeping?2:1) &&
       (sweeping || (!normal && !turtle && !rush && time>=35 && ticks<opening))) {
        Unit* scout=nullptr;
        for(auto& u:units) {
            if(u.team!=team || &u==lead || &u==wing || u.hp<u.maxHp*.55f ||
               u.target>=0 || u.focus>=0 || u.boarding>=0 || u.repairPad>=0 || u.refitPad>=0 ||
               u.recall || u.returnTarget>=0 || u.range<=0 || u.lane==flankLane ||
               (u.lane==scoutLane && !u.path.empty()) || (!sweeping && u.lane<0 && !u.path.empty()) ||
               mobility(u)==Mobility::Water || bomber(u) || canEntrench(u)) continue;
            if(!scout || u.speed>scout->speed) scout=&u;
        }
        if(scout) {
            auto point=searchSector(*this,team,scout->pos,wave+scouts+1);
            // A bearing gives the scout a place to investigate without
            // revealing the shooter or following it through the fog.
            for(auto it=effects.rbegin();it!=effects.rend();++it) {
                if(it->kind!=Fx::CounterPing || !allied(team,it->team) ||
                   canSee(team,it->from) || jammed(team,it->from)) continue;
                point=it->from;
                break;
            }
            if(range(point,scout->pos)>20 && formation({scout},point,false)) scout->lane=scoutLane;
        }
    }
    // A mobile wing takes a second approach while the main column keeps
    // pressure on the front. Orders end on a position, never a hidden ID.
    std::vector<Unit*> flank;
    // The Union keeps its escorts close to the guns. Caravan outriders use
    // a wider arc and a third vehicle to turn a flank.
    const auto approach=goal-front*66.f;
    const float sweep=doctrine==Doctrine::Caravan?160.f:doctrine==Doctrine::Union?108.f:128.f;
    const int wingSize=doctrine==Doctrine::Caravan?3:2;
    int column=0;
    for (auto& u:units) {
        if (u.team!=team || u.range==0 || u.recall || u.returnTarget>=0 || u.refitPad>=0 || u.repairPad>=0) continue;
        if(u.boarding>=0) continue;
        // A deployed crew may still switch targets without folding its
        // outriggers. Silence a battery already within reach before shelling
        // a distant HQ. Standard prioritizes anti-air cover for its aircraft.
        const bool fixed=canEntrench(u) && u.deploying;
        const auto suppress=[&]() {
            if(!u.kit.secondary || batteries.empty() || ticks<opening ||
               (u.role==Role::Bastion && u.deployment<1.f)) return false;
            const float minimum=u.role==Role::AtlasLauncher?atlasMinimum:
                                u.role==Role::Bastion?siegeMinimum:0.f;
            const auto reach=unitRange(u);
            const Building* gun=nullptr;
            float best=1.e6f;
            for(const auto* site:batteries) {
                const float d=distanceTo(u.pos,*site);
                if(d<minimum || d>reach) continue;
                const float score=d-(doctrine==Doctrine::Standard && antiAir(site->type)?36.f:0.f)
                                   -(site->id==u.focus?8.f:0.f);
                if(score>=best || !fireLines(u,center(*site),site->id,d,true).any()) continue;
                best=score;
                gun=site;
            }
            if(!gun) return false;
            u.clearOrders();
            u.path.clear();
            u.target=u.focus=gun->id;
            u.lane=-1;
            u.attackMove=false;
            return true;
        };
        if(fixed) {
            if(u.deployment>=1.f) suppress();
            continue;
        }
        // Leave critical cases to the rescue aircraft. Withdraw under our
        // own power while the workshop still has a free approach.
        if(!normal && u.hp>u.maxHp*.30f && u.hp<u.maxHp*(u.stars?.60f:.48f) &&
           unitSize(u)>2 && isLand(mobility(u)) && !lowPower(team) && &u!=lead && &u!=wing) {
            const float distance=std::min(240.f,u.speed*16.f);
            std::vector<std::pair<float,int>> pads;
            for(const auto& site:buildings) {
                if(site.team!=team || site.type!=Structure::Repair || site.progress<1 || site.disabled ||
                   site.hp<=0 || repairQueue(site.id)>=2) continue;
                const float gap=range(u.pos,site.pos);
                if(gap<distance) pads.emplace_back(gap,site.id);
            }
            // A nearby pad may be cut off. Try routes in distance order, breaking ties by ID.
            std::sort(pads.begin(),pads.end());
            for(const auto& pad:pads) if(!queueRepairFor(team,{u.id},pad.second)) {
                u.lane=-1;
                break;
            }
            if(u.repairPad>=0) continue;
        }
        // Use cover that lets the squad keep firing. A fresh Hard squad
        // need not wait for its first casualty to enter a firing position.
        if((turtle || !normal) && infantry(u.role) && u.target>=0 &&
           (u.hp<u.maxHp || !normal) && &u!=lead && &u!=wing) {
            if(auto* enemy=find(u.target);enemy && canSeeUnit(team,*enemy)) {
                std::vector<std::pair<float,int>> shelters;
                for(const auto& site:buildings) {
                    if(site.team!=team || !bunker(site.type) || site.progress<1 ||
                       site.hp<=site.maxHp*.25f || occupants(site.id)>=seats(site.id)) continue;
                    const float gap=distanceTo(u.pos,site);
                    if(gap<22.f && distanceTo(enemy->pos,site)<=unitRange(u) &&
                       clearFire(center(site),centerOfUnit(*enemy),site.id,enemy->id))
                        shelters.emplace_back(gap,site.id);
                }
                for(int i=0;i<citySiteCount;++i) {
                    if(city[i].hp<=city[i].maxHp*.2f || city[i].depot || city[i].bridge ||
                       (city[i].owner>=0 && city[i].owner!=team)) continue;
                    const auto door=cityAim(i,u.pos);
                    const auto gap=range(u.pos,door);
                    const int id=cityTargetBase+i;
                    if(gap>=18.f || range(enemy->pos,cityAim(i,enemy->pos))>unitRange(u) ||
                       occupants(id)>=seats(id) || !cityVisible(team,i) ||
                       !clearFire(door,centerOfUnit(*enemy),id,enemy->id)) continue;
                    shelters.emplace_back(gap,id);
                }
                // Entry also checks reservations by troops still en route.
                // Keep trying in distance order if the last seat is spoken for.
                std::sort(shelters.begin(),shelters.end());
                if(std::any_of(shelters.begin(),shelters.end(),[&](const auto& candidate) {
                    return enter({u.id},candidate.second,team);
                })) continue;
            }
        }
        // A new wave must not cancel a withdrawal halfway to safety.
        // The Union preserves damaged heavy hulls a little earlier.
        if(!normal && !air(u) && &u!=lead && &u!=wing) {
            const float recallAt=doctrine==Doctrine::Union && !infantry(u.role)?.48f:.35f;
            const bool retreat=u.hp<u.maxHp*recallAt || (u.lane==-4 && u.hp<u.maxHp*.85f);
            const auto kind=serviceFor(u);
            const float radius=depotRadius(kind);
            if(retreat || (veryHard && !raid && u.focus<0 && (u.id%6==0 || kind==DryDock))) {
                std::vector<std::pair<float,int>> sites;
                for(int i=0;i<citySiteCount;++i) {
                    const auto& yard=city[i];
                    if(yard.depot!=kind || yard.hp<=0 || yard.contested) continue;
                    const auto p=titan::coverFor(ground())[i].center;
                    if(!canSee(team,p) || allied(team,yard.owner)!=retreat) continue;
                    const float distance=range(u.pos,p);
                    if(distance<=(retreat?165.f:120.f)) sites.emplace_back(distance,i);
                }
                std::sort(sites.begin(),sites.end());
                bool assigned=false;
                for(const auto& [distance,i]:sites) {
                    const auto p=titan::coverFor(ground())[i].center;
                    if(distance<=radius) u.path.clear();
                    else if(u.lane!=-4 || u.path.empty() || range(u.path.back(),p)>radius) {
                        auto path=serviceRoute(u,p,radius);
                        if(path.empty()) continue;
                        u.path=std::move(path);
                    }
                    u.clearOrders();
                    u.focus=u.target=-1;
                    u.attackMove=false;
                    u.lane=-4;
                    assigned=true;
                    break;
                }
                if(assigned) continue;
                // Fall behind a healthy escort instead of trading the last
                // few hit points alone when no allied service site is open.
                if(retreat && isLand(mobility(u))) {
                    if(u.lane==-3 && !u.attackMove && !u.path.empty()) continue;
                    const auto* attacker=find(u.target);
                    if(attacker && !allied(team,attacker->team) && canSeeUnit(team,*attacker)) {
                        const Unit* screen=nullptr;
                        float screenGap=95.f;
                        const auto away=normalize(flat(u.pos-attacker->pos),-front);
                        for(const auto& ally:units) {
                            if(ally.team!=team || ally.id==u.id || ally.hp<ally.maxHp*.7f ||
                               ally.range<=0 || ally.onPad || !isLand(mobility(ally)) ||
                               ally.boarding>=0 || ally.repairPad>=0 || ally.refitPad>=0 ||
                               dot(ally.pos-u.pos,away)<12.f) continue;
                            const float gap=range(u.pos,ally.pos);
                            if(gap<screenGap) {screenGap=gap;screen=&ally;}
                        }
                        if(screen && formation({&u},screen->pos+away*10.f,false)) {
                            u.lane=-3;
                            continue;
                        }
                    }
                }
            }
        }
        // Patrol the coastal drill. A vessel can support its capture, but
        // cannot claim it or join a land formation racing for a distant HQ.
        if(u.role==Role::Gunboat || u.role==Role::Submarine) {
            if(u.focus>=0 || !u.path.empty()) continue;
            const auto patrol=relays[shore>0?drillCount-1:0].pos;
            const Building* coastal=nullptr;
            if(ticks>=firstRaid(team)) for(const auto& b:buildings) {
                if(allied(b.team,team) || !canSee(team,b.pos) || waterDepth(ground(),b.pos)<-u.range+5.f) continue;
                if(!coastal || b.type==Structure::Shipyard ||
                   (coastal->type!=Structure::Shipyard && range(u.pos,b.pos)<range(u.pos,coastal->pos)))
                    coastal=&b;
            }
            if(coastal) {
                u.focus=u.target=coastal->id;
                u.nextPath=ticks;
            } else if(range(u.pos,patrol)>40.f) {
                formation({&u},patrol,true);
            }
            continue;
        }
        // Use the team's own marching order. Global IDs are interleaved,
        // which used to make one side leave its artillery behind every raid.
        ++column;
        // Hold one column back on defense. A fortress guards its whole
        // perimeter until the build-up ends, then keeps half its army home.
        const bool sentry=(turtle && (ticks<firstRaid(team) || column%2==0)) ||
                          (economyFirst && ticks<firstRaid(team) && column%2==0) ||
                          (rush && ticks<firstRaid(team) && column>1);
        if(&u==lead || &u==wing) {
            if(u.focus!=raider->id) {
                u.lane=-1;
                u.focus=u.target=raider->id;
                u.nextPath=ticks;
                u.path.clear();
            }
            continue;
        }
        // A departing aircraft must not drag its pursuers into the enemy base.
        if(u.focus>=0 && canAttackAir(u)) {
            const auto* previous=find(u.focus);
            if(previous && air(*previous)) {
                u.focus=u.target=-1;
                u.path.clear();
            }
        }
        if(threat && (sentry || (veryHard && column%4==0))) {
            if(u.focus!=threat->id) {
                u.lane=-1;
                u.focus=u.target=threat->id;
                u.nextPath=ticks;
                u.path.clear();
            }
            continue;
        }
        if(suppress()) continue;
        if((u.lane==flankLane && (!u.path.empty() || !u.orders.empty())) ||
           (u.lane==scoutLane && !u.path.empty() && !targetBase)) continue;
        if(!normal && !sentry && raid && !sweeping && !air(u) && !infantry(u.role) && !canEntrench(u) &&
           u.speed>=12 && !u.kit.secondary && u.focus<0 && u.target<0 && range(u.pos,goal)>165 &&
           ticks>opening+4*tickRate && int(flank.size())<wingSize && (targetBase || seen.batteries || wave%2)) {
            flank.push_back(&u);
            continue;
        }
        if(sentry && u.focus<0) {
            if(u.path.empty() && u.target<0 && (u.lane!=-3 || range(u.pos,bases[team])>105)) {
                const float arc=(column%7-3)*.52f;
                const auto point=bases[team]+forward((bases[team].z<0?tau*.5f:0.f)+arc)*(rush?35.f:62.f);
                formation({&u},point,true);
                u.lane=-3;
            }
            continue;
        }
        // A passing patrol can secure an unclaimed yard. A claimed site
        // becomes a normal objective for subsequent raids and Engineers.
        if(!raid && !air(u) && u.focus<0 && u.target<0 && !lowPower(team)) {
            bool directed=false;
            for(const auto& yard:works) {
                if(!yard.active || !canSee(team,yard.pos)) continue;
                const auto distance=range(u.pos,yard.pos);
                if(distance<=claimRange) {
                    u.path.clear();
                    directed=true;
                } else if(distance<95.f && column%3==0) {
                    directed=formation({&u},yard.pos,true);
                }
                if(directed) break;
            }
            if(directed) continue;
        }
        const bool press=clearOutposts && u.lane<0 && u.focus<0 && range(u.pos,targetBase->pos)<2*buildRadius;
        if (press || (raid && (rush || column%5!=0))) {
            if(!targetBase) {
                if(u.lane!=-2 || u.path.empty()) {
                    formation({&u},objective,true);
                    u.lane=-2;
                }
                continue;
            }
            if(u.focus==targetBase->id && !u.path.empty()) continue;
            u.clearOrders();
            u.focus=u.target=targetBase->id;
            u.lane=-1;
            // Stagger the first search of long cross-map assaults.
            u.nextPath=ticks+u.id%15;
            u.path.clear();
            u.attackMove=false;
            continue;
        }
        if (u.focus>=0 || (u.lane==-2 && !u.path.empty())) continue;
        if (u.lane<0 || (strength[u.lane]>2 && allied(relays[u.lane].owner,team))) {
            if (u.lane>=0 && !air(u)) --strength[u.lane];
            float best=1.e6f;
            for (int i=0;i<drillCount;++i) {
                const auto& r=relays[i];
                float weight=105.f*strength[i]+range(u.pos,r.pos)*.21f
                    +(allied(r.owner,team)?24.f:0.f)-(r.contested && canSee(team,r.pos)?30.f:0.f);
                if (weight<best) { best=weight; u.lane=i; }
            }
            if (!air(u)) ++strength[u.lane];
            u.path.clear();
        }
        const auto& rig=relays[u.lane];
        if (u.path.empty() && range(u.pos,rig.pos)>relayRadius-2) {
            const float angle=strength[u.lane]==1 ? 0.f : (u.id%2 ? 1.4f : -1.4f);
            formation({&u},rig.pos+forward((bases[team].z<0?0.f:tau*.5f)+angle)*13.f,true);
        }
    }
    // The main force is already committed. Give the mobile wing spaced
    // lanes into the same objective and fall back to a direct route per unit.
    if(!flank.empty()) {
        for(auto* u:flank) u->lane=-1;
        const auto left=slot(approach+side*sweep,{}),right=slot(approach-side*sweep,{});
        const auto risk=[&](Vec3 corner) {
            return exposure(flank.front()->pos,corner,false)+exposure(corner,goal,false);
        };
        const Vec3 corner=risk(left)<=risk(right)?left:right;
        formation(flank,corner,true,Formation::Line);
        for(auto* u:flank) {
            if(!u->path.empty() && range(u->path.back(),corner)<40 &&
               formation({u},goal,true,Formation::Box,March::Queue)) u->lane=flankLane;
            else if(formation({u},goal,true)) u->lane=-2;
        }
    }
}

// Shared vision belongs to the alliance. Only the owner's Striders
// receive fire control, and deploying more dishes cannot stack the bonus.
bool Battle::surveySupport(int team) const {
    if(team<0 || team>=settings.players || settings.doctrine[team]!=Doctrine::Caravan) return false;
    return std::any_of(units.begin(),units.end(),[&](const Unit& u){
        return u.team==team && u.role==Role::Surveyor && u.deployment>=1 && u.hp>0;
    });
}

float Battle::unitRange(const Unit& u) const {
    const float reach=u.role==Role::Bastion && u.deployment>=1 ? siegeRange : u.range;
    if(reach<=0) return 0.f;
    const float bonus=u.role==Role::Strider && surveySupport(u.team)?surveyBonus:
                      siegeWalker(u) && u.deployment>=1?32.f:0.f;
    return reach+sensorBonus(u.team)+bonus;
}

bool Battle::designated(int team,int target) const {
    if(target<0 || team<0 || team>=settings.players) return false;
    const auto* v=find(target);
    const auto* site=v?nullptr:building(target);
    if(v) {
        if(allied(team,v->team) || air(*v) || !canSeeUnit(team,*v)) return false;
    } else if(site) {
        if(site->hp<=0 || allied(team,site->team) || !canSee(team,site->pos)) return false;
    } else if(target<cityTargetBase || target>=cityTargetBase+citySiteCount ||
              city[target-cityTargetBase].owner<0 || !cityContact(team,target)) return false;
    for(const auto& u:units) {
        if(u.role!=Role::Custom || u.design.roof!=3 || !allied(team,u.team) || u.target!=target ||
           u.hp<=0 || u.stunned(ticks) || u.onPad || u.refitPad>=0 || !u.ready[2] || u.ready[2]<ticks) continue;
        // A gun processed before the spotter still sees the mark on its renewal tick.
        const auto at=v?centerOfUnit(*v):site?center(*site):cityAim(target-cityTargetBase,u.pos);
        if((site?distanceTo(u.pos,*site):range(u.pos,at))<=unitRange(u) &&
           clearFire(centerOfUnit(u),at,u.id,target)) return true;
    }
    return false;
}

void Battle::returnToPad(Unit& u) {
    // Divert to a second launch site if the first one was sold, captured
    // or switched off. Rebuilding the last pad restores a stranded flight.
    const Building* pad=nullptr;
    float closest=std::numeric_limits<float>::max();
    for(const auto& site:buildings) {
        if(site.team!=u.team || site.type!=Structure::Helipad || site.hp<=0 ||
           site.progress<1 || site.disabled) continue;
        const float gap=range(u.pos,site.pos);
        if(gap<closest) { closest=gap; pad=&site; }
    }
    if(!pad || closest>12.f) {
        u.rearmTicks=0;
        if(!pad) u.path.clear();
        else u.path={surface(ground(),u,pad->pos)};
        return;
    }
    u.path.clear();
    if(++u.rearmTicks<3*tickRate) return;
    u.bombs=magazine;
    u.rearmTicks=0;
    u.recall=false;
    u.nextScan=ticks;
    const auto* target=find(u.returnTarget);
    const auto* base=building(u.returnTarget);
    if((target && !allied(u.team,target->team)) || (base && !allied(u.team,base->team)) ||
       cityHostile(u.team,u.returnTarget)) {
        // Revisit the observed position. Tracking resumes only after a
        // friendly sensor reacquires the target, including the drone itself.
        u.path={surface(ground(),u,u.lastContact)};
    } else {
        u.returnTarget=-1;
    }
}

namespace {
// A restored span has room for two hulls. Split through traffic before it
// reaches the deck, preserving the actual order (including a stop on it).
void bridgeLane(const Battle& b,Unit& u,Mobility mode) {
    if(mode==Mobility::Water) return;
    constexpr float gate=titan::crossing::halfSpan;
    for(int i=0;i<citySiteCount;++i) {
        if(!b.city[i].open || !b.city[i].bridge) continue;
        const auto& lot=titan::coverFor(b.ground())[i];
        if(lot.kind!=titan::CoverKind::NorthApproach) continue;
        const auto center=titan::crossing::center(lot);
        const auto d=u.pos-center;
        if(std::abs(d.z)<=gate || std::abs(d.z)>40 || std::abs(d.x)>32) continue;
        const float dir=d.z<0?1.f:-1.f;
        const auto end=u.path.front()-center;
        if(dir*end.z<gate) continue;
        const float crossingX=d.x-d.z*(end.x-d.x)/(end.z-d.z);
        if(std::abs(crossingX)>titan::crossing::halfLane) continue;
        const auto enter=surface(b.ground(),u,center+Vec3{-5*dir,0,-gate*dir});
        const auto leave=surface(b.ground(),u,center+Vec3{-5*dir,0,gate*dir});
        if(!b.traversable(u.pos,enter,mode) || !b.traversable(enter,leave,mode) ||
           !b.traversable(leave,u.path.front(),mode)) continue;
        u.path.insert(u.path.begin(),{enter,leave});
        // Keep the lane during normal waypoint smoothing. A destroyed
        // span still invalidates the segment in the very same update.
        const float distance=range(u.pos,enter)+2*gate;
        u.detourUntil=b.ticks+int(tickRate*(1+distance/std::max(4.f,.6f*u.speed)));
        return;
    }
}
}

void Battle::advance(Unit& u) {
    if(u.role==Role::AtlasLauncher && u.rearmTicks>0) --u.rearmTicks;
    u.hurt=std::max(0.f,u.hurt-3.f*dt);
    u.recoil=std::max(0.f,u.recoil-7.f*dt);
    u.recoilRight=std::max(0.f,u.recoilRight-7.f*dt);
    u.heavyRecoil=std::max(0.f,u.heavyRecoil-2.f*dt);
    if(u.stunned(ticks)) {
        // A forced stop is not a traffic jam. Preserve the route on restart.
        u.stalledAt=ticks;
        u.velocity={};
        return;
    }
    if(canEntrench(u)) {
        if(updateSiege(u)) return;
        if(fieldWorkshop(u) && u.deployment>=1) fieldService(u);
    }
    if(u.role==Role::Carrier || u.onPad) return;
    if(u.refitPad>=0) {
        updateRefit(u);
        if(u.refitPad>=0 && u.path.empty()) {
            u.velocity={};
            return;
        }
    }
    if(u.patrolling || u.pursuing || !u.orders.empty()) updateOrders(u);
    if (u.role==Role::Harvester) gather(u);
    if (u.role==Role::Engineer || u.role==Role::RepairTruck || u.role==Role::Medic) assist(u);
    const auto mode=mobility(u);
    const float reach=unitRange(u);
    const bool emplaced=canEntrench(u) && u.deployment>=1;
    const float minimum=u.role==Role::AtlasLauncher?atlasMinimum:emplaced && u.role==Role::Bastion?siegeMinimum:0.f;
    auto inSight=[&](Vec3 p,int id,float distance) {
        return canSee(u.team,p) && fireLines(u,p,id,distance,true).any();
    };
    auto spotted=[&](int id) {
        if(u.role==Role::Tempest && !validArcTarget(find(id),ticks)) return false;
        if(id>=cityTargetBase)
            return cityContact(u.team,id);
        if(auto v=find(id)) return !allied(u.team,v->team) && (!air(*v) || canAttackAir(u)) &&
                                   canSeeUnit(u.team,*v);
        if(auto site=building(id)) return !allied(u.team,site->team) && canSee(u.team,site->pos);
        return false;
    };
    if(u.recall) returnToPad(u);
    if(u.returnTarget>=0 && !u.recall) {
        if(spotted(u.returnTarget)) {
            u.focus=u.target=u.returnTarget;
            u.nextPath=ticks;
            u.returnTarget=-1;
        } else if(u.path.empty()) u.returnTarget=-1;
    }
    if(u.focus>=0 && !spotted(u.focus)) {
        u.focus=u.target=-1;
        if(!u.orders.empty()) u.path.clear();
        // Never follow a moving target through a blackout. Continue only
        // the route computed while the target was still visible.
        u.attackMove=true;
    }
    // Drop an automatic contact when a civilian house becomes neutral.
    // A player's deliberate demolition order still targets the structure.
    const auto* beast=animal(u.target);
    if(u.target>=0 && (!spotted(u.target) || (u.target>=cityTargetBase && u.focus!=u.target &&
        !(beast && beast->predator() && beast->threat==u.id) &&
        (u.target>=streetTargetBase || city[u.target-cityTargetBase].owner<0)))) {
        u.target=-1;
        u.nextScan=ticks;
    }
    // Ranged support screens a raid on the march and keeps the siege destination.
    // A player's explicit focus order always has priority.
    const auto* raid=autoplay[u.team] && u.range>=60.f && u.focus>=0 ? building(u.focus) : nullptr;
    if (u.range>0 && !u.recall && (u.focus<0 || raid) && ticks>=u.nextScan) {
        u.nextScan=ticks+10;
        float nearest=reach+.001f;
        u.target=raid ? raid->id : -1;
        const bool onTarget=raid && (u.path.empty() || distanceTo(u.pos,*raid)<=reach);
        if (!onTarget) for (const Unit& v:units) {
            if (allied(v.team,u.team) || (air(v) && !canAttackAir(u))) continue;
            if(u.role==Role::Tempest && !validArcTarget(&v,ticks)) continue;
            const float distance=range(u.pos,v.pos);
            if (distance>=minimum && distance<nearest && canSeeUnit(u.team,v) && inSight(centerOfUnit(v),v.id,distance)) {
                u.target=v.id;
                nearest=distance;
            }
        }
        if (u.role!=Role::Tempest && u.target<0 && (!autoplay[u.team] || ticks>=firstRaid(u.team))) {
            for (const auto& b:buildings) if (!allied(b.team,u.team)) {
                const float distance=distanceTo(u.pos,b);
                if (distance>=minimum && distance<nearest && inSight(center(b),b.id,distance)) {
                    u.target=b.id;
                    nearest=distance;
                }
            }
        }
        if(u.role!=Role::Tempest && u.target<0) for(const auto& [id,crew]:garrisons) {
            if(id<cityTargetBase || allied(u.team,crew.front().team)) continue;
            const auto aim=cityAim(id-cityTargetBase,u.pos);
            const float d=range(u.pos,aim);
            if(d>=minimum && d<nearest && spotted(id) && fireLines(u,aim,id,d,true).any()) {
                u.target=id;
                nearest=d;
            }
        }
        // Only a threatened soldier fires in self-defence. Neutral wildlife
        // never draws a whole column away from its objective.
        if(u.target<0 && humanInfantry(u.role)) for(int i=0;i<int(wildlife.size());++i) {
            const auto& a=wildlife[i];
            if(!a.predator() || a.threat!=u.id || a.hp<=0) continue;
            const float d=range(a.pos,u.pos);
            if(d<nearest && inSight(a.aim(),animalTargetBase+i,d)) {
                u.target=animalTargetBase+i;
                nearest=d;
            }
        }
        if(u.target<0 && u.stance==Stance::Aggressive && !emplaced) pursue(u,reach);
    }
    const auto* enemy=u.target<0 ? nullptr : find(u.target);
    const auto* base=enemy || u.target<0 ? nullptr : building(u.target);
    const int block=u.target>=cityTargetBase ? u.target-cityTargetBase : -1;
    const Vec3 hit=enemy?centerOfUnit(*enemy):base?center(*base):block>=0?cityAim(block,u.pos):Vec3{};
    const float distance=base?distanceTo(u.pos,*base):range(u.pos,hit);
    const bool engaging=(enemy||base||block>=0) && distance>=minimum && distance<=reach &&
        (block>=0?fireLines(u,hit,u.target,distance,true).any():inSight(hit,u.target,distance));
    if(u.role==Role::AtlasLauncher && !emplaced && engaging && u.focus>=0) {
        u.path.clear();
        u.velocity={};
        u.deploying=true;
        return;
    }
    if((emplaced || u.stance==Stance::Hold) && u.target>=0 && !engaging) {
        // A gun on its outriggers cannot chase an escaping target or hit
        // an attacker that crossed inside the minimum firing distance.
        u.target=u.focus=-1;
        u.nextScan=ticks+1;
    }
    if (!emplaced && u.focus>=0 && (!raid || u.target==u.focus)) {
        if (engaging) u.path.clear();
        else if (ticks>=u.nextPath) {
            const Vec3 point=base?approach(u.pos,*base):hit;
            if (air(u)) u.path={surface(ground(),u,bomber(u)?hit:point)};
            else {
                const bool coastal=mode==Mobility::Water ||
                    (isLand(mode) && (waterDepth(ground(),hit)>0 || (base && base->type==Structure::Shipyard)));
                // Once in range, find a clear angle around the obstruction
                // instead of driving straight at the target.
                if(coastal || block>=0 || distance<=reach) {
                    if(u.path.empty() || ((enemy || animal(u.target)) && ticks%120<24))
                        u.path=firingPosition(u,hit,u.target,reach);
                } else {
                    const Vec3 destination=slot(point,{},mode);
                    if (u.path.empty() || range(u.path.back(),destination)>5.f)
                        u.path=route(u.pos,destination,mode);
                    if(u.path.empty() && base)
                        u.path=firingPosition(u,hit,u.target,reach);
                }
            }
            // Break a blockade instead of repeatedly targeting a headquarters
            // hidden behind an unbroken wall of enemy structures.
            if(autoplay[u.team] && base &&
               (u.path.empty() || (range(u.pos,u.path.back())<1 && !engaging))) {
                const Building* victim=nullptr;
                for(const auto& b:buildings) {
                    if(allied(b.team,u.team) || b.id==u.focus || distanceTo(u.pos,b)>reach) continue;
                    if(!inSight(center(b),b.id,distanceTo(u.pos,b))) continue;
                    if(!victim || distanceTo(u.pos,b)<distanceTo(u.pos,*victim)) victim=&b;
                }
                u.focus=u.target=victim?victim->id:-1;
                u.nextScan=ticks;
                u.path.clear();
            }
            u.nextPath=ticks+(u.path.empty()?90:24);
        }
    }
    u.velocity={};
    if(emplaced || u.path.empty() || (u.attackMove && engaging)) {
        u.waypoint=u.pos;
        u.stalledAt=ticks;
        if(u.path.empty()) u.detours=0;
    } else if(!air(u)) unjam(u);
    if (!emplaced && !u.path.empty() && !(u.attackMove && engaging)) {
        if (!air(u)) {
            if((ticks+u.id)%8==0 && ticks>=u.detourUntil) {
                while(u.path.size()>=2 && traversable(u.pos,u.path[1],mode)) u.path.erase(u.path.begin());
                bridgeLane(*this,u,mode);
            }
            if(!traversable(u.pos,u.path.front(),mode)) {
                const auto goal=u.path.back();
                if(passable(goal,mode)) u.path=route(u.pos,goal,mode);
                else {
                    // New foundations can cover the destination itself.
                    // Try the approach side before a generic nearby slot,
                    // which could belong to an enclosed courtyard.
                    const auto from=flat(u.pos-goal);
                    const auto retreat=normalize(from,{});
                    const float approachLimit=std::min(length(from),3*buildCell);
                    u.path.clear();
                    for(float d=2;d<=approachLimit;d+=2) {
                        const auto p=goal+retreat*d;
                        if(!passable(p,mode)) continue;
                        u.path=route(u.pos,p,mode);
                        if(!u.path.empty()) break;
                    }
                    if(u.path.empty()) u.path=route(u.pos,slot(goal,{},mode),mode);
                }
            }
        }
        if (!u.path.empty()) {
            const Vec3 delta=flat(u.path.front()-u.pos);
            const float factor=mode==Mobility::Air || mode==Mobility::Water ? 1.f : speedFactor(u,travelSurface(u.pos));
            const float step=std::min(u.speed*factor*dt,length(delta));
            const Vec3 movement=normalize(delta,{})*step;
            // A rounded waypoint must never leave the hull wedged on the
            // wrong side of a clearance boundary after local separation.
            if(!passable(u.pos+movement,mode)) {
                u.path=route(u.pos,u.path.back(),mode);
            } else {
                u.velocity=movement/dt;
                u.pos=surface(ground(),u,u.pos+movement);
                if (length(delta)<=step+.001f) u.path.erase(u.path.begin());
                turn(u.baseYaw,heading(delta),3.7f);
                if (!isVehicle(u.role)) u.phase+=step;
                else if (u.kit.drive==2) u.phase+=dot(movement,forward(u.baseYaw))/1.05f;
                else {
                    const float stride=11.f*std::min(1.f,.5f+u.speed/22.f);
                    u.phase+=tau*step/stride;
                }
            }
        }
    }
    if (engaging) {
        const Vec3 aim=hit-centerOfUnit(u);
        const float span=length(flat(aim));
        turn(u.yaw,heading(aim),4.4f);
        turn(u.pitch,titan::syncmath::atan2(aim.y,span),2.f);
        if (u.kit.secondary) turn(u.elevation,titan::syncmath::atan2(100.f,span),2.f);
        if (std::abs(titan::wrapAngle(heading(aim)-u.yaw))<.12f) {
            fire(u,hit,u.target,distance);
        }
    } else {
        if (lengthSq(u.velocity)>0) turn(u.yaw,u.baseYaw,4.4f);
        turn(u.pitch,0,2.f);
    }
}

// Several orders can share one destination, and two columns can meet in a
// narrow lane. Without this the hulls keep pressing against each other.
void Battle::unjam(Unit& u) {
    if(range(u.pos,u.waypoint)>2.f) {
        u.waypoint=u.pos;
        u.stalledAt=ticks;
        return;
    }
    if(ticks-u.stalledAt<5*tickRate/4) return;
    u.stalledAt=ticks;
    ++u.detours;
    const bool precise=u.role==Role::Harvester && !u.manualTravel;
    // Do not mistake a traffic jam at the far end of a queue for arrival.
    // Attempts accumulate across waypoints, including earlier bottlenecks.
    const float tolerance=float(std::min(5,3+u.detours))*unitSize(u);
    if(!precise && u.path.size()==1 && range(u.pos,u.path.back())<tolerance) {
        // Close enough. The spot itself is taken.
        u.path.clear();
        return;
    }
    const auto mode=mobility(u);
    const Vec3 ahead=normalize(flat(u.path.front()-u.pos),{0,0,-1}), right{-ahead.z,0,ahead.x};
    // Let the front of a queue clear the obstacle first. A short wait
    // prevents every follower from picking the same evasive waypoint.
    // Keep an upper bound so a blocked leader cannot lock the whole file.
    const float step=2.2f*unitSize(u);
    if(u.role!=Role::Harvester && u.detours<=2 &&
       !traversable(u.pos,u.pos+right*step,mode) && !traversable(u.pos,u.pos-right*step,mode) &&
       std::any_of(units.begin(),units.end(),[&](const Unit& v) {
        if(v.id==u.id || !allied(u.team,v.team) || v.path.empty() || v.onPad || air(v)) return false;
        const auto d=flat(v.pos-u.pos);
        const float gap=length(d);
        if(gap>unitSize(u)+unitSize(v)+1 || dot(ahead,d)<.9f*gap) return false;
        const auto next=flat(v.path.front()-v.pos);
        return dot(ahead,next)>.8f*length(next);
    })) return;
    const auto vacant=[&](Vec3 p) {
        return std::none_of(units.begin(),units.end(),[&](const Unit& v) {
            return v.id!=u.id && v.hp>0 && !air(v) && range(v.pos,p)<unitSize(u)+unitSize(v)-1.f;
        });
    };
    // Everyone gives way to the right, then tries the other side.
    for(const Vec3 d:{right*step,ahead*(.5f*step)+right*step,right*-step}) {
        const Vec3 p=surface(ground(),u,u.pos+d);
        if(!traversable(u.pos,p,mode) || !vacant(p)) continue;
        u.path.insert(u.path.begin(),p);
        u.detourUntil=ticks+tickRate;
        return;
    }
    // Nose to nose in a single-file lane. Trucks edge past each other, so a
    // walled-in receiving bay cannot stop an economy. Other vehicles do so
    // only when backing out has failed.
    if(u.role==Role::Harvester || u.detours>4) {
        u.squeezeUntil=ticks+5*tickRate/2;
        return;
    }
    if(std::none_of(units.begin(),units.end(),[&](const Unit& v) {
        return v.id<u.id && v.hp>0 && !air(v) && !v.path.empty() &&
               range(v.pos,u.pos)<unitSize(u)+unitSize(v)+2.f && dot(v.pos-u.pos,ahead)>0;
    })) return;
    for(float back=4;back<=60;back+=4) {
        const Vec3 base=surface(ground(),u,u.pos-ahead*back);
        if(!traversable(u.pos,base,mode)) return;
        for(const float sign:{1.f,-1.f}) {
            const Vec3 p=surface(ground(),u,base+right*(sign*step));
            if(!traversable(base,p,mode) || !vacant(p)) continue;
            u.path.insert(u.path.begin(),{base,p});
            u.detourUntil=ticks+int(tickRate*(1+(back+step)/std::max(4.f,.6f*u.speed)));
            return;
        }
    }
}

// Sixteen-metre buckets keep contact checks local as armies grow. Ground
// contacts stay outside expanded footprints. Aircraft separate above them.
void Battle::separate() {
    const auto edge=sectorLimit(settings.compact)-unitRadius;
    auto index=[](float v) { return std::clamp(int((v+titan::kLimit)/binWidth),0,bins-1); };
    auto project=[&](const Unit& u,Vec3 p) {
        if(u.deployment>0 || u.stunned(ticks)) return false;
        return air(u) ? std::abs(p.x)<edge && std::abs(p.z)<edge : traversable(u.pos,p,mobility(u));
    };
    if(cells.empty()) cells.resize(bins*bins);
    for (int pass=0;pass<3;++pass) {
        for(int cell:activeCells) cells[cell].clear();
        activeCells.clear();
        for (int i=0;i<int(units.size());++i) {
            Unit& a=units[i];
            if(a.onPad || a.role==Role::Carrier) continue;
            const int x=index(a.pos.x), z=index(a.pos.z);
            for (int row=std::max(0,z-1);row<=std::min(bins-1,z+1);++row)
            for (int col=std::max(0,x-1);col<=std::min(bins-1,x+1);++col)
            for (int j:cells[row*bins+col]) {
                Unit& b=units[j];
                if (air(a)!=air(b)) continue;
                if ((a.squeezeUntil>ticks || b.squeezeUntil>ticks) && allied(a.team,b.team)) continue;
                const Vec3 delta=flat(a.pos-b.pos);
                const float gap=length(delta), width=unitSize(a)+unitSize(b);
                if (gap>=width) continue;
                // In a moving column the rear vehicle brakes instead of
                // accelerating a slower leader. Limit this to small closing
                // steps. Overlapping spawns still separate in both directions.
                if(gap>width-1 && !air(a) && allied(a.team,b.team) &&
                   a.role!=Role::Harvester && b.role!=Role::Harvester) {
                    const float va=dot(delta,a.velocity),vb=dot(delta,b.velocity);
                    if(va*vb>0 && (va>0?b.speed>a.speed:a.speed>b.speed) &&
                       va*va>.81f*gap*gap*lengthSq(a.velocity) &&
                       vb*vb>.81f*gap*gap*lengthSq(b.velocity)) {
                        Unit& rear=va>0?b:a;
                        const auto brake=rear.pos+delta*((va>0?-1.f:1.f)*(width-gap)/gap);
                        if(project(rear,brake)) {
                            rear.pos=surface(ground(),rear,brake);
                            continue;
                        }
                    }
                }
                // Trucks meeting head-on try to pass on a consistent side.
                // In a narrow cut let the outgoing truck make room as well.
                if (pass==0 && a.role==Role::Harvester && b.role==Role::Harvester &&
                    a.team==b.team && a.returning!=b.returning && gap>0) {
                    Unit& laden=a.returning?a:b;
                    Unit& outbound=a.returning?b:a;
                    const Vec3 side=Vec3{-delta.z,0,delta.x}*((a.returning?1.f:-1.f)*.17f/gap);
                    if (!outbound.path.empty() && !outbound.extraction) {
                        for(float sign:{1.f,-1.f}) {
                            const auto p=laden.pos+side*sign;
                            const auto q=outbound.pos-side*sign;
                            const bool freeP=project(laden,p),freeQ=project(outbound,q);
                            if(freeP) laden.pos=surface(ground(),laden,p);
                            if(freeQ) outbound.pos=surface(ground(),outbound,q);
                            if(freeP || freeQ) break;
                        }
                    }
                }
                Vec3 push=normalize(delta,{1,0,0})*(width-gap);
                bool moveA=project(a,a.pos+push*.5f);
                bool moveB=project(b,b.pos-push*.5f);
                if(!moveA && !moveB && gap<.25f*width) {
                    // Two hulls forced into the same spot between walls can
                    // only come apart along the lane.
                    push={-push.z,0,push.x};
                    moveA=project(a,a.pos+push*.5f);
                    moveB=project(b,b.pos-push*.5f);
                }
                if (moveA) {
                    const bool full=!moveB && project(a,a.pos+push);
                    a.pos=surface(ground(),a,a.pos+push*(full ? 1.f : .5f));
                }
                if (moveB) {
                    const bool full=!moveA && project(b,b.pos-push);
                    b.pos=surface(ground(),b,b.pos-push*(full ? 1.f : .5f));
                }
            }
            const int bin=index(a.pos.z)*bins+index(a.pos.x);
            if(cells[bin].empty()) activeCells.push_back(bin);
            cells[bin].push_back(i);
        }
    }
}
float Battle::defenseRange(Structure type,int team) const {
    if(type<Structure::Turret || type>=Structure::Count || team<0 || team>=settings.players || defeated[team]) return 0;
    return spec(type).range>0?spec(type).range+sensorBonus(team):0;
}

namespace {
struct DamagePool {
    float* incoming{};
    float hp{};
    int owner{-1};
    bool wall{};
};
DamagePool damagePool(Battle& b,int id) {
    if(b.animal(id)) {
        auto& a=b.wildlife[id-animalTargetBase];
        return {&a.incoming,a.hp,-1};
    }
    if(id>=streetTargetBase && id-streetTargetBase<int(b.street.size())) {
        auto& s=b.street[id-streetTargetBase];
        return {&s.incoming,s.hp,-1};
    }
    if(id>=cityTargetBase && id-cityTargetBase<citySiteCount) {
        auto& site=b.city[id-cityTargetBase];
        return {&site.incoming,site.hp,site.owner};
    }
    if(auto* unit=b.find(id))
        return {&b.units[unit-b.units.data()].incoming,unit->hp,unit->team};
    if(auto* site=b.building(id))
        return {&b.buildings[site-b.buildings.data()].incoming,site->hp,site->team,wallType(site->type)};
    return {};
}
// A launched shell or planted mine can hit after its owner boards a
// transport. Passengers stay absent from combat and target selection.
Unit* carriedShooter(std::vector<Unit>& fleet,int id) {
    for(auto& u:fleet) for(auto& passenger:u.passengers) {
        if(passenger.id==id) return &passenger;
        if(auto* nested=carriedShooter(passenger.passengers,id)) return nested;
    }
    return nullptr;
}
void promote(Unit& u) {
    if(u.hp<=0) return;
    for(auto& passenger:u.passengers) promote(passenger);
    int rank=u.stars;
    while(rank<int(rankThresholds.size()) && u.damageDealt>=rankThresholds[rank]) ++rank;
    if(rank==u.stars || u.maxHp<=0) return;
    // Scale from the current tier, without compounding the bonuses. Keep
    // the same health fraction even when one blast earns multiple stars.
    const float fraction=u.hp/u.maxHp;
    u.maxHp=u.maxHp*(10+rank)/(10+u.stars);
    u.hp=u.maxHp*fraction;
    u.stars=rank;
}
} // namespace

float Battle::dealDamage(int source,int team,int target,float amount,bool machineGun) {
    if(!(amount>0) || !std::isfinite(amount)) return 0;
    const auto pool=damagePool(*this,target);
    if(!pool.incoming || pool.hp<=0 || allied(team,pool.owner)) return 0;
    if(machineGun && pool.wall) amount*=.15f;
    if(const auto* v=find(target);v && siegeWalker(*v) && v->deployment>=1)
        amount*=!lowPower(v->team) && online(*this,v->team,Structure::Forge)?.65f:.75f;
    const bool fatal=*pool.incoming<pool.hp && *pool.incoming+amount>=pool.hp;
    if(fatal && team>=0 && team<settings.players && pool.owner>=0 && find(target))
        ++stats[team].kills;
    *pool.incoming+=amount;
    if(source>=0 && pool.owner>=0 && pool.owner<settings.players)
        damageClaims.push_back({source,team,target,amount});
    return amount;
}
void Battle::creditDamage() {
    // All simultaneous hits share the actual loss of HP proportionally,
    // including damage from defenses which grant no unit experience.
    for(auto& e:effects) if((e.kind==Fx::Laser || e.kind==Fx::Resonance) && e.age==0 && e.shotPower>0) {
        const auto pool=damagePool(*this,e.shooter);
        if(pool.incoming && *pool.incoming>pool.hp && *pool.incoming>0)
            e.shotPower*=pool.hp / *pool.incoming;
    }
    for(const auto& hit:damageClaims) {
        const auto pool=damagePool(*this,hit.target);
        if(!pool.incoming || *pool.incoming<=0 || pool.hp<=0) continue;
        const auto* active=find(hit.source);
        auto* shooter=active?&units[active-units.data()]:carriedShooter(units,hit.source);
        if(!shooter) for(auto& [id,crew]:garrisons) {
            auto it=std::find_if(crew.begin(),crew.end(),[&](const Unit& u){return u.id==hit.source;});
            if(it!=crew.end()) {shooter=&*it;break;}
        }
        const float total=*pool.incoming;
        if(shooter && shooter->team==hit.team) {
            shooter->damageDealt+=hit.damage*std::min(1.f,pool.hp/total);
            if(total>=pool.hp) if(auto* victim=find(hit.target); victim && canSeeUnit(hit.team,*victim))
                shooter->lastKillTick=ticks;
        }
    }
    damageClaims.clear();
}

namespace {
void laserHit(Battle& b,int source,int team,int target,float damage,Vec3 from,Vec3 to,
              Role role=Role::Rifleman,Structure site=Structure::Count) {
    Effect beam{Fx::Laser,from,to,team,0,.38f,role,site};
    beam.shooter=target;
    beam.shotPower=b.dealDamage(source,team,target,damage);
    // Share one impact per target and alliance this tick. Each beam keeps
    // its original owner and its shooter gets an independent damage claim.
    for(auto it=b.effects.rbegin();it!=b.effects.rend() && it->age==0;++it) {
        if(it->kind!=Fx::Laser || it->shooter!=target || it->shotPower<=0 || !b.allied(it->team,team)) continue;
        it->shotPower+=beam.shotPower;
        beam.shotPower=0;
        break;
    }
    b.effects.push_back(beam);
}
} // namespace

// The same guns are mounted on coastal defenses and escorts. A stable roll
// gives the same burst and miss direction to every peer after migration.
void Battle::fireBattery(bool rotary,int id,int team,int target,Vec3 tip,Vec3 hit,float multiplier,bool naval) {
    const auto roll=titan::hash32(id,ticks);
    const auto* v=find(target);
    const bool aerial=v && air(*v);
    const bool miss=roll%100u>=(rotary?95u:70u);
    const auto lateral=normalize(cross(up,hit-tip),{1,0,0});
    if(miss) hit+=lateral*((roll&256?1.f:-1.f)*(rotary?4.f:9.f))+up*2.f;
    else {
        const float damage=rotary?(aerial?22.f:13.f):(aerial?210.f:naval?175.f:130.f);
        dealDamage(naval?id:-1,team,target,multiplier*damage,rotary);
    }
    if(rotary) {
        const auto axis=lateral*(naval?gunSpacing:1.66f);
        for(float sign:{-1.f,1.f})
            effects.push_back({Fx::Bullet,tip+axis*sign,hit+axis*(.12f*sign),team,0,.10f});
    } else effects.push_back({Fx::Cannon,tip,hit,team,0,.27f});
}

void Battle::guard(Building& b) {
    // Only production runs on backup power. Freeze the battery's reload
    // and force a fresh target scan as soon as the grid recovers.
    if(lowPower(b.team)) {
        b.target=-1;
        b.nextScan=ticks;
        return;
    }
    b.reload=std::max(0.f,b.reload-1.f);
    const auto pivot=batteryPivot(b.type);
    const Vec3 origin=b.pos+up*pivot.y;
    auto aim=[&](Vec3 hit) {
        b.yaw=heading(hit-b.pos);
        const float span=std::max(.01f,range(hit,b.pos)+pivot.z);
        b.pitch=std::clamp(titan::syncmath::atan2(hit.y-origin.y,span),-.45f,1.3f);
    };
    // Keep tracking while reloading. Validate range and sight again on
    // every firing tick, even when the previous scan is still fresh.
    if(ticks<b.nextScan && (b.reload>0 || b.target<0)) {
        if(b.target<0) return;
        if(auto u=find(b.target); u && (!air(*u) || antiAir(b.type)) && canSeeUnit(b.team,*u)) {aim(centerOfUnit(*u));return;}
        if(auto s=building(b.target); s && canSee(b.team,s->pos)) {aim(center(*s));return;}
    }
    b.nextScan=ticks+6;
    b.target=-1;
    const bool flame=b.type==Structure::FlameTurret;
    const bool cannon=b.type==Structure::Cannon;
    const bool missile=b.type==Structure::Missile;
    float nearest=defenseRange(b.type,b.team);
    Vec3 hit{};
    int damage=missile?210:cannon?180:14;
    // Mobile threats take precedence over a siege. A blocked candidate
    // must not suppress a clear shot at the next visible enemy.
    for (auto& u:units) {
        if (allied(u.team,b.team) || (!antiAir(b.type) && air(u))) continue;
        const float distance=range(u.pos,b.pos);
        if(distance>nearest || !canSeeUnit(b.team,u) || !clearFire(origin,centerOfUnit(u),b.id,u.id)) continue;
        nearest=distance;
        b.target=u.id;
        hit=centerOfUnit(u);
        damage=missile?(air(u)?390:210):cannon?180:unitSize(u)<2?30:14;
    }
    if(b.target<0) for(auto& s:buildings) {
        if(allied(s.team,b.team)) continue;
        const float distance=distanceTo(b.pos,s);
        if(distance>nearest || !canSee(b.team,s.pos) || !clearFire(origin,center(s),b.id,s.id)) continue;
        nearest=distance;
        b.target=s.id;
        hit=center(s);
    }
    if(b.target<0) for(const auto& [id,crew]:garrisons) {
        if(id<cityTargetBase || allied(b.team,crew.front().team) || !cityVisible(b.team,id-cityTargetBase)) continue;
        const auto aimPoint=cityAim(id-cityTargetBase,b.pos);
        const float d=range(aimPoint,b.pos);
        if(d>nearest || !clearFire(origin,aimPoint,b.id,id)) continue;
        nearest=d;
        b.target=id;
        hit=aimPoint;
    }
    if(b.target<0) {b.pitch=batteryRestPitch(b.type);return;}
    aim(hit);
    if(b.reload>0) return;
    const Vec3 muzzle=batteryMuzzle(b,ticks);
    b.recoil=1;
    if(flame) {
        b.reload=15;
        ignite(b.team,b.id,b.target,muzzle,hit);
        return;
    }
    if(b.type==Structure::RotaryBattery || b.type==Structure::Flak) {
        const bool rotary=b.type==Structure::RotaryBattery;
        b.reload=rotary?6.f:120.f;
        const Vec3 tip=rotary?muzzle-normalize(cross(up,hit-muzzle),{1,0,0})*
            (titan::hash32(b.id,ticks)&1?-1.66f:1.66f):muzzle;
        fireBattery(rotary,b.id,b.team,b.target,tip,hit,1.f,false);
        return;
    }
    if(b.type==Structure::LaserTower) {
        b.reload=42;
        laserHit(*this,-1,b.team,b.target,100.f,muzzle,hit,Role::LaserBot,b.type);
        return;
    }
    b.reload=missile?130.f:cannon?80.f:8.f;
    if(missile) {
        Effect guided{Fx::Rocket,muzzle,hit,b.team,0,.20f+range(muzzle,hit)/200.f,Role::Rocketeer,b.type};
        guided.shooter=b.target;
        guided.shotPower=float(damage);
        effects.push_back(guided);
        return;
    }
    dealDamage(-1,b.team,b.target,float(damage),b.type==Structure::Turret);
    effects.push_back({cannon?Fx::Cannon:Fx::Bullet,muzzle,hit,b.team,0,cannon?.24f:.15f});
}

void Battle::ignite(int team,int source,int target,Vec3 from,Vec3 to,const Unit* shooter) {
    // The widening plume catches nearby infantry, but does not pass through cover.
    const auto* victim=find(target);
    const int owner=shooter?shooter->id:-1;
    const float powerScale=shooter?firepower(*shooter):1.f;
    dealDamage(owner,team,target,powerScale*(victim && unitSize(*victim)<2 ? 80.f : 39.f));
    const Vec3 jet=flat(to-from);
    for(auto& u:units) {
        if(u.id==target || allied(u.team,team) || air(u) ||
           (u.role==Role::Submarine && !canSeeUnit(team,u))) continue;
        const float k=std::clamp(dot(flat(u.pos-from),jet)/std::max(.01f,lengthSq(jet)),0.f,1.f);
        if(k<.1f || range(u.pos,from+jet*k)>1.f+4.f*k+unitSize(u)*.5f) continue;
        if(clearFire(from,centerOfUnit(u),source,u.id))
            dealDamage(owner,team,u.id,powerScale*(unitSize(u)<2 ? 42.f : 17.f));
    }
    effects.push_back({Fx::Flame,from,to,team,0,.55f});
}

// While acquiring a target or trying a new firing position, test the pose
// after traverse. A turret still turning or a clear gun reloading is not
// a reason to drive closer. At release, use the actual pose and cooldowns.
Battle::FireLines Battle::fireLines(const Unit& u,Vec3 hit,int target,float distance,bool predict) const {
    FireLines lines;
    if(!predict && !isVehicle(u.role) && u.ready[0]>ticks) return lines;
    const auto origin=centerOfUnit(u);
    // Keep the hull's sight line as well as barrel clearance. A side
    // weapon reaching around a corner cannot spot a target on its own.
    const bool arcing=u.role==Role::Bastion ? u.deployment>=1 : u.kit.secondary!=0 || u.role==Role::Grenadier;
    if(!arcing && !clearFire(origin,hit,u.id,target)) return lines;
    auto test=[&](int i,Vec3 tip,bool indirect=false) {
        // Keep muzzle flashes, arcing shells and obstruction tests attached
        // to the enlarged heavy models. The sight origin is already scaled.
        if(tip!=origin && modelScale(u)!=1.f) tip=u.pos+(tip-u.pos)*modelScale(u);
        lines.muzzle[i]=tip;
        // A barrel cannot protrude through cover. For a high-angle shot
        // lob() checks the full trajectory from the muzzle to first impact.
        lines.clear[i]=(tip==origin || clearFire(origin,tip,u.id,target)) &&
                       (indirect || clearFire(tip,hit,u.id,target));
    };
    float yaw=u.yaw,pitch=u.pitch,elevation=u.elevation;
    if(predict) {
        const auto aim=hit-origin;
        const float span=length(flat(aim));
        yaw=heading(aim);
        pitch=titan::syncmath::atan2(aim.y,span);
        if(u.kit.secondary) elevation=titan::syncmath::atan2(100.f,span);
    }
    if(!isVehicle(u.role)) {
        // Follow the elevated barrel rather than projecting it into the slope.
        const auto axis=forward(yaw)*titan::syncmath::cos(pitch)+up*titan::syncmath::sin(pitch);
        switch(u.role) {
        case Role::Crucible: test(0,origin+forward(yaw)*2.65f+up*2.65f,true); break;
        case Role::Tempest:
        case Role::Resonator: test(0,origin+axis*4.4f); break;
        case Role::Tank: test(0,u.pos+up*3.65f+axis*5.85f); break;
        case Role::GunnerBot:
        case Role::FlameBot:
        case Role::LaserBot: test(0,u.pos+up*2.8f+axis*2.4f); break;
        case Role::Submarine: test(0,u.pos+up*1.3f+axis*4.8f); break;
        case Role::FlameTank: test(0,origin+axis*6.8f); break;
        case Role::Grenadier:
            test(0,origin+up*.9f,true);
            if(lines.clear[0]) lines.clear[0]=grenadePath(lines.muzzle[0],hit,u.id,target);
            break;
        case Role::AtlasLauncher:
            if(predict || (u.deployment>=1 && u.rearmTicks==0))
                test(0,u.pos+up*14.7f-forward(u.baseYaw)*4.7f,true);
            break;
        case Role::Bastion:
            if(u.deployment==1) test(0,u.pos+up*6.6f+forward(yaw)*7.7f,true);
            else test(0,u.pos+up*4.2f+axis*6.9f);
            break;
        case Role::Gunboat:
        case Role::Corvette:
            if(predict) {
                auto boat=u;
                boat.yaw=yaw;
                boat.pitch=pitch;
                test(0,gunboatMuzzle(boat,time));
            } else test(0,gunboatMuzzle(u,time));
            break;
        default:
            lines.muzzle[0]=origin;
            lines.clear[0]=true;
            break;
        }
        return lines;
    }
    // Only the rocket rack can engage aircraft. An artillery chassis
    // must close to side-gun range before those guns can join in.
    const auto* contact=find(target);
    const bool sides=(!contact || !air(*contact)) &&
        ((!u.kit.secondary && u.design.roof!=3) || distance<=sideReach(u.kit.left+u.kit.right)+sensorBonus(u.team));
    const bool rack=(u.design.roof<=1 || u.design.roof==3 || u.design.roof==4) &&
                    (predict || u.ready[2]<=ticks);
    if(!rack && (!sides || (!predict && u.ready[0]>ticks && u.ready[1]>ticks))) return lines;
    const auto pose=titan::animateRig(u.team==0?0:1,{u.pos,u.velocity,yaw,pitch,u.phase,
        u.recoil,u.hurt,0,time,u.kit,u.heavyRecoil,u.baseYaw,elevation,u.recoilRight,ground()});
    for(int i=0;sides && i<2;++i) {
        if(!predict && u.ready[i]>ticks) continue;
        test(i,i?pose.gun:pose.gunLeft);
        if(predict && lines.clear[i]) return lines;
    }
    if(rack) test(2,u.design.roof==3?origin:pose.missile,u.kit.secondary!=0);
    return lines;
}

namespace {
bool heavyMortar(const Battle& battle,const Unit& u) {
    return u.design.roof==4 || (u.role==Role::Strider && battle.surveySupport(u.team));
}
}

void Battle::fire(Unit& u,Vec3 hit,int targetId,float distance,int shelter,Vec3 port) {
    FireLines lines;
    if(shelter>=0) {
        // The firing port has already been checked against all other cover.
        lines.muzzle[0]=port;
        lines.clear[0]=true;
    } else lines=fireLines(u,hit,targetId,distance,false);
    if(!lines.any()) return;
    auto strike=[&](float damage,bool machineGun=false) {
        dealDamage(u.id,u.team,targetId,damage*firepower(u),machineGun);
    };
    const auto tip=lines.muzzle[0];
    if(u.role==Role::Tempest) {
        const auto* target=find(targetId);
        if(!validArcTarget(target,ticks) || allied(target->team,u.team)) return;
        auto& victim=units[target-units.data()];
        u.ready[0]=ticks+5*tickRate;
        u.recoil=1;
        victim.stunnedUntil=ticks+shockTicks;
        victim.velocity={};
        strike(65.f);
        effects.push_back({Fx::Arc,tip,hit,u.team,0,.32f,u.role});
        return;
    }
    if(u.role==Role::Crucible) {
        u.ready[0]=ticks+5*tickRate;
        u.recoil=1;
        lob(u,tip,hit,targetId,shelter);
        return;
    }
    if(u.role==Role::Grenadier || u.role==Role::AtlasLauncher) {
        const bool atlas=u.role==Role::AtlasLauncher;
        if(atlas) u.rearmTicks=atlasReload;
        u.ready[0]=ticks+(atlas?atlasReload:2*tickRate);
        u.recoil=1;
        lob(u,tip,hit,targetId,shelter);
        return;
    }
    if(u.role==Role::Gunboat && u.design.left>=3) {
        const bool rotary=u.design.left==3;
        u.ready[0]=ticks+(rotary?6:tickRate);
        const auto muzzle=transformPoint(gunboatPose(u,time).barrels,{0,0,-gunLength});
        fireBattery(rotary,u.id,u.team,targetId,muzzle,hit,firepower(u),true);
        u.recoil=1;
        return;
    }
    if(u.role==Role::LaserBot) {
        u.ready[0]=ticks+36;
        u.recoil=1;
        laserHit(*this,u.id,u.team,targetId,52.f*firepower(u),tip,hit,u.role);
        return;
    }
    if(u.role==Role::Resonator) {
        u.ready[0]=ticks+3*tickRate;
        u.recoil=1;
        const auto axis=normalize(flat(hit-tip),forward(u.yaw));
        Vec3 end=hit;
        // Continue through a mobile target until the next solid obstruction.
        const bool mobile=find(targetId)!=nullptr;
        if(mobile) {
            for(float d=range(tip,hit)+2;d<=unitRange(u)-4.4f;d+=2) {
                auto p=tip+axis*d;
                p.y=groundHeight(ground(),p)+3.f;
                if(!clearFire(tip,p,u.id,-1)) break;
                end=p;
            }
        }
        Effect pulse{Fx::Sonic,tip,end,u.team,0,sonicCharge+std::max(1.f,range(tip,end))/sonicSpeed,u.role};
        pulse.shooter=u.id;
        pulse.shotPower=firepower(u);
        if(!mobile) pulse.sonicSite=targetId;
        effects.push_back(pulse);
        return;
    }
    if(u.role==Role::Tank || u.role==Role::GunnerBot) {
        const bool tank=u.role==Role::Tank;
        u.ready[0]=ticks+(tank?65:15);
        u.recoil=1;
        if(tank) u.heavyRecoil=1;
        strike(tank?100.f:22.f,!tank);
        effects.push_back({tank?Fx::Cannon:Fx::Bullet,tip,hit,u.team,0,tank?.24f:.12f,u.role});
        return;
    }
    if(u.role==Role::Submarine) {
        u.ready[0]=ticks+90;
        u.revealedUntil=ticks+submergedDelay;
        u.recoil=1;
        strike(176.f);
        effects.push_back({Fx::Rocket,tip,hit,u.team,0,.39f,Role::Submarine});
        return;
    }
    if(u.role==Role::Bastion) {
        if(u.deployment==1) {
            lob(u,tip,hit,targetId);
            u.ready[0]=ticks+3*tickRate;
        } else {
            strike(162.f);
            effects.push_back({Fx::Cannon,tip,hit,u.team,0,.22f,Role::Bastion});
            u.ready[0]=ticks+78;
        }
        u.heavyRecoil=u.recoil=1;
        return;
    }
    if (u.role==Role::FlameTank || u.role==Role::FlameBot) {
        u.ready[0]=ticks+(u.role==Role::FlameBot?24:15);
        u.recoil=1;
        ignite(u.team,shelter>=0?shelter:u.id,targetId,tip,hit,&u);
        return;
    }
    if(bomber(u)) {
        if (u.bombs>0) {
            // Reuse the delayed explosive impact, with a steep drop instead
            // of the high artillery arc. The bomb does not follow a moving target.
            auto point=hit;
            if(auto* victim=find(targetId)) point=victim->pos+up*.4f;
            else if(auto* structure=building(targetId)) point.y+=spec(structure->type).half.y;
            Effect bomb{Fx::Shell,u.pos+up*.8f,point,u.team,0,.52f,Role::Helicopter};
            bomb.arc=5.f;
            bomb.shooter=u.id;
            bomb.shotPower=firepower(u);
            effects.push_back(bomb);
            --u.bombs;
            u.ready[0]=ticks+19;
        }
        if(!u.bombs) {
            u.returnTarget=targetId;
            u.lastContact=hit;
            u.recall=true;
            u.attackMove=false;
            u.focus=u.target=-1;
            u.path.clear();
        }
        return;
    }
    if (!isVehicle(u.role)) {
        const bool boat=u.role==Role::Gunboat || u.role==Role::Corvette;
        const bool laser=air(u) && u.design.left==1;
        const bool missile=boat && (u.design.left==1 || u.role==Role::Corvette);
        const bool rocket=u.role==Role::Rocketeer || missile;
        u.ready[0]=ticks+(missile?90:boat?45:laser?24:air(u)?8:rocket?90:12);
        u.recoil=1;
        if(laser) laserHit(*this,u.id,u.team,targetId,32.f*firepower(u),tip,hit);
        else {
            strike(missile?178.f:boat?83.f:rocket?108.f:9.f,!boat && !rocket);
            effects.push_back({rocket?Fx::Rocket:Fx::Bullet,tip,hit,u.team,0,rocket?.25f:.1f});
        }
        return;
    }
    for(int i=0;i<2;++i) {
        if(!lines.clear[i]) continue;
        const bool laser=(i ? u.kit.right : u.kit.left)!=0;
        u.ready[i]=ticks+(laser ? 25 : 8);
        const float damage=u.role==Role::Strider?38.f:laser?20.f:6.f;
        if(laser) laserHit(*this,u.id,u.team,targetId,damage*firepower(u),lines.muzzle[i],hit);
        else {
            effects.push_back({Fx::Bullet,lines.muzzle[i],hit,u.team,0,.09f});
            strike(damage,true);
        }
        (i ? u.recoilRight : u.recoil)=1;
    }
    if(!lines.clear[2]) return;
    if(u.design.roof==3) {
        // Renew the artillery mark silently. The HUD reads it via designated().
        u.ready[2]=ticks+tickRate;
        return;
    }
    if (u.kit.secondary) {
        lob(u,lines.muzzle[2],hit,targetId);
        u.ready[2]=ticks+(heavyMortar(*this,u)?4:6)*tickRate;
    } else {
        u.ready[2]=ticks+5*tickRate;
        for (float x : {-1.5f,-.5f,.5f,1.5f}) {
            const Vec3 offset=forward(u.yaw+tau*.25f)*x;
            effects.push_back({Fx::Rocket,lines.muzzle[2]+offset,hit+offset,u.team,0,.24f});
        }
        strike(4.f*31.f);
    }
    u.heavyRecoil=1;
}

// Match the launcher's impact point and collision sampling before a
// grenadier stops moving or commits to firing from a window.
bool Battle::grenadePath(Vec3 from,Vec3 hit,int source,int target) const {
    if(const auto* v=find(target)) hit=v->pos+up*.4f;
    Effect shell{Fx::Shell,from,hit,0,0,1,Role::Grenadier};
    shell.arc=grenadeArc;
    for(int i=1;i<=arcSteps;++i) {
        const auto p=shell.trajectory(float(i)/arcSteps);
        if(!clearFire(from,p,source,target)) return false;
        from=p;
    }
    return true;
}

void Battle::lob(const Unit& u,Vec3 muzzle,Vec3 hit,int targetId,int shelter) {
    const int source=shelter>=0?shelter:u.id;
    const bool grenade=u.role==Role::Grenadier,atlas=u.role==Role::AtlasLauncher;
    const float duration=grenade?.45f+range(u.pos,hit)/95.f:atlas?1.6f+range(u.pos,hit)/140.f:.8f+range(u.pos,hit)/105.f;
    Effect shell{Fx::Shell,muzzle,hit,u.team,0,duration,u.role};
    shell.shooter=u.id;
    if(grenade) shell.arc=grenadeArc;
    if(atlas) shell.arc=198.f;
    if(u.role==Role::Crucible) shell.arc=70.f;
    const bool marked=!grenade && designated(u.team,targetId);
    shell.shotPower=firepower(u)*(heavyMortar(*this,u)?1.8f:1.f)*(marked?1.15f:1.f);
    if(auto* v=find(targetId); v && !air(*v)) {
        shell.to=v->pos+up*.4f;
        // Extrapolate the last observed velocity only at launch, never
        // steer a projectile after a turn, a jam or the spotter's death.
        if(marked) {
            Vec3 lead=flat(v->velocity)*duration;
            if(!v->path.empty() && length(lead)>range(v->pos,v->path.front()))
                lead=flat(v->path.front()-v->pos);
            const auto aim=v->pos+lead;
            if(passable(aim,mobility(*v))) shell.to=surface(ground(),*v,aim)+up*.4f;
        }
    }
    Vec3 prev=shell.from;
    for(int i=1;i<=arcSteps;++i) {
        const float t=float(i)/arcSteps;
        const Vec3 p=shell.trajectory(t);
        if(!clearFire(prev,p,source,targetId)) {
            // Find the last clear point. Restricting the parabola to
            // [0, fraction] scales its quadratic term by fraction².
            float fraction=float(i-1)/arcSteps,blocked=t;
            for(int j=0;j<8;++j) {
                const float probe=(fraction+blocked)*.5f;
                if(clearFire(prev,shell.trajectory(probe),source,targetId)) fraction=probe;
                else blocked=probe;
            }
            shell.to=shell.trajectory(fraction);
            shell.arc*=fraction*fraction;
            shell.duration=std::max(dt,duration*fraction);
            break;
        }
        prev=p;
    }
    if(!grenade) traceLaunch(u);
    effects.push_back(shell);
}

void Battle::updateEffects() {
    std::vector<Effect> resonances;
    for (auto& e:effects) {
        e.age+=dt;
        if(e.kind==Fx::Sonic) {
            if(e.age<sonicCharge) continue;
            const float span=range(e.from,e.to);
            const auto axis=normalize(flat(e.to-e.from),Vec3{0,0,-1});
            const float front=e.sonicProgress()*span;
            const float back=std::max(0.f,front-sonicSpeed*dt);
            auto strike=[&](int id,Vec3 p,bool solid) {
                auto& hits=e.sonicHits;
                const auto slot=std::find(hits.begin(),hits.end(),0);
                if(slot==hits.end() || std::find(hits.begin(),slot,id)!=slot) return;
                const float power=sonicDamage[slot-hits.begin()]*e.shotPower;
                const float dealt=dealDamage(e.shooter,e.team,id,solid?power*.6f:power);
                if(dealt<=0) return;
                *slot=id;
                auto& impact=resonances.emplace_back(Fx::Resonance,p,p,e.team,0.f,.54f,Role::Resonator);
                impact.shooter=id;
                impact.shotPower=dealt;
            };
            // Resolve contacts in travel order even when several share a tick.
            // A small overlap catches units moving toward the advancing front.
            std::array<std::pair<float,const Unit*>,3> near{};
            for(const auto& v:units) {
                if(e.sonicHits.back()) break;
                if(v.hp<=0 || air(v) || allied(v.team,e.team) ||
                   std::find(e.sonicHits.begin(),e.sonicHits.end(),v.id)!=e.sonicHits.end()) continue;
                const auto delta=flat(v.pos-e.from);
                const float d=dot(delta,axis);
                if(d<std::max(0.f,back-.7f) || d>front || length(delta-axis*d)>sonicWidth(d) ||
                   !canSeeUnit(e.team,v) || !clearFire(e.from,centerOfUnit(v),e.shooter,v.id)) continue;
                std::pair<float,const Unit*> candidate{d,&v};
                for(auto& slot:near) if(!slot.second || candidate.first<slot.first) {
                    std::swap(slot,candidate);
                    if(!candidate.second) break;
                }
            }
            for(const auto& contact:near) if(auto v=contact.second) strike(v->id,centerOfUnit(*v),false);
            if(e.age>=e.duration && e.sonicSite>=0 && clearFire(e.from,e.to,e.shooter,e.sonicSite))
                strike(e.sonicSite,e.to,true);
            continue;
        }
        if(e.kind==Fx::Rocket && e.structure==Structure::Missile) {
            // Only steer while the contact remains observable. Hidden subs
            // and abandoned targets cannot be hit by following a stale ID.
            if(const auto* v=find(e.shooter)) {
                if(v->hp<=0 || !canSeeUnit(e.team,*v)) e.shooter=-1;
                else e.to=centerOfUnit(*v);
            } else if(e.shooter>=0 && e.shooter<cityTargetBase && !building(e.shooter)) {
                // A passenger is absent from the battlefield. Never reacquire
                // its ID on unloading. Buildings and city lots are fixed targets.
                e.shooter=-1;
            }
            if(e.age>=e.duration) {
                if(e.shooter>=0) dealDamage(-1,e.team,e.shooter,e.shotPower);
                e={Fx::Impact,e.to,e.to,e.team,0,.35f};
            }
            continue;
        }
        // Six thermal pulses at half-second intervals. Use the same cover and
        // attribution rules as the initial hit, but re-query moving targets.
        const bool burning=e.kind==Fx::Slag;
        if(burning) {
            if(int(2*e.age)==int(2*(e.age-dt))) continue;
        } else if(e.kind!=Fx::Shell || e.age<e.duration) continue;
        // Only the volume containing the detonation may be crossed by the
        // blast. The original target may have disappeared during flight.
        int origin=-1;
        for(const auto& b:buildings)
            if(intersects(e.to,e.to,{center(b),spec(b.type).half},0)) {origin=b.id;break;}
        if(origin<0) for(int i=0;i<citySiteCount;++i)
            if(city[i].hp>0 && intersects(e.to,e.to,obstacles[i],0)) {origin=cityTargetBase+i;break;}
        const bool bomb=e.role==Role::Helicopter;
        const bool grenade=e.role==Role::Grenadier,atlas=e.role==Role::AtlasLauncher;
        const bool crucible=e.role==Role::Crucible;
        const float radius=crucible?slagRadius:grenade?10.f:atlas?22.f:bomb?14.f:18.f;
        const float damage=e.shotPower*(crucible?(burning?32.f:165.f):grenade?125.f:atlas?800.f:bomb?245.f:e.role==Role::Bastion?490.f:180.f);
        for (Unit& v:units) if (!allied(v.team,e.team)) {
            // Surface splash cannot reach a passing aircraft. Preserve a
            // direct airburst inside its hull for shells and bombs.
            if(air(v) && (crucible || grenade || atlas || length(centerOfUnit(v)-e.to)>unitSize(v))) continue;
            if(v.role==Role::Submarine && !canSeeUnit(e.team,v)) continue;
            const float dist=crucible?range(v.pos,e.to):length(v.pos-e.to);
            if (dist<radius && clearFire(e.to,centerOfUnit(v),origin,v.id))
                dealDamage(e.shooter,e.team,v.id,damage*(1-dist/radius));
        }
        for (auto& b:buildings) if (!allied(b.team,e.team)) {
            // Blast falloff starts at the closest point on the building,
            // including the roof when an airburst is above its footprint.
            const auto half=spec(b.type).half;
            const float vertical=std::max(0.f,std::abs(e.to.y-center(b).y)-half.y);
            const float dist=titan::syncmath::hypot(distanceTo(e.to,b),vertical);
            if (dist<radius && clearFire(e.to,center(b),origin,b.id))
                dealDamage(e.shooter,e.team,b.id,damage*(1-dist/radius));
        }
        for(int i=0;i<int(wildlife.size());++i) {
            const auto& a=wildlife[i];
            const float d=length(a.pos-e.to);
            if(a.hp>0 && d<radius && clearFire(e.to,a.aim(),origin,animalTargetBase+i))
                dealDamage(e.shooter,e.team,animalTargetBase+i,damage*(1-d/radius));
        }
        blastCity(e.to,radius,damage,e.team,e.shooter,origin);
        if(burning) continue;
        if(crucible && waterDepth(ground(),e.to)<=0) {
            const auto bed=onGround(ground(),e.to)+up*.45f;
            Effect pool{Fx::Slag,bed,bed,e.team,0,slagLifetime,e.role};
            pool.shooter=e.shooter;
            pool.shotPower=e.shotPower;
            e=pool;
        } else e={Fx::Explosion,e.to,e.to,e.team,0,2.1f};
    }
    effects.insert(effects.end(),resonances.begin(),resonances.end());
    retireEffects(dt);
}

void Battle::objectives() {
    for (Relay& r : relays) {
        // Allied occupants do not contest each other or steal an owned rig.
        // Keep the current claimant while present, otherwise hand progress
        // to an ally in the ring.
        int team=-1;
        r.contested=false;
        for (const Unit& u:units) {
            if (air(u) || mobility(u)==Mobility::Water || range(u.pos,r.pos)>relayRadius) continue;
            if (team>=0 && !allied(team,u.team)) { r.contested=true; break; }
            if (team<0 || u.team==r.capturing) team=u.team;
        }
        if (r.contested) continue;
        if (team<0 || allied(team,r.owner) || (r.capturing>=0 && !allied(team,r.capturing))) {
            r.progress=std::max(0.f,r.progress-dt*.3f);
            if (r.progress==0) r.capturing=-1;
            continue;
        }
        r.capturing=team;
        r.progress+=dt*.2f;
        if (r.progress>=.99999f) {
            r.owner=team;
            r.capturing=-1;
            r.progress=0;
        }
    }
    if (ticks%tickRate!=0) return;
    for (int team=0;team<settings.players;++team) {
        int held=0;
        for (const Relay& r : relays) if (r.owner==team) ++held;
        const int income=std::min(5*held,std::max(0,capacity[team]-credits[team]));
        stats[team].income+=income;
        credits[team]+=income;
    }
}

void Battle::wreck(const Unit& u) {
    reclaim(u);
    visitUnitAndPassengers(u,[&](const Unit& victim) {
        ++stats[victim.team].lost;
        // Embarked units retain their boarding coordinates until they unload.
        const auto pos=&victim==&u?u.pos:onGround(ground(),u.pos);
        effects.push_back({Fx::Wreck,pos,pos+(centerOfUnit(victim)-victim.pos),victim.team,0,
            unitSize(victim)<2?.66f:1.85f,victim.role,Structure::Count,victim.design,
            victim.yaw,victim.baseYaw,victim.phase,{victim.deployment,victim.rearmTicks>0?1.f:0.f,0}});
    });
}

void Battle::wreck(const Building& b) {
    effects.push_back({Fx::Wreck,b.pos,center(b),b.team,0,2.45f,
        Role::Rifleman,b.type,{},b.yaw,0.f,b.progress});
}

#include "wildlife.inc"

void Battle::sampleReport() {
    // Keep the opening and halve the sampling frequency in very long games.
    if(history.size()==reportLimit) {
        for(int i=1;i<reportLimit/2;++i) history[i]=history[i*2];
        history.resize(reportLimit/2);
        sampleInterval*=2;
    }
    auto& point=history.emplace_back();
    point.tick=ticks;
    for(int p=0;p<settings.players;++p)
        point.byColor[settings.colors[p]]={stats[p],credits[p],count(p)};
}

void Battle::step() {
    if (winner>=0) return;
    if(history.empty()) sampleReport(); // Resuming a pre-history save.
    time=float(++ticks)*dt;
    weather=weatherAt(arena,ticks,settings.weatherMode);
    updateMines();
    updateEffects();
    for (int team=0;team<settings.players;++team) {
        // Spread construction searches and long routes across frames in large
        // skirmishes. All armies receive their opening orders on tick one.
        const auto level=settings.difficulty[team];
        const int interval=decisionTicks(level);
        const int offset=settings.players>2 ? team*interval*3/40 : 0;
        if (autoplay[team] && !defeated[team] &&
            (ticks==1 || (ticks>=interval && ticks%interval==offset))) think(team);
    }
    economy();
    for (Unit& u:units) advance(u);
    defendShelters();
    updateWildlife();
    // End-of-tick damage lets opposing units destroy each other simultaneously.
    creditDamage();
    for(auto& a:wildlife) if(a.incoming>0) {
        a.hp=std::max(0.f,a.hp-a.incoming);
        a.incoming=0;
        if(a.hp<=0) {
            a.deathTick=ticks;
            a.threat=-1;
            a.speed=0;
        }
    }
    for (Unit& u:units) if (u.incoming>0) {
        u.hp-=u.incoming;
        u.hurt=std::min(1.f,u.hurt+.18f+u.incoming*.004f);
        u.incoming=0.f;
        if (u.hp<=0) wreck(u);
    }
    std::vector<std::pair<int,titan::Cover>> collapsed;
    for (auto& b:buildings) {
        if(b.incoming>0 && baseBuilding(b.type)) baseHitAt[b.team]=ticks;
        b.hp-=b.incoming;
        b.incoming=0.f;
        if (b.hp<=0) wreck(b);
        if (b.hp<=0 && occupants(b.id)) collapsed.emplace_back(b.id,foundation(b));
    }
    // Finish incoming fire first. Earning a rank cannot undo a fatal shot.
    for(auto& u:units) promote(u);
    for(auto& [id,crew]:garrisons) for(auto& u:crew) promote(u);
    bool captured=false;
    for (auto& u:units) if(!u.stunned(ticks)) captured|=finishService(u);
    std::erase_if(units,[](const Unit& u){return u.hp<=0;});
    for(auto& site:buildings) if(site.hp<=0 && !site.queue.empty()) retireLine(site);
    const bool removed=std::erase_if(buildings,[](const Building& b){return b.hp<=0;})!=0;
    if (captured || removed) {
        const auto oldCount=buildings.size();
        updateVictory();
        if (removed || oldCount!=buildings.size()) buildGraph();
        refresh();
    }
    updateCity();
    for(const auto& [id,box]:collapsed) releaseCrew(id,box,true);
    updateGarrisons();
    updateBoarding();
    separate();
    launchHarvesters();
    objectives();
    if(settings.mission) convoy::advance(*this);
    updateDepots();
    if(winner<0) updateWorks();
    updateRescue();
    recordImpacts();
    updateSight();
    if(winner>=0 || ticks-history.back().tick>=sampleInterval) sampleReport();
}

} // namespace tc
