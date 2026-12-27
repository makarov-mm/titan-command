#include "battle.hpp"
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
constexpr float tau = 2.f * titan::kPi<float>;
constexpr float edge = titan::kLimit - unitRadius;
constexpr Vec3 up{0,1,0};
Vec3 flat(Vec3 v) { return {v.x,0,v.z}; }
float range(Vec3 a, Vec3 b) { return length(flat(b-a)); }
float heading(Vec3 v) { return std::atan2(v.x,-v.z); }
Vec3 forward(float a) { return {std::sin(a),0,-std::cos(a)}; }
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
bool terrainClear(Arena arena, Vec3 a, Vec3 b) {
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

bool validDesign(Design d) {
    return d.drive>=0 && d.drive<=3 && d.hull>=0 && d.hull<=1 &&
        d.left>=0 && d.left<=1 && d.right>=0 && d.right<=1 && d.roof>=0 && d.roof<=1;
}
bool air(const Unit& u) { return u.role==Role::Helicopter; }
Vec3 surface(Arena arena,const Unit& u,Vec3 p) {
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
    Vec3 d=flat(p-b.pos);
    const Vec3 h=spec(b.type).half;
    const float k=std::max(std::abs(d.x)/(h.x+6.f),std::abs(d.z)/(h.z+6.f));
    return k<.001f ? b.pos+Vec3{0,0,h.z+6.f} : b.pos+d/k;
}
bool selected(const std::vector<int>& ids, const Unit& u) {
    return !u.team && std::find(ids.begin(),ids.end(),u.id)!=ids.end();
}
Blueprint orderType(Role r,Design d) { return r==Role::Custom ? spec(d) : spec(r); }
} // namespace

const StructureSpec& spec(Structure type) {
    // Cost, net power, construction seconds, HP, half extents, weapon range.
    static constexpr StructureSpec catalog[] = {
        {"Headquarters",       850,  20,22,6500,{14,6,9}, 0},
        {"Power plant",        220, 100, 8,1800,{ 6,6,5}, 0},
        {"Refinery",           400, -25,12,2700,{ 9,6,7}, 0},
        {"Barracks",           180, -10, 7,1600,{ 6,4,5}, 0},
        {"Factory",            480, -30,14,3100,{ 9,5,7}, 0},
        {"Silo",               100,   0, 5,1250,{ 4,5,4}, 0},
        {"Radar",              210, -15, 8,1300,{ 5,7,5}, 0},
        {"Repair pad",         230, -15, 8,1750,{ 7,2,6}, 0},
        {"Shipyard",           360, -20,11,2450,{ 9,5,9}, 0},
        {"Helipad",            360, -20,11,1900,{ 7,2,7}, 0},
        {"Machine gun turret", 140, -10, 6,1350,{ 3,3,3},46},
        {"Cannon",             230, -15, 9,1750,{ 4,3,4},63},
        {"Missile battery",    310, -20,11,1500,{ 4,4,4},76}
    };
    return catalog[int(type)];
}
const Blueprint& spec(Role role) {
    static constexpr Blueprint catalog[] = {
        {"Brawler",   120,  8,  8.5f, 1500, 40, {1,0,0,0}, {2,1,0,0,0}},
        {"Flanker",    90,  6, 15.f,  1000, 48, {2,1,0,0}, {1,0,1,0,0}},
        {"Marksman",  140,  9, 11.f,  1150, 69, {0,1,1,0}, {2,0,1,1,0}},
        {"Artillery", 170, 11, 15.f,  1000, 94, {2,0,0,1}, {1,0,0,0,1}},
        {"Rifleman",   35,  3, 10.f,   310, 34, {}},
        {"Rocketeer",  60,  4,  9.f,   360, 52, {}},
        {"Engineer",   60,  5, 10.f,   320,  0, {}},
        {"Harvester", 180,  9, 12.f,  1400,  0, {2,0,0,0}},
        {"Gunboat",   160,  9, 17.f,  1100, 58, {2,0,0,0}},
        {"Scout helicopter",155,9,23.f,670, 50, {}},
        {"Custom",     80,  6, 19.f,   820, 40, {2,0,0,0}}
    };
    return catalog[int(role)];
}
Blueprint spec(Design d) {
    if (!validDesign(d)) d={};
    constexpr int chassisCost[]{0,15,20,45};
    constexpr float speed[]{19,15,11,18}, armor[]{820,1000,1150,940};
    const int lasers=d.left+d.right;
    const int cost=80+chassisCost[d.drive]+40*d.hull+20*lasers+65*d.roof;
    titan::Loadout kit{d.drive==2 ? d.hull : 2,d.left,d.right,d.roof};
    return {"Custom",cost,float((cost+14)/15),speed[d.drive]*(d.hull?.78f:1.f),
            armor[d.drive]+400*d.hull,d.roof?94.f:lasers==2?69.f:lasers==1?48.f:40.f,kit,d};
}
Structure producer(Role role) {
    if (role>=Role::Rifleman && role<=Role::Engineer) return Structure::Barracks;
    if (role==Role::Harvester) return Structure::Refinery;
    if (role==Role::Helicopter) return Structure::Helipad;
    if (role==Role::Gunboat) return Structure::Shipyard;
    return Structure::Factory;
}
float unitSize(const Unit& u) {
    if (u.role>=Role::Rifleman && u.role<=Role::Engineer) return 1.5f;
    if (u.role==Role::Gunboat) return 5.8f;
    if (air(u)) return 4.f;
    return unitRadius;
}
Vec3 centerOfUnit(const Unit& u) {
    float height = u.kit.drive==2 ? 5.84f : u.kit.drive==1 ? 8.55f : 8.86f;
    if (!isVehicle(u.role)) height = u.role==Role::Harvester ? 3.5f : 2.2f;
    return u.pos+up*height;
}

