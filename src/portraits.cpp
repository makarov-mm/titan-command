#include "hud.hpp"
#include "models.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <system_error>
#include <thread>

namespace tc {
namespace {
// The purchase sheet uses the actual articulated meshes. Render it once on
// the CPU when constructing the atlas, before the graphics device exists.
constexpr int tile=144, columns=Atlas::width/tile, startY=Atlas::portraitsY, size=tile*2;
constexpr int presets=int(Structure::Count), rigs=presets+int(Role::Custom);
constexpr int trucks=rigs+96, decks=trucks+8, drones=decks+6, count=drones+6;
static_assert(startY+((count+columns-1)/columns)*tile<=Atlas::height);

int portraitId(Role r,Design d) {
    if(r==Role::Custom) return rigs+d.drive+4*d.hull+8*d.left+16*d.right+32*d.roof;
    if(r==Role::Harvester) return trucks+d.drive+4*d.hull;
    if(r==Role::Gunboat && d.platform==1) return decks+d.drive*3+d.left;
    if(r==Role::Helicopter && d.platform==2) return drones+d.drive*3+d.left;
    return presets+int(r);
}
void show(Hud& hud,Rect r,int id,bool locked) {
    if(id<0 || id>=count) return;
    const float left=float(id%columns*tile)+(locked?2*Atlas::width:0);
    const float top=float(startY+id/columns*tile);
    hud.image(r,{left+1,top+1,tile-2.f,tile-2.f},rgb(0xffffff));
}
struct Point {
    Vec3 pos, color;
    float height;
};
// Filmic response as in shaders/grade.glsl, tabulated for the sum of four
// samples. Everything above the last entry is white.
struct Response {
    static constexpr int entries=4096;
    static constexpr float range=48.f;
    std::array<uint8_t,entries> value;
    Response() {
        for(int i=0;i<entries;++i) {
            const float v=(i+.5f)*range/entries*(.25f*.44f);
            value[i]=uint8_t(255*std::pow(std::clamp(v*(2.51f*v+.03f)/(v*(2.43f*v+.59f)+.14f),0.f,1.f),1/2.2f)+.5f);
        }
    }
    uint32_t operator()(float sum) const {return value[std::clamp(int(sum*(entries/range)),0,entries-1)];}
};
struct Sheet {
    std::vector<Point> vertices;
    std::vector<float> depth;
    std::vector<Vec3> pixels;
    int x0{}, y0{};
    const Response develop;
    // Spiral of depth taps around a sample for its ambient shade.
    struct Tap { int x,y,offset; float near_,span,far_,fade; } taps[12];

    Sheet() {
        for(int i=0;i<12;++i) {
            const float turn=2.39996f*i, reach=2.5f+1.35f*i;
            const int x=int(std::cos(turn)*reach), y=int(std::sin(turn)*reach);
            taps[i]={x,y,y*size+x,.35f*reach,1/(1.05f*reach),4*reach,1/(5*reach)};
        }
    }
    float shade(int x,int y) const {
        const int at=y*size+x;
        const bool inside=x>=20 && y>=20 && x<size-20 && y<size-20;
        float sum=0;
        for(const auto& t:taps) {
            if(!inside && (x+t.x<0 || y+t.y<0 || x+t.x>=size || y+t.y>=size)) continue;
            const float ahead=depth[at+t.offset]-depth[at];
            if(ahead<=t.near_) continue;
            const float a=std::min(1.f,(ahead-t.near_)*t.span), b=saturate((ahead-t.far_)*t.fade);
            sum+=a*a*(3-2*a)*(1-b*b*(3-2*b));
        }
        return sum/12.f;
    }

