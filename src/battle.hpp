#pragma once

#include "arena/terrain.hpp"
#include "arena/street.hpp"
#include "modules.hpp"
#include "map.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace tc {
using titan::Arena;
using titan::Vec3;
inline constexpr int tickRate = 60, cargoCapacity = 220;
inline constexpr int siegeTicks=5*tickRate/2, submergedDelay=5*tickRate/2;
inline constexpr float siegeRange=145.f, siegeMinimum=34.f, sonarRange=120.f;
inline constexpr int drillCount = 5, maxPlayers = 8;

// A team field on a unit is its owning player slot. Alliances never merge
// ownership, treasuries, command authority or color choices.
enum class Difficulty { Easy, Normal, Hard, VeryHard, Count };
enum class Tactic { Balanced, Fortress, Economy, Rush, Count };
enum class VictoryRule { AllBases, Headquarters };
enum class Doctrine { Standard, Union, Caravan };
enum class WeatherMode { Dynamic, Clear, Rain, Snow, Count };
struct Score { int built{},kills{},lost{},income{},harvested{},spent{}; };
struct ReportValues {
    Score totals{};
    int credits{},units{};
};
struct ReportSample {
    int tick{};
    // Colors stay unique and follow their commanders when a network client
    // exchanges the local slot with the host. History needs no per-turn swaps.
    std::array<ReportValues,maxPlayers> byColor{};
};
inline constexpr int reportLimit=360, reportInterval=5*tickRate;
struct ForwardSite { Vec3 pos{}; int claimant{-1},heldTicks{}; bool active{}; };
inline constexpr int claimTicks=5*tickRate;
inline constexpr int campaignCount=17, trainingMission=campaignCount+1;
inline constexpr float claimRange=33.f;
inline constexpr float depotRadius(ServiceKind kind) {return kind==DryDock?42.f:30.f;}
inline constexpr float depotServiceRadius(ServiceKind kind) {return depotRadius(kind)+6.f;}
inline constexpr float depotHealth=1400.f, depotRate=70.f;
struct Skirmish {
    int players{2};
    std::array<int,maxPlayers> alliance{0,1,2,3,4,5,6,7}, colors{0,1,2,3,4,5,6,7};
    // Positions permute all map markers. Active slots come first, followed
    // by vacant starts, independently of colors, alliances and network seats.
    std::array<int,maxPlayers> positions{0,1,2,3,4,5,6,7};
    int compact{};
    int padAt(int index) const;
    int startIndex(int player) const;
    int oreLayer() const;
    void setPlayers(int count);
    std::array<Difficulty,maxPlayers> difficulty=[] {
        std::array<Difficulty,maxPlayers> values{};
        values.fill(Difficulty::Normal);
        return values;
    }();
    std::array<Tactic,maxPlayers> tactic{};
    VictoryRule victory{VictoryRule::AllBases};
    std::array<Doctrine,maxPlayers> doctrine{};
    int mission{};
    bool night{};
    WeatherMode weatherMode{WeatherMode::Dynamic};
    std::uint32_t wildlifeSeed{};
    bool valid() const;
};
Skirmish preset(int players,int teamSize=1);
Vec3 startPoint(Arena arena,int players,int slot);
inline constexpr float buildCell = 10.f;
inline constexpr float jammerRadius = 126.f, mobileJammerRadius = 94.f, relayPostRadius = 180.f;
inline constexpr Vec3 relayLabel{0,15,0};
inline constexpr float relayRadius = 18.f, unitRadius = 4.35f, buildRadius = 54.f;
enum class Surface { Road, Soil, Mud, Water, Sand, Snow, Rubble, Slope, Shallows, Scree, Ice };
Surface surfaceAt(Arena arena, Vec3 point, float saturation=0);
Surface landSurface(Arena arena, Vec3 point, float saturation=0);
struct Weather {
    // World-space wind and its integral keep airborne material moving
    // continuously across gusts. Snow and water describe the surface.
    Vec3 wind{}, drift{};
    float clouds{}, sun{}, snow{}, water{}, snowfall{}, rain{};
};
Weather weatherAt(Arena arena,int ticks,WeatherMode mode=WeatherMode::Dynamic);
// The non-flying modes index the cached route graph. Keep Air last.
enum class Mobility { Land, Water, Hover, Tracks, Walker, Air };
inline constexpr int routeModes=int(Mobility::Air);
constexpr bool isLand(Mobility m) {
    return m==Mobility::Land || m==Mobility::Tracks || m==Mobility::Walker;
}
// Shore distance is horizontal. Only natural, gently sloping banks allow
// fording. The deep channel and the vertical walls of ports stay intact.
constexpr float bankLimit(Arena a,Mobility m) {
    if(a==Arena::Pier || a==Arena::Industrial || a==Arena::Flooded || a==Arena::Concrete)
        return -unitRadius;
    return m==Mobility::Walker ? 10.f : m==Mobility::Tracks ? 5.f : -unitRadius;
}
enum class Structure { HQ, Power, Refinery, Barracks, Factory, Silo, Radar, Repair,
                       Shipyard, Helipad, Tech, Reactor, Jammer,
                       Turret, Cannon, Missile, FlameTurret, Wall, Bunker, FieldBunker,
                       RelayPost, Forge, SalvageYard,
                       RotaryBattery, Flak, LaserTower, WireWall, SteelBunker, SandbagBunker, CounterBattery, Count };