void Battle::reset(Arena location) {
    *this = Battle{};
    arena = location;
    credits = {1400,1400};
    nextRaid = {75*tickRate,75*tickRate};
    effects.reserve(128);
    for (int i : {0,1}) bases[i]=onGround(arena,titan::foundrySites[i]);
    relays[0].pos = onGround(arena,{-59,0,-4});
    relays[1].pos = onGround(arena,{-3,0,-8});
    relays[2].pos = onGround(arena,{57,0,10});
    // The shore drill faces the navigable approach, within naval gun range.
    constexpr Vec3 shoreDrill[]={{40,0,-12},{-39,0,-18},{34,0,9},
                                 {39,0,4},{-39,0,-12},{-45,0,-26}};
    const bool east=titan::coasts[int(arena)].side>0;
    relays[east?2:0].pos=onGround(arena,shoreDrill[int(arena)]);
    for (int t : {0,1}) place(Structure::HQ,t,bases[t],true);
    for (int t : {0,1}) {
        auto initial=[&](Structure type,Vec3 offset) {
            for (int ring=0;ring<=20;++ring) for (int k=0;k<=ring*6;++k) {
                Vec3 p=bases[t]+offset+forward(tau*k/(ring*6.f+1))*(ring*2.f);
                if (!canBuild(type,p,t)) {
                    place(type,t,p,true);
                    return;
                }
            }
        };
        if(t && east) {
            initial(Structure::Refinery,{-32,0,0});
            initial(Structure::Factory,{-62,0,0});
            initial(Structure::Power,{-42,0,-10});
        } else {
            initial(Structure::Refinery,{32,0,0});
            initial(Structure::Factory,{-32,0,0});
            initial(Structure::Power,{t?49.f:50.f,0,0});
        }
    }
    buildGraph();
    refresh();
    std::vector<Vec3> taken;
    const float coast=east?1.f:-1.f;
    // Place the north field on the same side of each warehouse or ridge
    // as the refinery exit. Short opening hauls keep both economies viable.
    constexpr Vec3 northMine[]={{-20,0,-90},{60,0,-81},{13,0,-86},
                                {-18,0,-85},{72,0,-78},{62,0,-75}};
    for (Vec3 p : {Vec3{39,0,79}, northMine[int(arena)], {-32,0,76},{east?-56.f:20.f,0,-66},
                   {-85*coast,0,-17},{36*coast,0,30},{5,0,34},{-13,0,-44}}) {
        const Vec3 site=slot(p,taken);
        fields.push_back({site,4800,4800});
        taken.push_back(site);
    }
    for (int team : {0,1}) {
        constexpr Role formation[] = {Role::Brawler, Role::Flanker, Role::Brawler,
                                      Role::Marksman, Role::Artillery, Role::Marksman};
        const float dir=team ? 1.f : -1.f;
        for (int i=0;i<6;++i) {
            Vec3 offset{(i%3-1)*15.f,0,dir*(i<3 ? 36.f : 21.f)};
            const Vec3 p=slot(bases[team]+offset,taken);
            deploy(formation[i],team,p);
            taken.push_back(p);
        }
        for (const auto& b:buildings) if (b.team==team && b.type==Structure::Refinery) {
            Vec3 p=slot(b.pos+Vec3{0,0,dir*15},taken);
            deploy(Role::Harvester,team,p);
            taken.push_back(p);
        }
    }
    effects.clear();
}

void Battle::deploy(Role role,int team,Vec3 position,Design d,std::string planName) {
    Unit& u=units.emplace_back();
    auto type=orderType(role,d);
    u.id=nextId++;
    u.team=team;
    u.role=role;
    u.pos=surface(arena,u,position);
    u.kit=type.kit;
    u.design=type.design;
    u.planName=std::move(planName);
    u.range=type.range;
    u.speed=type.speed;
    u.hp=u.maxHp=type.hp;
    u.baseYaw=u.yaw=team ? tau*.5f : 0;
    u.gathering=role==Role::Harvester;
    u.elevation=u.kit.secondary ? .7f : 0.f;
    effects.push_back({Fx::Spawn,u.pos,u.pos,team,0,.8f});
}

int Battle::count(int team) const {
    return int(std::count_if(units.begin(),units.end(),[&](const Unit& u){return u.team==team;}));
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
    for (size_t i=0;i<obstacles.size();++i) {
        if (i>=countStatic) {
            const int id=buildings[i-countStatic].id;
            if (id==source || id==target) continue;
        }
        if (intersects(a,b,obstacles[i],0)) return false;
    }
    return terrainClear(arena,a,b);
}
bool Battle::passable(Vec3 p,Mobility m) const {
    const float radius=m==Mobility::Water?5.8f:unitRadius;
    const float limit=titan::kLimit-radius;
    if(!(std::abs(p.x)<=limit && std::abs(p.z)<=limit)) return false;
    if(m==Mobility::Air) return true;
    if(m==Mobility::Land && waterDepth(arena,p)>-radius) return false;
    if(m==Mobility::Water && waterDepth(arena,p)<radius) return false;
    for(const auto& b:obstacles)
        if(std::abs(b.center.x-p.x)<=b.half.x+radius &&
           std::abs(b.center.z-p.z)<=b.half.z+radius) return false;
    return true;
}

bool Battle::traversable(Vec3 a,Vec3 b,Mobility m) const {
    if(!passable(a,m) || !passable(b,m)) return false;
    if(m==Mobility::Air) return true;
    const float radius=m==Mobility::Water?5.8f:unitRadius;
    for(const auto& box:obstacles) if(intersects(a,b,box,radius)) return false;
    if(m==Mobility::Hover) return true;
    return titan::clearsShore(arena,a,b,m==Mobility::Water?1.f:-1.f,radius);
}