    void triangle(const Point& a,const Point& b,const Point& c,bool clip) {
        const auto p=a.pos;
        const auto row=std::minmax({p.y,b.pos.y,c.pos.y}), column=std::minmax({p.x,b.pos.x,c.pos.x});
        const int loY=std::max(0,int(std::ceil(row.first))), hiY=std::min(size-1,int(row.second));
        const int loX=std::max(0,int(std::ceil(column.first))), hiX=std::min(size-1,int(column.second));
        if(loX>hiX || loY>hiY) return;
        const auto e=b.pos-p, f=c.pos-p;
        const float det=e.x*f.y-e.y*f.x;
        if(std::abs(det)<.001f)return;
        const float inv=1.f/det, ux=f.y*inv, vx=-e.y*inv;
        const auto cut=[](float slope) {return slope==0?0.f:-1/slope;};
        const float cuts[]{cut(ux),cut(vx),cut(-ux-vx)};
        for(int y=loY;y<=hiY;y++) {
            // Clip the row against the three edges, then test depth only.
            const float dy=y-p.y, u0=-f.x*dy*inv, v0=e.x*dy*inv;
            const float starts[]{u0,v0,1-u0-v0}, slopes[]{ux,vx,-ux-vx};
            float from=loX-p.x, to=hiX-p.x;
            for(int i=0;i<3;++i) {
                if(slopes[i]>0) from=std::max(from,starts[i]*cuts[i]);
                else if(slopes[i]<0) to=std::min(to,starts[i]*cuts[i]);
                else if(starts[i]<0) to=from-1;
            }
            const int last=int(std::floor(to+p.x));
            for(int x=std::max(loX,int(std::ceil(from+p.x)));x<=last;++x) {
                const float dx=x-p.x, u=u0+ux*dx, v=v0+vx*dx;
                const int at=y*size+x;
                const float z=p.z+u*e.z+v*f.z;
                if(z<=depth[at])continue;
                if(clip && a.height*(1-u-v)+b.height*u+c.height*v<-.02f) continue;
                depth[at]=z;
                pixels[at]=a.color*(1-u-v)+b.color*u+c.color*v;
            }
        }
    }

