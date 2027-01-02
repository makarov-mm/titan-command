#ifdef _WIN32
#include <windows.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <psapi.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#endif
#include "client.hpp"
#include "developed.hpp"
#include "graphics.hpp"
#include "sprites.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <stdexcept>

namespace {
using namespace tc;

void check(bool value,const char* why) {
    if(!value) throw std::runtime_error(why);
}

void harvestCursor(Client& c) {
    c.reset(Arena::Pier);
    auto& b=c.battle;
    BattleFixture::develop(b);
    b.autoplay={};
    const auto truck=std::find_if(b.units.begin(),b.units.end(),[](const Unit& u){
        return u.team==0 && u.role==Role::Harvester;
    });
    check(truck!=b.units.end(),"harvest cursor needs a Harvester");
    c.hud.vertices=&c.frame.overlay;
    auto mining=[&] {
        c.frame.overlay.clear();
        c.harvesting=false;
        c.drawHud();
        return c.harvesting;
    };
    for(auto& ore:b.fields) {
        if(!b.canSee(0,ore.pos) || ore.amount<=0) continue;
        c.camera.center(ore.pos);
        c.pointer(c.camera.screen(ore.pos));
        if(c.action(c.cursor) || c.aim(c.cursor,false).city>=0) continue;
        c.selected={b.units.front().id};
        check(!mining(),"combat unit showed harvest cursor");
        c.selected={truck->id};
        check(mining(),"no cursor over a visible mineral cell");
        ore.rich=true;
        check(mining(),"no cursor over a rich mineral cell");
        c.order(c.cursor,false,false);
        check(truck->gathering && truck->field==int(&ore-b.fields.data()),"cursor and order targeted different cells");
        c.pointer(c.mini(ore.pos));
        check(mining(),"minimap did not use the harvest cursor");
        c.pointer(c.camera.screen(ore.pos));
        ore.amount=0;
        check(!mining(),"stale harvest cursor over an empty cell");
        return;
    }
    check(false,"no visible ore for harvest cursor");
}

bool bloodMark(Vec4 v) { return v.z< -300.f && v.z> -400.f && v.w>0; }

void projectileTiming(Client& c) {
    const auto timing=[](Fx kind,Structure site,float duration,float fraction) {
        Effect shot{kind,{},{},0,0,duration,Role::Rocketeer,site};
        check(std::abs(shot.flightTime()-duration*fraction)<.00001f,"wrong projectile flight clock");
        int flybys=0;
        for(int tick=1;tick<=tickRate;++tick) {
            shot.age=float(tick)/tickRate;
            if(!shot.flybyDue()) continue;
            ++flybys;
            check(shot.age>=duration*fraction*.24f && shot.age-1.f/tickRate<duration*fraction*.24f,
                  "flyby out of sync with projectile");
        }
        check(flybys==1,"flyby missing or triggered twice");
    };
    timing(Fx::Cannon,Structure::Count,.24f,.56f);
    timing(Fx::Rocket,Structure::Count,.25f,.66f);
    timing(Fx::Rocket,Structure::Missile,.6f,1.f);
    timing(Fx::Shell,Structure::Count,.9f,1.f);

    c.reset(Arena::Pier);
    auto& b=c.battle;
    b.autoplay={};
    const Vec3 target{360,2,0};
    c.camera.focus=target;
    check(waterDepth(b.ground(),target)>10,"missile target is offshore");
    const auto ripple=[&] {
        std::fill(b.sight.begin(),b.sight.end(),1);
        c.groundMarks(b,c.camera,false);
        return std::any_of(c.frame.ground.begin()+groundTiles*groundTiles,
                           c.frame.ground.begin()+int(c.frame.ground.front().z),
                           [&](Vec4 v){return v.z== -86.f && v.x==target.x && v.y==target.z;});
    };
    b.effects={{Fx::Rocket,{260,6,0},target,0,.38f,.6f,Role::Rocketeer,Structure::Missile}};
    // At 66% a direct rocket has arrived, while the guided round is in flight.
    b.step();
    check(!ripple(),"guided missile created an early splash");
    for(int tick=0;tick<14;++tick) b.step();
    check(ripple() && std::count_if(b.effects.begin(),b.effects.end(),[&](const Effect& e){
        return e.kind==Fx::Impact && e.to==target;
    })==1,"guided missile should make a single surface impact");
    const Vec3 high=target+Vec3{0,24,0};
    b.effects={{Fx::Impact,high,high,0,0,.35f},{Fx::Wreck,high,high,0,0,1.85f,Role::Helicopter}};
    check(!ripple(),"airburst over water created a surface impact");
}

void flameVisibility(Client& c) {
    c.reset(Arena::Pier);
    auto& b=c.battle;
    b.updateSight();
    const auto target=b.bases[0],source=b.bases[1];
    check(b.canSee(0,target) && !b.canSee(0,source),"flame sight fixture");
    c.camera.focus=target;
    b.effects={{Fx::Flame,source,target,1,0,1}};
    Uniforms scene{};
    illuminate(scene,c.camera,b);
    const auto p=scene.lamps[0].place;
    check(scene.limits.x==1 && p.w==27 && b.canSee(0,{p.x,p.y,p.z}),"flame revealed its hidden source");
    b.effects={{Fx::Explosion,source,source,-1,0,1}};
    illuminate(scene,c.camera,b);
    check(scene.limits.x==0,"hidden neutral explosion lit the scene");

    b.effects={{Fx::Arc,source,target,1,.1f,.32f,Role::Tempest}};
    illuminate(scene,c.camera,b);
    check(scene.limits.x>0,"electric flash");
    for(int i=0;i<scene.limits.x;++i) {
        const auto q=scene.lamps[i].place;
        check(b.canSee(0,{q.x,q.y,q.z}),"electric flash revealed hidden source");
    }
    b.effects={{Fx::Slag,source,source,1,.4f,slagLifetime,Role::Crucible}};
    illuminate(scene,c.camera,b);
    check(scene.limits.x==0,"hidden molten pool");
    b.effects={{Fx::Sonic,source,target,1,.05f,.64f,Role::Resonator}};
    illuminate(scene,c.camera,b);
    check(scene.limits.x==0,"hidden sonic charge leaked across the map");
    b.effects={{Fx::Sonic,target,target+Vec3{60,0,0},0,.39f,.64f,Role::Resonator}};
    illuminate(scene,c.camera,b);
    check(scene.limits.x==1 && std::abs(scene.lamps[0].place.x-target.x-30.f)<.01f,
          "pressure front light follows the damage clock");
    b.effects={{Fx::Laser,target,source,1,.04f,.38f}};
    illuminate(scene,c.camera,b);
    check(scene.limits.x==0,"laser hit revealed a hidden target");
    b.effects={{Fx::Laser,source,target,1,.17f,.38f}};
    illuminate(scene,c.camera,b);
    check(scene.limits.x==1 && scene.lamps[0].color.x>scene.lamps[0].color.z,
          "only warm impact light remains after the laser stops");
    b.effects[0].age=.24f;
    illuminate(scene,c.camera,b);
    check(scene.limits.x==0,"laser light outlived the flash");

    b.effects={{Fx::Laser,target,target+Vec3{18,0,0},0,.04f,.38f}};
    illuminate(scene,c.camera,b);
    bool beam=false;
    for(int i=0;i<int(scene.limits.x);++i)
        beam|=std::abs(scene.lamps[i].place.x-target.x-9.f)<.01f;
    check(beam,"combat beam did not illuminate its visible midpoint");
    b.effects[0].shotPower=0;
    illuminate(scene,c.camera,b);
    check(scene.limits.x==1,"cosmetic beam duplicated the impact or path lights");

    // The impact is just inside the first visible cell. Even the last
    // three percent of the shot starts outside it.
    constexpr int n=Battle::sightSide;
    b.sight.assign(n*n,0);
    b.sight[(n/2)*n+n/2]=1;
    c.camera.focus={.125f,0,1};
    b.effects={{Fx::Flame,{-28,0,1},c.camera.focus,1,0,1}};
    illuminate(scene,c.camera,b);
    const auto edge=scene.lamps[0].place;
    check(scene.limits.x==1 && b.canSee(0,{edge.x,edge.y,edge.z}),
          "edge-of-sight flame lit an unseen cell");
}

void casualties(Client& c) {
    c.reset(Arena::Pier);
    auto& b=c.battle;
    BattleFixture::develop(b);
    b.autoplay={};
    Unit tank=*std::find_if(b.units.begin(),b.units.end(),[](const Unit& u){return u.role==Role::Flanker;});
    const auto p=tank.pos;
    c.camera.focus=p;
    Unit infantry=tank;
    infantry.id=100;
    infantry.role=Role::Rifleman;
    infantry.design={};
    infantry.incoming=infantry.maxHp*2;
    infantry.pos+=Vec3{1.5f,0,-2.62f};
    b.units={tank,infantry};
    c.stepWorld();
    c.groundMarks(b,c.camera,false);
    check(std::any_of(c.frame.ground.begin()+groundTiles*groundTiles,
                      c.frame.ground.begin()+int(c.frame.ground.front().z),bloodMark),
          "human death should stain the ground immediately");
    for(int i=1;i<tickRate;++i) c.stepWorld();
    check(b.units.size()==1 && b.remains.size()==1 && b.remains.front().fallenSoldier(),
          "fallen infantry did not outlive the impact");
    check(b.scars.empty(),"infantry death left a crater");
    b.units.front().pos.x+=3;
    for(int i=0;i<6;++i) c.stepWorld();
    check(!c.trails.empty() && c.trails.back().blood>0,"tread passing over infantry left no stain");
    c.groundMarks(b,c.camera,false);
    const auto end=c.frame.ground.begin()+int(c.frame.ground.front().z);
    check(std::any_of(c.frame.ground.begin()+groundTiles*groundTiles,end,bloodMark),
          "missing ground pool");
    check(std::any_of(c.frame.ground.begin()+groundTiles*groundTiles,end,[](Vec4 v){return v.z>172;}),
          "missing stained tread");
    for(int j=0;j<7;++j) {
        b.units.front().pos.x+=3;
        for(int i=0;i<6;++i) c.stepWorld();
    }
    check(c.trails.back().blood==0,"tread did not run clean");
    b.units.front().incoming=tank.maxHp*2;
    c.stepWorld();
    check(b.scars.size()==1,"missing vehicle scar");
    for(int i=0;i<tickRate*3;++i) c.stepWorld();
    check(b.effects.empty() && b.remains.size()==2,"resting debris expired with the explosion");
    for(int i=0;i<tickRate*7;++i) c.stepWorld();
    check(b.remains.empty() && c.trailOrigins.empty() && c.trails.empty(),"post-battle records leaked");
    check(b.scars.size()==1,"long-lived crater lost with debris");
    auto site=std::find_if(b.buildings.begin(),b.buildings.end(),[](const Building& a){
        return a.type==Structure::Factory && !a.team;
    });
    site->incoming=site->maxHp*2;
    c.stepWorld();
    check(std::any_of(b.scars.begin(),b.scars.end(),[](const Scar& s){return s.foundation && s.halfX==15;}),
          "3x3 construction site left no foundation");
}

void botDebris(Client& c) {
    c.reset(Arena::Pier);
    auto& b=c.battle;
    b.autoplay={};
    auto& bot=b.units[2];
    bot.role=Role::LaserBot;
    bot.incoming=bot.maxHp*2;
    c.camera.center(bot.pos);
    for(int i=0;i<3*tickRate;++i) c.stepWorld();
    check(b.remains.size()==1 && b.remains.front().role==Role::LaserBot &&
          !b.remains.front().fallenSoldier(),"bot lost its mechanical debris");
    c.groundMarks(b,c.camera,false);
    check(std::none_of(c.frame.ground.begin()+groundTiles*groundTiles,
                       c.frame.ground.begin()+int(c.frame.ground.front().z),bloodMark),
          "robot left a human blood pool");
    for(int i=0;i<3*tickRate;++i) c.stepWorld();
    check(b.remains.empty(),"expired robot debris retained");
}

void boundedHistory(Client& c) {
    c.reset(Arena::Pier);
    auto& b=c.battle;
    b.autoplay={};
    b.units.clear();
    check(b.remains.empty() && b.scars.empty(),"new match retained old damage");
    // Generate many independent artillery contacts without engaging the AI.
    // The local contact grid is offset in each pass to move the eviction ring.
    const auto bombard=[&](int offset) {
        b.effects.clear();
        for(int i=0;i<64*64;++i) {
            const Vec3 point{float((i%64)*10-320+offset),0,float((i/64)*10-320)};
            b.effects.push_back({Fx::Cannon,point,point,0,.55f,1.f});
        }
        b.step();
    };
    bombard(0);
    check(b.scars.size()==scarBudget,"scar stress did not reach cap");
    const auto* memory=b.scars.data();
    for(int n=1;n<5;++n) bombard(n*4);
    check(b.scars.size()==scarBudget && b.scars.data()==memory,"scar memory grew with bombardment");
    b.effects.clear();
    for(int round=0;round<100;++round) {
        const auto* previous=b.remains.data();
        for(int i=0;i<512;++i)
            b.effects.push_back({Fx::Wreck,{},{},0,1.9f,1.85f,Role::Brawler});
        b.retireEffects(1.f/tickRate);
        check(b.effects.empty() && b.remains.size()==remainsBudget,"resting wreck cap failed");
        check(!round || b.remains.data()==previous,"resting poses reallocated");
    }
    b.retireEffects(7.f);
    check(b.remains.empty(),"survivors after lifetime expiry");
    // Reserved vertex buffers can stay warm. Their capacity must stop
    // growing even if the whole history is in the camera frustum.
    const auto p=b.bases[0];
    c.camera.focus=p;
    c.trails.assign(4096,Client::Trail{p,{2.4f,0,0},1,b.ticks-13,.71f});
    c.drawDust(b,c.camera,false);
    check(c.frame.sprites.size()==900*6,"dust vertex cap");
    c.frame.sprites.clear();
    c.drawDust(b,c.camera,false,true);
    check(c.frame.sprites.size()==96*6,"balanced dust cap");
    const auto capacity=c.frame.sprites.capacity();
    for(int pass=0;pass<150;++pass) {
        c.frame.sprites.clear();
        c.drawDust(b,c.camera,false);
        check(c.frame.sprites.size()==5400 && c.frame.sprites.capacity()==capacity,"dust buffer grew");
    }
    c.frame.sprites.clear();
    c.trails.assign(1,Client::Trail{p,{0,0,2.9f},2,b.ticks-7,1});
    c.drawDust(b,c.camera,false);
    check(c.frame.sprites.size()==6,"walker foot did not kick up dust");
    c.frame.sprites.clear();
    c.trails.front().tick=b.ticks-2*tickRate;
    c.drawDust(b,c.camera,false);
    check(c.frame.sprites.empty(),"old contact still emitted dust");
    std::cout<<"20,480 impact events, 51,200 wrecks, 150 saturated dust frames. "
             <<scarBudget<<" scars, "<<remainsBudget<<" resting poses, "<<capacity<<" reserved effect vertices.\n";
}

// Optional hardware run. Replay one deterministic engagement twice on a
// single device to separate first-use caches from per-battle growth.
#if defined(_WIN32) || defined(__APPLE__)
void renderStress(Client& c,const std::filesystem::path& bin,const std::filesystem::path& shot) {
#ifdef _WIN32
    using Microsoft::WRL::ComPtr;
    Graphics request{};
    request.api=Api::Vulkan;
    const auto cfg=candidates(request).front();
#else
    Graphics cfg{};
    cfg.api=Api::Metal;
#endif
    Renderer renderer(nullptr,bin,c.hud.makeAtlas(),cfg);
    c.renderer=&renderer;
    c.camera.resize(1280,720);
    c.audio.mute(true);
    c.reset(Arena::Pier);
    std::cout<<std::fixed<<std::setprecision(1);
#ifdef _WIN32
    ComPtr<IDXGIFactory1> factory;
    ComPtr<IDXGIAdapter1> gpu;
    ComPtr<IDXGIAdapter3> adapter;
    if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) && cfg.adapter>=0 &&
       SUCCEEDED(factory->EnumAdapters1(UINT(cfg.adapter),&gpu))) gpu.As(&adapter);
    std::cout<<"pass sec privateMiB gpuLocalMiB";