constexpr bool factionSite(Structure type) {
    return type>=Structure::RelayPost && type<=Structure::SalvageYard;
}
constexpr Structure factionBuilding(Doctrine d) {
    return Structure(int(Structure::RelayPost)+int(d));
}
constexpr bool baseBuilding(Structure type) {
    return type<Structure::Turret || factionSite(type);
}
constexpr bool wallType(Structure type) {return type==Structure::Wall || type==Structure::WireWall;}
constexpr bool bunker(Structure type) {
    return type==Structure::Bunker || type==Structure::FieldBunker ||
           type==Structure::SteelBunker || type==Structure::SandbagBunker;
}
constexpr bool antiAir(Structure type) {
    return type==Structure::Missile || type==Structure::RotaryBattery ||
           type==Structure::Flak || type==Structure::LaserTower;
}
constexpr Structure defenseFor(Doctrine d) {
    return d==Doctrine::Union?Structure::RotaryBattery:d==Doctrine::Caravan?Structure::Flak:Structure::Missile;
}
constexpr Structure wallFor(Doctrine d) {return d==Doctrine::Caravan?Structure::WireWall:Structure::Wall;}
constexpr Structure fortFor(Doctrine d) {
    return d==Doctrine::Union?Structure::SteelBunker:d==Doctrine::Caravan?Structure::SandbagBunker:Structure::Bunker;
}
constexpr bool availableTo(Doctrine d,Structure type) {
    if(factionSite(type)) return type==factionBuilding(d);
    if(wallType(type)) return type==wallFor(d);
    if(bunker(type) && type!=Structure::FieldBunker) return type==fortFor(d);
    if(type==Structure::LaserTower) return d==Doctrine::Standard;
    return !antiAir(type) || type==defenseFor(d);
}
constexpr int footprint(Structure type) {
    if(factionSite(type)) return 2;
    if (type==Structure::HQ || type==Structure::Refinery || type==Structure::Factory ||
        type==Structure::Reactor || type==Structure::Tech) return 3;
    return type==Structure::Silo || type>=Structure::Turret ? 1 : 2;
}
inline Vec3 snapBuild(Structure type, Vec3 p) {
    const float offset=footprint(type)%2 ? 0.f : buildCell*.5f;
    for (int i:{0,2}) p[i]=std::floor((p[i]-offset)/buildCell+.5f)*buildCell+offset;
    return p;
}
enum class Role { Brawler, Flanker, Marksman, Artillery, Rifleman, Rocketeer, Engineer,
                  Harvester, Gunboat, Helicopter, RepairTruck, FlameTank,
                  Corvette, Bomber, Strider, Carrier, APC, Dropship, LandingCraft,
                  Submarine, Bastion, Tank, Medic, GunnerBot, Minelayer, Crawler, FlameBot, LaserBot, BunkerTruck,
                  Grenadier, AtlasLauncher, Surveyor, GatlingBoat, FlakBoat, Rotorcraft, Listener, Resonator, Crucible, Tempest, Custom };
constexpr Role specialistTank(Doctrine d) {
    return d==Doctrine::Union?Role::Crucible:d==Doctrine::Caravan?Role::Tempest:Role::Resonator;
}
constexpr bool specialistTank(Role r) {
    return r==Role::Resonator || r==Role::Crucible || r==Role::Tempest;
}
inline constexpr int shockTicks=2*tickRate, recoveryTicks=2*tickRate;
inline constexpr float slagRadius=12.f, slagLifetime=3.1f;
constexpr Role specialistBot(Doctrine d) {
    return d==Doctrine::Union?Role::GunnerBot:d==Doctrine::Caravan?Role::FlameBot:Role::LaserBot;
}
constexpr Role heavyInfantry(Doctrine d) {return d==Doctrine::Caravan?Role::Grenadier:Role::Rocketeer;}
constexpr Role deployableFor(Doctrine d) {
    return d==Doctrine::Union?Role::AtlasLauncher:d==Doctrine::Caravan?Role::Surveyor:Role::Bastion;
}
constexpr Role escortFor(Doctrine d) {
    return d==Doctrine::Union?Role::GatlingBoat:d==Doctrine::Caravan?Role::FlakBoat:Role::Corvette;
}
constexpr Role aircraftFor(Doctrine d) {return d==Doctrine::Caravan?Role::Rotorcraft:Role::Helicopter;}
constexpr int navalWeapon(Doctrine d) {return d==Doctrine::Standard?1:d==Doctrine::Union?3:4;}
constexpr bool escort(Role r) {return r==Role::Corvette || r==Role::GatlingBoat || r==Role::FlakBoat;}
constexpr bool siegeVehicle(Role r) {return r==Role::Bastion || r==Role::AtlasLauncher;}
constexpr bool counterTruck(Role r) {return r==Role::Listener || r==Role::Surveyor;}
inline constexpr float counterRadius=320.f, counterSeconds=5.f;
inline constexpr float atlasMinimum=45, atlasRange=185, surveyRadius=265;
inline constexpr int atlasReload=8*tickRate;
constexpr Structure deploymentType(Role role) {
    return role==Role::Crawler?Structure::HQ:role==Role::BunkerTruck?Structure::FieldBunker:Structure::Count;
}
inline constexpr std::array infantryRoles{Role::Rifleman,Role::Rocketeer,Role::Engineer,Role::Medic,
                                          Role::GunnerBot,Role::FlameBot,Role::LaserBot,Role::Grenadier};