    void render(Atlas& atlas,const WorldData& world,const Frame& frame,int id) {
        const bool site=id<presets;
        const Vec3 eye=normalize(site?Vec3{.68f,.78f,1.f}:Vec3{.78f,.61f,-1.f});
        const Vec3 xAxis=normalize(cross(Vec3{0,1,0},eye)), yAxis=cross(xAxis,eye);
        // The key light comes from the upper left of every card.
        const Vec3 light=normalize(eye*.42f-xAxis*.75f+Vec3{0,.80f,0});
        Aabb bounds;
        vertices.clear();
        for(const auto& item:frame.draws) {
            for(unsigned k=0;k<item.mesh.indexCount;++k) {
                const auto& v=world.mesh.vertices[world.mesh.indices[item.mesh.firstIndex+k]];
                const auto p=transformPoint(item.model,v.position);
                const auto n=surfaceNormal(item.model,unpackNormal(v));
                const Vec3 q{dot(xAxis,p),dot(yAxis,p),dot(eye,p)};
                if(!site || p.y>=-.02f) bounds.add(q);
                Vec3 dye{sq(v.color.r/255.f),sq(v.color.g/255.f),sq(v.color.b/255.f)};
                bool lamp=v.color.a==uint8_t(Material::Neon) || v.color.a==17;
                // The same scheme as on the battlefield. Team paint covers the
                // upper plates over dark primer.
                constexpr Vec3 primer{.075f,.082f,.092f}, coat{.050f,.170f,.400f};
                switch(v.color.a) {
                    case art::Hull: dye=lerp(lerp(primer,coat,.45f),coat,smoothstep(.2f,.8f,std::abs(n.y)));break;
                    case art::Stripe: dye={.62f,.60f,.54f};break;
                    case art::Lamp: dye={.10f,.62f,1.35f};lamp=true;break;
                    case art::Accent: dye=primer;break;
                    case art::Visor: dye={1.7f,.52f,.06f};lamp=true;break;
                }
                const float rim=1.f-std::abs(dot(n,eye));
                const float key=std::max(0.f,dot(n,light));
                Vec3 tint=dye*(Vec3{.40f,.47f,.56f}*(.65f+.35f*n.y)+Vec3{2.75f,2.45f,2.05f}*key)+
                          Vec3{.05f,.065f,.08f}*(rim*rim*rim);
                if(lamp) tint=dye*1.6f;
                vertices.push_back({q,tint,p.y});
            }
        }
        if(vertices.empty())return;
        const Vec3 range=bounds.hi-bounds.lo;
        const float scale=size*std::min((site?1.00f:.96f)/std::max(.01f,range.x),.88f/std::max(.01f,range.y));
        for(auto& v:vertices) v.pos=(v.pos-bounds.center())*scale+Vec3{size*.5f,size*.48f,0};
        depth.assign(size*size,-1.e6f);
        pixels.resize(size*size);
        for(size_t j=0;j+2<vertices.size();j+=3)
            triangle(vertices[j],vertices[j+1],vertices[j+2],site);
        x0=tile*(id%columns); y0=startY+tile*(id/columns);
        for(int y=0;y<tile;++y)for(int x=0;x<tile;++x) {
            const float px=2.f*x/tile-1,py=2.f*y/tile-1;
            const float pool=std::max(0.f,1.f-px*px*.70f-(py+.1f)*(py+.1f)*.9f);
            const Vec3 sky=Vec3{.0085f,.0100f,.0115f}+Vec3{.040f,.045f,.050f}*(pool*pool);
            Vec3 sum{};
            for(int j:{0,1})for(int k:{0,1}) {
                const int ix=x*2+k,iy=y*2+j,i=iy*size+ix;
                if(depth[i]<-1.e5f) {
                    const bool shadow=ix>10 && iy>8 && depth[i-size*8-10]>-1.e5f;
                    sum+=sky*(shadow?.30f:1.f);
                } else {
                    // Anything in front of this point takes some of its sky.
                    sum+=pixels[i]*(1-.80f*shade(ix,iy));
                }
            }
            atlas.pixels[(y0+y)*Atlas::width+x0+x]=develop(sum.x)|(develop(sum.y)<<8)|(develop(sum.z)<<16)|0xff000000u;
        }
    }
};
}
void bakePortraits(Atlas& atlas) {
    WorldData world;
    Models models;
    models.build(world);
    // The cards are independent of each other and only read the meshes.
    std::atomic<int> next{};
    const auto work=[&] {
        Sheet sheet;
        Frame frame;
        for(int id=next++;id<count;id=next++) {
            frame.draws.clear();
            if(id<presets) {
                models.preview(frame,Structure(id),{},true);
            } else {
                Unit u;
                Design d{};
                u.role=id<rigs?Role(id-presets):id<trucks?Role::Custom:id<decks?Role::Harvester:
                       id<drones?Role::Gunboat:Role::Helicopter;
                if(id<rigs) d=spec(u.role).design;
                else if(id<trucks) {
                    const int n=id-rigs;
                    d={n%4,(n/4)%2,(n/8)%2,(n/16)%2,n/32};
                } else if(id<decks) d={(id-trucks)%4,(id-trucks)/4,0,0,0,true};
                else {
                    const int n=id-(id<drones?decks:drones);
                    d={n/3,0,n%3,0,0,false,id<drones?1:2};
                }
                u.design=d;u.cargo=cargoCapacity;u.bombs=3;
                u.kit=(id<rigs?spec(u.role):spec(d)).kit;
                u.phase=.54f;u.elevation=.74f;
                models.drawUnit(frame,world,u,Arena::Pier,.57f,false);
            }
            sheet.render(atlas,world,frame,id);
        }
    };
    std::vector<std::thread> crew;
    const unsigned limit=std::clamp(std::thread::hardware_concurrency(),1u,8u);
    try {
        while(crew.size()+1<limit) crew.emplace_back(work);
    } catch(const std::system_error&) { /* Fewer hands take a little longer. */ }
    work();
    for(auto& worker:crew) worker.join();
}
void Hud::portrait(Rect r,Role role,Design design,bool locked) {show(*this,r,portraitId(role,design),locked);}
void Hud::portrait(Rect r,Structure type,bool locked) {show(*this,r,int(type),locked);}
} // namespace tc