#else
    std::cout<<"pass sec footprintMiB";
#endif
    std::cout<<" marksCapacity spriteCapacity trailOrigins scars remains\n";
    for(int pass=1;pass<=2;++pass) {
        c.exhibition.reset();
        c.menuOrigins.clear();
        c.menuTrails.clear();
        c.goHome(false);
        for(int frame=1;frame<=900;++frame)
#ifdef __APPLE__
        @autoreleasepool
#endif
        {
            c.update(.1f);
            c.compose();
            const auto& battle=c.exhibition->battle;
            check(c.frame.gpuParticles && c.frame.sprites.empty() &&
                  c.frame.particles.size()<=Sprites::budget/6,"invalid particle stream");
            check(battle.remains.size()<=remainsBudget && battle.scars.size()<=scarBudget &&
                  c.menuTrails.size()<=4096,"live history exceeded limits");
            check(renderer.draw(c.frame,{})==DrawResult::Presented,"offscreen presentation failed");
            if(frame%150) continue;
            std::cout<<pass<<' '<<frame/10<<' ';
#ifdef _WIN32
            PROCESS_MEMORY_COUNTERS_EX memory{};
            check(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),
                                       sizeof(memory))!=FALSE,"process memory counters unavailable");
            DXGI_QUERY_VIDEO_MEMORY_INFO info{};
            const bool local=adapter && SUCCEEDED(adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info));
            std::cout<<memory.PrivateUsage/1048576.<<' '<<(local?info.CurrentUsage/1048576.:-1.);
