#include "hud.hpp"
#include "portrait_raster.hpp"
#include "cover.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <system_error>
#include <thread>
#include <exception>
#include <mutex>

namespace tc {
namespace {
// The purchase sheet uses the actual articulated meshes. Render it once on
// the CPU when constructing the atlas, before the graphics device exists.
constexpr int tile=Atlas::portraitTile, columns=Atlas::width/tile, startY=Atlas::portraitsY;
constexpr int presets=int(Structure::Count), rigs=presets+int(Role::Custom);
constexpr int trucks=rigs+96, decks=trucks+8, drones=decks+10, rotor=drones+6, special=rotor+6;
// Eight silhouettes per doctrine. Show the actual mobility kit and roof
// even on a mixed custom rig. Armament and armour follow its stock fitting.
constexpr int count=special+3*8;
static_assert(startY+((count+columns-1)/columns)*tile<=Atlas::height);

int portraitId(Role r,Design d) {
    if(r==Role::Custom && d.drive>=4) return special+(d.drive-4)*8+(d.roof<3?1+d.roof:0);
    if(r==Role::Custom && d.roof>=3) return special+(d.roof-3)*8+4+d.drive;
    if(r==Role::Custom) return rigs+d.drive+4*d.hull+8*d.left+16*d.right+32*d.roof;
    if(r==Role::Harvester) return trucks+d.drive+4*d.hull;
    if(r==Role::Gunboat && d.platform==1) return decks+d.drive*5+d.left;
    if((r==Role::Helicopter || r==Role::Rotorcraft) && d.platform==2)
        return (r==Role::Rotorcraft?rotor:drones)+d.drive*3+d.left;
    return presets+int(r);
}
void show(Hud& hud,Rect r,int id,bool locked) {
    if(id<0 || id>=count) return;
    const float left=float(id%columns*tile)+(locked?2*Atlas::width:0);
    const float top=float(startY+id/columns*tile);
    hud.image(r,{left+1,top+1,tile-2.f,tile-2.f},rgb(0xffffff));
}

}
void bakePortraits(Atlas& atlas) {
    WorldData world;
    Models models;
    models.build(world);
    coverArt::bake(atlas,models,world);
    // The cards are independent of each other and only read the meshes.
    std::atomic<int> next{};
    const auto render=[&] {
        portraits::Sheet<tile> sheet;
        Frame frame;
        for(int id=next++;id<count;id=next++) {
            frame.draws.clear();
            if(id<presets) {
                models.preview(frame,Structure(id),{},true,spec(Structure(id)).range>0?1.90f:0.f);
            } else {
                Unit u;
                Design d{};
                u.role=id<rigs?Role(id-presets):id<trucks || id>=special?Role::Custom:id<decks?Role::Harvester:
                       id<drones?Role::Gunboat:Role::Helicopter;
                if(id<rigs) d=spec(u.role).design;
                else if(id>=special) {
                    const int model=id-special, slot=model%8;
                    d=signature(Doctrine(model/8));
                    if(slot>=4) d.drive=slot-4;
                    else if(slot>0) d.roof=slot-1;
                }
                else if(id<trucks) {
                    const int n=id-rigs;
                    d={n%4,(n/4)%2,(n/8)%2,(n/16)%2,n/32};
                } else if(id<decks) d={(id-trucks)%4,(id-trucks)/4,0,0,0,true};
                else {
                    const int n=id-(id<drones?decks:id<rotor?drones:rotor);
                    const int payloads=id<drones?5:3;
                    d={n/payloads,0,n%payloads,0,0,false,id<drones?1:2};
                }
                u.design=d;u.cargo=cargoCapacity;u.bombs=3;
                if(u.role==Role::Listener) u.deployment=1.f;
                if(d.roof==3) u.target=0; // Hold the optics forward for the purchase portrait.
                u.kit=(id<rigs?spec(u.role):spec(d)).kit;
                u.phase=.54f;u.elevation=.74f;
                const bool caravan=(id>=rotor && id<special) || u.role==Role::Rotorcraft;
                models.drawUnit(frame,world,u,Arena::Pier,.57f,false,caravan?Doctrine::Caravan:Doctrine::Standard);
            }
            const int x=tile*(id%columns), y=startY+tile*(id/columns);
            sheet.render(atlas.pixels.data()+y*Atlas::width+x,Atlas::width,world,frame,
                         id<presets,id<presets && !factionSite(Structure(id)));
        }
    };
    std::exception_ptr failure;
    std::mutex guard;
    const auto work=[&] {
        try { render(); }
        catch(...) {
            next=count;
            std::lock_guard lock(guard);
            if(!failure) failure=std::current_exception();
        }
    };
    std::vector<std::jthread> crew;
    const unsigned limit=std::clamp(std::thread::hardware_concurrency(),1u,8u);
    try {
        while(crew.size()+1<limit) crew.emplace_back(work);
    } catch(const std::system_error&) { /* Fewer hands take a little longer. */ }
    work();
    for(auto& worker:crew) worker.join();
    if(failure) std::rethrow_exception(failure);
}
void Hud::portrait(Rect r,Role role,Design design,bool locked) {show(*this,r,portraitId(role,design),locked);}
void Hud::portrait(Rect r,Structure type,bool locked) {show(*this,r,int(type),locked);}
} // namespace tc