inline constexpr int infantryCount=int(infantryRoles.size());
constexpr bool robotInfantry(Role role) {
    return role==Role::GunnerBot || role==Role::FlameBot || role==Role::LaserBot;
}
constexpr bool humanInfantry(Role role) {
    return (role>=Role::Rifleman && role<=Role::Engineer) || role==Role::Medic || role==Role::Grenadier;
}
constexpr bool infantry(Role role) {
    return humanInfantry(role) || robotInfantry(role);
}
constexpr bool availableTo(Doctrine d,Role r) {
    if(specialistTank(r)) return r==specialistTank(d);
    if(r==Role::Listener) return d!=Doctrine::Caravan;
    if(robotInfantry(r)) return r==specialistBot(d);
    if(r==Role::Rocketeer || r==Role::Grenadier) return r==heavyInfantry(d);
    if(siegeVehicle(r) || r==Role::Surveyor) return r==deployableFor(d);
    if(escort(r)) return r==escortFor(d);
    if(r==Role::Helicopter || r==Role::Rotorcraft) return r==aircraftFor(d);
    return true;
}
constexpr int soldierIndex(Role role) {
    for(int i=0;i<infantryCount;++i) if(infantryRoles[i]==role) return i;
    return -1;
}
struct Design {
    int drive{}, hull{}, left{}, right{}, roof{};
    bool harvester{};
    // Platform 0 uses the land rig. Ships (1) and aircraft (2) store their
    // two chassis in drive and their three mission modules in left.
    int platform{};
    bool operator==(const Design&) const = default;
};
// Drives 4..6 and roof mounts 3..5 are independent, faction-specific parts.
inline constexpr int roofCost[]{0,65,100,65,145,115};
constexpr Design signature(Doctrine d) {
    if(d==Doctrine::Union) return {5,1,0,0,4};
    if(d==Doctrine::Caravan) return {6,1,0,0,5};
    return {4,0,0,0,3};
}
constexpr int baseDrive(int drive) {
    return drive==6?1:drive>=4?2:drive;
}
constexpr int partFaction(Design d) {
    if(d.platform==1) return d.left==1?0:d.left==3?1:d.left==4?2:-1;
    return d.drive>=4?d.drive-4:d.roof>=3?d.roof-3:-1;
}
constexpr bool factionPreset(Design d) {
    return partFaction(d)>=0 && partFaction(d)<=2 && d==signature(Doctrine(partFaction(d)));
}
bool validDesign(Design design);
struct Blueprint {
    const char* name;
    int cost;
    float buildTime, speed, hp, range;
    titan::Loadout kit;
    Design design{};
};
struct StructureSpec {
    const char* name;
    int cost, power;
    float buildTime, hp;
    Vec3 half;
    float range;
};
const StructureSpec& spec(Structure type);
const Blueprint& spec(Role role);
Blueprint spec(Design design);
inline float lineTankHealth(Doctrine doctrine) {
    if(doctrine==Doctrine::Union) return 1400.f;
    if(doctrine==Doctrine::Caravan) return 1125.f;
    return spec(Role::Tank).hp;
}
Structure producer(Role role);
constexpr bool canRally(Structure type) {
    return type==Structure::Barracks || type==Structure::Factory || type==Structure::Helipad ||
           type==Structure::Refinery || type==Structure::Shipyard;
}
inline bool isVehicle(Role role) {
    return role<=Role::Artillery || role==Role::Custom || role==Role::Strider;
}
Blueprint orderType(Role role,Design design);
inline constexpr int orderLimit=50;
struct Job {
    Role role{};
    Design design{};
    float progress{};
    std::string planName;
    int sequence{};
    int paid{}; // Refund the actual purchase, even after a balance update.
};
struct Building {
    int id{}, team{};
    Structure type{};
    Vec3 pos{};
    float hp{}, maxHp{}, progress{}, yaw{}, recoil{};
    std::deque<Job> queue;
    float incoming{}, pitch{}, reload{}; // Reload is measured in powered ticks.
    int target{-1}, nextScan{};
    bool repairing{}, disabled{};
    bool harvesterPending{}; // Included with a new Refinery, separate from paid orders.
    Vec3 rally{};
    bool rallySet{}, rallyBlocked{};
    int builder{team}; // Stays with the site across engineer takeovers.
    int deployedFrom{-1}; // Transient UI link across network prediction, never persisted.
    int completedAt{-1}; // Only an actual construction completion sets this tick.
};
inline bool canRally(const Building& site) {
    return canRally(site.type) && (site.type!=Structure::Refinery || site.harvesterPending);
}
inline bool victoryTarget(const Building& b,VictoryRule rule) {
    if(b.hp<=0) return false;
    if(rule==VictoryRule::Headquarters) return b.type==Structure::HQ && b.progress==1;
    return b.team>=0 && b.team<maxPlayers && b.type!=Structure::Count;
}
inline constexpr Vec3 gemColors[]={{.24f,.075f,.52f},{.045f,.23f,.64f},{.03f,.42f,.36f}};
struct Mine {
    Vec3 pos{};
    int team{}, source{}, armedAt{};
    float power{1};
};
inline constexpr int mineReload=6*tickRate;
struct WallPlan {
    std::array<Vec3,7> cells{};
    std::array<bool,7> blocked{};
    int count{}, cost{};
    const char* issue{};
};
struct Mineral {
    Vec3 pos{};
    int amount{}, initial{};
    int deposit{};
    bool rich{};
};
inline Vec3 unloadPoint(const Building& b) { return b.pos+Vec3{0,0,13.f}; }
constexpr Structure worksType(int i) { return i==0?Structure::Factory:Structure::Helipad; }
inline titan::Cover worksLot(const ForwardSite& site,int i) {
    const auto type=worksType(i);
    const float h=.5f*buildCell*footprint(type)-.45f;
    const auto y=spec(type).half.y;
    return {site.pos+Vec3{0,y,0},{h,y,h}};
}
inline titan::Cover foundation(const Building& b) {
    const float h=.5f*buildCell*footprint(b.type)-.45f;
    const float y=spec(b.type).half.y;
    const float inset=b.type==Structure::Refinery ? (h-7.5f)*.5f : 0.f;
    return {b.pos+Vec3{0,y,-inset},{h,y,h-inset}};
}
enum class Stance { Defensive, Aggressive, Hold };
enum class Formation { Box, Line, Column, Wedge };
enum class March { Replace, Queue, Patrol };
inline constexpr unsigned fieldOrderLimit=32;
struct FieldOrder {
    Vec3 point{};
    int target{-1};
    bool engage{};
};

