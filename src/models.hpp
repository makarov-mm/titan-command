#pragma once

#include "outpost.hpp"
#include "renderer.hpp"
#include <unordered_map>

namespace tc {

namespace art {
// All panels use paint-role materials, so both fleets can share the same
// joint meshes. Draw and debris keep only ranges into the immutable atlas.
struct ArsenalParts {
    Assembly atlas,surveyor,listener,gear,rotary,flak,heli;
    titan::MeshRange ram,panniers,grenade;
};
struct SpecialistParts {
    struct Walker { titan::MeshRange spine,thigh,shin,foot; } kestrel, rampart;
    titan::MeshRange halfTrack,anchor;
    Assembly optic,mortar,hoist;
    titan::MeshRange hook,line,canopy,stand;
};
}

// Build once after the map and before GPU upload. Draw calls reference only
// persistent index ranges, so the client can release the CPU vertex buffer.
class Models {
public:
    void build(titan::WorldData& world);
    // Called by draw() for the battlefield and separately for the workshop.
    void setColors(Frame& frame, const Battle& battle) const;
    void draw(Frame& frame, const titan::WorldData& world, const Battle& battle, const Camera& camera) const;
    void drawUnit(Frame& frame, const titan::WorldData& world, const Unit& unit,
                  titan::Ground arena, float time, bool fine=true, Doctrine doctrine=Doctrine::Standard) const;
    void preview(Frame& frame, Structure type, Vec3 pos, bool valid, float yaw=0.f,
                 Doctrine doctrine=Doctrine::Standard) const;

private:
    art::Outpost outpost;
    art::SpecialistParts specialist;
    art::ArsenalParts arsenal;
    // The paint roles are resolved at draw time, so every player shares
    // these meshes, including the new owner of a captured building.
    struct Fittings {
        std::array<titan::MeshRange,int(Structure::Count)> sites{};
        titan::MeshRange tracks{};
    } standard, foundry, convoy;
    const Fittings& fittingsFor(Doctrine side) const {
        return side==Doctrine::Union?foundry:side==Doctrine::Caravan?convoy:standard;
    }
    void dressSite(Frame&,Structure,Doctrine,const Mat4&,Vec4,bool shadow,bool generating=false,float time=0) const;
    titan::MeshRange beam{}, tooling{};
    titan::MeshRange flywheel{}, generator{}, fieldKit{}, deployedBay{};
    void buildFittings(titan::WorldData& world);
    struct Creature {
        titan::MeshRange body,head,tail,leg[2];
    };
    Creature fauna[int(AnimalKind::Count)]{};
    void buildWildlife(titan::WorldData& world);
    void drawAnimal(Frame&,const Animal&,titan::Ground,int ticks) const;
    art::Assembly depotModels[3][2]{};
    titan::MeshRange concreteShard;
    void buildDepot(titan::WorldData& world);
    void drawDepot(Frame& frame,const titan::WorldData& world,const Battle& b,int index) const;
    struct Fleet {
        art::Assembly troops[infantryCount], gunship, boat, truck, repair, burner;
        std::array<art::Assembly,6> expedition{};
        std::array<art::Assembly,3> fieldTanks{};
        titan::MeshRange fieldTracks{};
        titan::MeshRange stabilizer, sling, mine, robotBoot, bunkerCab;
        titan::MeshRange wheels, tire, hover, jets, armor, cargo, plating, boot, scaffold, hook, scanner;
        titan::MeshRange pontoons, launcher, array, wing, bomb, pods[3], rich, mixed;
        std::array<std::vector<titan::MeshRange>,int(Structure::Count)> debris;
    } fleet[2];
    std::unordered_map<uint32_t,titan::Aabb> bounds;
    void drawWreck(Frame&, const titan::WorldData&, const Battle&, const Effect&) const;
};
} // namespace tc
