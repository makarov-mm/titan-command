#pragma once

#include "arena/terrain.hpp"
#include "modules.hpp"
#include <array>
#include <deque>
#include <string>
#include <vector>

namespace tc {
using titan::Arena;
using titan::Vec3;
inline constexpr int tickRate = 60, cargoCapacity = 220;
inline constexpr float relayRadius = 18.f, unitRadius = 4.35f, buildRadius = 54.f;
enum class Mobility { Land, Water, Hover, Air };
enum class Structure { HQ, Power, Refinery, Barracks, Factory, Silo, Radar, Repair,
                       Shipyard, Helipad, Turret, Cannon, Missile, Count };
enum class Role { Brawler, Flanker, Marksman, Artillery, Rifleman, Rocketeer, Engineer,
                  Harvester, Gunboat, Helicopter, Custom };
struct Design {
    int drive{}, hull{}, left{}, right{}, roof{};
    bool operator==(const Design&) const = default;
};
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
Structure producer(Role role);
inline bool isVehicle(Role role) { return role<=Role::Artillery || role==Role::Custom; }
struct Job {
    Role role{};
    Design design{};
    float progress{};
    std::string planName;
};
struct Building {
    int id{}, team{};
    Structure type{};
    Vec3 pos{};
    float hp{}, maxHp{}, progress{}, yaw{}, recoil{};
    std::deque<Job> queue;
    float incoming{};
    int ready{};
};
struct Mineral {
    Vec3 pos{};
    int amount{}, initial{};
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
    int cargo{}, field{-1}, repairId{-1}, retry{}, extraction{};
    bool returning{}, gathering{}, manualTravel{};
    std::string planName;
};
Mobility mobility(const Unit& u);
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
enum class Fx { Bullet, Laser, Shell, Explosion, Spawn, Rocket, Wreck };
struct Effect {
    Fx kind{};
    Vec3 from{}, to{};
    int team{};
    float age{}, duration{};
};

// All positions are in metres, all angles in radians. A step advances exactly 1/60 s.
class Battle {
public:
    Arena arena{Arena::Pier};
    int ticks{};
    float time{};
    std::vector<Unit> units;
    std::vector<Building> buildings;
    std::vector<Mineral> fields;
    std::vector<Effect> effects;
    std::array<Relay,3> relays{};
    std::array<Vec3,2> bases{};
    std::array<int,2> credits{}, capacity{}, power{}, demand{};
    std::array<bool,2> radar{};
    std::array<std::deque<Role>,2> queue;
    std::array<bool,2> autoplay{false,true};
    int winner{-1};

    void reset(Arena location);
    void step();
    const char* move(const std::vector<int>& ids, Vec3 dest, bool attackMove = false);
    void attack(const std::vector<int>& ids, int target);
    void stop(const std::vector<int>& ids);
    bool harvest(const std::vector<int>& ids, Vec3 fieldPos);
    bool repair(const std::vector<int>& ids, int buildingId);
    bool produce(Role role, int team = 0, Design design = {}, std::string planName = {});
    const char* canProduce(Role role, int team = 0, Design design = {}) const;
    bool cancel(int buildingId);
    bool build(Structure type, Vec3 pos, int team = 0);
    const char* canBuild(Structure type, Vec3 pos, int team = 0) const;
    float buildProgress(int team) const;
    int count(int team) const;
    const Unit* find(int id) const;
    const Building* building(int id) const;
    bool passable(Vec3 p, Mobility m=Mobility::Land) const;
    bool traversable(Vec3 a, Vec3 b, Mobility m=Mobility::Land) const;
    std::vector<Vec3> berths(int team=0) const;
    float shipyardYaw(Vec3 pos) const;
    Vec3 launchPoint(Vec3 pos) const;
    bool visible(Vec3 from, Vec3 to) const;

private:
    // Bits for each mode at the two-metre grid vertices. Edges are checked
    // against continuous shore distances and the actual obstacle footprints.
    std::vector<unsigned char> navigation;
    std::vector<std::array<unsigned short,3>> regions;
    std::vector<titan::Cover> obstacles;
    std::array<int,2> productionCycle{}, nextRaid{};
    std::array<std::vector<int>,16*16> cells;
    int nextId{1};

    void buildGraph();
    bool clearFire(Vec3 a, Vec3 b, int source, int target) const;
    std::vector<Vec3> route(Vec3 from, Vec3 dest, Mobility m=Mobility::Land) const;
    std::vector<Vec3> firingPosition(const Unit& u, Vec3 hit, int target, float reach) const;
    bool launch(Building& b, Job& job);
    Vec3 slot(Vec3 desired, const std::vector<Vec3>& taken, Mobility m=Mobility::Land) const;
    void deploy(Role role, int team, Vec3 position, Design d={}, std::string planName={});
    void place(Structure type, int team, Vec3 position, bool complete);
    bool formation(std::vector<Unit*> squad, Vec3 dest, bool engage);
    void think(int team);
    void advance(Unit& u);
    void separate();
    void fire(Unit& u, Vec3 hit, int targetId, float& incoming);
    void updateEffects();
    void objectives();
    void economy();
    void refresh();
    void gather(Unit& u);
    void assist(Unit& u);
    void guard(Building& b);
};
} // namespace tc