struct Unit {
    int id{}, team{};
    Role role{};
    titan::Loadout kit{};
    Design design{};
    Vec3 pos{}, velocity{};
    float yaw{}, baseYaw{}, pitch{}, elevation{}, phase{};
    float hp{}, maxHp{}, recoil{}, recoilRight{}, heavyRecoil{}, hurt{}, speed{}, range{};
    int target{-1};
    std::vector<Vec3> path;
    bool attackMove{};
    int focus{-1}, lane{-1}, nextPath{}, nextScan{};
    std::array<int,3> ready{};
    float incoming{};
    int lastKillTick{-100};
    int stunnedUntil{};
    bool stunned(int tick) const {return tick<stunnedUntil;}
    bool insulated(int tick) const {return stunnedUntil>0 && tick<stunnedUntil+recoveryTicks;}
    int cargo{}, field{-1}, repairId{-1}, retry{}, extraction{};
    int leavingBay{}; // Tick at which a truck stops waiting for the lane beside the bay.
    // Last point of real progress. Traffic can hold a hull while its tracks turn.
    Vec3 waypoint{};
    int stalledAt{}, detours{}, detourUntil{}, squeezeUntil{};
    bool returning{}, gathering{}, manualTravel{};
    bool servicing{}, capturing{}, triage{};
    float serviceProgress{};
    int serviceTicks{}, dock{-1};
    std::string planName;
    int richCargo{}, partialCredit{};
    int bombs{}, rearmTicks{}, returnTarget{-1};
    Vec3 lastContact{};
    int crossing{-1};
    bool recall{};
    int refitPad{-1}, refitTicks{}, refitPaid{}, refitSequence{};
    float refitProgress{};
    Design refitDesign{};
    std::string refitName;
    // Queue membership is an order on the unit. Death or another order
    // removes the reservation without leaving a stale pad-side job.
    int repairPad{-1}, repairSequence{};
    float rescueDeclinedAt{};
    Vec3 padExit{};
    bool onPad{}, leavingPad{};
    // A Carrier holds a vehicle in passengers only while the sling is loaded.
    int rescueTarget{-1};
    bool retiring{};
    // Transport occupants retain their ID, health and cooldowns but do not
    // participate in world queries, combat, capture or observation.
    std::vector<Unit> passengers;
    int boarding{-1}, boardingBlockedUntil{};
    int revealedUntil{};
    unsigned char sonarContacts{};
    float deployment{};
    bool deploying{};
    float damageDealt{};
    int stars{};
    Stance stance{Stance::Defensive};
    std::vector<FieldOrder> orders;
    Vec3 patrolStart{},patrolEnd{},post{};
    bool patrolling{},pursuing{};

    void clearOrders() { orders.clear(); patrolling=pursuing=false; }
    bool busy() const {
        return !path.empty() || focus>=0 || boarding>=0 || crossing>=0 || repairId>=0 ||
               repairPad>=0 || refitPad>=0 || recall || returnTarget>=0;
    }
};
inline bool siegeWalker(const Unit& u) {return u.role==Role::Custom && u.design.drive==5;}
inline bool fieldWorkshop(const Unit& u) {return u.role==Role::Custom && u.design.roof==5;}
inline bool canEntrench(const Unit& u) {return siegeVehicle(u.role) || counterTruck(u.role) || siegeWalker(u) || fieldWorkshop(u);}
inline constexpr std::array<float,3> rankThresholds{2000.f,6000.f,12000.f};
inline float firepower(const Unit& u) {return 1.f+.1f*u.stars;}
constexpr int transportCapacity(Role role) {
    return role==Role::APC ? 6 : role==Role::Dropship ? 8 : role==Role::LandingCraft ? 12 : 0;
}
inline int passengerCount(const Unit& u) {return int(u.passengers.size());}
inline float damageWear(const Unit& u) {
    if(u.hp<=0 || u.hp>=.5f*u.maxHp || humanInfantry(u.role)) return 0;
    return .24f+.76f*(1.f-2.f*u.hp/u.maxHp);
}
inline bool mobileJammer(const Unit& u) {
    return (u.role==Role::Custom && u.design.roof==2) || (u.role==Role::Gunboat && u.design.left==2);
}
inline bool bomber(const Unit& u) {
    return u.role==Role::Bomber || (u.role==Role::Helicopter && u.design.left==2);
}
inline bool canAttackAir(const Unit& u) {
    if(u.range<=0) return false;
    if(u.role==Role::Helicopter || u.role==Role::Rotorcraft) return !bomber(u);
    if(u.role==Role::Tempest || u.role==Role::Rocketeer || escort(u.role)) return true;
    if(u.role==Role::Gunboat) return u.design.left==1 || u.design.left>=3;
    return isVehicle(u.role) && u.design.roof==0 && !u.kit.secondary;
}
inline bool validArcTarget(const Unit* v,int tick) {
    return v && !humanInfantry(v->role) && !v->insulated(tick);
}
int refitCost(const Unit& u, Design target);
bool canService(const Unit& helper,const Unit& target);
float speedFactor(const Unit& u,Surface surface);
Mobility mobility(const Unit& u);
// Scale articulated meshes around the ground contact. Navigation radii
// remain independent so heavy vehicles still fit a one-cell street.
inline float modelScale(const Unit& u) {
    switch(u.role) {
    case Role::LandingCraft: return 1.24f;
    case Role::Submarine: return 1.22f;
    case Role::Crawler: return 1.16f;
    case Role::Strider: return 1.14f;
    case Role::Bastion: case Role::AtlasLauncher: return 1.12f;
    case Role::Custom: return siegeWalker(u) ? 1.14f : u.design.hull ? 1.07f : 1.f;
    default: return 1.f;
    }
}
inline ServiceKind serviceFor(const Unit& u) {
    if(humanInfantry(u.role)) return Hospital;
    const auto m=mobility(u);
    return m==Mobility::Water?DryDock:m==Mobility::Air?NoService:Garage;
}
inline bool canClaim(ServiceKind kind,const Unit& u) {
    const auto m=mobility(u);
    return m!=Mobility::Air && (kind==DryDock || m!=Mobility::Water);
}
float unitSize(const Unit& u);
Vec3 centerOfUnit(const Unit& u);

