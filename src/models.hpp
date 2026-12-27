#pragma once

#include "outpost.hpp"
#include "renderer.hpp"

namespace tc {

// Build once after the map and before GPU upload. Draw calls reference only
// persistent index ranges, so the client can release the CPU vertex buffer.
class Models {
public:
    void build(titan::WorldData& world);
    void draw(Frame& frame, const titan::WorldData& world, const Battle& battle, const Camera& camera) const;
    void drawUnit(Frame& frame, const titan::WorldData& world, const Unit& unit,
                  Arena arena, float time, bool fine=true) const;
    void preview(Frame& frame, Structure type, Vec3 pos, bool valid, float yaw=0.f) const;

private:
    art::Outpost outpost;
    struct Fleet {
        art::Assembly troops[3], helicopter, boat, truck;
        titan::MeshRange wheels, tire, hover, jets, armor, cargo, tailRotor, boot, scaffold;
    } fleet[2];
};
} // namespace tc
