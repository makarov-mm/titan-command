// Shared construction methods for both chassis. Materials use the same
// (square-root linear RGB, byte id) representation as mech_surface.glsl.
#pragma once
#include "mech/skeleton.hpp"

namespace titan::mech {

enum Finish : std::uint8_t {
    Lacquer = 0, Onyx = 1, Ceramic = 2, Rubber = 3, Alloy = 4,
    Enamel = 6, Chrome = 7, Insulator = 9,
    Lamp = 13, Carbon = 16, Arc = 17, Optical = 21
};

inline Color coat(Finish f, Vec3 pigment = {1,1,1}) { return Color::linearTint(pigment).withAlpha(f); }

struct Palette {
    Color shell, stripe, accent, power, armor, visor;
    Color coal = coat(Onyx);
    Color joint = coat(Ceramic);
    Color seal = coat(Rubber);
    Color iron = coat(Alloy,{.25f,.31f,.39f});
    Color cap = coat(Alloy,{.65f,.73f,.80f});
    Color steel = coat(Chrome,{.91f,.92f,.95f});
    Color copper = coat(Chrome,{.94f,.49f,.17f});
    Color braids = coat(Carbon);
    Color white = coat(Enamel,{.90f,.91f,.90f});
    Color soot = coat(Insulator,{.009f,.012f,.018f});
    Color yellow = coat(Enamel,{1,.57f,.017f});
    explicit Palette(bool enemy);
};

struct Rib {
    // altitude of this section, center in x, z, half-width, half-depth,
    // fraction of each corner shaved away, crossfall across a half-width.
    float y, x, z, w, d, cut = .26f, roll = 0;
};

// One builder stores a whole rigid link. Near and distant variants are made
// from the same section drawings, with fewer circular segments and fasteners.
struct Tool : Palette {
    bool foe, fine;
    MeshBuilder b;
    explicit Tool(bool enemy, bool detailed) : Palette(enemy), foe(enemy), fine(detailed) {}

    void panel(Color c, Vec3 p, Vec3 h, float bevel = 0);
    void rod(Color c, Vec3 a, Vec3 z, float r, int edges = 14, float tip = 0);
    void lathe(Color c, Vec3 pivot, Vec3 axis, std::initializer_list<Vec2> profile, int edges = 28);
    void tube(Color c, std::initializer_list<Vec3> path, float r);
    void hull(Color c, std::initializer_list<Rib> sections);
    void rivet(Vec3 center, Vec3 normal, float r = .044f);
    void hinge(Vec3 center, float s, float radius, float width, Color rim);
    void shutter(Vec3 center, float width, float height, int n, bool powered = false);
    void hazard(Vec3 center, float width, float height, int count);
    void clampPlate(Vec3 center, float width);
    void chevrons(Vec3 center, float radius, Color ink);
    void serial(Vec3 center, float height, int digits, Color ink);
    void jewel(Vec3 center, float radius, Color light);
    void ram(float length, float radius, bool cylinder);

    // All coordinates within a fixture are relative to its local datum.
    template<class Function> void at(Mat4 frame, Function build) {
        const Mat4 previous = b.transform;
        b.transform = previous * frame;
        build();
        b.transform = previous;
    }

    void pelvis();
    void upperLeg(float s);
    void lowerLeg(float s);
    void shoe(float s);
    void sensors();
    void platform();
    void powerPack(float s);
    void cradle(float s);
    void rotary();
    void laser(float s);
    void rack();
    void missiles();
    void breech();
    void barrel();
};
}  // namespace titan::mech