bool Battle::formation(std::vector<Unit*> squad, Vec3 dest, bool engage) {
    if (squad.empty()) return false;
    const auto m=mobility(*squad.front());
    bool assigned=false;
    const int size = int(squad.size());
    const int columns = int(std::ceil(std::sqrt(float(size))));
    const int rows = (size+columns-1)/columns;
    Vec3 origin{};
    for (const auto* u : squad) origin += u->pos;
    Vec3 face = normalize(flat(dest-origin/float(size)),{0,0,-1});
    Vec3 side{-face.z,0,face.x};
    std::vector<Vec3> taken;
    for (int i=0; i<size; ++i) {
        const int row = i/columns, width = std::min(columns,size-row*columns);
        const Vec3 offset = (i%columns-(width-1)*.5f)*side + ((rows-1)*.5f-row)*face;
        const Vec3 p = slot(dest+offset*(m==Mobility::Water?13.f:11.f),taken,m);
        taken.push_back(p);
        auto nearest = std::min_element(squad.begin(),squad.end(),[&](Unit* a, Unit* b) {
            return range(a->pos,p)<range(b->pos,p);
        });
        Unit& u = **nearest;
        squad.erase(nearest);
        auto path=route(u.pos,p,m);
        if(path.empty()) continue;
        assigned=true;
        u.path=std::move(path);
        u.repairId=-1;
        if (u.role==Role::Harvester) { u.gathering=true; u.manualTravel=true; u.retry=ticks; }
        u.focus = u.target = -1;
        u.attackMove = engage;
        u.nextScan = ticks;
    }
    return assigned;
}

const char* Battle::move(const std::vector<int>& ids,Vec3 dest,bool attackMove) {
    if(winner>=0 || !std::isfinite(dest.x) || !std::isfinite(dest.z)) return "Invalid order";
    std::array<std::vector<Unit*>,4> groups;
    const bool wet=waterDepth(arena,dest)>0;
    bool accepted=false,compatible=false;
    for(auto& u:units) if(selected(ids,u)) {
        const auto m=mobility(u);
        if((m==Mobility::Water && !wet) || (m==Mobility::Land && wet)) continue;
        compatible=true;
        groups[int(m)].push_back(&u);
    }
    if(!compatible) return wet?"Land route only":"Water route only";
    for(auto& group:groups) if(!group.empty() && formation(std::move(group),dest,attackMove))
        accepted=true;
    return accepted?nullptr:"No route";
}
void Battle::stop(const std::vector<int>& ids) {
    if (winner>=0) return;
    for (Unit& u : units) if (!u.team && std::find(ids.begin(),ids.end(),u.id)!=ids.end()) {
        u.path.clear();
        u.focus = u.target = -1;
        u.attackMove = false;
        u.repairId=-1;
        u.gathering=false;
        u.velocity = {};
    }
}
void Battle::attack(const std::vector<int>& ids,int target) {
    const Unit* foe=find(target);
    const Building* base=building(target);
    if (winner>=0 || !((foe && foe->team) || (base && base->team))) return;
    for (Unit& u:units) if (selected(ids,u) && u.range>0) {
        u.path.clear();
        u.attackMove=false;
        u.focus=u.target=target;
        u.nextPath=ticks;
    }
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
        u.path.clear();
        u.field=index;
        u.gathering=true;
        u.manualTravel=false;
        u.retry=ticks;
        u.extraction=0;
        ok=true;
    }
    return ok;
}
bool Battle::repair(const std::vector<int>& ids,int id) {
    const auto* b=building(id);
    if (winner>=0 || !b || b->team || b->progress<1) return false;
    bool ok=false;
    for (auto& u:units) if (selected(ids,u) && u.role==Role::Engineer) {
        u.path.clear();
        u.repairId=id;
        u.retry=ticks;
        ok=true;
    }
    return ok;
}