// Drilling rigs use the original capture ring and map marker layout.
struct Relay {
    Vec3 pos{};
    int owner{-1};
    float progress{};
    int capturing{-1};
    bool contested{};
};
enum class Fx { Bullet, Laser, Shell, Explosion, Spawn, Rocket, Wreck, Cannon, Flame, Refit, Impact, Service, CounterPing, Sonic, Resonance, Arc, Slag };
inline constexpr float sonicCharge=.14f, sonicSpeed=130.f;
inline constexpr float sonicDamage[]{210.f,145.f,95.f};
inline constexpr float sonicWidth(float distance) { return 2.4f+.095f*distance; }
struct Effect {
    Fx kind{};
    Vec3 from{}, to{};
    int team{};
    float age{}, duration{};
    Role role{Role::Rifleman};
    Structure structure{Structure::Count};
    Design design{};
    float yaw{}, baseYaw{}, phase{};
    Vec3 extent{}; // Half the footprint of a block that loses its floors.
    float arc=100.f;
    // Shells retain the shooter and launch bonus. Guided battery rockets use
    // this ID for their moving target and shotPower for the committed damage.
    // Lasers store the target ID and the HP lost to the volley on its first beam.
    int shooter{-1};
    float shotPower{1.f};
    // A pressure front crosses a moving contact just once, including across saves.
    std::array<int,3> sonicHits{};
    int sonicSite=-1;
    float sonicProgress() const { return std::clamp((age-sonicCharge)/(duration-sonicCharge),0.f,1.f); }
    float laserBeamTime() const { return structure==Structure::LaserTower?.21f:.16f; }
    // The tail of a direct-fire effect is the flash after arrival. Ballistic
    // shells and guided missiles keep flying until the simulation resolves them.
    bool guidedMissile() const { return kind==Fx::Rocket && structure==Structure::Missile; }
    float flightFraction() const {
        if(kind==Fx::Cannon) return .56f;
        if(kind==Fx::Rocket && !guidedMissile()) return .66f;
        return 1.f;
    }
    float flightTime() const { return duration*flightFraction(); }
    bool flybyDue() const {
        if(kind!=Fx::Shell && kind!=Fx::Rocket && kind!=Fx::Cannon) return false;
        const float flight=flightTime(), trigger=flight*.24f;
        // Even a direct-fire Bastion round spends 123 ms in flight.
        return flight>=.12f && age>=trigger && age-1.f/tickRate<trigger;
    }
    bool fallenSoldier() const {
        return kind==Fx::Wreck && structure==Structure::Count && humanInfantry(role);
    }
    float restLifetime() const { return fallenSoldier()?6.2f:5.4f; }
    Vec3 trajectory(float t) const {
        Vec3 p=lerp(from,to,t);
        if (kind==Fx::Shell) {
            if(role==Role::AtlasLauncher) p=lerp(from,to,t*t*(3-2*t));
            p.y+=arc*t*(1-t);
        }
        return p;
    }
};

// Visual terrain damage never changes navigation, sight or friendly fire.
struct Scar {
    Vec3 pos;
    float halfX{}, halfZ{};
    bool foundation{};
};
inline constexpr size_t scarBudget=1536, remainsBudget=128;

// All positions are in metres, all angles in radians. A step advances exactly 1/60 s.
struct CitySite {
    float hp{},maxHp{},progress{},incoming{};
    int worker{-1},owner{-1},capturing{-1};
    int lastThreat{}; // Time of entry, local contact or combat, in simulation ticks.
    bool bridge{},open{},contested{};
    ServiceKind depot{};
    // Remember visible changes until a scout returns.
    unsigned char knownStage{};
    unsigned char stage() const {
        if(bridge) return open?3:0;
        if(!maxHp) return 0;
        return hp<=0?3:hp<=maxHp/3?2:hp<=maxHp*2/3?1:0;
    }
};
inline constexpr int cityTargetBase=0x40000000;
inline constexpr int citySiteCount=int(std::tuple_size_v<titan::Layout>);
inline constexpr int streetTargetBase=cityTargetBase+citySiteCount;

