#pragma once

#include "outpost.hpp"
#include "renderer.hpp"
#include <unordered_map>

namespace tc {

// Build once after the map and before GPU upload. Draw calls reference only
// persistent index ranges, so the client can release the CPU vertex buffer.
class Models {
public:
    void build(titan::WorldData& world);
    // Called by draw() for the battlefield and separately for the workshop.
    void setColors(Frame& frame, const Battle& battle) const;
    void draw(Frame& frame, const titan::WorldData& world, const Battle& battle, const Camera& camera) const;
    void drawUnit(Frame& frame, const titan::WorldData& world, const Unit& unit,
                  Arena arena, float time, bool fine=true, Doctrine doctrine=Doctrine::Standard) const;
    void preview(Frame& frame, Structure type, Vec3 pos, bool valid, float yaw=0.f) const;

private:
    art::Outpost outpost;
    // The paint roles are resolved at draw time, so every player shares
    // these meshes, including the new owner of a captured building.
    struct Fittings {
        std::array<titan::MeshRange,int(Structure::Count)> sites{};
        titan::MeshRange tracks{};
    } foundry, convoy;
    titan::MeshRange flywheel{}, generator{}, fieldKit{}, deployedBay{};
    void buildFittings(titan::WorldData& world);
    art::Assembly depotModels[2]{};
    titan::MeshRange concreteShard;
    void buildDepot(titan::WorldData& world);
    void drawDepot(Frame& frame,const titan::WorldData& world,const Battle& b,int index) const;
    struct Fleet {
        art::Assembly troops[infantryCount], gunship, boat, truck, repair, burner;
        std::array<art::Assembly,6> expedition{};
        std::array<art::Assembly,3> fieldTanks{};
        titan::MeshRange stabilizer, sling, mine, robotBoot, bunkerCab;
        titan::MeshRange wheels, tire, hover, jets, armor, cargo, plating, boot, scaffold, hook, scanner;
        titan::MeshRange pontoons, launcher, array, wing, bomb, pods[3], rich, mixed;
        std::array<std::vector<titan::MeshRange>,int(Structure::Count)> debris;
    } fleet[2];
    std::unordered_map<uint32_t,titan::Aabb> bounds;
    void drawWreck(Frame&, const titan::WorldData&, const Battle&, const Effect&) const;
};
} // namespace tc