#else
            task_vm_info_data_t info{};
            mach_msg_type_number_t count=TASK_VM_INFO_COUNT;
            check(task_info(mach_task_self(),TASK_VM_INFO,reinterpret_cast<task_info_t>(&info),&count)
                  ==KERN_SUCCESS,"process footprint unavailable");
            std::cout<<info.phys_footprint/1048576.;
#endif
            const auto capacity=c.frame.gpuParticles?c.frame.particles.capacity():c.frame.sprites.capacity();
            std::cout<<' '<<c.frame.ground.capacity()<<' '
                     <<capacity<<' '<<c.menuOrigins.size()<<' '<<battle.scars.size()<<' '
                     <<battle.remains.size()<<'\n';
        }
    }
    std::cout<<renderer.gpuName()<<'\n';
    if(!shot.empty()) check(renderer.draw(c.frame,shot)==DrawResult::Presented,"offscreen PNG failed");
    c.renderer=nullptr;
}
#endif
}

#ifdef _WIN32
int wmain(int argc,wchar_t** argv) {
#elif defined(__APPLE__)
int main(int argc,char** argv) {
#else
int main() {
#endif
    try {
        auto client=std::make_unique<tc::Client>();
        harvestCursor(*client);
        projectileTiming(*client);
        flameVisibility(*client);
        casualties(*client);
        botDebris(*client);
        boundedHistory(*client);
#ifdef _WIN32
        if(argc>1) {
            check((argc==3 || argc==4) && std::wstring_view(argv[1])==L"--render",
                  "usage: effects_tests --render bin-directory [image.png]");
            check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)),"COM initialization failed");
            renderStress(*client,std::filesystem::path(argv[2])/"assets",argc==4?argv[3]:L"");
            CoUninitialize();
        }
#elif defined(__APPLE__)
        if(argc>1) @autoreleasepool {
            check((argc==3 || argc==4) && std::string_view(argv[1])=="--render",
                  "usage: effects_tests --render bin-directory [image.png]");
            renderStress(*client,argv[2],argc==4?argv[3]:"");
        }
#endif
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
    return 0;
}