// A dedicated, bounded target range keeps animals out of army ownership,
// production, fog emitters, victory checks and the human casualty ledger.
inline constexpr int animalTargetBase=0x41000000, wildlifeLimit=12, animalTrailTicks=9*tickRate;
enum class AnimalKind : unsigned char { Deer,Bear,Orca,Boar,Gazelle,PolarBear,Tapir,Count };
struct AnimalSpec {const char* name; float hp,speed,height,scale;};
inline constexpr AnimalSpec wildlifeSpecies[]={
    {"Deer",85,15,2.4f,1.f}, {"Brown bear",260,12,2.2f,1.22f},
    {"Orca",360,10,.64f,1.f}, {"Wild boar",135,11,1.35f,.86f},
    {"Gazelle",65,17,2.f,.87f}, {"Polar bear",295,12,2.2f,1.28f},
    {"Tapir",120,10,1.7f,.98f}
};
static_assert(std::size(wildlifeSpecies)==int(AnimalKind::Count));
struct Animal {
    AnimalKind kind{};
    Vec3 pos{},home{};
    float hp{},incoming{},yaw{},heading{},speed{},stride{};
    int threat{-1},decision{},biteReady{},deathTick{-1};
    const AnimalSpec& stats() const {return wildlifeSpecies[int(kind)];}
    bool aquatic() const {return kind==AnimalKind::Orca;}
    bool predator() const {return kind==AnimalKind::Bear || kind==AnimalKind::PolarBear;}
    Vec3 aim() const {return pos+Vec3{0,stats().height,0};}
};
inline constexpr float crossingHealth=720.f;
struct StreetSite {
    titan::StreetProp prop;
    float hp{},incoming{};
    bool knownGone{};
};
class Battle;
namespace network_detail { unsigned signature(const Battle&); }
class Battle {
    friend class Duel;
    friend unsigned network_detail::signature(const Battle&);
public:
    Arena arena{Arena::Pier};
    std::shared_ptr<const titan::TerrainLayer> landform;
    titan::Ground ground() const { return {arena,landform.get()}; }
    Weather weather{};
    bool night{};
    Surface travelSurface(Vec3 p) const;
    Surface currentSurface(Vec3 p) const {
        if(waterDepth(ground(),p)>0) return Surface::Water;
        return landform && landform->road(p)?Surface::Road:landSurface(arena,p,weather.water);
    }
    int ticks{};
    float time{};
    std::vector<Unit> units;
    // Do not reorder after deployment. Dead slots remain valid for queued orders.
    std::vector<Animal> wildlife;
    const Animal* animal(int id) const {
        return id>=animalTargetBase && id-animalTargetBase<int(wildlife.size())?
               &wildlife[id-animalTargetBase]:nullptr;
    }
    std::vector<Building> buildings;
    std::vector<Mineral> fields;
    std::vector<Mine> mines;
    std::array<CitySite,citySiteCount> city{};
    std::vector<StreetSite> street;
    bool streetLightOn(int i) const {
        // A utility span has two poles, a parked car and its lamp, then a fence.
        return i>=3 && i<int(street.size()) && street[i].prop.kind==titan::StreetKind::Light &&
               !street[i].knownGone && !street[i-3].knownGone && !street[i-2].knownGone;
    }
    bool coverActive(int index,bool remembered=false) const {
        const auto& c=city[index];
        return remembered ? c.knownStage<3 : !c.open && (c.bridge || c.maxHp==0 || c.hp>0);
    }
    int cityAt(Vec3 point) const;
    bool cityOrder(const std::vector<int>& ids,int index);
    // Both civilian plots and built defenses use their combat target ID.
    // Only the shelter participates in world queries while the crew is inside.
    std::map<int,std::vector<Unit>> garrisons;
    int seats(int id) const;
    int occupants(int id) const {
        const auto it=garrisons.find(id);
        return it==garrisons.end()?0:int(it->second.size());
    }
    int shelterOwner(int id) const;
    bool enter(const std::vector<int>& ids,int id,int team=0);
    bool evacuate(int id);
    std::vector<Effect> effects;
    std::vector<Effect> remains;
    std::vector<Scar> scars;
    void retireEffects(float elapsed);
    std::array<Relay,drillCount> relays{};
    Skirmish settings{};
    std::array<Score,maxPlayers> stats{};
    std::vector<ReportSample> history;
    int sampleInterval=reportInterval;
    int missionProgress{};
    std::array<ForwardSite,2> works{};
    void initWorks();
    void updateWorks();
    bool allied(int a,int b) const {
        return a>=0 && b>=0 && a<settings.players && b<settings.players &&
               settings.alliance[a]==settings.alliance[b];
    }
    int color(int player) const {
        return player>=0 && player<settings.players ? settings.colors[player] : -1;
    }
    std::array<bool,maxPlayers> defeated{};
    std::array<Vec3,maxPlayers> bases{};
    // Canonical seat exchanged with local slot zero after an offline
    // handover. Authored sites stay in map order after an HQ relocates.
    std::uint8_t guestLayout{};
    Vec3 startingPoint(int player) const;
    Skirmish rematch() const;
    std::array<int,maxPlayers> credits{}, capacity{}, power{}, demand{};
    std::array<int,maxPlayers> baseHitAt{};
    std::array<bool,maxPlayers> radar{};
    std::array<std::deque<Role>,maxPlayers> queue;
    std::array<bool,maxPlayers> autoplay{false,true};
    int winner{-1};

    // Each 8 m cell holds a bit per commander. Allies share live vision and map memory.
    static constexpr int sightSide = 150;
    std::vector<unsigned char> sight, interference;
    std::vector<unsigned char> drillSector; // nearest rig for each sensor cell
    std::vector<int> lastSeen;
    void updateSight();
    void packFog(std::vector<titan::Vec4>& ground) const;
    // Last observed local values for displaying scouted deposits on the radar.
    std::vector<int> knownOre;
    bool canSee(int team,Vec3 p) const;
    bool cityVisible(int team,int index) const;
    bool canSeeUnit(int team,const Unit& u) const;
    bool explored(int team,Vec3 p) const;
    float fog(int team,Vec3 p) const;
    bool jammed(int team,Vec3 p) const;

