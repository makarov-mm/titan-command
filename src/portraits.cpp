#include "hud.hpp"
#include "models.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
namespace {
// The purchase sheet uses the actual articulated meshes. Render it once on
// the CPU when constructing the atlas, before the Vulkan device exists.
constexpr int tile=144, columns=Atlas::width/tile, startY=1024, size=tile*2;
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
struct Sheet {
    std::vector<Point> vertices;
    std::vector<float> depth;
    std::vector<Vec3> pixels;
    int x0{}, y0{};
    Vec3 light=normalize(Vec3{-.42f,.87f,-.5f});

    void triangle(const Point& a,const Point& b,const Point& c,bool clip) {
        const auto p=a.pos, e=b.pos-p, f=c.pos-p;
        const float det=e.x*f.y-e.y*f.x;
        if(std::abs(det)<.001f)return;
        const float inv=1.f/det;
        const int loX=std::max(0,int(std::ceil(std::min({p.x,b.pos.x,c.pos.x}))));
        const int loY=std::max(0,int(std::ceil(std::min({p.y,b.pos.y,c.pos.y}))));
        const int hiX=std::min(size-1,int(std::max({p.x,b.pos.x,c.pos.x})));
        const int hiY=std::min(size-1,int(std::max({p.y,b.pos.y,c.pos.y})));
        for(int y=loY;y<=hiY;y++) for(int x=loX;x<=hiX;x++) {
            const float dx=x-p.x,dy=y-p.y;
            const float u=(f.y*dx-f.x*dy)*inv, v=(e.x*dy-e.y*dx)*inv;
            if(u<0 || v<0 || u+v>1)continue;
            const int at=y*size+x;
            const float z=p.z+u*e.z+v*f.z;
            if(z<=depth[at])continue;
            if(clip && a.height*(1-u-v)+b.height*u+c.height*v<-.02f) continue;
            depth[at]=z;
            pixels[at]=a.color*(1-u-v)+b.color*u+c.color*v;
        }
    }

    void render(Atlas& atlas,const WorldData& world,const Frame& frame,int id) {
        const bool site=id<presets;
        const Vec3 eye=normalize(site?Vec3{.68f,.78f,1.f}:Vec3{.78f,.61f,-1.f});
        const Vec3 xAxis=normalize(cross(Vec3{0,1,0},eye)), yAxis=cross(xAxis,eye);
        Aabb bounds;
        vertices.clear();
        for(const auto& item:frame.draws) {
            for(unsigned k=0;k<item.mesh.indexCount;++k) {
                const auto& v=world.mesh.vertices[world.mesh.indices[item.mesh.firstIndex+k]];
                const auto p=transformPoint(item.model,v.position);
                const auto n=surfaceNormal(item.model,unpackNormal(v));
                const Vec3 q{dot(xAxis,p),dot(yAxis,p),dot(eye,p)};
                if(!site || p.y>=-.02f) bounds.add(q);
                Vec3 dye{v.color.r/255.f,v.color.g/255.f,v.color.b/255.f};
                switch(v.color.a) {
                    case art::Hull: dye={.18f,.59f,.93f};break;
                    case art::Stripe: dye={.99f,.94f,.79f};break;
                    case art::Lamp: dye={.31f,.96f,1.f};break;
                    case art::Accent: dye={.04f,.26f,.48f};break;
                    case art::Visor: dye={1,.41f,.09f};break;
                }
                const float rim=1.f-std::abs(dot(n,eye));
                const float key=std::max(0.f,dot(n,light));
                const float warmth=std::max(0.f,dot(n,normalize(Vec3{1,.4f,.12f})));
                Vec3 tint=dye*(.58f+.54f*key+.22f*std::max(n.y,0.f))+
                           Vec3{.11f,.175f,.19f}*(rim*rim)+Vec3{.16f,.068f,.011f}*warmth;
                if(v.color.a==art::Lamp || v.color.a==art::Visor)tint=dye*1.28f;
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
            const float pool=std::max(0.f,1.f-px*px*.64f-(py+.2f)*(py+.2f));
            const Vec3 sky=Vec3{.044f,.100f,.125f}+Vec3{.162f,.225f,.253f}*pool+
                Vec3{.02f,.027f,.032f}*float(((x+2*y)%37)==0);
            Vec3 sum{};
            for(int j:{0,1})for(int k:{0,1}) {
                const int ix=x*2+k,iy=y*2+j,i=iy*size+ix;
                if(depth[i]<-1.e5f) {
                    const bool shadow=ix>6 && iy>12 && depth[i-size*12-6]>-1.e5f;
                    sum+=sky*(shadow?.33f:1.f);
                } else {
                    const float seam=ix>1 && iy>1 && (depth[i-size*2]>depth[i]+10 || depth[i-2]>depth[i]+10)?.76f:1.f;
                    sum+=pixels[i]*seam;
                }
            }
            const auto ink=Color::rgb(.25f*sum.x,.25f*sum.y,.25f*sum.z);
            atlas.pixels[(y0+y)*Atlas::width+x0+x]=ink.r|(ink.g<<8)|(ink.b<<16)|0xff000000u;
        }
    }
};
}
void bakePortraits(Atlas& atlas) {
    WorldData world;
    Models models;
    models.build(world);
    Sheet sheet;
    Frame frame;
    for(int id=0;id<count;++id){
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
}
void Hud::portrait(Rect r,Role role,Design design,bool locked) {show(*this,r,portraitId(role,design),locked);}
void Hud::portrait(Rect r,Structure type,bool locked) {show(*this,r,int(type),locked);}
} // namespace tc
