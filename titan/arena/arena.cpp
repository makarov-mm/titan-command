// Procedural arenas. All ground coordinates and obstacle envelopes are shared
// with gameplay. Kilometre-scale scenery is kept in separate, non-shadowing chunks.
#include "arena/arena.hpp"
#include "core/random.hpp"
#include "arena/terrain.hpp"
#include "arena/district.hpp"
#include "arena/street.hpp"
#include "world/materials.hpp"
#include "world/world.hpp"

#include <string>
#include <string_view>

namespace titan {
namespace {

using M = Material;
constexpr float pi = kPi<float>;
constexpr Vec3 up{0, 1, 0}, right{1, 0, 0}, out{0, 0, 1};
constexpr Vec3 vermilion{0.87f, 0.125f, 0.037f}, ochre{0.99f, 0.52f, 0.038f};
constexpr Vec3 enamel{0.86f, 0.87f, 0.79f}, frost{0.60f, 0.78f, 0.88f}, navy{0.043f, 0.096f, 0.14f};
constexpr Vec3 ink{0.027f, 0.035f, 0.044f}, aqua{0.047f, 0.48f, 0.54f}, rust{0.4f, 0.085f, 0.036f};
constexpr Vec3 steel{0.24f, 0.30f, 0.36f}, orange{1.0f, 0.24f, 0.046f}, ice{0.18f, 0.79f, 1.0f};
constexpr float sides[]{-1.0f, 1.0f};

Mat4 yaw(Vec3 p, float angle) {
    return toMat4(Quat::axisAngle(up, angle), p);
}

// A compact set of single-line stencils. Coordinates run from 00 to 68.
// A slash lifts the brush. Rendering the paint as geometry preserves tiny labels
// in secondary views and avoids another atlas and its associated mip seams.
std::string_view stencil(char glyph) {
    switch (glyph) {
    case '0': return "100107185867615010/1167";
    case '1': return "063830/0060";
    case '2': return "071858676451110060";
    case '3': return "08586765546361501001/2454";
    case '4': return "180363/5850";
    case '5': return "680804546361501001";
    case '6': return "6758180701105061635404";
    case '7': return "08686620";
    case '8': return "140507185867655414031050616354";
    case '9': return "0110506167581807051454";
    case 'A': return "000718586760/0363";
    case 'B': return "000858676554040314/5463615000";
    case 'C': return "6758180701105061";
    case 'D': return "00084866624000";
    case 'E': return "68080060/0454";
    case 'F': return "000868/0454";
    case 'G': return "67581807011050616434";
    case 'H': return "0008/6068/0464";
    case 'I': return "0868/3830/0060";
    case 'J': return "186861501001";
    case 'K': return "0800/0368/245060";
    case 'L': return "080060";
    case 'M': return "0008346860";
    case 'N': return "00086068";
    case 'O': return "100107185867615010";
    case 'P': return "00085867655404";
    case 'Q': return "100107185867625010/3360";
    case 'R': return "00085867655404/3460";
    case 'S': return "675818070514546361501001";
    case 'T': return "0868/3830";
    case 'U': return "080110506168";
    case 'V': return "0806306668";
    case 'W': return "0800346068";
    case 'X': return "0068/0860";
    case 'Y': return "083468/3430";
    case 'Z': return "08680060";
    case '-': return "1454";
    default: return {};
    }
}

struct Yard : MeshBuilder {
    std::array<Vec3,2>* vents=nullptr;
    std::vector<Vec3> blossoms,crowns;
    // Pack the bending weight in the unused negative half of the AO
    // attribute. Ordinary meshes and the signed shoreline depth lie above
    // this band. All copies of a shared point get exactly the same weight.
    void wind(std::size_t first,Vec3 root,float height,float stiffness=1.f) {
        const float y=transformPoint(transform,root).y;
        const float inverse=1.f/std::max(1.f,height);
        const float amplitude=std::min(1.f,.22f+.055f*height)/stiffness;
        for(auto i=first;i<mesh.vertices.size();++i) {
            auto& v=mesh.vertices[i];
            const float t=saturate((v.position.y-y)*inverse);
            const float bend=std::min(1.f,amplitude*t*(.24f+.76f*t));
            if(bend>.001f) v.normal[3]=std::int16_t(-16384-int(bend*16383.f));
        }
    }
    void shattered(Vec3 local) {
        if(!vents) return;
        const auto p=transformPoint(transform,local);
        auto& a=(*vents)[0];
        auto& b=(*vents)[1];
        if(a.y==0) a=p;
        else if(length(p-a)>6.f && (b.y==0 || length(p-a)>length(b-a))) b=p;
    }
    void paint(Vec3 tint, M m = M::PaintedMetal) { color = tinted(m, tint); }
    void use(M m) { color = tinted(m); }
    void rod(Vec3 a, Vec3 b, float radius, int n = 6) { cylinder(a, b, radius, radius, n, false); }
    void beam(Vec3 a, Vec3 b, float halfWidth, float halfDepth) {
        const Mat4 parent = transform;
        const Vec3 v = normalize(b - a);
        const Vec3 u = normalize(cross(v, std::abs(v.z) < 0.96f ? out : up));
        transform = parent * Mat4::fromBasis(u, v, cross(u, v), (a + b) * 0.5f);
        box({}, {halfWidth, distance(a, b) * 0.5f, halfDepth});
        transform = parent;
    }
    void rect(Vec3 p, float w, float h) {
        quad(p + Vec3{-w,-h,0}, p + Vec3{w,-h,0}, p + Vec3{w,h,0}, p + Vec3{-w,h,0});
    }
    void label(std::string_view text, Vec3 p, float height, float width = 0.79f) {
        const float h = height / 9.0f;
        const float advance = height * width;
        float start = p.x - (float(text.size()) - 1) * advance * 0.5f;
        for (char c : text) {
            Vec2 prev;
            bool lift = true;
            const auto code = stencil(c);
            for (std::size_t k = 0; k < code.size();) {
                if (code[k] == '/') { lift = true; ++k; continue; }
                const Vec2 pt{start + (float(code[k] - '0') - 3) * advance * 0.107f, p.y + (float(code[k+1] - '0') - 4) * h};
                if (!lift) {
                    const Vec2 d = normalize(pt - prev);
                    const Vec2 n{-d.y * h * 0.6f, d.x * h * 0.6f};
                    const Vec2 a = prev - d * (h * 0.32f), b = pt + d * (h * 0.32f);
                    // Overlapping brush strokes must not share a depth at the joins.
                    const float z=p.z+.00073f*float(k)+.00031f;
                    quad({a.x-n.x,a.y-n.y,z},{b.x-n.x,b.y-n.y,z},{b.x+n.x,b.y+n.y,z},{a.x+n.x,a.y+n.y,z});
                }
                prev = pt;
                lift = false;
                k += 2;
            }
            start += advance;
        }
    }
    // Painted diagonal stripes in local XY, facing +Z.
    void hatching(Vec3 p, float width, float height, int n) {
        const float dx = width / float(n + 1);
        for (int i = 0; i < n; ++i) {
            const Vec3 a = p + Vec3{dx * float(i) - width * 0.5f, -height * 0.5f, 0};
            const Vec3 v{dx * 0.55f, 0, 0}, d{dx, height, 0};
            quad(a, a+v, a+v+d, a+d);
        }
    }
    // An enamel hook emblem used by the port authority.
    void crest(Vec3 p, float r) {
        for (float s : sides) {
            const auto tip = p + Vec3{s*r, r*0.52f, 0};
            const auto mid = p + Vec3{0, -r*0.15f, 0};
            const Vec3 thick = up * (-0.55f*r);
            if (s > 0) quad(mid, mid+thick, tip+thick, tip);
            else quad(tip, tip+thick, mid+thick, mid);
        }
        rect(p + up * (0.50f*r), r*0.19f, r*0.25f);
    }
    void cable(Vec3 a, Vec3 b, float sag, float radius) {
        std::array<Vec3, 13> path;
        for (std::size_t i = 0; i < path.size(); ++i) {
            const float t = float(i) / float(path.size()-1);
            path[i] = lerp(a,b,t) - up * (4*sag*t*(1-t));
        }
        tube(path, radius, 5);
    }
};

MeshRange append(WorldData& w, const MeshData& mesh) {
    const MeshRange range{w.mesh.indexCount(), mesh.indexCount()};
    w.mesh.append(mesh);
    return range;
}

void chunk(WorldData& w, const Yard& b, bool shadow = true) {
    if (b.mesh.indices.empty()) return;
    DrawChunk c;
    c.bounds = b.mesh.bounds();
    c.castsShadow = shadow;
    c.mesh = append(w,b.mesh);
    w.chunks.push_back(c);
    w.crowns.insert(w.crowns.end(),b.crowns.begin(),b.crowns.end());
    w.blossoms.insert(w.blossoms.end(),b.blossoms.begin(),b.blossoms.end());
}

void lamp(WorldData& w, const Yard& b, Vec3 position, Vec3 tint, float radius) {
    w.lights.push_back({transformPoint(b.transform, position), tint, radius});
}

std::string serial(int id) {
    return (id < 10 ? "0" : "") + std::to_string(id);
}


// Cut the road surface itself. A repaired bridge supplies the drivable top
// at y=0; the recessed channel remains under it in every visual stage.
struct DrainCuts {
    std::vector<Vec3> spans;
    Yard rim;
    explicit DrainCuts(Ground ground) {
        for(const auto& c:coverFor(ground))
            if(c.kind==CoverKind::NorthApproach) spans.push_back(crossing::center(c));
        rim.use(M::Deck);
    }
    void patch(float l,float r,float t,float b) {
        if(l<r && t<b) rim.quad({l,0,b},{r,0,b},{r,0,t},{l,0,t});
    }
    bool clip(float x,float z,float step) {
        using namespace crossing;
        const float u=x-step,v=z-step;
        for(auto p:spans) {
            if(x<=p.x-reach || u>=p.x+reach || z<=p.z-halfCut || v>=p.z+halfCut) continue;
            const float l=std::max(u,p.x-reach),r=std::min(x,p.x+reach);
            const float t=std::max(v,p.z-halfCut),b=std::min(z,p.z+halfCut);
            patch(u,l,v,z); patch(r,x,v,z);
            patch(l,r,v,t); patch(l,r,b,z);
            return true;
        }
        return false;
    }
};

void channels(WorldData& world,Ground ground) {
    using namespace crossing;
    for(const auto& c:coverFor(ground)) if(c.kind==CoverKind::NorthApproach) {
        const auto origin=center(c);
        Yard b;
        b.transform=yaw(origin,0);
        const bool snow=ground==Arena::Icebreaker || ground==Arena::Polar;
        const bool arid=ground==Arena::Giza || ground==Arena::Canyon || ground==Arena::Desert;
        const Vec3 stone=snow?frost*.69f:arid?Vec3{.51f,.359f,.25f}:Vec3{.286f,.269f,.228f};
        Rng rng(hash32(int(origin.x),int(origin.z),425));
        b.paint(ink,M::ConcreteDark);
        b.box({0,-6.27f,0},{reach+.2f,.34f,halfCut+.2f});
        for(float s:sides) {
            b.paint(stone*.52f,M::Concrete);
            b.box({s*reach,-3.04f,0},{.53f,3.15f,halfCut});
            b.box({0,-3.04f,s*halfCut},{reach,3.10f,.34f});
            for(int i=-8;i<=8;++i) {
                const float x=i*6.f;
                b.paint(stone*rng.range(.67f,1.04f),M::FacadeConcrete);
                b.box({x,-2.97f,s*(halfCut-.44f)},{2.95f,3.05f,.24f});
                if(std::abs(x)<halfLane+2.f) continue;
                b.paint(stone*.74f,M::Concrete);
                b.box({x,-2.71f,s*(halfCut-.89f)},{.36f,3.15f,.51f});
                b.paint(i%2?steel*.71f:rust*.41f,M::GalvanizedSteel);
                b.box({x,.62f,s*halfCut},{.14f,.61f,.14f});
                b.box({x,1.1f,s*halfCut},{3.f,.093f,.092f});
            }
            b.paint(rust*.74f,M::GalvanizedSteel);
            b.rod({-reach,-3.f,s*6.95f},{reach,-3.f,s*6.95f},.41f,9);
            b.paint(steel*.5f);
            for(int i=-5;i<=5;++i) b.rod({i*9.f-.12f,-3,s*6.95f},{i*9.f+.12f,-3,s*6.95f},.52f,10);
            b.paint(ink,M::DarkMetal);
            b.cable({s*29,-.13f,-8.61f},{s*32,.1f,8.61f},2.4f,.12f);
            b.cable({s*30,-.13f,-8.61f},{s*33,.1f,8.61f},1.7f,.071f);
        }
        for(int i=0;i<130;++i) {
            const float r=rng.range(.22f,1.55f);
            const Vec3 p{rng.range(-49,49),-5.98f,rng.range(-6.3f,6.3f)};
            b.paint(stone*rng.range(.16f,.48f),M::Concrete);
            b.cylinder(p,p+up*r*.59f,r,r*.44f,6);
        }
        chunk(world,b);
    }
}

// Local X,Y lie on the pier, positive Y facing north. Different microlayers of
// paint have distinct depths, including for the inverse-Z reflection view.
Vec3 stripe(Arena arena);
void deck(WorldData& w,Ground ground) {
    const Arena arena=ground.arena;
    constexpr float edge = kLimit + 5;
    Yard b;
    b.use(M::ConcreteDark);
    b.box({0,-7.95f,0}, {edge,1.4f,edge});
    DrainCuts cuts(ground);
    b.use(M::Deck);
    if(!hasTerrain(ground)) {
        // A four-sided apron around the flat port avoids touching the
        // perimeter. Keep cells smaller than the spacing between cuts.
        for(int z=40-int(kLimit);z<=int(kLimit);z+=40)
            for(int x=40-int(kLimit);x<=int(kLimit);x+=40)
                if(!cuts.clip(float(x),float(z),40)) cuts.patch(x-40.f,float(x),z-40.f,float(z));
    }
    chunk(w,b,false);
    if (hasTerrain(ground)) {
        // Copy the navigation triangulation exactly, including its diagonal.
        constexpr int n=30;
        static_assert(Terrain::cells%n==0);
        const auto& terrain=terrainFor(ground);
        for (int j=0;j<Terrain::cells;j+=n) for (int i=0;i<Terrain::cells;i+=n) {
            Yard tile;
            tile.use(M::Deck);
            for (int z=j;z<=j+n;++z) for (int x=i;x<=i+n;++x) {
                Vec3 pos{x*Terrain::step-kLimit,terrain.grid[z][x],z*Terrain::step-kLimit};
                const auto k=tile.vertex(pos,groundNormal(ground,pos),{});
                if (x==i || z==j || cuts.clip(pos.x,pos.z,Terrain::step)) continue;
                tile.triangle(k-n-2,k-1,k-n-1);
                tile.triangle(k-n-1,k-1,k);
            }
            chunk(w,tile);
        }
    }

    chunk(w,cuts.rim,false);
    // Rural roads keep only the asphalt and its painted traffic lanes.
    if(arena==Arena::Autumn || arena==Arena::Archipelago || arena==Arena::Breadbasket ||
       (arena>=Arena::Blossom && arena<=Arena::Icebreaker)) return;
    Yard p;
    const Mat4 plane = Mat4::fromBasis(right, -out, up, {});
    const float roadX=13.f*int(arena), roadZ=roadOffsetZ(arena);
    const auto crane=plane*Mat4::translation({roadX,0,0});
    const auto junction=plane*Mat4::translation({roadX,-roadZ,0});
    constexpr Vec3 oldWhite{.36f,.345f,.298f};
    const Vec3 oldYellow=arena==Arena::Pier?Vec3{.52f,.28f,.063f}:stripe(arena)*.65f;
    // The east crane rail survives. The west shoulder carries freight.
    p.transform=crane;
    auto craneTrack=[&](float start,float end) {
        const float y=-.5f*(start+end),half=.5f*(end-start);
        p.paint(oldYellow);
        p.rect({13.4f,y,.006f},.165f,half);
        p.rect({13.94f,y,.006f},.055f,half);
        p.paint(ink);
        p.rect({15.3f,y,.004f},.18f,half);
        p.use(M::GalvanizedSteel);
        p.rect({15.3f,y,.008f},.072f,half);
    };
    float trackStart=1-kLimit;
    std::sort(cuts.spans.begin(),cuts.spans.end(),[](Vec3 a,Vec3 d){ return a.z<d.z; });
    for(const auto gap:cuts.spans) if(std::abs(gap.x-roadX)<crossing::reach) {
        craneTrack(trackStart,gap.z-crossing::halfCut);
        trackStart=gap.z+crossing::halfCut;
    }
    if(trackStart<kLimit-1) craneTrack(trackStart,kLimit-1);
    for (int i = 1-int(kLimit/4); i < int(kLimit/4); ++i) {
        const float y = float(i) * 4;
        if(crossing::overlaps(coverFor(ground),{roadX,0,-y},{0,0,.1f})) continue;
        p.use(M::DarkMetal);
        p.rect({15.3f, y, 0.016f}, 0.29f, 0.089f);
        p.paint(oldYellow);
        p.rect({13, y, 0.007f}, i % 4 ? 0.22f : 0.5f, 0.081f);
    }
    for (float s : sides) {
        // Perimeter service road.
        for (int i = 0; i < 2; ++i) {
            p.transform = plane * toMat4(Quat::axisAngle(out, float(i)*pi/2), Vec3{});
            p.paint(oldYellow);
            p.rect({s*(kLimit-3), 0, 0.007f}, 0.14f, kLimit-3);
            p.rect({s*(kLimit-14), 0, 0.007f}, 0.13f, kLimit-14);
            p.paint(oldWhite);
            for (float y=20-kLimit;y<=kLimit-20;y+=8)
                p.rect({s*(kLimit-8.5f),y,.013f},.09f,2.2f);
            p.paint(oldYellow);
            for (float y=8-kLimit;y<kLimit;y+=8)
                p.hatching({s*(kLimit-1.3f),y,.005f},2.4f,1.55f,2);
        }
        // Ramp ID readable from either direction.
        p.transform = junction * toMat4(Quat::axisAngle(out, s > 0 ? 0.f : pi), Vec3{});
        p.paint(oldWhite);
        p.label(arena==Arena::Pier?(s>0 ? "07" : "09"):serial(int(arena)+1), {0,-61,0.009f}, 5.2f, 0.51f);
        p.paint(oldYellow);
        p.rect({0,-64.25f,0.009f}, 2.57f,0.14f);
        p.transform = junction;
    }
    // A turntable marking at the centre, interrupted for the two access roads.
    const auto ringPoint = [](float angle, float radius) {
        return Vec3{std::cos(angle)*radius, std::sin(angle)*radius,0.011f};
    };
    for (int i = 0; i < 120; ++i) {
        const float a = pi*float(i)/60, da = pi/60;
        const auto arc = [&](float r, float d, float f) {
            p.quad(ringPoint(a,r),ringPoint(a,r+d),ringPoint(a+da*f,r+d),ringPoint(a+da*f,r));
        };
        p.paint(oldWhite);
        if (i%30 >= 2 && i%30 < 28) arc(12.15f,0.38f,1);
        p.paint(oldYellow);
        arc(11.04f,0.16f,1);
        if (i%5==0) arc(9.4f,1.56f,0.42f);
        else arc(10.43f,0.52f,0.23f);
    }
    p.paint(oldWhite);
    p.crest({0,0,0.009f},4.7f);
    chunk(w,p,false);
    p.mesh={};
    // The shader draws continuous asphalt and road markings on every
    // landscape. Add district stencils only at the paved yard junctions.
    Rng paintWear(hash32(int(arena),1146));
    for (int axis=0;axis<2;++axis) for (int lane=-3;lane<=3;++lane) {
        if (!axis && lane==0) continue;
        for (int sector=-3;sector<=3;++sector) {
            const float x=roadX+200.f*(axis?sector:lane);
            const int row=axis?lane:sector;
            const float z=std::abs(row)==3?(row>0?473.f:-447.f):roadZ+160.f*row;
            if (std::max(std::abs(x),std::abs(z))>kLimit-53) continue;
            p.transform=plane*toMat4(Quat::axisAngle(out,axis*pi/2),{x,-z,0});
            for (float side:sides) {
                // Sun-bleached stop bars break up around the wheel paths.
                for(int strip=-5;strip<=5;++strip) {
                    if(paintWear.chance(.12f)) continue;
                    p.paint(oldWhite*paintWear.range(.49f,1.08f));
                    p.rect({side*4.4f+strip*.74f,side*16.7f,.008f},.365f,paintWear.range(.13f,.26f));
                }
                if(paintWear.chance(.45f)) continue;
                p.paint(oldYellow);
                p.hatching({side*11.f,side*21.f,.006f},2.f,5.32f,2);
                p.paint(oldWhite*paintWear.range(.48f,1.08f));
                p.label(serial(1+(lane+3)*7+(sector+3)),{side*14.4f,side*21,.009f},3.4f,.62f);
                {
                    constexpr float y=38.f;
                    Vec3 v{side*4.37f,side*y,.008f};
                    p.rect(v,.18f,1.38f);
                    for (float e:sides) {
                        const Vec3 tip=v+up*(side*2.7f), delta{e*1.35f,-side*1.94f,0};
                        const Vec3 tail{0,-side*1.05f,0};
                        p.quad(tip,tip+tail,tip+tail+delta,tip+delta);
                    }
                }
            }
        }
        if (p.mesh.indices.empty()) continue;
        chunk(w,p,false);
        p.mesh={};
    }
    // A wide, unblocked staging area at each base. The painted bays and
    // safety stripes have no collision volume and stay below the water pass.
    for (Vec3 home:deploymentSites(arena)) {
        home.x=std::floor(home.x*.1f+.5f)*10;
        home.z=std::floor(home.z*.1f+.5f)*10;
        p.transform=plane*toMat4(Quat::axisAngle(out,home.z>0?0.f:pi),{home.x,-home.z,0});
        for (float s:sides) {
            p.paint(oldYellow);
            p.rect({s*25.8f,29,.012f},.17f,15.5f);
            p.rect({s*20.8f,44.5f,.012f},4.83f,.17f);
            p.hatching({s*28.5f,28.5f,.019f},3.58f,18.f,4);
            p.paint(oldWhite);
            p.label(home.z>0?"S":"N",{s*28.5f,41,.011f},4.4f);
            for (int lane=-1;lane<=1;++lane) for (float y:{21.f,36.f}) {
                p.rect({lane*15.f+s*6.4f,y,.011f},.085f,4.96f);
                p.rect({lane*15.f+s*4.85f,y-4.9f,.011f},1.465f,.085f);
            }
        }
    }
    p.transform=plane;
    // Registration corners and a band of cross-hatching outside each load.
    int id = 0;
    for (const Cover& c : coverFor(ground)) {
        ++id;
        if(arena!=Arena::Pier || c.kind!=CoverKind::Local) continue;
        const Vec3 base{c.center.x,-c.center.z,0};
        const float x = c.half.x + 0.65f, y = c.half.z + 0.65f;
        p.paint(oldYellow);
        for (float s : sides) for (float t : sides) {
            p.rect(base + Vec3{s*(x-1.6f),t*y,0.012f},1.7f,0.11f);
            p.rect(base + Vec3{s*x,t*(y-1.63f),0.014f},0.1f,1.52f);
        }
        p.hatching(base+Vec3{0,-y-0.8f,0.012f},x*1.26f,1.36f,int(x*1.35f));
        p.paint(oldWhite);
        p.label(serial(id), base + Vec3{-x-2.28f,0,0.01f},2.4f,0.67f);
    }
    chunk(w,p,false);
}

Mat4 quaySide(int side) {
    return yaw({}, float(side)*pi*0.5f) * Mat4::translation({0,0,-kLimit});
}
constexpr int bays=int(2*kLimit/60);
constexpr float bayCenter(int i) { return 60.f*(float(i)+.5f)-kLimit; }
constexpr float mastOffset(int i) { return i%2 == 0 ? 9.f : -9.f; }
constexpr float mastDepth = 2.35f;

void perimeter(WorldData& w) {
    for (int side = 0; side < 4; ++side) {
        const auto frame = quaySide(side);
        for (int n=0;n<bays;++n) {
            Yard b;
            b.transform = frame * Mat4::translation({bayCenter(n),0,0});
            b.paint(steel);
            // Trim the inner lip at the two shared quay corners.
            const float trim=n==0?.09f:n==bays-1?-.09f:0.f;
            b.box({trim,.07f,-1.37f},{30-std::abs(trim),.14f,1.55f});
            for (int j = 0; j < 10; ++j) {
                const float x = 6 * (float(j) - 4.5f);
                b.use(M::ConcreteDark);
                b.box({x,0.67f,-0.78f},{2.98f,0.68f,0.78f});
                b.use(M::Concrete);
                b.box({x,1.46f,-0.78f},{2.97f,0.12f,0.80f});
                b.paint(ink);
                b.rect({x,0.89f,0.015f},2.96f,0.39f);
                b.paint(ochre);
                b.hatching({x,0.89f,0.026f},5.86f,0.77f,6);
                b.use(j%2 == 0 ? M::SignalAmber : M::SignalRed);
                b.box({x,1.62f,-0.46f},{0.36f,0.055f,0.095f});
                // Mooring horns, front bumpers and reflectors.
                if (j % 2 == 0) {
                    b.use(M::DarkMetal);
                    b.box({x,-2.9f,-5.24f},{1.07f,3.8f,0.43f});
                    b.box({x,0.06f,-3.9f},{0.86f,0.12f,0.65f});
                    b.paint(ochre);
                    b.cylinder({x,0.14f,-3.9f},{x,1.1f,-3.9f},0.44f,0.32f,10);
                    b.rod({x-0.7f,1,-3.9f},{x+0.7f,1,-3.9f},0.24f);
                }
            }
            // Drain slots face the platform.
            b.paint(ink);
            const float left=n==0?-29.f:-30.f, rightEnd=n==bays-1?29.f:30.f;
            b.quad({left,.012f,.88f},{rightEnd,.012f,.88f},{rightEnd,.012f,.52f},{left,.012f,.52f});
            b.use(M::GalvanizedSteel);
            for (int i=0;i<80;++i) {
                const float x=.75f*i-30.f;
                b.quad({x,.017f,.88f},{x+.12f,.017f,.88f},{x+.12f,.017f,.52f},{x,.017f,.52f});
            }
            // Banks of four sodium / arc lamps give the pier a human scale.
            b.transform = b.transform * Mat4::translation({mastOffset(n),0,-mastDepth}) *
                          Mat4::scale({.82f,.42f,.82f});
            b.use(M::Concrete);
            b.box({0,1.8f,0},{0.56f,1.8f,0.56f});
            b.paint(steel);
            b.cylinder({0,2,0},{0,20,0},0.32f,0.16f,8);
            for (int i=0;i<4;++i) {
                b.box({0,5.f+4*i,0},{0.23f,0.07f,0.25f});
            }
            b.box({0,19.5f,0},{2.9f,0.14f,0.26f});
            b.use(M::SignalRed);
            b.box({0,20.45f,0},{0.12f,0.5f,0.12f});
            for (float x : {-2.25f,-0.75f,0.75f,2.25f}) {
                b.use(M::DarkMetal);
                b.box({x,19.5f,0.23f},{0.63f,0.51f,0.23f});
                b.use(side%2 ? M::LampCold : M::LampWarm);
                b.quad({x-0.57f,18.99f,0.47f},{x+0.57f,18.99f,0.47f},{x+0.57f,20.04f,1.0f},{x-0.57f,20.04f,1.0f});
            }
            lamp(w,b,{0,18,1},(side%2 ? frost : Vec3{1,0.62f,0.3f})*98,36);
            chunk(w,b);
        }
    }
}


// The tall blocks are reinforced transfer sheds. Both the recessed loading bay
// and its light apron are cut back from the collision face, never out into play.
void shed(WorldData& w, Yard& b, int id, const Cover& c, bool detail) {
    const Vec3 h = c.half;
    const float top=2*h.y;
    const Vec3 base{c.center.x,0,c.center.z};
    const Vec3 accent = id%3 == 0 ? aqua : id%3 == 1 ? vermilion : ochre;
    const Vec3 body = id%2 ? navy : steel;
    const auto number = serial(id);
    b.transform = Mat4::translation(base);
    b.use(M::ConcreteDark);
    b.box({0,0.65f,0},{h.x,0.65f,h.z});
    b.paint(body);
    b.box({0,h.y+0.27f,0},{h.x-0.58f,h.y-0.93f,h.z-0.58f});
    b.paint(enamel*0.52f);
    b.box({0,top-0.58f,0},{h.x-.08f,0.11f,h.z-.08f});
    // Ribs, ventilation banks and raised edges all lie inside the hit volume.
    for (float s:sides) {
        b.box({0,top-.25f,s*(h.z-.19f)},{h.x,.25f,.19f});
        b.box({s*(h.x-.19f),top-.25f,0},{.19f,.25f,h.z-.38f});
    }
    if (detail) {
        b.paint(steel);
        for (float x=1-h.x;x<h.x;x+=2) b.box({x,top-0.46f,0},{0.035f,0.021f,h.z-0.41f});
        for (float s:sides) {
            const float dx=s*(h.x-3.1f);
            b.paint(steel);
            b.box({dx,top-.32f,0},{1.25f,.14f,5.32f});
            for (float z : {-3.45f,0.f,3.45f}) {
                b.use(M::DarkMetal);
                b.cylinder({dx,top-.2f,z},{dx,top-.10f,z},1.06f,1.06f,16);
                b.use(M::GalvanizedSteel);
                for (int k=-5;k<=5;++k) {
                    const float x=k*.181f;
                    const float dz=std::sqrt(1.11f-x*x);
                    b.quad({dx+x-.028f,top-.06f,z+dz},{dx+x+.028f,top-.06f,z+dz},
                           {dx+x+.028f,top-.06f,z-dz},{dx+x-.028f,top-.06f,z-dz});
                }
            }
            b.paint(ochre);
            for (float span : {1.03f,1.53f}) {
                const float x=s*(h.x-span);
                b.cylinder({x,top-.27f,2-h.z},{x,top-.27f,h.z-2},.137f,.137f,7);
            }
        }
    }
    for (int face=0; face<4; ++face) {
        const float span = face%2 ? h.z : h.x;
        const float d = face%2 ? h.x : h.z;
        b.transform = yaw(base,float(face)*pi/2) * Mat4::translation({0,0,d});
        const float windowY=top-2.42f;
        const float windowH=std::min(1.05f,top*0.059f);
        b.paint(accent);
        b.box({0,top-0.75f,-0.36f},{span-(face%2?.73f:.09f),0.38f,0.29f});
        b.use(M::DarkMetal);
        b.box({0,windowY,-0.43f},{span-0.32f,windowH+0.14f,0.22f});
        const int windows = 2*int(span/1.53f);
        const float bay=(2*span-1.6f)/float(windows);
        for (int j=0; j<windows; ++j) {
            const float x=-span+0.8f+bay*(float(j)+0.5f);
            b.use((j+face*2+id)%7<2 ? M::WindowLit : M::WindowGlass);
            b.rect({x,windowY,-0.20f},bay*0.456f,windowH);
        }
        if (detail) {
            b.paint(steel);
            b.box({0,windowY,-0.14f},{span-0.68f,0.048f,0.075f});
            b.paint(ink);
            b.box({0,windowY-windowH-0.18f,-0.33f},{span-0.58f,0.095f,0.29f});
            for (float s:sides) {
                b.use(M::GalvanizedSteel);
                const float x=s*(span-1.11f);
                b.cylinder({x,.35f,-.2f},{x,top-1.35f,-.2f},.116f,.116f,8);
                b.use(M::DarkMetal);
                for (float y=1.6f;y<top-1.4f;y+=2.6f)
                    b.cylinder({x,y,-.2f},{x,y+.084f,-.2f},.15f,.15f,8);
            }
        }
        const float usable=windowY-windowH-0.41f;
        const float xdoor=span*0.30f, radius=std::min(4.5f,span*0.315f), height=std::min(6.6f,usable-1.4f);
        // Rolled metal skins and inset corner columns.
        const int ribs=int(span*3.1f);
        for (int k=-ribs;k<=ribs;k+=detail ? 1 : 6) {
            const float x=float(k)*(span-0.7f)/float(ribs);
            if (face%2 == 0 && std::abs(x-xdoor) < radius+0.3f) continue;
            b.paint(body*1.10f);
            b.rect({x,.5f*usable+.54f,-.41f},.047f,.5f*usable-.54f);
        }
        for (float s:sides) {
            b.use(M::Concrete);
            b.box({s*(span-0.46f),top*0.48f,-0.43f},{0.40f,top*0.48f-(face%2?.09f:.04f),0.46f});
            b.paint(ink);
            b.rect({s*(span-0.46f),1.95f,0.011f},0.38f,1.85f);
            b.paint(ochre);
            for (float y=0.46f; y<3.6f; y+=0.7f)
                b.rect({s*(span-0.46f),y,0.021f},0.37f,0.16f);
            b.use(M::SignalAmber);
            b.box({s*(span-0.46f),top-0.75f,-0.065f},{0.21f,0.20f,0.125f});
        }
        if (face%2 == 0) {
            b.paint(ink);
            b.box({xdoor,height*0.5f,-0.28f},{radius+0.4f,height*0.5f+0.32f,0.19f});
            b.paint({0.36f,0.40f,0.43f});
            b.rect({xdoor,height*0.5f,-0.076f},radius,height*0.49f);
            if (detail) {
                for (float y=0.18f;y<height;y+=0.32f) {
                    b.paint(steel);
                    b.rect({xdoor,y,-0.07f},radius,0.036f);
                }
                for (float s:sides) {
                    b.paint(ochre);
                    b.cylinder({xdoor+s*(radius+0.2f),0,-0.045f},{xdoor+s*(radius+0.2f),1.37f,-0.045f},0.11f,0.11f,8);
                    b.paint(ink);
                    b.cylinder({xdoor+s*(radius+0.2f),0.7f,-0.045f},{xdoor+s*(radius+0.2f),1.02f,-0.045f},0.115f,0.115f,8);
                }
                b.paint(ink);
                b.label("GATE "+number,{xdoor,2.4f,-0.047f},0.77f);
                b.hatching({xdoor,0.46f,-0.045f},radius*2,0.6f,12);
            }
            b.use(M::DarkMetal);
            b.box({xdoor,height+0.5f,-0.27f},{radius+0.65f,0.27f,0.27f});
            b.use(id%2 ? M::LampCold : M::LampWarm);
            b.box({xdoor,height+0.44f,-0.075f},{radius*0.76f,0.086f,0.089f});
            if (detail) lamp(w,b,{xdoor,height,1.0f},(id%2 ? ice : orange)*35,18);
            const float signX=-span*0.47f;
            b.paint(accent);
            b.box({signX,usable*0.53f,-0.365f},{span*0.256f,usable*0.454f,0.12f});
            b.paint(id%3 == 2 ? ink : enamel);
            b.label(number,{signX,usable*0.64f,-0.222f},std::min(span*0.30f,usable*0.42f));
            b.label("BAY",{signX,usable*0.285f,-0.222f},span*0.139f);
            continue;
        }
        // Open-frame trusses line the blind sides. Large, legible bay badges
        // read from the side in a close pass around the corner.
        for (float s:sides) {
            b.paint(frost*0.61f);
            const float x1=1.5f-span, x2=-0.3f*span;
            b.beam({s*x1,1.2f,-0.24f},{s*x2,usable,-0.24f},0.11f,0.15f);
            b.beam({s*x2,1.2f,-0.195f},{s*x1,usable,-0.195f},0.11f,0.15f);
            b.box({s*x2,0.5f*usable,-0.27f},{0.16f,0.5f*usable,0.24f});
        }
        b.paint(accent);
        b.box({0,usable*0.53f,-0.345f},{0.29f*span,usable*0.466f,0.143f});
        b.paint(id%3 == 2 ? ink : enamel);
        b.crest({0,usable*0.71f,-0.19f},std::min(span*0.155f,usable*0.17f));
        b.label(number,{0,usable*0.35f,-0.19f},std::min(span*0.295f,usable*0.32f));
        if (detail) {
            b.paint(ink);
            b.box({span-2.3f,1.23f,-0.32f},{0.72f,1.23f,0.29f});
            b.paint(enamel*0.45f);
            b.rect({span-2.3f,1.19f,-0.017f},0.61f,1.14f);
            b.use(M::WindowGlass);
            b.rect({span-2.3f,1.64f,-0.01f},0.4f,0.39f);
            b.use(M::SignalGreen);
            b.box({span-2.3f,2.59f,-0.16f},{0.34f,0.083f,0.14f});
        }
    }
}

constexpr Vec3 freight[] = {rust*.68f, navy, {.062f,.164f,.225f}, {.405f,.116f,.048f}, steel*.68f,
                            {.52f,.275f,.06f}, {.062f,.179f,.155f}, enamel*.56f};

// The outside faces share one solid backing. Only the exposed doors and
// roof plates need paint geometry, irrespective of how deep the stack is.
void stack(Yard& b, int id, const Cover& c, bool detail) {
    const bool across=c.half.x>=c.half.z;
    const auto group=yaw({c.center.x,0,c.center.z},across?0.f:pi/2);
    const float w=across?c.half.x:c.half.z, d=across?c.half.z:c.half.x;
    const int nx=std::max(1,int(std::round(w/6.28f)));
    const int nz=std::max(1,int(std::round(d/1.35f)));
    const int ny=std::max(1,int(std::round(c.half.y/1.32f)));
    const float x=w/nx, y=c.half.y/ny, z=d/nz;
    b.transform=group;
    b.paint(ink);
    b.box({0,c.half.y,0},{w-.069f,c.half.y-.034f,d-.069f});
    auto paint=[&](int i,int j,int k) {
        const auto batch=hash32(id,231,k/3)%std::size(freight);
        const auto box=hash32(i+j*11,k,id*73u);
        const Vec3 coat=freight[box%4?batch:box%std::size(freight)];
        return lerp(coat,steel*.64f,.28f*unitFloat(hash32(i,k,id))) *
               (.75f+.41f*unitFloat(box));
    };
    b.transform=group*Mat4::fromBasis(right,-out,up,{0,c.half.y*2,0});
    for (int i=0;i<nx;++i) for (int k=0;k<nz;++k) {
        const auto color=paint(i,ny-1,k);
        const Vec3 center{-w+x*(1+2*i),d-z*(1+2*k),-.024f};
        b.paint(color);
        b.rect(center,x-.041f,z-.052f);
        if (!detail) continue;
        b.paint(color*.69f);
        for (float dx=.4f-x;dx<x-.24f;dx+=.59f)
            b.rect(center+Vec3{dx,0,.022f},.069f,z-.19f);
    }
    for (float s:sides) {
        for (int j=0;j<ny;++j) {
            b.transform=group*yaw({0,y*(1+2*j),s*d},s>0?0:pi);
            for (int i=0;i<nx;++i) {
                const auto color=paint(s>0?i:nx-1-i,j,s>0?nz-1:0);
                const Vec3 center{-w+x*(1+2*i),0,-.045f};
                b.paint(color);
                b.rect(center,x-.042f,y-.046f);
                if (!detail) continue;
                b.paint(color*.69f);
                for (float dx=.41f-x;dx<x-.32f;dx+=.52f)
                    b.rect(center+Vec3{dx,0,.012f},.068f,y-.17f);
                b.paint(color);
                b.rect(center+Vec3{-.23f*x,0,.023f},.58f*x,y*.54f);
                b.paint(enamel);
                b.crest(center+Vec3{-.61f*x,0,.036f},y*.49f);
                b.label((i+j)%2?"ARC":"TIDE",center+Vec3{-.135f*x,0,.036f},y*.62f);
                b.rect(center+Vec3{x-1.04f,y-.52f,.034f},.61f,.22f);
            }
            b.transform=group*yaw({s*w,y*(1+2*j),0},s*pi/2);
            for (int k=0;k<nz;++k) {
                const auto color=paint(s>0?nx-1:0,j,s>0?nz-1-k:k);
                const Vec3 center{-d+z*(1+2*k),0,-.044f};
                b.paint(color);
                b.rect(center,z-.044f,y-.052f);
                if (!detail) continue;
                b.paint(color*.71f);
                b.rect(center+Vec3{0,0,.009f},z-.12f,y-.14f);
                b.use(M::GalvanizedSteel);
                for (float u:sides) for (float v:{.22f,.7f})
                    b.rect(center+Vec3{u*z*v,0,.024f},.032f,y-.12f);
                b.paint(enamel);
                b.rect(center+Vec3{z*.5f,.64f,.033f},.18f,.11f);
                b.paint(ochre);
                b.rect(center+Vec3{z*.5f,.33f,.033f},.18f,.11f);
            }
        }
    }
}

#include "industrial.inc"

void tenement(Yard&,Ground,const Cover&,int,int);
void clearing(Yard&,Ground,const Cover&,int);
void fieldCrossing(Yard&,Arena,const Cover&,int);
void viaduct(Yard&,Arena,const Cover&,int);
void installation(Yard&,Arena,const Cover&,int,bool);
bool grove(Yard&,Arena,const Cover&,int);
void localLandmark(WorldData&,Yard&,Arena,const Cover&,int);
void ridgeGrowth(Yard&,Arena,Vec3,Vec3,Rng&);
#include "cliffs.inc"

constexpr Vec3 mint{.07f,.88f,.58f};

// The rotor is shared by the distant wind farm and the smaller field stations.
// The axle includes the rotor radius, so the blade mesh has unit span.
void turbine(WorldData& world,Yard& b,float height,float radius,float phase) {
    if(!world.rotor.indexCount) {
        Yard rotor;
        const auto section=[](float y,float x,float chord,float thickness) {
            return std::vector<Vec3>{{x-chord,y,-thickness*.42f},{x,y,thickness},
                                     {x+chord,y,thickness*.12f},{x,y,-thickness}};
        };
        for(int i=0;i<3;++i) {
            rotor.transform=toMat4(Quat::axisAngle(out,2*pi*i/3),{});
            rotor.paint(enamel);
            const auto band=section(.86f,-.026f,.034f,.009f);
            rotor.loft({section(.06f,0,.026f,.023f),section(.24f,.024f,.074f,.025f),
                        section(.57f,.014f,.056f,.016f),band},true,false);
            rotor.paint(vermilion);
            rotor.loft({band,section(1.f,-.052f,.015f,.005f)},true,true);
        }
        rotor.transform={};
        rotor.paint(mint);
        rotor.cylinder({0,0,-.074f},{0,0,.079f},.116f,.083f,14);
        rotor.paint(enamel);
        rotor.cylinder({0,0,.074f},{0,0,.157f},.085f,.029f,14);
        world.rotor=append(world,rotor.mesh);
    }
    const auto base=b.transform;
    b.transform=base*Mat4::scale({radius,radius,radius});
    const float h=height/radius;
    b.paint(enamel);
    b.cylinder({0,-.37f,0},{0,h,0},.108f,.049f,14);
    b.beveledBox({0,h,-.052f},{.104f,.105f,.215f},.035f);
    b.paint(ink);
    b.cylinder({0,h,.14f},{0,h,.221f},.078f,.066f,12);
    b.use(M::SignalRed);
    b.box({0,h+.116f,-.178f},{.021f,.017f,.021f});
    world.turbines.push_back({b.transform*Mat4::translation({0,h,.248f}),radius,phase});
    b.transform=base;
}

// Reuse existing solid lots, including their height and projectile envelope.
bool windStation(WorldData& world,Yard& b,Arena arena,const Cover& c,int id) {
    const bool cape=arena==Arena::Wind && (id==1 || id==49 || id==99 || id==123 || id==126);
    const bool farm=arena==Arena::Breadbasket && (id==10 || id==19 || id==27 || id==131);
    const bool coast=arena==Arena::Archipelago && (id==25 || id==57 || id==103 || id==129);
    if(!cape && !farm && !coast) return false;
    const float floor=district::slab(arena,c);
    const float h=c.half.y*2-floor;
    if(h<6.f) return false;
    const float radius=std::min({h*.31f,c.half.x*.72f,c.half.z*.72f});
    b.transform=Mat4::translation({c.center.x,floor,c.center.z});
    b.paint(steel,M::Concrete);
    b.box({0,-floor*.5f,0},{c.half.x,.5f*floor,c.half.z});
    b.paint(navy);
    b.beveledBox({0,h*.145f,0},{c.half.x*.89f,h*.145f,c.half.z*.85f},.29f);
    b.paint(steel*.66f,M::GalvanizedSteel);
    b.box({0,h*.29f,0},{c.half.x*.9f,.12f,c.half.z*.86f});
    for(float side:sides) {
        b.paint(mint);
        b.box({0,h*.19f,c.half.z*.85f*side},{c.half.x*.8f,.17f,.057f});
        b.paint(ochre);
        b.box({side*c.half.x*.65f,h*.14f,c.half.z*.86f*side},{.76f,h*.14f,.15f});
        b.use(M::WindowGlass);
        for(int i=-2;i<=2;++i)
            b.box({i*c.half.x*.19f,h*.108f,c.half.z*.85f*side},{c.half.x*.077f,h*.044f,.054f});
        b.paint(steel);
        for(int i=-2;i<=2;++i)
            b.box({side*c.half.x*.61f,h*.29f+.19f,i*.72f},{1.15f,.21f,.242f});
    }
    b.transform=b.transform*yaw({},.54f);
    turbine(world,b,h-radius-.06f,radius,id*1.17f);
    return true;
}

void shelters(WorldData& w,Ground ground) {
    const Arena arena=ground.arena;
    escarpments(w,ground);
    const district::District buildings(w,arena);
    district::streetFurniture(w,ground);
    int id=0;
    for (const Cover& c : coverFor(ground)) {
        Yard site;
        ++id;
        if(c.kind!=CoverKind::Local) {
            auto& lot=w.cityLots.emplace_back();
            lot.index=id-1;
            for(int stage=0;stage<4;++stage) {
                Yard layer;
                if(c.kind==CoverKind::Tenement) {
                    if(stage==1 || stage==2) layer.vents=&lot.vents[stage-1];
                    if(stage<3) tenement(layer,ground,c,id,stage);
                    else clearing(layer,ground,c,id);
                    if(!stage) district::billboard(layer,ground,c,id);
                } else if(!stage) viaduct(layer,arena,c,id);
                else fieldCrossing(layer,arena,c,stage);
                lot.stages[stage]=append(w,layer.mesh);
            }
            if(coverFor(arena)[id-1].kind!=CoverKind::Local) continue;
        }
        // Keep all template scenery when its former mutable lot slot has
        // been assigned to a player-placed tenement.
        const auto& local=coverFor(arena)[id-1];
        if(windStation(w,site,arena,local,id) || buildings.draw(site,arena,local,id)) {
            chunk(w,site);
            continue;
        }
        if(arena>=Arena::Industrial) localLandmark(w,site,arena,local,id);
        else if(!grove(site,arena,local,id)) {
            if (arena!=Arena::Pier) installation(site,arena,local,id,true);
            else if (local.half.y>=6) shed(w,site,id,local,true);
            else stack(site,id,local,true);
        }
        chunk(w,site);
    }
}


// Cantilever gantries on apron rails. The boom hinges at its first seaward
// joint so the high and low cranes have visibly different silhouettes.
void crane(WorldData& w, Vec3 foot, float heading, float angle, int id, Vec3 color) {
    Yard b;
    const Mat4 pivot=yaw(foot,heading);
    b.transform=pivot;
    b.use(M::ConcreteDark);
    b.box({0,-4.5f,0},{21,4.5f,12});
    for (float s:sides) {
        b.use(M::DarkMetal);
        b.box({0,0.12f,s*7},{20,0.13f,0.3f});
        b.paint(color*0.78f);
        b.box({0,12.5f,s*5.55f},{14,1.33f,0.76f});
        b.paint(color);
        b.beam({-14,1,s*7},{-6,41,s*3.1f},1.06f,0.89f);
        b.beam({14,1,s*7},{11,41,s*3.1f},1.24f,0.94f);
        b.beam({-11.7f,12,s*5.5f},{10.7f,40,s*3.2f},0.47f,0.44f);
        b.beam({12.9f,12,s*5.5f},{-5.8f,40,s*3.2f},0.46f,0.42f);
        for (float t:sides) {
            b.paint(ink);
            b.box({t*14,0.81f,s*7},{3.47f,0.65f,0.94f});
            b.paint(ochre);
            b.box({t*14,1.94f,s*7},{3.85f,0.72f,1.11f});
            b.paint(ink);
            b.transform = pivot * yaw({t*14,1.94f,s*8.12f}, s < 0 ? pi : 0.f);
            b.hatching({},7.6f,1.41f,6);
            b.transform = pivot;
        }
        // Pylon and stays to the counterweight, fixed and outer boom.
        b.paint(color);
        const auto tip=Vec3{10,66,s*3.45f};
        b.beam({-5,43,s*3},tip,0.66f,0.66f);
        b.beam({11,43,s*3},tip,0.82f,0.69f);
        b.beam({2,53,s*3.16f},{10,53,s*3.16f},0.43f,0.43f);
        b.beam({2,53,s*3.16f},{10.5f,43,s*3},0.39f,0.39f);
        b.use(M::DarkMetal);
        b.rod(tip,{-31,43,s*3.5f},0.18f);
        b.rod(tip,{-19,43,s*3.5f},0.145f);
        for (float x : {26.f,55.f}) {
            b.rod(tip,{14+x*std::cos(angle),43+x*std::sin(angle),s*3.35f},0.16f);
        }
        b.use(M::SignalRed);
        b.box(tip,{0.34f,0.57f,0.34f});
    }
    b.paint(color);
    for (float y : {21.f,32.f,40.f,53.f,65.4f}) {
        b.box({y<40?14-y*0.08f:10.4f,y,0},{0.89f,0.66f,y<40?5.25f:3.85f});
    }
    // Raised motor housing and service walk along the short arm.
    b.paint(enamel);
    b.box({-18.2f,45.6f,0},{8.9f,3.8f,4.7f});
    b.paint(color);
    b.box({-18.2f,49.57f,0},{9.2f,0.3f,4.9f});
    for (float s:sides) {
        b.transform=pivot*yaw({-18.2f,0,0}, s>0 ? 0.f : pi);
        b.paint(color);
        b.label("PORT "+serial(id),{0,46.6f,4.73f},2.4f);
        b.use(M::WindowGlass);
        for (float x=-7.55f;x<7.7f;x+=1.38f)
            b.rect({x,44.24f,4.73f},0.58f,0.55f);
    }
    b.transform=pivot;
    b.use(M::DarkMetal);
    b.box({-31,44.9f,0},{2.4f,2.4f,4.1f});
    b.paint(steel);
    b.box({-20,50.7f,0},{2.8f,1.0f,2.6f});
    b.rod({-20,50,0},{-20,56,0},0.13f);
    b.use(M::SignalRed);
    b.box({-20,56,0},{0.22f,0.35f,0.22f});
    for (int j=0;j<2;++j) {
        const float span = j==0 ? 48.f : 56.f;
        b.transform = pivot * toMat4(Quat::axisAngle(out,j==0?0.f:angle), Vec3{j==0?-34.f:14.f,40,0});
        for (float s:sides) {
            b.paint(color);
            b.box({span*0.5f,0,s*3.2f},{span*0.5f,0.63f,0.61f});
            b.box({span*0.5f,3.72f,s*3.2f},{span*0.5f,0.36f,j?.48f:.46f});
            for (float x=0;x<span;x+=4) {
                b.paint(j==1 && x>43 ? enamel : color);
                const float y=int(x)%8 ? 0.f : 3.7f;
                b.beam({x,y,s*3.2f},{x+4,3.7f-y,s*3.2f},0.267f,int(x)%8?.25f:.225f);
                if(s>0) b.box({x,0,0},{0.18f,0.26f,3.2f});
            }
            b.paint(ochre);
            b.box({span*0.5f,5.08f,s*3.55f},{span*0.5f,0.069f,j?.095f:.075f});
            for (float x=j?4.f:0.f;x<=span;x+=4) b.box({x,4.47f,s*3.55f},{0.056f,0.65f,0.06f});
        }
        b.paint(color);
        b.box({span,1.84f,0},{0.58f,2.37f,3.85f});
        b.use(M::SignalRed);
        b.box({span,4.71f,0},{0.3f,0.42f,0.31f});
        b.use(M::LampWarm);
        for (float x=6;x<span;x+=12)
            b.box({x,-0.65f,2.85f},{0.82f,0.27f,0.42f});
    }
    // Suspended spreader and cabin with their own banks of lights.
    b.transform=pivot;
    const float carriage=angle>0.15f ? 3.f : 43.f;
    b.paint(color*0.67f);
    b.box({carriage,39.6f,0},{4.24f,0.96f,4.24f});
    b.paint(ochre);
    b.box({carriage,36.64f,3.28f},{1.97f,2,1.76f});
    b.use(M::WindowGlass);
    b.box({carriage,36.9f,3.32f},{2.01f,1.25f,1.78f});
    const float bridge = angle>0.15f ? 18.f:24.f;
    for (float s:sides) for (float t:sides) {
        b.use(M::DarkMetal);
        b.rod({carriage+3.2f*s,39,1.86f*t},{carriage+4.9f*s,bridge,1.68f*t},0.081f);
        b.rod({carriage+2.17f*s,39,1.86f*t},{carriage+4.3f*s,bridge,1.68f*t},0.081f);
    }
    b.paint(ochre);
    b.box({carriage,bridge,0},{6.2f,0.93f,1.94f});
    b.paint(ink);
    b.hatching({carriage,bridge,1.96f},12,1.82f,9);
    b.use(M::LampCold);
    for (float s:sides) b.box({carriage+5.73f*s,bridge,1.96f},{0.23f,0.25f,0.2f});
    if (angle<0.15f) {
        b.paint(navy);
        b.box({carriage,bridge-2.37f,0},{6.03f,1.44f,1.47f});
        b.paint(enamel);
        b.label("TIDE",{carriage,bridge-2.37f,1.49f},1.72f);
    }
    chunk(w,b);
}

// Side-on deep-water cargo carrier to the east. Each deck uses its own sweep
// through the bow sections rather than painting the silhouette on a wall.
void carrier(WorldData& w) {
    Yard b;
    b.transform=yaw({kLimit+48,0,0},-pi/2);
    struct Section { float x,r,h; };
    constexpr Section hull[] = {{-103,10,6},{-92,14,5},{-71,15,4},{56,15,4},{75,13.8f,5},{92,9.3f,6.8f},{108,2.8f,9.1f},{111,0.8f,9.6f}};
    for (std::size_t k=1;k<std::size(hull);++k) {
        auto [xa,ra,ha]=hull[k-1];
        auto [xb,rb,hb]=hull[k];
        for (float s:sides) {
            const Vec3 la{xa,-9,ra*0.77f*s}, lb{xb,-9,rb*0.77f*s};
            const Vec3 ma{xa,-1.7f,ra*0.96f*s}, mb{xb,-1.7f,rb*0.96f*s};
            const Vec3 a{xa,ha,ra*s}, c{xb,hb,rb*s};
            const auto strip = [&](Vec3 p,Vec3 q,Vec3 r,Vec3 t) {
                if (s>0) b.quad(p,q,r,t); else b.quad(t,r,q,p);
            };
            b.paint(rust);
            strip(la,lb,mb,ma);
            b.paint(navy*0.65f);
            strip(ma,mb,c,a);
            b.paint(enamel);
            strip(a,c,c+up*0.34f,a+up*0.34f);
        }
        b.paint(steel);
        b.quad({xa,ha,ra},{xb,hb,rb},{xb,hb,-rb},{xa,ha,-ra});
    }
    b.paint(navy);
    b.box({-102.95f,-1,0},{0.1f,7,10});
    b.box({111,0,0},{0.1f,9.65f,0.8f});
    b.paint(enamel);
    b.label("NORTH TIDE",{-25,1.27f,15.2f},3.4f);
    // Bridge, funnel, navigation mast and work lights.
    b.box({-75,14.2f,0},{8.9f,9.6f,10});
    b.box({-75,24,0},{10.4f,2.4f,14});
    for (int i=0;i<5;++i) {
        const float y=8+3.38f*i;
        b.paint(frost);
        b.box({-75,y,0},{9.41f,0.19f,10.93f});
        for (int j=0;j<8;++j) {
            b.use((i+j)%3 ? M::WindowGlass : M::WindowLit);
            b.box({-82+2.f*j,y+0.97f,10},{0.52f,0.46f,0.11f});
        }
    }
    b.use(M::WindowGlass);
    b.box({-75,24.5f,0},{10.58f,1.21f,14.1f});
    b.paint(vermilion);
    b.box({-90,16,0},{3.7f,10.6f,5.5f});
    b.paint(ink);
    b.box({-90,26,0},{3.8f,2.12f,5.6f});
    b.paint(enamel);
    b.crest({-90,21,5.6f},2.73f);
    b.cylinder({-73,26,0},{-73,40,0},0.66f,0.23f,8);
    for (float y:{31.f,34.f,37.f}) b.box({-73,y,0},{0.37f,0.17f,40-y});
    for (float s:sides) {
        b.rod({-73,38,0},{-73,26,12*s},0.09f);
        b.use(s>0?M::SignalGreen:M::SignalRed);
        b.box({-75,26.8f,13*s},{0.39f,0.39f,0.36f});
        b.paint(enamel);
    }
    b.use(M::LampWarm);
    b.box({-73,40,0},{0.28f,0.35f,0.29f});
    // Lashing stacks on the ship, with occasional gaps for walkways.
    Rng rng(3417);
    for (int i=0;i<11;++i) {
        const float x=-57+i*13.f;
        const int rows=3+rng.index(4);
        for (int j=0;j<9;++j) {
            const float z=(float(j)-4)*2.8f;
            const int count=rows-(rng.chance(0.27f)?1:0);
            for (int k=0;k<count;++k) {
                const float y=5.52f+k*2.83f;
                b.paint(freight[rng.index(8)]);
                b.box({x,y,z},{6.3f,1.37f,1.34f});
                if (j==8 && k%2 == 0) {
                    b.paint(enamel);
                    b.crest({x-4,y,z+1.36f},0.88f);
                }
            }
        }
    }
    b.paint(steel);
    b.cylinder({94,6,0},{94,22,0},0.5f,0.25f,7);
    b.cable({94,20,0},{106,9,0},1,0.12f);
    b.use(M::LampCold);
    b.box({94,22,0},{0.26f,0.47f,0.26f});
    chunk(w,b);
}



// Shore and cone follow the same radial grid. Normals are reconstructed from
// all incident triangles to avoid seams at patch boundaries. A strip is one draw.
template<class HeightFn>
void relief(WorldData& w, Vec3 origin, int sectors, int steps, float extent, float start, float snow, HeightFn&& height) {
    std::vector<Vec3> point, normal;
    point.reserve(std::size_t(sectors)*(steps+1));
    for (int i=0;i<sectors;++i) {
        const float a=2*pi*float(i)/float(sectors);
        for (int j=0;j<=steps;++j) {
            const float r=lerp(start,extent,float(j)/float(steps));
            const Vec3 v{std::sin(a)*r,0,-std::cos(a)*r};
            point.push_back(origin+v+up*height(v.x,v.z,r));
        }
    }
    normal.resize(point.size());
    const auto at = [=](int i,int j) { return std::size_t((i%sectors)*(steps+1)+j); };
    for (int i=0;i<sectors;++i) for (int j=0;j<steps;++j) {
        const auto a=at(i,j),b=at(i+1,j),c=at(i+1,j+1),d=at(i,j+1);
        const Vec3 n=cross(point[c]-point[a],point[d]-point[b]);
        normal[a]+=n;
        normal[b]+=n;
        normal[c]+=n;
        normal[d]+=n;
    }
    // At a steep fold the area-weighted average may lean through one of
    // its incident slopes. Lift only those normals back above every face.
    const auto constrain=[&](std::size_t a, std::size_t b, std::size_t c) {
        const Vec3 n = cross(point[b]-point[a],point[c]-point[a]);
        for (auto k : {a,b,c}) {
            Vec3& avg = normal[k];
            const float floor = -(avg.x*n.x + avg.z*n.z) / std::max(n.y,0.00001f);
            avg.y = std::max(avg.y,1.005f*floor);
        }
    };
    for (int i=0;i<sectors;++i) for (int j=0;j<steps;++j) {
        const auto a=at(i,j),b=at(i+1,j),c=at(i+1,j+1),d=at(i,j+1);
        constrain(a,b,c);
        constrain(a,c,d);
    }
    const int part=sectors/8;
    for (int k=0;k<8;++k) {
        Yard b;
        for (int i=k*part;i<=k*part+part;++i) {
            for (int j=0;j<=steps;++j) {
                const auto ix=at(i,j);
                const Vec3 v=point[ix],n=normalize(normal[ix]);
                const float patch=fbm(v.x/78,v.z/78,3,179);
                const float frostLine=smoothstep(snow-21,snow+9,v.y + 52*patch - 125*std::max(0.f,0.84f-n.y));
                const Vec3 rock=lerp(Vec3{0.12f,0.15f,0.19f},Vec3{0.028f,0.102f,0.084f},smoothstep(0.55f,0.85f,n.y)*smoothstep(200.f,65.f,v.y));
                b.paint(lerp(rock*(1.f+patch*0.52f),Vec3{0.93f,0.94f,0.99f},frostLine),M::Concrete);
                b.ao=0.85f+0.15f*n.y;
                const auto d=b.vertex(v,n,{v.x,v.z});
                if (i>k*part && j>0) {
                    const auto a=d-std::uint32_t(steps+2);
                    b.triangle(a,d-1,d);
                    b.triangle(a,d,a+1);
                }
            }
        }
        chunk(w,b,false);
    }
}

void headlands(WorldData& w) {
    relief(w,{},600,26,2260,1.52f*kLimit,218,[](float x,float z,float r) {
        const float shore=fbm(x/432,z/435,4,773);
        const float land=ridged(x/438,z/430,5,121);
        const float channel=smoothstep(-450.f,140.f,z);
        const float mass=smoothstep(1.52f*kLimit+19,1590.f,r+197*shore);
        const float shoulder=1.f-0.44f*smoothstep(1800.f,2300.f,r);
        const float broad=fbm(x/726,z/717,3,5483);
        const float shelf=fbm(x/174,z/177,3,193);
        return (158+channel*47)*mass*shoulder*(.64f+.37f*land+.69f*broad+.35f*shore+.21f*shelf)-17;
    });
    // The eroded, snow-capped volcano on the far side of the main channel.
    relief(w,{-155,0,-1640},288,38,781,0.5f,231,[](float x,float z,float r) {
        const float ridges=ridged(x/(16+0.096f*r),z/(16+0.096f*r),4,121);
        const float slope=saturate(1-r/758);
        const float cap=379.f*std::pow(slope,1.39f)-13.f;
        const float rim=26.f*smoothstep(47.f,12.f,r);
        return cap + (47.f*(ridges-.41f)+29.f*fbm(x/160,z/158,4,188))*smoothstep(5.f,70.f,r) - rim;
    });
}

void buildings(WorldData& w, Vec3 coast, float heading, int seed) {
    Yard b;
    const auto t=yaw(coast,heading);
    b.transform=t;
    b.use(M::ConcreteDark);
    b.box({0,-6,0},{203,8,90});
    Rng rng(seed);
    for (int k=0;k<4;++k) for (int n=0;n<10;++n) {
        const float x=-179.f+n*40.f+rng.range(-2.f,2.f), z=66.f-k*43.f;
        const float w2=rng.range(11.f,18.f), d2=rng.range(10.f,18.f);
        const float height=k==0 ? rng.range(8.f,27.f) : rng.range(20.f,155.f-0.42f*std::abs(x));
        const int steps=height>85 ? 3 : height>52 ? 2 : 1;
        const Vec3 tint=rng.chance(0.5f)?frost:enamel;
        const M kind=height>45 ? M::FacadeGlass : rng.chance(0.6f) ? M::FacadeConcrete : M::FacadeBrick;
        b.transform=t*Mat4::translation({x,0,z});
        float y=1;
        for (int i=0;i<steps;++i) {
            const float u=w2-2*i, v=d2-2*i;
            const float y1=(i+1==steps) ? height : height*(1.f-(i==0?0.36f:0.14f));
            b.paint(tint,kind);
            const Vec3 corners[]={{-u,0,v},{u,0,v},{u,0,-v},{-u,0,-v},{-u,0,v}};
            for (int j=0;j<4;++j) {
                const Vec3 a=corners[j],c=corners[j+1];
                const float shift=float(rng.index(70)*21);
                b.quad(a+up*y,c+up*y,c+up*y1,a+up*y1,{shift,y},{shift+distance(a,c),y1});
            }
            b.paint(steel);
            b.box({0,y1,0},{u+0.18f,0.72f,v+0.18f});
            if (steps==3 && i==2) {
                b.paint(rng.chance(0.5f)?ice:orange, M::Neon);
                b.box({0,y1+0.84f,0},{u,0.23f,v});
            }
            y=y1;
        }
        b.use(M::ConcreteDark);
        b.box({0,height+2.6f,0},{w2*0.46f,2.4f,d2*0.39f});
        if (height>70) {
            const float h=height+rng.range(10,31);
            b.use(M::GalvanizedSteel);
            b.cylinder({0,height+4,0},{0,h,0},0.68f,0.17f,5);
            b.use(M::SignalRed);
            b.box({0,h,0},{0.39f,0.74f,0.42f});
        }
    }
    chunk(w,b,false);
}

// Cable-stayed road bridge. A clear central span frames the opponent on spawn.
void bridge(WorldData& w) {
    Yard b;
    b.transform=yaw({42,0,-kLimit-635},radians(-6.f));
    b.use(M::Concrete);
    b.box({0,28,0},{870,1.6f,12});
    for (float s:sides) {
        const float x=s*197;
        for (float z:sides) {
            b.paint(frost);
            b.beam({x,-10,z*17},{x,128,z*1.35f},2.07f,2.0f);
            b.paint(orange,M::Neon);
            b.box({x,129,z*1.35f},{0.54f,1.38f,0.72f});
            b.paint(steel);
            for (int n=0;n<16;++n) for (float d:sides) {
                const float k=float(n)/15.f;
                const Vec3 high{x,71+54*k,z*(7.8f-k*6.4f)};
                b.rod(high,{x+d*(26+162*k),29,z*11},0.19f,5);
            }
        }
        b.use(M::ConcreteDark);
        b.box({x,1,0},{7,12,22});
        b.use(M::Concrete);
        for (int m=0;m<7;++m) {
            const float h=(412+m*72)*s;
            b.box({h,10,0},{2.1f,18,8});
            b.box({h,24,0},{4.75f,2.9f,10});
        }
    }
    for (float x=-738;x<740;x+=19) {
        b.paint(ink);
        b.box({x,31,11},{0.11f,3.8f,0.11f});
        b.use(M::LampWarm);
        b.box({x,35,11},{0.39f,0.42f,0.43f});
    }
    chunk(w,b,false);
}

void horizon(WorldData& w) {
    headlands(w);
    buildings(w,{-539,0,-kLimit-587},radians(27.f),271);
    buildings(w,{kLimit+552,0,-565},radians(-37.f),247);
    buildings(w,{kLimit+501,0,254},radians(-106.f),722);
    buildings(w,{-442,0,kLimit+404},radians(149.f),354);
    bridge(w);
}

// The back of the pier faces a tank farm on a separate spit. The pipe rack,
// catwalks and striped vent towers distinguish it from the crane end of the map.
void processingPlant(WorldData& w) {
    Yard b;
    const auto shore=yaw({-25,0,kLimit+169},pi);
    b.transform=shore;
    b.use(M::ConcreteDark);
    b.box({0,-4,0},{224,6,78});
    for (float x=-210;x<=210;x+=14) {
        b.paint(ink);
        b.box({x,-0.5f,78.1f},{1.6f,3.8f,0.65f});
        b.use(M::LampWarm);
        b.box({x,3.68f,78},{0.28f,0.37f,0.42f});
    }
    for (int i=0;i<5;++i) {
        const float h=18+float(i%2)*5;
        b.transform=shore*Mat4::translation({-184+39.f*i,2,37});
        b.use(M::Concrete);
        b.cylinder({0,-1,0},{0,1.3f,0},17.7f,17.4f,30);
        b.paint(i%2 ? frost : enamel);
        b.cylinder({0,1,0},{0,h,0},16,16,36);
        b.paint(i==0 ? rust : steel);
        b.cylinder({0,h,0},{0,h+3,0},16.6f,1.1f,36);
        b.paint(i%2 ? vermilion : aqua);
        b.cylinder({0,h-4,0},{0,h-2,0},16.07f,16.07f,36,false);
        b.paint(steel);
        for (float y=4;y<h-5;y+=4)
            b.cylinder({0,y,0},{0,y+0.12f,0},16.12f,16.12f,36,false);
        b.cylinder({0,h+3,0},{0,h+4.4f,0},1.6f,1.6f,12);
        // An eaves railing and an individual ladder around the tank.
        std::array<Vec3,33> rim;
        for (int j=0;j<=32;++j) {
            const float a=pi*float(j)/16;
            rim[j]={std::cos(a)*16.35f,h+1.23f,std::sin(a)*16.35f};
            if(j<32) b.rod(rim[j]-up*1.35f,rim[j],0.07f,4);
        }
        b.tube(rim,0.077f,4);
        b.paint(ochre);
        for (float s:sides) b.box({s*0.49f,h*0.5f,16.42f},{0.07f,h*0.5f+0.62f,0.07f});
        for (float y=1;y<h;y+=0.71f) b.box({0,y,16.46f},{0.54f,0.051f,0.073f});
        b.use(M::SignalAmber);
        b.box({0,h+4.85f,0},{0.24f,0.43f,0.21f});
    }
    b.transform=shore;
    for (float y : {5.f,7.f,9.f}) {
        b.paint(y==7 ? vermilion : steel);
        b.cylinder({-203,y,65},{198,y,65},0.81f,0.81f,10);
    }
    for (float x=-198;x<196;x+=10.f) {
        b.use(M::DarkMetal);
        b.box({x,6.1f,66.1f},{0.29f,4.2f,0.22f});
        b.paint(enamel);
        b.box({x,6.1f,63.9f},{0.29f,4.2f,0.23f});
        b.box({x,10.38f,65},{0.39f,0.22f,1.54f});
    }
    Rng rng(95);
    for (int i=0;i<5;++i) {
        const float x=17+i*41.f, height=rng.range(26.f,39.f);
        b.paint(steel);
        b.box({x,height*0.5f,-3},{16,height*0.5f,23});
        b.paint(navy);
        for (float y=5;y<height;y+=4.5f) {
            b.box({x,y,0},{17,0.48f,23});
            for (float dx=-13;dx<14;dx+=3.8f) {
                b.use(rng.chance(0.7f)? M::WindowLit : M::WindowGlass);
                b.rect({x+dx,y-1.6f,20.05f},1.62f,0.62f);
            }
            b.paint(navy);
        }
        const float top=height+((i==2||i==3)?59.f:16.f);
        b.use(M::Concrete);
        b.cylinder({x,height-1,5},{x,top-12,5},5.12f,3.1f,18);
        for (int j=0;j<4;++j) {
            b.paint(j%2?vermilion:enamel);
            b.cylinder({x,top-12.f+j*3,5},{x,top-9.f+j*3,5},3.1f,3.1f,18,false);
        }
        b.paint(ink);
        b.cylinder({x,top-0.1f,5},{x,top+0.51f,5},3.25f,3.25f,18);
        b.use(M::SignalRed);
        b.box({x,top+1,7.8f},{0.35f,0.57f,0.33f});
        b.paint(ochre);
        for (float z : {34.f,37.f,40.f}) {
            b.cylinder({x,height-1,z},{x,3,z},0.91f,0.91f,10);
        }
        b.cylinder({x,height-1,40},{x,height-1,15},0.91f,0.91f,10);
        b.paint(steel);
        b.beam({x-14,4,50},{x+14,21,50},0.54f,0.54f);
        b.beam({x-14,21,49.94f},{x+14,4,49.94f},0.54f,0.54f);
        for (float side:sides) b.box({x+side*14,12,50},{0.71f,10,0.84f});
        b.box({x,21,50},{17,0.69f,1.12f});
        b.use(M::LampCold);
        b.box({x,20.25f,50.7f},{2.5f,0.24f,0.62f});
    }
    chunk(w,b,false);
}

// Intermediate outcrops separate the far peaks from the working harbour.
// Each slope is a stack of fractured shelves. Their repeated channels cross
// several strata before breaking under the irregular line of conifers.
void bluff(WorldData& w, Vec3 base, float facing, float width, float depth, float high, std::uint32_t seed) {
    constexpr int cols=112, rows=18;
    std::array<std::array<Vec3,rows+1>,cols+1> grid;
    Yard b;
    b.transform=yaw(base,facing);
    Rng rng(seed);
    for (int i=0; i<=cols; ++i) {
        const float u=2.f*i/cols-1;
        const float shoulder=smoothstep(1.f,.55f,std::abs(u));
        const float crest=0.76f+0.42f*fbm(1.7f*u,5.17f,5,seed)+.15f*fbm(6.f*u,1.31f,4,seed);
        const float ledge=fbm(6*u,.4f,3,seed+21);
        const float shelf=fbm(1.1f*u,1.2f,3,seed+4);
        for (int j=0; j<=rows; ++j) {
            const float v=float(j)/rows;
            const float warp=fbm(8*u,5*v,3,seed+916);
            const float relief=fbm(13*u+1.4f*v+0.23f*warp,3.8f*v,3,seed+312);
            const float ravine=1.f-ridged(10*u+v,1.7f*v,3,seed+86);
            const float t=v+.12f*shelf+.04f*relief;
            const float dome=std::max(0.f,std::sin(pi*saturate(t)));
            const float cliff=std::pow(dome,.73f);
            const float toe=1.f-0.18f*smoothstep(.15f,.23f,t)*smoothstep(.42f,.31f,t);
            const float h=high*shoulder*(cliff*(crest+.18f*ledge-.11f*ravine)+.12f*relief)*toe;
            const float z=depth*(.5f-v+.21f*shelf+.09f*ledge+.045f*relief);
            grid[i][j]={u*width*.5f+warp*1.35f,h-12,z};
        }
        grid[i].front().y=-12;
        grid[i].back().y=-12;
    }
    const auto normal=[&](int i, int j) {
        const auto across=grid[std::min(i+1,cols)][j]-grid[std::max(i-1,0)][j];
        const auto uphill=grid[i][std::min(j+1,rows)]-grid[i][std::max(j-1,0)];
        return normalize(cross(across,uphill));
    };
    for (int i=0; i<=cols; ++i) {
        for (int j=0; j<=rows; ++j) {
            const Vec3 v=grid[i][j], n=normal(i,j);
            const float shadow=fbm(v.x/18,v.z/35,3,seed);
            const float stratum=.89f+.11f*std::cos(v.y*.9f+v.x*.067f);
            const float forest=smoothstep(.33f,.83f,n.y+.3f*shadow)*smoothstep(0.f,12.f,v.y);
            const Vec3 granite=Vec3{.31f,.30f,.29f}*stratum;
            const Vec3 spruce=Vec3{.030f,.070f,.042f};
            b.paint(lerp(granite,spruce,forest)*(.80f+.61f*shadow),M::Concrete);
            b.ao=saturate(.89f+.3f*shadow);
            const auto idx=b.vertex(v,n,{v.x,v.z});
            if (i==0 || j==0) continue;
            const auto first=idx-rows-2;
            if ((i+j)%2==0) {
                b.triangle(first,idx-1,idx);
                b.triangle(first,idx,first+1);
            } else {
                b.triangle(first,idx-1,first+1);
                b.triangle(first+1,idx-1,idx);
            }
        }
    }
    // Break the smoothing at narrow crevices instead of averaging across
    // both sides of the cut. Only sharp faces need extra corner vertices.
    auto& vertices=b.mesh.vertices;
    auto& indices=b.mesh.indices;
    for (std::size_t k=0;k<indices.size();k+=3) {
        const Vec3 a=vertices[indices[k]].position, edge=vertices[indices[k+1]].position-a;
        const Vec3 n=normalize(cross(edge,vertices[indices[k+2]].position-a));
        for (std::size_t j=0;j<3;++j) {
            auto& index=indices[k+j];
            Vertex v=vertices[index];
            if (dot(n,unpackNormal(v))<.74f) {
                v.normal=packNormal(n,float(v.normal[3])/32767.f);
                index=std::uint32_t(vertices.size());
                vertices.push_back(v);
            }
        }
    }
    // Place roots on the mesh. Two tiers retain a spiky, irregular outline.
    b.ao=1;
    for (int i=2;i<cols-1;++i) {
        const float clump=fbm(float(i)*.08f,1.3f,3,seed);
        for (int j=4;j<=12;++j) {
            const Vec3 p=grid[i][j]-up*1.4f;
            if (p.y<2 || normal(i,j).y<.56f || !rng.chance(.36f+clump*.52f)) continue;
            const float height=rng.range(5.f,14.f)*(1+.35f*clump);
            const float girth=height*rng.range(.15f,.24f);
            const auto tint=Vec3{.016f,.076f,.059f}*rng.range(.65f,1.45f);
            for (float tier:{0.f,.44f}) {
                const float y=height*tier;
                const Vec3 top=p+up*(y+height*.56f);
                const float r=girth*(1.f-.81f*tier);
                b.paint(tint*(1+tier*.45f));
                const auto tip=b.vertex(top,up,{});
                const float angle=rng.range(0,2*pi);
                for (int k=0;k<4;++k) {
                    const float a=angle+float(k)*pi*.5f;
                    const Vec3 radial{std::cos(a),0,-std::sin(a)};
                    b.vertex(p+up*y+radial*r,normalize(radial+up*.25f),{radial.x,radial.z});
                }
                for (std::uint32_t k=0;k<4;++k) b.triangle(tip,tip+1+k,tip+1+(k+1)%4);
            }
        }
    }
    chunk(w,b,false);
}

#include "nature.inc"
#include "biomes.inc"
#include "city.inc"
#include "water.inc"

constexpr Vec3 sand{.86f,.36f,.13f};

Vec3 stripe(Arena arena) {
    switch (arena) {
        case Arena::Polar: return orange;
        case Arena::Wind: return mint;
        default: return ochre;
    }
}

// Erosion works around several offset spires per outcrop. Each rim keeps
// the same fault lines through the cap, recesses and lower strata.
void quarryOutcrop(Yard& b,const Cover& c,int id) {
    Rng rng(hash32(id,397));
    const auto h=c.half;
    const auto base=b.transform;
    const float ground=groundHeight(Arena::Canyon,c.center);
    const float high=2*h.y-ground;
    const auto rock=lerp(Vec3{.41f,.116f,.056f},sand,rng.range(.17f,.9f));
    const Vec3 slope=radial(rng.range(0,2*pi))*.07f;
    const float ledge=rng.range(.41f,.69f);
    struct Layer { float y,radius,albedo; };
    const Layer rim[]={
        {0,1,.41f},{.24f,.89f,.7f},{ledge-.09f,.76f,.88f},{ledge-.06f,.69f,.59f},
        {ledge,.77f,.54f},{ledge+.05f,.75f,1.08f},{.86f,.62f,.99f},{.98f,.54f,1.24f}
    };
    auto spire=[&](Vec3 offset,Vec3 radius,float height) {
        constexpr int rays=19;
        const float twist=rng.range(0,2*pi);
        const Vec3 drift=radial(twist)*rng.range(.11f,.36f);
        const Vec3 crest=offset+radius*drift;
        struct Fault {Vec3 axis; float stretch,cut,light;};
        std::array<Fault,rays> ribs;
        for(int i=0;i<rays;++i) {
            Vec3 axis=radial(twist+(i+rng.range(-.26f,.26f))*2*pi/rays);
            const float cut=rng.chance(.18f)?rng.range(.22f,.44f):rng.range(0,.14f);
            ribs[i]={axis,1+dot(axis,slope)-.26f*cut,cut,.94f-cut*.47f+rng.range(-.08f,.18f)};
        }
        std::array<Vec3,rays> prev{},next{};
        for(const auto& bed:rim) {
            for(int i=0;i<rays;++i) {
                const auto& fault=ribs[i];
                float magnitude=bed.radius*(1.f-fault.cut)+rng.range(-.048f,.048f);
                auto p=lerp(offset,crest,bed.y)+radius*fault.axis*magnitude;
                p.y=bed.y>0 ? ground+height*std::min(1.f,bed.y*fault.stretch) : -.1f;
                next[i]=p;
            }
            if(bed.y>0) for(int i=0;i<rays;++i) {
                int j=(i+1)%rays;
                b.paint(rock*(bed.albedo*ribs[i].light),M::Rock);
                b.quad(prev[j],prev[i],next[i],next[j]);
            }
            prev=next;
        }
        Vec3 peak=crest+up*(ground+height);
        for(int i=0;i<rays;++i) {
            int j=(i+1)%rays;
            const auto normal=normalize(cross(next[j]-peak,next[i]-peak));
            b.paint(rock*(1.16f+.15f*ribs[i].light),M::Rock);
            const auto k=b.vertex(peak,normal,{});
            b.vertex(next[j],normal,{});
            b.vertex(next[i],normal,{});
            b.triangle(k,k+1,k+2);
        }
    };
    const Vec3 foot{h.x,0,h.z};
    const auto axis=radial(rng.range(0,2*pi));
    spire({},foot,high*rng.range(.31f,.55f));
    spire(foot*axis*.23f,foot*rng.range(.59f,.76f),high);
    spire(foot*axis*(-.45f),foot*rng.range(.43f,.55f),high*rng.range(.48f,.94f));
    // Outlying buttresses, detached cap rock and a talus skirt at terrain height.
    for(int k=0;k<5;++k) {
        auto ray=radial((k+rng.unit())*(2*pi/5));
        auto r=rng.range(.17f,.36f);
        Vec3 p=foot*ray*(1-r);
        spire(p,foot*r,high*rng.range(.24f,.78f));
    }
    const float stagger=rng.range(0,pi);
    for(int i=0;i<37;++i) {
        const float a=stagger+i*2.39f;
        const auto dir=radial(a);
        float radius=rng.range(.39f,2.1f);
        const Vec3 p=(foot-Vec3{radius,0,radius})*dir*rng.range(.87f,1.f);
        const auto root=p+up*groundHeight(Arena::Canyon,c.center+p);
        const auto tint=rock*rng.range(.63f,1.4f);
        const float height=radius*rng.range(.53f,1.59f);
        stoneBlock(b,root,radius,height,tint,rng);
    }
    b.transform=base;
}

void installation(Yard& b,Arena arena,const Cover& c,int id,bool detail) {
    const auto h=c.half;
    const float top=2*h.y;
    const auto base=Mat4::translation({c.center.x,0,c.center.z});
    b.transform=base;
    if (arena==Arena::Jungle || arena==Arena::Desert) {
        ruin(b,arena,h,id,detail);
        return;
    }
    if (arena==Arena::Canyon) {
        quarryOutcrop(b,c,id);
        return;
    }
    const bool polar=arena==Arena::Polar;
    const Vec3 band=stripe(arena), shell=polar?frost:enamel*.75f;
    b.use(M::ConcreteDark);
    b.box({0,.69f,0},{h.x,.69f,h.z});
    b.paint(shell);
    b.beveledBox({0,h.y+.44f,0},{h.x-.22f,h.y-.62f,h.z-.22f},.62f);
    b.paint(polar?enamel:steel);
    b.box({0,top-.24f,0},{h.x,.24f,h.z});
    b.paint(band,M::PaintedMetal);
    b.box({0,top-1.1f,0},{h.x,.22f,h.z});
    for (int face=0;face<4;++face) {
        const float span=face%2?h.z:h.x;
        const float depth=face%2?h.x:h.z;
        b.transform=base*yaw({},face*pi*.5f)*Mat4::translation({0,0,depth});
        b.paint(ink);
        b.box({0,h.y,-.24f},{span-.87f,h.y-1.43f,.15f});
        b.paint(band,M::PaintedMetal);
        b.rect({-span+3.26f,h.y,-.055f},2.16f,h.y-1.5f);
        b.paint(enamel);
        b.label(serial(id),{-span+3.26f,h.y,-.035f},1.75f,.8f);
        for (float x=6.4f-span;x<span-1.25f;x+=2.4f) {
            b.paint(steel);
            b.rect({x,h.y,-.034f},.16f,h.y-.52f);
            if (x+2.25f>span-1.25f) continue;
            b.paint(polar?ice:mint,M::WindowGlass);
            b.rect({x+1.2f,top-2.44f,-.062f},1.02f,.63f);
            if (detail) {
                b.paint(shell*.55f);
                for (float y=1.8f;y<top-3.1f;y+=.46f)
                    b.rect({x+1.2f,y,-.046f},1.07f,.11f);
            }
        }
        if (detail) {
            b.paint(ochre);
            b.hatching({0,.7f,.018f},span*1.7f,.48f,int(span));
            b.use(M::LampCold);
            b.rect({0,top-.28f,.012f},span*.38f,.085f);
        }
    }
    b.transform=base;
    b.paint(ink);
    for (float x=3-h.x;x<h.x-2;x+=5) {
        b.box({x,top-.06f,0},{1.95f,.07f,h.z-2});
        if (detail) for (float z=2.3f-h.z;z<h.z-2;z+=.52f) {
            b.paint(steel);
            b.quad({x-1.8f,top+.022f,z+.1f},{x+1.8f,top+.022f,z+.1f},
                   {x+1.8f,top+.022f,z-.1f},{x-1.8f,top+.022f,z-.1f});
        }
        b.paint(ink);
    }
    if(detail && id%3!=0) {
        // A service spine crosses the roof louvers. Keep taller fixtures
        // near its center so the painted perimeter still reads from above.
        b.transform=base*yaw({0,top,0},id%2?pi:0.f);
        b.paint(steel);
        b.box({0,.19f,0},{h.x-1,.16f,1.9f});
        for(float s:sides) {
            const float x=s*(h.x-3.1f);
            b.paint(shell);
            b.beveledBox({x,.71f,0},{1.91f,.6f,1.85f},.23f);
            b.paint(ink);
            b.cylinder({x,1.28f,0},{x,1.51f,0},1.42f,1.42f,12);
            b.paint(steel);
            for(int j=0;j<3;++j) {
                const Vec3 v{1.31f*std::cos(j*pi/3),0,1.31f*std::sin(j*pi/3)};
                const Vec3 p{x,1.57f,0};
                for(float sign:sides) b.beam(p+v*(sign*.28f),p+v*sign,.185f,.065f);
            }
            b.paint(band);
            b.cylinder({x,1.6f,0},{x,1.76f,0},.47f,.4f,8);
            b.rod({0,.62f,.78f*s},{x,.62f,.78f*s},.21f);
        }
        b.paint(navy);
        b.box({0,.79f,0},{1.95f,.48f,1.37f});
        b.paint(polar?orange:mint);
        b.box({0,1.35f,0},{1.92f,.093f,.49f});
        b.transform=base;
    }
}

void quarry(Yard& b,Rng& rng) {
    for (int row=0;row<2;++row) for (int i=-13;i<=13;++i) {
        const float x=i*48.f+rng.range(-15,15), z=-rng.range(149,184)-row*114;
        float radius=rng.range(22,43), y=-13;
        const float height=rng.range(34,107)+row*48;
        for (int j=0;j<10;++j) {
            const float next=radius*rng.range(.84f,1.03f);
            const float dy=height*.1f;
            b.paint(sand*(j%3==0?.51f:j%3==1?.84f:1.04f),M::Concrete);
            b.cylinder({x,y,z},{x,y+dy,z},radius,next,9);
            y+=dy;radius=next;
        }
        for (int j=0;j<6;++j) {
            Vec3 base{x+rng.range(-20,20),-12,z+radius*1.3f};
            b.paint(sand*rng.range(.58f,1.f),M::Concrete);
            b.cylinder(base,base+up*height*rng.range(.4f,.98f),11,6,6);
        }
    }
    // A long exposed ore conveyor on braced steel trestles.
    b.paint(ink);
    b.box({0,24,-29},{kLimit+1.12f,1.25f,3});
    b.paint(ochre);
    for (float x=-kLimit;x<kLimit;x+=30) {
        b.box({x,9,-29},{1,15,2});
        b.beam({x,-3,-28},{x+15,23,-28},.55f,.52f);
        b.beam({x+30,-3,-28.08f},{x+15,23,-28.08f},.55f,.52f);
        b.box({x+15,25,-25.9f},{15,.4f,.3f});
    }
}

void observatory(Yard& b,int side) {
    const Mat4 root=b.transform;
    for (int i=-5;i<=5;++i) {
        b.transform=root*yaw({i*110.f,0,-108.f-22*std::abs(i%2)},i*-.42f+side*.12f);
        b.paint(steel);
        b.cylinder({0,-9,0},{0,33,0},10,5,16);
        b.paint(orange);
        b.cylinder({0,23,0},{0,27,0},7,7,16);
        b.beam({-14,49,0},{0,28,0},2,1.8f);
        b.beam({14,49,0},{0,28,0},2,1.8f);
        b.transform=b.transform*toMat4(Quat::axisAngle(right,.91f),{0,46,0});
        // Parabolic ribs, alternating panels, rim and suspended receiver.
        const auto point=[](int j,float r) {
            const float a=2*pi*j/32;
            return Vec3{r*std::cos(a),.012f*r*r,r*std::sin(a)};
        };
        for (int j=0;j<32;++j) {
            b.paint(j%2?enamel:frost);
            for (float r=1;r<31;r+=5)
                b.quad(point(j,r),point(j+1,r),point(j+1,r+5),point(j,r+5));
            b.paint(steel);
            b.rod(point(j,31),point(j+1,31),j%2?.49f:.47f);
            b.rod(point(j,31),{},.26f);
            if (j%8==0) b.rod(point(j,31),{0,26,0},.29f);
        }
        b.paint(orange);
        b.cylinder({0,24,0},{0,28,0},2,1.6f,12);
        b.use(M::SignalRed);
        b.box({0,29,0},{.4f,1,.4f});
    }
    b.transform=root;
    for (float x:{-56.f,54.f}) {
        b.paint(frost);
        b.cylinder({x,-7,-40},{x,12,-40},19,19,24);
        for (int j=0;j<9;++j) {
            const float a=pi*j/18, c=pi*(j+1)/18;
            b.paint(j==0?orange:enamel);
            b.cylinder({x,12+19*std::sin(a),-40},{x,12+19*std::sin(c),-40},
                       19*std::cos(a),std::max(.05f,19*std::cos(c)),24);
        }
    }
}

void turbines(WorldData& world,Yard& b,Rng& rng) {
    const auto root=b.transform;
    for (int i=-6;i<=6;++i) {
        const float height=rng.range(68,104);
        // Keep rotor tips clear of the playable water at all camera turns.
        b.transform=root*yaw({i*92.f,0,i%2?-210.f:-170.f},rng.range(-.65f,.65f));
        turbine(world,b,height,44.f,rng.range(0,2*pi));
    }
    b.transform=root;
    for (int i=0;i<360;++i) {
        Vec3 base{rng.range(-kLimit,kLimit),-6,rng.range(-54,-24)};
        const float h=rng.range(13,31);
        b.paint(Vec3{.030f,.072f,.040f}*rng.range(.7f,1.6f),M::Concrete);
        for (int j=0;j<3;++j)
            b.cylinder(base+up*(h*.22f*j),base+up*(h*(.57f+.22f*j)),h*(.19f-.03f*j),.06f,7);
    }
}

void surroundings(WorldData& w,Arena arena) {
    Yard ground;
    ground.paint(arena==Arena::Canyon?sand:arena==Arena::Polar?frost:
                 arena==Arena::Wind?Vec3{.088f,.115f,.055f}:navy,M::Concrete);
    ground.box({0,-12,0},{kLimit+1600,7,kLimit+1600});
    chunk(w,ground,false);
    if (arena==Arena::Wind || arena==Arena::Polar) {
        const bool snow=arena==Arena::Polar;
        relief(w,{},384,26,2100,1.52f*kLimit,snow?24.f:165.f,[=](float x,float z,float r){
            const float t=smoothstep(1.52f*kLimit,1.52f*kLimit+420,r);
            return -9+t*(snow?186:112)*(.62f+.61f*ridged(x/170,z/170,5,84)+.4f*fbm(x/85,z/85,4,43));
        });
    }
    for (int side=0;side<4;++side) {
        Yard b;
        b.transform=quaySide(side);
        Rng rng(871+side*13);
        switch (arena) {
            case Arena::Canyon: quarry(b,rng); break;
            case Arena::Polar: observatory(b,side); break;
            case Arena::Wind: turbines(w,b,rng); break;
            default: break;
        }
        chunk(w,b,false);
    }
}

void coast(WorldData& w) {
    bluff(w,{-27,0,kLimit+412},pi,516,212,146,1174);
    bluff(w,{-191,0,kLimit+309},pi,306,96,81,501);
    bluff(w,{-kLimit-388,0,95},pi*.50f,606,238,156,754);
    bluff(w,{-kLimit-251,0,-kLimit-208},pi*.26f,398,117,77,125);
    bluff(w,{kLimit+204,0,-kLimit-275},-pi*.22f,391,123,89,82);
    bluff(w,{kLimit+344,0,-129},-pi*.48f,362,99,68,901);
    bluff(w,{kLimit+196,0,kLimit+199},-pi*.79f,321,167,114,94);
}

} // namespace

const std::vector<Cover>& cliffFootprints(Arena arena) {
    return arenaData<surveyCliffs>(arena).sections;
}
const std::vector<Cover>& cliffsFor(Arena arena) {
    return cliffPlan(arena).sections;
}

const Layout& coverFor(Arena arena) {
    return hasTerrain(arena)?terrainFor(arena).cover:layoutFor(arena);
}

void buildArena(WorldData& world,Ground ground) {
    const Arena arena=ground.arena;
    channels(world,ground);
    channelSurface(world,ground);
    foreshore(world,ground);
    if (arena==Arena::Jungle || arena==Arena::Desert) {
        landscape(world,ground);
        if(arena==Arena::Desert) vergeGrowth(world,ground);
        shelters(world,ground);
        return;
    }
    deck(world,ground);
    vergeGrowth(world,ground);
    if(arena<Arena::Industrial) perimeter(world);
    shelters(world,ground);
    if (arena!=Arena::Pier) {
        surroundings(world,arena);
        return;
    }
    crane(world,{-73,0,-kLimit-80},pi,radians(28.f),7,vermilion);
    crane(world,{83,0,-kLimit-80},0,0,9,vermilion);
    crane(world,{-kLimit-80,0,32},pi/2,0,11,ochre);
    carrier(world);
    coast(world);
    processingPlant(world);
    horizon(world);
}

} // namespace titan