    void reset(Arena location,Skirmish options={},const SectorMap* map=nullptr);
    // Each online silo displays the same fractional fill of the shared stockpile.
    float siloFill(const Building& b) const {
        if(b.type!=Structure::Silo || b.disabled || b.progress<1.f) return 0.f;
        return std::clamp(float(credits[b.team])/std::max(1,capacity[b.team]),0.f,1.f);
    }
    bool toggleRepair(int id);
    bool togglePower(int id);
    int saleValue(int id) const;
    bool sell(int id);
    void step();
    void trainingRaid();
    float dealDamage(int source,int team,int target,float amount,bool machineGun=false);
    const char* move(const std::vector<int>& ids,Vec3 dest,bool attackMove=false,
                     Formation shape=Formation::Box,March command=March::Replace);
    bool attack(const std::vector<int>& ids,int target,bool append=false);
    bool setStance(const std::vector<int>& ids,Stance value);
    bool embark(const std::vector<int>& ids,int transportId);
    bool unload(const std::vector<int>& ids);
    bool unloadFor(int owner,const std::vector<int>& ids);
    const char* deployIssue(int id) const;
    const char* deployVehicle(int id);
    const char* deployHQ(int id) {
        const auto* u=find(id);
        return u && u->role==Role::Crawler?deployVehicle(id):"Invalid order";
    }
    const char* layMines(const std::vector<int>& ids);
    WallPlan wallPlan(int anchor,Vec3 until) const;
    int wallAt(Vec3 p) const;
    int extendWall(int anchor,Vec3 until);
    int extendWallFrom(Vec3 from,Vec3 until);
    bool toggleSiege(const std::vector<int>& ids);
    void stop(const std::vector<int>& ids);
    bool harvest(const std::vector<int>& ids, Vec3 fieldPos);
    bool repair(const std::vector<int>& ids, int buildingId);
    bool produce(Role role, int team = 0, Design design = {}, std::string planName = {});
    const char* partIssue(Design design,int team=0) const;
    const char* techIssue(Structure type,int team=0) const;
    const char* techIssue(Role role,int team=0,Design design={}) const;
    const char* setRally(int buildingId,Vec3 point);
    bool clearRally(int buildingId);
    const char* canProduce(Role role,int team=0,Design design={},std::string_view planName={}) const;
    int orderCount(Role role,int team=0,bool saved=false) const;
    bool cancel(int buildingId);
    int pending(Role role,Design d={},std::string_view name={},float* furthest=nullptr) const;
    bool cancelOrder(Role role,Design d={},std::string_view name={});
    const char* canRefit(int unitId, Design d,int pad=-1) const;
    const char* refit(int unitId, Design d,std::string name,int pad=-1);
    const char* sendToRepair(int unitId);
    const char* queueRepair(const std::vector<int>& ids,int padId);
    int repairQueue(int padId) const;
    int carrierCount(int team) const;
    int carrierReady(int team) const;
    const Unit* airlift(int carrierId) const;
    const char* approachDepot(const std::vector<int>& ids, int index);
    bool build(Structure type, Vec3 pos, int team = 0);
    const char* canBuild(Structure type, Vec3 pos, int team = 0) const;
    float buildProgress(int team) const;
    bool lowPower(int team=0) const { return demand[team]>power[team]; }
    float defenseRange(Structure type,int team=0) const;
    static constexpr float surveyBonus=46.f;
    bool surveySupport(int team) const;
    float unitRange(const Unit& u) const;
    bool designated(int team,int target) const;
    int count(int team) const;
    const Unit* find(int id) const;
    const Building* building(int id) const;
    bool sheltered(Vec3 p) const;
    bool passable(Vec3 p, Mobility m=Mobility::Land) const;
    bool traversable(Vec3 a, Vec3 b, Mobility m=Mobility::Land) const;
    bool landConnected(Vec3 a,Vec3 b) const {
        const auto path=route(a,b);
        return !path.empty() && path.back().x==b.x && path.back().z==b.z;
    }
    std::vector<Vec3> berths(int team=0) const;
    float shipyardYaw(Vec3 pos) const;
    // A powered Radar extends the reach of every weapon.
    float sensorBonus(int team) const {
        return team>=0 && team<settings.players && radar[team]?8.f:0.f;
    }
    Vec3 launchPoint(Vec3 pos) const;
    bool visible(Vec3 from, Vec3 to) const;

private:
    friend class Exhibition;
    friend struct BattleFixture;
    friend struct Snapshot;
    void sampleReport();
    void spend(int team,int amount) {
        credits[team]-=amount;
        // A refund from an order in a legacy save can predate our counters.
        stats[team].spent=std::max(0,stats[team].spent+amount);
    }
    std::array<Vec3,maxPlayers> startSites{};
    // Bits for each mode at one-third build-cell intervals. Edges are checked
    // against continuous shore distances and the actual obstacle footprints.
    std::vector<unsigned char> navigation;
    // Component labels depend only on the current graph and travel mode.
    mutable std::array<std::vector<unsigned short>,routeModes> regions;
    mutable std::vector<int> flood;
    const std::vector<unsigned short>& components(int mode) const;
    std::vector<unsigned char> sightBuffer,closeBuffer,drillCoverage;
    std::array<unsigned char,drillCount> drillViewers{};
    void seedDrillSight(std::vector<unsigned char>& bits,const std::array<unsigned char,maxPlayers>& friends);
    mutable std::vector<titan::Vec4> packedFog;
    mutable int packedAt{-1};
    std::vector<std::array<unsigned char,routeModes>> links;
    std::vector<std::vector<int>> movementBins;
    std::vector<titan::Cover> obstacles;
    // Indices of steep terrain tiles. They limit movement, not visibility.
    int slopeFirst{},slopeEnd{};
    std::vector<titan::Cover> rubble;
    std::array<int,maxPlayers> productionCycle{}, nextRaid{};
    static constexpr int binWidth=16, bins=int(2*titan::kLimit)/binWidth+1;
    std::vector<std::vector<int>> cells;
    std::vector<int> activeCells;
    int nextId{1}, nextOrder{1};
    void spawnWildlife();
    void updateWildlife();
    void initDepots(const SectorMap& map);
    void updateDepots();
    void cancelRefit(Unit& u);
    void updateRefit(Unit& u);
    void updateRescue();
    void staffCarriers();
    void routeCarrier(Unit& c,std::vector<Unit>& arrivals);
    void workPad(const Building& pad,std::vector<Unit>& arrivals);
    void cancelRepair(Unit& u);
    bool parkingClear(const Unit& u,Vec3 point) const;
    Vec3 parking(const Unit& u,Vec3 center) const;
    Vec3 repairExit(const Unit& u) const;
    std::array<int,maxPlayers> reserveCarriers{}, fundedPads{}, replacementAt{};
    std::vector<Vec3> serviceRoute(const Unit& u,Vec3 center,float radius) const;
    int firstRaid(int team) const;