const char* Battle::canBuild(Structure type,Vec3 p,int team) const {
    if (winner>=0) return "Game over";
    if (int(type)<0 || type>=Structure::Count || team<0 || team>1 ||
        !std::isfinite(p.x) || !std::isfinite(p.z)) return "Invalid order";
    const auto& bp=spec(type);
    const Vec3 h=bp.half;
    if (credits[team]<bp.cost) return "Insufficient credits";
    if (std::abs(p.x)+h.x>119 || std::abs(p.z)+h.z>119) return "Outside map";
    if(type==Structure::Shipyard) {
        if(std::abs(waterDepth(arena,p))>3.f) return "Place on the shoreline";
        const Vec3 f=forward(shipyardYaw(p)),side{-f.z,0,f.x};
        // Both outer corners of the back platform need solid ground and
        // both ends of the seaward face must be over water.
        for(float offset:{-6.f,0.f,6.f}) {
            if(waterDepth(arena,p+side*offset-f*8)<-1.f &&
               waterDepth(arena,p+side*offset+f*8)>1.f) continue;
            return "Place on the shoreline";
        }
        auto exit=launchPoint(p);
        if(!passable(exit,Mobility::Water)) return "Keep the launch channel clear";
        for(const auto& u:units) if(!air(u) && range(u.pos,exit)<5.8f+unitSize(u))
            return "Keep the launch channel clear";
    } else {
        // Check the whole footprint, including narrow cuts and curved banks.
        const float reach=length(Vec3{h.x,0,h.z});
        if(waterDepth(arena,p)>=-reach-2) {
            for(float x=-h.x;x<=h.x;x+=1) for(float z=-h.z;z<=h.z;z+=1)
                if(waterDepth(arena,p+Vec3{x,0,z})>=-.5f) return "Build on land";
        }
    }
    auto overlap=[&](Vec3 center,Vec3 half,float gap) {
        return std::abs(center.x-p.x)<h.x+half.x+gap && std::abs(center.z-p.z)<h.z+half.z+gap;
    };
    bool nearby=false;
    for (const auto& b:buildings) {
        if (b.team==team && b.progress==1 && range(b.pos,p)<=buildRadius) nearby=true;
        if (overlap(b.pos,spec(b.type).half,2.f)) return "Site blocked";
        if (b.type==Structure::Shipyard && overlap(launchPoint(b.pos),{},6.f))
            return "Keep the launch channel clear";
    }
    if (!nearby) return "Build near your base";
    for (const auto& f:fields) if (f.amount && overlap(f.pos,{},6.f)) return "Mineral field";
    for (const auto& r:relays) if (overlap(r.pos,{},5.f)) return "Drill site";
    for (const auto& c:titan::coverFor(arena)) if (overlap(c.center,c.half,1.f)) return "Site blocked";
    for (const auto& u:units)
        if (!air(u) && overlap(u.pos,{},std::max(unitRadius,unitSize(u))+.1f)) return "Site blocked";
    return nullptr;
}
void Battle::place(Structure type,int team,Vec3 p,bool complete) {
    Building& b=buildings.emplace_back();
    b.id=nextId++;
    b.team=team;
    b.type=type;
    b.pos=onGround(arena,p);
    b.maxHp=spec(type).hp;
    b.hp=complete ? b.maxHp : .2f*b.maxHp;
    b.progress=complete ? 1.f : 0.f;
    b.yaw=type==Structure::Shipyard?shipyardYaw(p):(team?tau*.5f:0);
}
bool Battle::build(Structure type,Vec3 p,int team) {
    if (canBuild(type,p,team)) return false;
    credits[team]-=spec(type).cost;
    place(type,team,p,false);
    buildGraph();
    return true;
}
const char* Battle::canProduce(Role role,int team,Design design) const {
    if (winner>=0) return "Game over";
    if (role<Role::Brawler || role>Role::Custom || team<0 || team>1 ||
        (role==Role::Custom && !validDesign(design))) return "Invalid order";
    for (const auto& b:buildings) if (b.team==team && b.type==producer(role) && b.progress==1) {
        return credits[team]>=orderType(role,design).cost ? nullptr : "Insufficient credits";
    }
    switch (producer(role)) {
    case Structure::Barracks: return "Requires barracks";
    case Structure::Shipyard: return "Requires shipyard";
    case Structure::Helipad: return "Requires helipad";
    case Structure::Refinery: return "Requires refinery";
    default: return "Requires factory";
    }
}
bool Battle::produce(Role role,int team,Design design,std::string planName) {
    if (canProduce(role,team,design)) return false;
    Building* factory=nullptr;
    for (auto& b:buildings) if (b.team==team && b.type==producer(role) && b.progress==1) {
        if (!factory || b.queue.size()<factory->queue.size()) factory=&b;
    }
    const auto type=orderType(role,design);
    credits[team]-=type.cost;
    factory->queue.push_back({role,type.design,0,std::move(planName)});
    refresh();
    return true;
}
bool Battle::cancel(int id) {
    if (winner>=0) return false;
    for (auto& b:buildings) if (!b.team && b.id==id && !b.queue.empty()) {
        const auto& job=b.queue.back();
        credits[0]+=orderType(job.role,job.design).cost;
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
    capacity={3000,3000};
    for (auto& jobs:queue) jobs.clear();
    for (const auto& b:buildings) if (b.progress==1) {
        const int net=spec(b.type).power, t=b.team;
        if (net>0) power[t]+=net;
        else demand[t]-=net;
        if (b.type==Structure::Silo) capacity[t]+=2500;
        if (b.type==Structure::Radar) radar[t]=true;
        for (const auto& job:b.queue) queue[t].push_back(job.role);
    }
    for (int t:{0,1}) if (demand[t]>power[t]) radar[t]=false;
}

bool Battle::launch(Building& b,Job& job) {
    const bool boat=job.role==Role::Gunboat;
    Vec3 dest{};
    if(boat) {
        dest=launchPoint(b.pos);
        if(!passable(dest,Mobility::Water)) return false;
        for(const auto& u:units)
            if(!air(u) && range(dest,u.pos)<5.8f+unitSize(u)) return false;
    } else {
        std::vector<Vec3> taken;
        for(const auto& u:units) if(air(u)==(job.role==Role::Helicopter)) taken.push_back(u.pos);
        const auto m=job.role==Role::Helicopter?Mobility::Air:
            job.role==Role::Custom && job.design.drive==3?Mobility::Hover:Mobility::Land;
        dest=slot(b.pos+Vec3{0,0,b.team?14.f:-14.f},taken,m);
        if(!passable(dest,m)) return false;
    }
    deploy(job.role,b.team,dest,job.design,std::move(job.planName));
    if(boat) {
        auto& u=units.back();
        u.baseYaw=u.yaw=b.yaw;
        for(float turnBy:{0.f,1.57f,-1.57f,.78f,-.78f}) {
            Vec3 beyond=dest+forward(b.yaw+turnBy)*13.f;
            if(traversable(dest,beyond,Mobility::Water)) {u.path={beyond}; break;}
        }
    }
    return true;
}

void Battle::economy() {
    bool changed=false;
    for (auto& b:buildings) {
        const auto t=b.team;
        const bool offline=power[t]<demand[t];
        b.recoil=std::max(0.f,b.recoil-3.f*dt);
        if (b.progress<1) {
            const float previous=b.progress;
            b.progress+=dt/spec(b.type).buildTime;
            if (b.progress>.99998f) { b.progress=1; changed=true; }
            b.hp=std::min(b.maxHp,b.hp+.8f*b.maxHp*(b.progress-previous));
            continue;
        }
        if (!b.queue.empty()) {
            auto& job=b.queue.front();
            const auto bp=orderType(job.role,job.design);
            job.progress+=(offline?.35f:1.f)*dt/bp.buildTime;
            if (job.progress>.99998f) {
                job.progress=1.f;
                if(!launch(b,job)) continue;
                b.queue.pop_front();
                changed=true;
            }
        }
        if (offline) continue;
        if (b.type==Structure::Repair) {
            for (auto& u:units) if (u.team==t && distanceTo(u.pos,b)<=14 && unitSize(u)>2)
                u.hp=std::min(u.maxHp,u.hp+85*dt);
        }
        if (spec(b.type).range>0) guard(b);
    }
    if (changed) refresh();
}

void Battle::gather(Unit& u) {
    if (!u.gathering || (u.manualTravel && !u.path.empty()) || ticks<u.retry) return;
    u.manualTravel=false;
    const int t=u.team;
    if (u.field>=0 && fields[u.field].amount==0) { u.field=-1; u.path.clear(); }
    if (u.cargo==cargoCapacity || (u.field<0 && u.cargo)) u.returning=true;
    if (u.returning) {
        const Building* closest=nullptr;
        for (const auto& b:buildings) if (b.team==t && b.type==Structure::Refinery && b.progress==1) {
            if (!closest || distanceTo(u.pos,b)<distanceTo(u.pos,*closest)) closest=&b;
        }
        u.retry=ticks+20;
        if (!closest) { u.path.clear(); return; }
        if (distanceTo(u.pos,*closest)>8.f) {
            if (!u.path.empty()) return;
            auto dock=[&](const Building& refinery) {
                for (int i=0;i<13 && u.path.empty();++i) {
                    const Vec3 from=i==0?u.pos:refinery.pos+forward(tau*i/12.f)*20.f;
                    const Vec3 goal=slot(approach(from,refinery),{});
                    if (distanceTo(goal,refinery)<=8.f) u.path=route(u.pos,goal);
                }
            };
            dock(*closest);
            if (u.path.empty()) for (const auto& b:buildings)
                if (b.team==t && b.type==Structure::Refinery && b.progress==1 && &b!=closest)
                    dock(b);
            return;
        }
        u.path.clear();
        int delivered=std::min(u.cargo,std::max(0,capacity[t]-credits[t]));
        credits[t]+=delivered;
        u.cargo-=delivered;
        u.returning=u.cargo>0;
        return;
    }
    if (u.field<0) {
        std::vector<std::pair<float,int>> candidates;
        for (int i=0;i<int(fields.size());++i) {
            if (fields[i].amount>0) candidates.emplace_back(range(u.pos,fields[i].pos),i);
        }
        std::sort(candidates.begin(),candidates.end());
        for (auto item:candidates) {
            u.path=route(u.pos,fields[item.second].pos);
            if (!u.path.empty()) {u.field=item.second; break;}
        }
        if (u.field<0) { u.retry=ticks+tickRate; return; }
    }
    auto& field=fields[u.field];
    if (range(u.pos,field.pos)>6.f) {
        if (!u.path.empty()) return;
        u.path=route(u.pos,field.pos);
        if (u.path.empty()) { u.retry=ticks+tickRate; u.field=-1; }
        return;
    }
    u.path.clear();
    if (++u.extraction>=3) {
        u.extraction=0;
        const int load=std::min({3,field.amount,cargoCapacity-u.cargo});
        field.amount-=load;
        u.cargo+=load;
    }
}

void Battle::assist(Unit& u) {
    if (!u.path.empty()) return;
    if (u.repairId>=0 && !building(u.repairId)) u.repairId=-1;
    for (auto& b:buildings) {
        if (b.team!=u.team || b.progress<1 || (u.repairId>=0 && u.repairId!=b.id)) continue;
        if (distanceTo(u.pos,b)>13.f) {
            if (u.repairId==b.id && ticks>=u.retry) {
                u.path=route(u.pos,slot(approach(u.pos,b),{}));
                u.retry=ticks+tickRate;
            }
        } else if (b.hp<b.maxHp) {
            b.hp=std::min(b.maxHp,b.hp+55*dt);
            u.yaw=heading(b.pos-u.pos);
            if (ticks%15==0) effects.push_back({Fx::Laser,centerOfUnit(u),center(b),u.team,0,.12f});
            return;
        } else if (u.repairId==b.id) u.repairId=-1;
    }
}
void Battle::think(int team) {
    auto has=[&](Structure target) {
        return std::any_of(buildings.begin(),buildings.end(),[&](const Building& b){
            return b.team==team && b.type==target;
        });
    };
    if (credits[team]>=100) {
        Structure order=Structure::Count;
        if (!has(Structure::Refinery)) order=Structure::Refinery;
        else if (power[team]<demand[team]+15) order=Structure::Power;
        else if (!has(Structure::Factory)) order=Structure::Factory;
        else if (time>=8 && !has(Structure::Barracks)) order=Structure::Barracks;
        else if (time>=18 && !has(Structure::Turret)) order=Structure::Turret;
        else if (time>=30 && !has(Structure::Radar)) order=Structure::Radar;
        else if (time>=44 && !has(Structure::Cannon)) order=Structure::Cannon;
        else if (time>=65 && !has(Structure::Repair)) order=Structure::Repair;
        if(order==Structure::Count && time>=12 && !has(Structure::Shipyard)) {
            const auto sites=berths(team);
            if(!sites.empty()) build(Structure::Shipyard,sites.front(),team);
        }
        if (order!=Structure::Count && credits[team]>=spec(order).cost) {
            const float distance=spec(order).range>0 ? 39.f : 26.f;
            const Vec3 wanted=bases[team]+Vec3{0,0,team ? distance : -distance};
            bool done=false;
            for (int ring=0;ring<=13 && !done;++ring)
                for (int k=0;k<=ring*5 && !done;++k) {
                    const Vec3 p=wanted+forward(tau*k/(ring*5.f+1))*(ring*3.f);
                    done=build(order,p,team);
                }
        }
    }
    const auto& orders=queue[team];
    int trucks=int(std::count(orders.begin(),orders.end(),Role::Harvester));
    for (const auto& u:units) if (u.team==team && u.role==Role::Harvester) ++trucks;
    if (trucks<1 || (time>=35 && trucks<2)) produce(Role::Harvester,team);
    if(time>=24 && has(Structure::Shipyard) &&
       std::find(orders.begin(),orders.end(),Role::Gunboat)==orders.end() &&
       std::none_of(units.begin(),units.end(),[&](const Unit& u){return u.team==team && u.role==Role::Gunboat;}))
        produce(Role::Gunboat,team);
    if (ticks>=8*tickRate && queue[team].size()<2) {
        constexpr Role order[]={Role::Flanker, Role::Rocketeer, Role::Brawler, Role::Marksman,
                                Role::Rifleman, Role::Artillery, Role::Marksman};
        Role r=order[productionCycle[team]%7];
        const bool skim=productionCycle[team]%7==4;
        if ((skim && produce(Role::Custom,team,{3,0,1,0,0})) ||
            produce(r,team) || (producer(r)==Structure::Barracks && produce(Role::Flanker,team)) ||
            (producer(r)==Structure::Factory && produce(Role::Rocketeer,team))) ++productionCycle[team];
    }
    const Building* hq=nullptr;
    for (const auto& b:buildings) if (b.team!=team && b.type==Structure::HQ && b.progress==1) {
        hq=&b;
        break;
    }
    const bool raid=hq && ticks>=nextRaid[team];
    if (raid) nextRaid[team]=ticks+24*tickRate;
    std::array<int,3> strength{};
    for (const Unit& u:units) if (u.team==team && u.lane>=0) ++strength[u.lane];
    for (auto& u:units) {
        if (u.team!=team || u.range==0) continue;
        // Patrol the coastal drill. A vessel can support its capture, but
        // cannot claim it or join a land formation racing for a distant HQ.
        if(u.role==Role::Gunboat) {
            if(u.focus>=0 || !u.path.empty()) continue;
            const int shore=titan::coasts[int(arena)].side>0?2:0;
            const auto patrol=relays[shore].pos;
            const Building* coastal=nullptr;
            if(time>=75) for(const auto& b:buildings) {
                if(b.team==team || waterDepth(arena,b.pos)<-u.range+5.f) continue;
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
        if (raid && (u.id%5 || count(team)<=5)) {
            u.focus=u.target=hq->id;
            u.lane=-1;
            u.nextPath=ticks;
            u.path.clear();
            u.attackMove=false;
            continue;
        }
        if (u.focus>=0) continue;
        if (u.lane<0 || (strength[u.lane]>2 && relays[u.lane].owner==team)) {
            if (u.lane>=0) --strength[u.lane];
            float best=1.e6f;
            for (int i=0;i<3;++i) {
                const auto& r=relays[i];
                float weight=70.f*strength[i]+range(u.pos,r.pos)*.45f
                    +(r.owner==team?24.f:0.f)-(r.contested?30.f:0.f);
                if (weight<best) { best=weight; u.lane=i; }
            }
            ++strength[u.lane];
            u.path.clear();
        }
        const auto& rig=relays[u.lane];
        if (u.path.empty() && range(u.pos,rig.pos)>relayRadius-2) {
            const bool push=rig.owner!=team && u.role!=Role::Artillery;
            const float angle=strength[u.lane]==1 ? 0.f : (u.id%2 ? 1.4f : -1.4f);
            formation({&u},rig.pos+forward((team?0.f:tau*.5f)+angle)*13.f,!push);
        }
    }
}

void Battle::advance(Unit& u) {
    u.hurt=std::max(0.f,u.hurt-3.f*dt);
    u.recoil=std::max(0.f,u.recoil-7.f*dt);
    u.recoilRight=std::max(0.f,u.recoilRight-7.f*dt);
    u.heavyRecoil=std::max(0.f,u.heavyRecoil-2.f*dt);
    if (u.role==Role::Harvester) gather(u);
    if (u.role==Role::Engineer) assist(u);
    const auto mode=mobility(u);
    const float reach=u.range+(radar[u.team]?8.f:0.f);
    auto inSight=[&](Vec3 p,int id) {
        return u.kit.secondary || clearFire(centerOfUnit(u),p,u.id,id);
    };
    if (u.focus>=0 && !find(u.focus) && !building(u.focus)) {
        u.focus=u.target=-1;
        u.path.clear();
    }
    if (u.range>0 && u.focus<0 && ticks>=u.nextScan) {
        u.nextScan=ticks+10;
        float nearest=reach+.001f;
        u.target=-1;
        for (const Unit& v:units) {
            if (v.team==u.team) continue;
            const float distance=range(u.pos,v.pos);
            if (distance<nearest && inSight(centerOfUnit(v),v.id)) {
                u.target=v.id;
                nearest=distance;
            }
        }
        if (u.target<0 && (!autoplay[u.team] || time>=75)) {
            for (const auto& b:buildings) if (b.team!=u.team) {
                const float distance=distanceTo(u.pos,b);
                if (distance<nearest && inSight(center(b),b.id)) {
                    u.target=b.id;
                    nearest=distance;
                }
            }
        }
    }
    const auto* enemy=u.target<0 ? nullptr : find(u.target);
    const auto* base=enemy || u.target<0 ? nullptr : building(u.target);
    const Vec3 hit=enemy?centerOfUnit(*enemy):base?center(*base):Vec3{};
    const float distance=base?distanceTo(u.pos,*base):range(u.pos,hit);
    const bool engaging=(enemy||base) && distance<=reach && inSight(hit,u.target);
    if (u.focus>=0) {
        if (engaging) u.path.clear();
        else if (ticks>=u.nextPath) {
            const Vec3 point=base?approach(u.pos,*base):hit;
            if (air(u)) u.path={surface(arena,u,point)};
            else {
                const bool coastal=mode==Mobility::Water ||
                    (mode==Mobility::Land && (waterDepth(arena,hit)>0 || (base && base->type==Structure::Shipyard)));
                if(coastal) {
                    if(u.path.empty() || (enemy && ticks%120<24))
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
                    if(b.team==u.team || b.id==u.focus || distanceTo(u.pos,b)>reach) continue;
                    if(!inSight(center(b),b.id)) continue;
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
    if (!u.path.empty() && !(u.attackMove && engaging)) {
        if (!air(u)) {
            while (u.path.size()>=2 && traversable(u.pos,u.path[1],mode)) u.path.erase(u.path.begin());
            if (!traversable(u.pos,u.path.front(),mode)) u.path=route(u.pos,slot(u.path.back(),{},mode),mode);
        }
        if (!u.path.empty()) {
            const Vec3 delta=flat(u.path.front()-u.pos);
            const float step=std::min(u.speed*dt,length(delta));
            const Vec3 movement=normalize(delta,{})*step;
            // A rounded waypoint must never leave the hull wedged on the
            // wrong side of a clearance boundary after local separation.
            if(!passable(u.pos+movement,mode)) {
                u.path=route(u.pos,u.path.back(),mode);
                return;
            }
            u.velocity=movement/dt;
            u.pos=surface(arena,u,u.pos+movement);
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
    if (engaging) {
        const Vec3 aim=hit-centerOfUnit(u);
        const float span=length(flat(aim));
        turn(u.yaw,heading(aim),4.4f);
        turn(u.pitch,std::atan2(aim.y,span),2.f);
        if (u.kit.secondary) turn(u.elevation,std::atan2(100.f,span),2.f);
        if (std::abs(titan::wrapAngle(heading(aim)-u.yaw))<.12f) {
            auto& damage=enemy ? units[enemy-units.data()].incoming : buildings[base-buildings.data()].incoming;
            fire(u,hit,u.target,damage);
        }
    } else {
        if (lengthSq(u.velocity)>0) turn(u.yaw,u.baseYaw,4.4f);
        turn(u.pitch,0,2.f);
    }
}

// Sixteen-metre buckets keep contact checks local as armies grow. Ground
// contacts stay outside expanded footprints. Aircraft separate above them.
void Battle::separate() {
    auto index=[](float v) { return std::clamp(int((v+128.f)/16.f),0,15); };
    auto project=[&](const Unit& u,Vec3 p) {
        return air(u) ? std::abs(p.x)<edge && std::abs(p.z)<edge : traversable(u.pos,p,mobility(u));
    };
    for (int pass=0;pass<3;++pass) {
        for (auto& cell:cells) cell.clear();
        for (int i=0;i<int(units.size());++i) {
            Unit& a=units[i];
            const int x=index(a.pos.x), z=index(a.pos.z);
            for (int row=std::max(0,z-1);row<=std::min(15,z+1);++row)
            for (int col=std::max(0,x-1);col<=std::min(15,x+1);++col)
            for (int j:cells[row*16+col]) {
                Unit& b=units[j];
                if (air(a)!=air(b)) continue;
                const Vec3 delta=flat(a.pos-b.pos);
                const float gap=length(delta), width=unitSize(a)+unitSize(b);
                if (gap>=width) continue;
                const Vec3 push=normalize(delta,{1,0,0})*(width-gap);
                const bool moveA=project(a,a.pos+push*.5f);
                const bool moveB=project(b,b.pos-push*.5f);
                if (moveA && (moveB || project(a,a.pos+push)))
                    a.pos=surface(arena,a,a.pos+push*(moveB ? .5f : 1.f));
                if (moveB && (moveA || project(b,b.pos-push)))
                    b.pos=surface(arena,b,b.pos-push*(moveA ? .5f : 1.f));
            }
            cells[index(a.pos.z)*16+index(a.pos.x)].push_back(i);
        }
    }
}
void Battle::guard(Building& b) {
    if (ticks<b.ready) return;
    const bool cannon=b.type==Structure::Cannon;
    const bool missile=b.type==Structure::Missile;
    Unit* target=nullptr;
    float nearest=spec(b.type).range+(radar[b.team]?8.f:0.f);
    const Vec3 origin=center(b)+up*spec(b.type).half.y;
    for (auto& u:units) {
        if (u.team==b.team || (cannon && air(u))) continue;
        const float distance=range(u.pos,b.pos);
        if (distance<nearest && clearFire(origin,centerOfUnit(u),b.id,u.id)) {
            nearest=distance;
            target=&u;
        }
    }
    if (!target) { b.ready=ticks+8; return; }
    b.yaw=heading(target->pos-b.pos);
    b.recoil=1;
    b.ready=ticks+(missile?130:cannon?80:8);
    const int damage=missile?(air(*target)?390:210):cannon?180:unitSize(*target)<2?30:14;
    target->incoming+=float(damage);
    effects.push_back({missile?Fx::Rocket:Fx::Bullet,origin,centerOfUnit(*target),b.team,0,missile?.34f:.12f});
}

void Battle::fire(Unit& u,Vec3 hit,int targetId,float& incoming) {
    if (!isVehicle(u.role)) {
        if (u.ready[0]>ticks) return;
        const bool rocket=u.role==Role::Rocketeer || air(u);
        const bool boat=u.role==Role::Gunboat;
        u.ready[0]=ticks+(air(u)?50:rocket?80:boat?45:9);
        u.recoil=1;
        incoming+=air(u)?57.f:rocket?108.f:boat?83.f:8.f;
        effects.push_back({rocket?Fx::Rocket:Fx::Bullet,centerOfUnit(u),hit,u.team,0,rocket?.25f:.1f});
        return;
    }
    const bool sideRange=!u.kit.secondary || range(u.pos,hit)<=40.f;
    if (u.ready[2]>ticks && (!sideRange || (u.ready[0]>ticks && u.ready[1]>ticks))) return;
    const auto pose=titan::animateRig(u.team,{u.pos,u.velocity,u.yaw,u.pitch,u.phase,
        u.recoil,u.hurt,0,time,u.kit,u.heavyRecoil,u.baseYaw,u.elevation,u.recoilRight,arena});
    for (int i=0;i<2 && sideRange;++i) {
        if (u.ready[i]>ticks) continue;
        const bool laser=(i ? u.kit.right : u.kit.left)!=0;
        const Vec3 start=i ? pose.gun : pose.gunLeft;
        u.ready[i]=ticks+(laser ? 25 : 8);
        if (!clearFire(centerOfUnit(u),start,u.id,targetId) || !clearFire(start,hit,u.id,targetId)) continue;
        effects.push_back({laser?Fx::Laser:Fx::Bullet,start,hit,u.team,0,laser?.16f:.09f});
        incoming+=laser?20.f:6.f;
        (i ? u.recoilRight : u.recoil)=1;
    }
    if (u.ready[2]>ticks) return;
    if (u.kit.secondary) {
        const float duration=.8f+range(u.pos,hit)/105.f;
        Vec3 end=hit,prev=pose.missile;
        if (auto* v=find(targetId); v && !air(*v)) end=v->pos+up*.4f;
        for (int i=1;i<=24;++i) {
            const float t=float(i)/24.f;
            const Vec3 p=lerp(pose.missile,end,t)+up*(100.f*t*(1-t));
            if (!clearFire(prev,p,u.id,targetId)) { end=prev; break; }
            prev=p;
        }
        effects.push_back({Fx::Shell,pose.missile,end,u.team,0,duration});
        u.ready[2]=ticks+6*tickRate;
    } else {
        u.ready[2]=ticks+5*tickRate;
        if (!clearFire(pose.missile,hit,u.id,targetId)) return;
        for (float x : {-1.5f,-.5f,.5f,1.5f}) {
            const Vec3 offset=forward(u.yaw+tau*.25f)*x;
            effects.push_back({Fx::Rocket,pose.missile+offset,hit+offset,u.team,0,.24f});
        }
        incoming+=4.f*31.f;
    }
    u.heavyRecoil=1;
}

void Battle::updateEffects() {
    for (auto& e:effects) {
        e.age+=dt;
        if (e.kind!=Fx::Shell || e.age<e.duration) continue;
        for (Unit& v:units) if (v.team!=e.team) {
            const float dist=air(v)?length(v.pos-e.to):range(v.pos,e.to);
            if (dist<18.f && visible(e.to,centerOfUnit(v))) v.incoming+=180.f*(1-dist/18.f);
        }
        for (auto& b:buildings) if (b.team!=e.team) {
            const float dist=distanceTo(e.to,b);
            if (dist<18.f && clearFire(e.to,center(b),-1,b.id)) b.incoming+=180.f*(1-dist/18.f);
        }
        e={Fx::Explosion,e.to,e.to,e.team,0,.48f};
    }
    std::erase_if(effects,[](const Effect& e){return e.age>=e.duration;});
}

void Battle::objectives() {
    for (Relay& r : relays) {
        int present[2]{};
        for (const Unit& u : units) if (!air(u) && mobility(u)!=Mobility::Water && range(u.pos,r.pos)<=relayRadius) ++present[u.team];
        r.contested=present[0] && present[1];
        if (r.contested) continue;
        const int team=present[0] ? 0 : present[1] ? 1 : -1;
        if (team<0 || team==r.owner || (r.capturing>=0 && team!=r.capturing)) {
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
    for (int team : {0,1}) {
        int held=0;
        for (const Relay& r : relays) if (r.owner==team) ++held;
        credits[team]+=std::min(5*held,std::max(0,capacity[team]-credits[team]));
    }
}

void Battle::step() {
    if (winner>=0) return;
    time=float(++ticks)*dt;
    updateEffects();
    for (int team:{0,1}) if (autoplay[team] && (ticks==1 || ticks%(2*tickRate)==0)) think(team);
    economy();
    for (Unit& u:units) advance(u);
    // End-of-tick damage lets opposing units destroy each other simultaneously.
    for (Unit& u:units) if (u.incoming>0) {
        u.hp-=u.incoming;
        u.hurt=std::min(1.f,u.hurt+.18f+u.incoming*.004f);
        u.incoming=0.f;
        if (u.hp<=0) effects.push_back({Fx::Wreck,centerOfUnit(u),centerOfUnit(u),u.team,0,.72f});
    }
    std::erase_if(units,[](const Unit& u){return u.hp<=0;});
    for (auto& b:buildings) {
        b.hp-=b.incoming;
        b.incoming=0.f;
        if (b.hp<=0) effects.push_back({Fx::Wreck,center(b),center(b),b.team,0,.9f});
    }
    if (std::erase_if(buildings,[](const Building& b){return b.hp<=0;})) {
        buildGraph();
        refresh();
        bool alive[2]{};
        for (const auto& b:buildings) if (b.type==Structure::HQ && b.progress==1) {
            if (!alive[b.team]) bases[b.team]=b.pos;
            alive[b.team]=true;
        }
        if (!alive[0] && !alive[1]) winner=count(1)>count(0)?1:0;
        else if (!alive[0] || !alive[1]) winner=alive[0]?0:1;
    }
    separate();
    objectives();
}
} // namespace tc
