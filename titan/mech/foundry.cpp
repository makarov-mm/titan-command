#include "mech/foundry.hpp"
#include "mech/locomotion.hpp"

namespace titan::mech {

Palette::Palette(bool enemy) {
    // Shared hardpoints fit the polar white and carmine series.
    shell  = coat(Lacquer, enemy ? Vec3{.56f,.018f,.012f} : Vec3{.86f,.895f,.90f});
    stripe = coat(Enamel, enemy ? Vec3{.94f,.65f,.15f} : Vec3{.99f,.105f,.006f});
    accent = coat(Lacquer, enemy ? Vec3{.145f,.049f,.035f} : Vec3{.91f,.079f,.006f});
    power  = coat(Arc, enemy ? Vec3{1,.065f,.008f} : Vec3{.012f,.63f,1});
    armor  = coat(Lacquer, enemy ? Vec3{.088f,.063f,.070f} : Vec3{.052f,.102f,.172f});
    visor  = coat(Optical, enemy ? Vec3{1,.29f,.08f} : Vec3{.09f,.54f,.95f});
}

void Tool::panel(Color c, Vec3 p, Vec3 h, float bevel) {
    b.color = c;
    if (bevel > 0 && (fine || bevel >= .13f)) b.beveledBox(p, h, std::min({bevel, h.x * .91f, h.y * .91f, h.z * .91f}));
    else b.box(p, h);
}

void Tool::rod(Color c, Vec3 a, Vec3 z, float r, int edges, float tip) {
    b.color = c;
    b.cylinder(a, z, r, tip > 0 ? tip : r, fine ? edges : std::clamp(edges / 3, 5, 10));
}

void Tool::lathe(Color c, Vec3 pivot, Vec3 axis, std::initializer_list<Vec2> profile, int edges) {
    b.color = c;
    at(linkFrame(pivot, pivot - axis, std::abs(axis.x) > .95f ? Z : X), [&] {
        b.lathe(profile, fine ? edges : std::clamp(edges / 3, 6, 12), .45f);
    });
}

void Tool::tube(Color c, std::initializer_list<Vec3> path, float r) {
    b.color = c;
    b.tube(path, r, fine ? 10 : 5);
}

void Tool::hull(Color c, std::initializer_list<Rib> sections) {
    if (sections.size() < 2) return;
    const float lower = sections.begin()->y, height = (sections.end()-1)->y - lower;
    if (std::abs(height) < 1e-6f) return;
    // Longitudinal loft on custom octagonal sections. Each chamfer has two
    // narrow rolled edges to carry the moving specular line over the corners.
    b.color = c;
    std::vector<std::vector<Vec3>> rings;
    for (const Rib a : sections) {
        const float k = 1.f - a.cut;
        const Vec2 rim[] = {{-k,-1}, {-1,-k}, {-1,k}, {-k,1}, {k,1}, {1,k}, {1,-k}, {k,-1}};
        auto& ring = rings.emplace_back();
        const auto add = [&](Vec2 v) { ring.push_back({a.x + a.w*v.x, a.y + a.roll*v.x, a.z + a.d*v.y}); };
        for (int j = 0; j < 8; ++j) {
            if (!fine) add(rim[j]);
            else {
                const auto rolled = [&](Vec2 u) {
                    const Vec2 radial = u - rim[j];
                    return rim[j] + radial * std::min(.26f, .043f / length(Vec2{radial.x*a.w, radial.y*a.d}));
                };
                add(rolled(rim[(j + 7) % 8]));
                add(rolled(rim[(j + 1) % 8]));
            }
        }
    }
    const std::size_t base = b.mesh.vertices.size();
    b.loft(rings, true, true, .68f);
    // Reserve the negative UV tile for a panel-local edge coordinate. Each
    // side strip runs from 0 to 1 across, and the original draw stations
    // define the longitudinal coordinate. The caps keep their planar UVs.
    for (std::size_t i = 0; i < rings.front().size(); ++i) {
        const auto start = base + 2 * rings.size() * i;
        const bool rolled = fine && !(i & 1);
        for (std::size_t j = 0; j < rings.size(); ++j) {
            const float v = (sections.begin()[j].y - lower) / height;
            b.mesh.vertices[start + 2*j].uv = {-10.f, v};
            b.mesh.vertices[start + 2*j + 1].uv = {rolled ? -10.f : -9.f, v};
        }
    }
}

void Tool::rivet(Vec3 center, Vec3 normal, float r) {
    if (!fine) return;
    rod(iron, center - normal * (.16f*r), center + normal * (.19f*r), r * 1.24f, 9);
    rod(cap, center + normal * (.16f*r), center + normal * (.53f*r), r, 6);
}

void Tool::hinge(Vec3 p, float s, float radius, float width, Color rim) {
    // A ring gear, a raised boss, and the six bolts of its removable cover.
    const Vec3 axis = X * s;
    const auto along = [&](float t) { return p + axis * (t * width); };
    rod(joint, along(-.95f), along(.90f), radius, 28);
    rod(iron, along(-1), along(1), .90f * radius, 28);
    rod(rim, along(.94f), along(1.038f), .79f * radius, 28);
    rod(coal, along(1.03f), along(1.056f), .55f * radius, 20);
    // Inside face has a shallower bearing and a recessed hexagonal drive.
    // Keep it flush enough to clear the opposite knee at full stride.
    if (radius > .4f) {
        rod(armor, along(-.999f), along(-1.033f), .813f * radius, 24);
        rod(cap, along(-1.026f), along(-1.07f), .597f * radius, 24);
        rod(iron, along(-1.066f), along(-1.102f), .457f * radius, 16, .40f * radius);
        rod(soot, along(-1.095f), along(-1.11f), .235f * radius, 6);
        if (fine) {
            for (int j = 0; j < 8; ++j) {
                const float a = j * kPi<float>/4;
                rivet(along(-1.033f) + Vec3{0,std::cos(a),std::sin(a)}*(radius * .702f), -axis, radius * .048f);
            }
            rod(copper, along(-1.106f), along(-1.113f), .165f*radius, 6);
        }
    }
    if (!fine) return;
    rod(cap, along(1.05f), along(1.093f), .423f * radius, 12);
    rod(iron, along(1.09f), along(1.112f), .261f * radius, 6);
    for (int j = 0; j < 6; ++j) {
        const float a = j * kPi<float>/3;
        rivet(along(1.038f) + Vec3{0,std::cos(a),std::sin(a)} * (radius * .674f), axis, radius * .061f);
    }
}

// Shutters, numbers, optics and warning bands face local +Z.
void Tool::shutter(Vec3 p, float width, float height, int n, bool powered) {
    panel(iron, p, {.5f*width,.5f*height,.07f}, .044f);
    panel(soot, p+.062f*Z, {.45f*width,.445f*height,.03f});
    if (powered) panel(power, p+.092f*Z, {.39f*width,.386f*height,.01f});
    const int count = fine ? n : (n+1)/2;
    const float h = height*.82f/count;
    for (int j = 0; j < count; ++j) {
        at(T(p + Y*(h*(j-.5f*(count-1))) + Z*.117f)*rx(.45f), [&] {
            panel(armor, {}, {.442f*width,.235f*h,.055f}, .013f);
        });
    }
}

void Tool::hazard(Vec3 p, float width, float height, int count) {
    const float step = width / (count + .55f);
    const Vec3 v{.60f * step, height, 0};
    panel(soot, p, {.5f*width,.5f*height,.009f});
    b.color = yellow;
    for (int j = 0; j < count; ++j) {
        const Vec3 a = p + X*(j*step-.48f*width) - Y*(height*.5f) + Z*.012f, d = X * (.52f*step);
        b.quad(a,a+d,a+d+v,a+v);
    }
}

void Tool::clampPlate(Vec3 p, float w) {
    if (!fine) return;
    panel(coal,p,{.52f*w,.171f*w,.030f},.018f);
    panel(iron,p+Z*.039f,{.484f*w,.142f*w,.022f},.017f);
    for (float s : {-1.f,1.f}) rivet(p + X*(s*w*.37f) + Z*.064f, Z,.062f*w);
    panel(cap,p+Z*.056f,{.197f*w,.08f*w,.034f},.017f);
    panel(armor,p+Z*.092f,{.109f*w,.024f*w,.006f});
}

void Tool::chevrons(Vec3 p, float r, Color ink) {
    b.color = ink;
    for (int i=0; i<2; ++i) {
        const Vec3 root = p + Y*((.42f-i*.52f)*r);
        const Vec3 tail = root - Y*(.31f*r);
        const Vec3 v = X*r, d = Y*(.52f*r);
        b.quad(tail - v - d, tail, root, root - v - d);
        b.quad(tail, tail + v - d, root + v - d, root);
    }
}

void Tool::serial(Vec3 p, float h, int digits, Color ink) {
    // A condensed two-digit stencil formed from seven slashed strokes.
    constexpr int mask[] = {63,6,91,79,102,109,125,7,127,111};
    constexpr Vec2 line[] = {{0,.448f},{.238f,.224f},{.238f,-.224f},{0,-.448f},
                              {-.238f,-.224f},{-.238f,.224f},{0,0}};
    b.color = ink;
    for (int n = 0; n < 2; ++n) {
        const int flags = mask[n == 0 ? digits/10 : digits%10];
        for (int i = 0; i < 7; ++i) if ((1 << i) & flags) {
            const bool flat = i == 0 || i == 3 || i == 6;
            Vec3 q = p + Vec3{line[i].x + (n ? .361f : -.361f), line[i].y, 0}*h;
            const Vec3 across = (flat ? X : Y) * ((flat ? .182f : .205f)*h);
            const Vec3 up = (flat ? Y : -X) * (.054f*h);
            b.quad(q-across-up, q+across-up, q+across+up, q-across+up);
        }
    }
}

void Tool::jewel(Vec3 p, float r, Color light) {
    rod(iron,p,p+Z*(.25f*r),r,20);
    rod(coal,p+Z*(.23f*r),p+Z*(.42f*r),.84f*r,20);
    rod(light,p+Z*(.39f*r),p+Z*(.60f*r),.70f*r,20,.62f*r);
    if (fine) rod(coat(Lamp),p+Z*(.58f*r),p+Z*(.626f*r),.29f*r,16);
}

void Tool::ram(float l, float r, bool cylinder) {
    rod(cylinder ? iron : steel, {}, -Y*l, r, 16);
    rod(iron, -X*r*1.1f, X*r*1.1f, 1.21f*r, 16);
    if (cylinder) {
        rod(accent, -Y*r*1.3f, -Y*l*.76f, r*1.14f);
        rod(cap,-Y*l*.90f,-Y*l*.99f,1.19f*r);
        if (fine) for (int i = 0; i < 3; ++i) {
            const Vec3 a = -Y*l*(.21f + .106f*i);
            rod(iron,a,a-Y*.036f,1.19f*r);
        }
    }
}

void manufacture(Tool& tool, int i) {
    if (i < Chest) {
        driveGeometry(tool, static_cast<Link>(i));
        return;
    }
    switch (i) {
    case Chest: tool.platform(); break;
    case Head: tool.sensors(); break;
    case PrimaryL: case PrimaryR: tool.cradle(i==PrimaryR ? 1.f : -1.f); break;
    case DrumL: case DrumR: tool.rotary(); break;
    case LaserL: case LaserR: tool.laser(i==LaserR ? 1.f : -1.f); break;
    case Rack: tool.rack(); break;
    case Pods: tool.missiles(); break;
    case Breech: tool.breech(); break;
    case Tube: tool.barrel(); break;
    }
}
}  // namespace titan::mech

namespace titan {
void buildRigs(WorldData& world) {
    for (int type = 0; type < 2; ++type) {
        MechModel& model = world.mechs[type];
        // Include full tube elevation, turning track corners and high knee lifts.
        model.bounds = {{-6.3f,-.35f,-7.95f}, {6.3f,20.3f,6.3f}};
        for (const bool fine : {true,false}) {
            auto& parts = fine ? model.parts : model.farParts;
            for (int i = 0; i < mech::Count; ++i) {
                mech::Tool tool(type!=0, fine);
                mech::manufacture(tool,i);
                parts[i] = {world.mesh.indexCount(), tool.b.mesh.indexCount()};
                world.mesh.append(tool.b.mesh);
            }
        }
    }
}
}  // namespace titan