    void initCity();
    void updateCity();
    titan::Cover shelterBox(int id) const;
    void updateGarrisons();
    void redeployGarrisons(int team);
    void defendShelters();
    bool releaseCrew(int id,const titan::Cover& box,bool collapse);
    void blastCity(Vec3 point,float radius,float damage,int team,int source,int origin);
    bool cityHostile(int team,int id) const;
    bool cityContact(int team,int id) const;
    void rerouteCrossings();
    Vec3 cityAim(int index,Vec3 from) const;
    void buildGraph();
    bool clearFire(Vec3 a, Vec3 b, int source, int target) const;
    struct FireLines {
        Vec3 muzzle[3]{};
        bool clear[3]{};
        bool any() const { return clear[0] || clear[1] || clear[2]; }
    };
    FireLines fireLines(const Unit& u,Vec3 hit,int target,float distance,bool predict) const;
    std::vector<Vec3> route(Vec3 from, Vec3 dest, Mobility m=Mobility::Land) const;
    std::vector<Vec3> firingPosition(const Unit& u, Vec3 hit, int target, float reach) const;
    bool dispatchToRally(Building& site,Unit& unit);
    bool launch(Building& b, Job& job);
    bool launchSlot(Vec3 exit,const std::vector<Vec3>& taken,Mobility mode,Vec3& dest) const;
    Vec3 slot(Vec3 desired, const std::vector<Vec3>& taken, Mobility m=Mobility::Land) const;
    void deploy(Role role, int team, Vec3 position, Design d={}, std::string planName={});
    void place(Structure type, int team, Vec3 position, bool complete);
    bool formation(std::vector<Unit*> squad,Vec3 dest,bool engage,
                   Formation shape=Formation::Box,March command=March::Replace);
    void updateOrders(Unit& u);
    void stopUnit(Unit& u);
    const char* queueRepairFor(int team,const std::vector<int>& ids,int padId);
    bool attackFor(int owner,const std::vector<int>& ids,int target,bool append);
    void pursue(Unit& u,float reach);
    void think(int team);
    bool recoverHQ(int team);
    const char* deployIssueFor(int team,int id) const;
    const char* deployVehicleFor(int team,int id);
    bool erect(Structure type,int team,Vec3 wanted);
    void advance(Unit& u);
    void unjam(Unit& u);
    void updateBoarding();
    void embarkUnit(Unit& u,std::vector<Unit>& passengers);
    std::vector<Vec3> boardingRoute(const Unit& infantry,const Unit& transport) const;
    void positionSensor(Unit& u);
    void traceLaunch(const Unit& shooter);
    bool updateSiege(Unit& u);
    void fieldService(Unit& u);
    void reclaim(const Unit& wreck);
    void returnToPad(Unit& u);
    void separate();
    struct Hit {int source,team,target;float damage;};
    std::vector<Hit> damageClaims;
    void creditDamage();
    void fire(Unit& u,Vec3 hit,int targetId,float distance,int shelter=-1,Vec3 port={});
    bool grenadePath(Vec3 from,Vec3 hit,int source,int target) const;
    void lob(const Unit& u,Vec3 muzzle,Vec3 hit,int targetId,int shelter=-1);
    void updateEffects();
    void recordImpacts();
    size_t nextScar{};
    void objectives();
    void economy();
    void refresh();
    const Building* alternateLine(const Building& site) const;
    void retireLine(Building& site);
    void balanceLines();
    void launchHarvesters();
    void gather(Unit& u);
    void seedMinerals(const SectorMap& map);
    const char* canPlace(Structure type,Vec3 p,int team,bool remote,int crawler) const;
    void updateMines();
    void assist(Unit& u);
    bool finishService(Unit& u);
    void wreck(const Unit& u);
    void wreck(const Building& b);
    void updateVictory();
    void ignite(int team,int source,int target,Vec3 from,Vec3 to,const Unit* shooter=nullptr);
    void guard(Building& b);
    void fireBattery(bool rotary,int id,int team,int target,Vec3 tip,Vec3 hit,float power,bool naval);
};
} // namespace tc
