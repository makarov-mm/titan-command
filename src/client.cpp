#include "keys.hpp"
#include <chrono>
#include "layout_ui.hpp"
#include "arena/arena.hpp"
#include "arena/district.hpp"
#include "world/materials.hpp"
#include "mech/locomotion.hpp"

namespace tc {
void drawEffects(Frame& frame,const Camera& camera,const Battle& battle,const WorldData& world);
namespace {
bool includes(const std::vector<int>& ids, int id) { return std::find(ids.begin(),ids.end(),id)!=ids.end(); }
// Group vehicles by their job, not by chassis, paint or blueprint name.
// A second laser and a different roof mount change a custom tank's role.
int unitClass(const Unit& u) {
    if(u.role==Role::Gunboat || u.role==Role::Helicopter)
        return (u.role==Role::Gunboat?40:48)+u.design.left;
    if(u.role==Role::Custom)
        // Keep selection IDs below the setup actions, including new roof types.
        // Walkers that can deploy are a separate group from regular gun rigs.
        return 80+18*int(siegeWalker(u))+3*u.design.roof+u.design.left+u.design.right;
    return int(u.role);
}
int tile(float coordinate) {
    return std::clamp(int((coordinate+kLimit)/groundTileSize),0,groundTiles-1);
}

Reflection facadeReturn(const Battle& world,const Camera& view,Vec3 source) {
    // Measure the excess path via a nearby facade relative to the direct
    // sound. Only visible buildings can affect the return through the fog.
    constexpr float reach=38;
    float best=reach*reach;
    Vec3 point{};
    const auto test=[&](Vec3 center,Vec3 half) {
        const auto relative=source-center;
        if(std::abs(relative.x)>reach+half.x || std::abs(relative.z)>reach+half.z) return;
        Vec3 face=center;
        for(int i:{0,1,2}) face[i]+=std::clamp(relative[i],-half[i],half[i]);
        const float d=lengthSq(face-source);
        if(d>1 && d<best && world.canSee(0,center)) {best=d;point=face;}
    };
    const auto& lots=titan::coverFor(world.ground());
    for(int i=0;i<citySiteCount;++i)
        if(world.city[i].hp>0 && !world.city[i].bridge) test(lots[i].center,lots[i].half);
    for(const auto& site:world.buildings) {
        if(site.hp<=0 || site.progress<1 || wallType(site.type)) continue;
        const auto box=foundation(site);
        test(box.center,box.half);
    }
    if(best>=reach*reach) return {};
    const float d=std::sqrt(best);
    const float detour=d+length(point-view.focus)-length(source-view.focus);
    const float pan=view.screen(point).x/std::max(1.f,view.width-view.sidebar)*2-1;
    return {detour/343.f,pan,.32f*(1.f-d/reach)};
}

// Fit daylight to the portion of the map visible in this frame. Padding
// keeps nearby off-screen shadow casters, the snapped origin avoids shimmer.
void daylight(Uniforms& scene,const Camera& cam,bool studio) {
    // A low sun from the left of the default view. It lights one of the two
    // visible facades and lays the shadow of each building across the ground.
    const auto sun=studio?normalize(Vec3{.62f,1.02f,-.34f}):normalize(Vec3{.64f,.62f,.46f});
    Aabb bounds;
    constexpr float border=kLimit+42.f;
    for(float x:{0.f,cam.width-cam.sidebar}) for(float y:{0.f,cam.height}) {
        const auto p=cam.atHeight({x,y},0);
        bounds.add(Vec3{std::clamp(p.x,-border,border),0,std::clamp(p.z,-border,border)});
    }
    const float radius=studio?19.f:std::max(80.f,length(bounds.extent())+56.f);
    const float distance=std::max(310.f,1.8f*radius);
    const Vec3 origin=studio?Vec3{}:bounds.center();
    scene.light=orthographicReversed(radius,radius,2.f,2*distance+10)*
        viewMatrix(origin+sun*distance,-sun,{0,1,0});
    if(!studio) for(int axis:{0,1}) {
        float& offset=scene.light.col[3][axis];
        offset=std::round(offset*(shadowSize*.5f))/(shadowSize*.5f);
    }
    scene.sun={sun,0};
    scene.grid={kLimit,groundTileSize,float(groundTiles),studio?1.f:radius/185.f};
}
}
void Client::reloadScene() {
    renderedArena=Arena::Count;
    if(panel==Panel::Maps && charts.landscape && !charts.newLandscape) loadWorld(charts.landscape->ground());
    else loadWorld(inField()?charts.field->ground():mainBackground?titan::Ground{battle.arena}:battle.ground());
}
Client::WorldMesh::WorldMesh(titan::Ground ground) {
    buildArena(data,ground);
    MeshBuilder quad;
    quad.quad({-1,0,1},{1,0,1},{1,0,-1},{-1,0,-1});
    plane={data.mesh.indexCount(),quad.mesh.indexCount()};
    data.mesh.append(quad.mesh);
    models.build(data);
}
bool Client::worldReady(titan::Ground ground) const {
    return renderedArena==ground.arena && !world.chunks.empty() &&
           (ground.layer?renderedTerrain==ground.layer->stamps:renderedTerrain.empty());
}
bool Client::prepareMapMesh() {
    if(!renderer) return true;
    const auto ground=charts.landscape->ground();
    const bool ready=worldReady(ground);
    if(pendingMesh.valid()) {
        if(pendingMesh.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return ready;
        if(!ready && pendingArena==ground.arena && pendingLayer.get()==ground.layer) {
            loadWorld(ground);
            return true;
        }
        (void)pendingMesh.get(); // A newer selection superseded this build.
        pendingLayer.reset();
    }
    if(ready) return true;
    pendingArena=ground.arena;
    pendingLayer=charts.landscape->landform;
    // The worker owns the immutable terrain. The renderer and all client
    // state, including the live battle, remain on the presentation thread.
    pendingMesh=std::async(std::launch::async,[arena=pendingArena,layer=pendingLayer] {
        return std::make_unique<WorldMesh>(titan::Ground{arena,layer.get()});
    });
    return false;
}
void Client::loadWorld(titan::Ground arena) {
    if(!renderer) return;
    std::unique_ptr<WorldMesh> next;
    if(pendingMesh.valid()) {
        auto built=pendingMesh.get();
        if(pendingArena==arena.arena && pendingLayer.get()==arena.layer) next=std::move(built);
        pendingLayer.reset();
    }
    if(worldReady(arena)) return;
    if(!next) next=std::make_unique<WorldMesh>(arena);
    renderer->upload(next->data.mesh);
    next->data.mesh={};
    frame.draws.clear(); // Old ranges no longer address the uploaded mesh.
    world=std::move(next->data);
    models=std::move(next->models);
    water=studio=next->plane;
    renderedArena=arena.arena;
    renderedTerrain.clear();
    if(arena.layer) renderedTerrain=arena.layer->stamps;
}
void Client::reset(Arena arena,bool demo,Skirmish options,const SectorMap* chosen) {
    if constexpr(demoEdition) {
        if(options.mission && options.mission!=trainingMission) return;
        chosen=nullptr; // Always reconstruct a built-in layout, including on restart.
    }
    reportSeat=0;
    reportView={};
    if(archive.recording) recordFrame(true);
    mainBackground=canContinue=false;
    gameSpeed=1;
    tickBudget=0;
    closeChat();
    radio={};
    audio.clearRadio();
    audio.startMission();
    exhibition.reset();
    menuTrails.clear();
    menuOrigins.clear();
    ambienceDelay=mechanicalDelay=impactGuard=0;
    charts.field.reset();
    if(!chosen || chosen->arena!=arena || chosen->compact!=options.compact || !chosen->valid()) charts.choose(arena,options.compact);
    else charts.choice=*chosen;
    charts.active=charts.choice;
    charts.activeFile=charts.chosenFile;
    battle.reset(arena,options,&charts.active);
    camera.mapLimit=sectorLimit(battle.settings.compact);
    prepareSetup();
    tool=None;
    battle.autoplay[0]=demo;
    loadWorld(battle.ground());
    cancelDrag();
    trails.clear();
    trailOrigins.clear();
    groups={};
    formationMode=Formation::Box;
    refitting=refitPad=-1;
    lastUnit=-1;
    selected.clear();
    if(!demo) for(auto& u:battle.units) if(u.team==0 && (isVehicle(u.role) || u.role==Role::Tank)) selected.push_back(u.id);
    camera.turn=1;
    camera.sidebar=330*scale();
    camera.center(onGround(battle.ground(),battle.bases[0]+Vec3{0,0,-26}));
    staging=!demo;
    panel=previous=Panel::None;
    hideUI=attackMode=false;
    markerAge=2;
    noticeTime=0;
    tab=Tab::Base;
    selectedBuilding=-1;
    placing=Structure::Count;
    page=0;
    berths.clear();
    nextBerthCheck=0;
}
// Tire and tread history is cosmetic. Fast-forwarding a capture and
// playing the same number of live ticks must leave the same surface marks.
constexpr int trailLife=9*tickRate;
constexpr int snowLife=15*tickRate;
static void sampleTracks(const Battle& battle,std::deque<Client::Trail>& trails,
                         std::unordered_map<int,Client::TrailOrigin>& trailOrigins) {
    using TrailOrigin=Client::TrailOrigin;
    // The title can advance several ticks in one frame and skip an exact
    // second boundary. Expire by age so dead actors never accumulate.
    std::erase_if(trailOrigins,[&](const auto& e){return battle.ticks-e.second.lastSeen>=tickRate;});
    const auto stamp=[&](Vec3 p,Vec3 axis,int drive,float blood=0.f) {
        const auto surface=battle.currentSurface(p);
        if(surface==Surface::Water) return;
        const float pressure=surface==Surface::Mud?1.f:surface==Surface::Soil?.71f:.37f;
        if(trails.size()>=4096) trails.pop_front();
        trails.push_back({p,axis,drive,battle.ticks,pressure,blood,battle.weather.snow});
    };
    for(const auto& u:battle.units) {
        if (!isLand(mobility(u))) continue;
        if(!battle.canSeeUnit(0,u)) {
            trailOrigins.erase(u.id);
            continue;
        }
        const bool onFoot=infantry(u.role);
        const float pi=kPi<float>;
        const float phase=u.role==Role::Harvester?u.phase*(2*pi/10.f):u.phase;
        const int contact=onFoot?int(u.phase/1.625f+.5f):int(phase/pi);
        auto& start=trailOrigins.try_emplace(u.id,TrailOrigin{u.pos,contact}).first->second;
        start.lastSeen=battle.ticks;
        auto delta=u.pos-start.pos;
        delta.y=0;
        if(onFoot || baseDrive(u.design.drive)==2) {
            if(contact==start.step) continue;
            start={u.pos,contact,0,battle.ticks};
            if(lengthSq(u.velocity)<.01f || lengthSq(delta)>100.f) continue;
            if(onFoot) {
                const auto fwd=normalize(u.velocity);
                const auto offset=Vec3{-fwd.z,0,fwd.x}*(contact%2?.28f:-.28f);
                stamp(u.pos+offset+fwd*.65f,fwd*.85f,3);
                continue;
            }
            // Ask the animation solver for the planted shoe. The Strider's
            // second pair lands on the opposite side in the same half-cycle.
            const bool four=u.role==Role::Strider || siegeWalker(u);
            const Vec3 rear=transformVector(mech::ry(-u.baseYaw),mech::Z*2.02f);
            for(int j=0;j<1+int(four);++j) {
                RigInput v{u.pos,u.velocity,u.role==Role::Harvester?u.baseYaw:u.yaw,u.pitch,
                           phase+pi*j,u.recoil,u.hurt,0,battle.time,u.kit};
                if(four) v.pos+=j?rear:-rear;
                v.arena=battle.ground();
                RigPose pose;
                mech::locomotion(pose,u.team==0?0:1,v);
                const auto& sole=pose.parts[mech::ShoeL+(contact+j)%2];
                stamp(transformPoint(sole,{}),transformVector(sole,-mech::Z*2.9f),2);
            }
        } else {
            if(lengthSq(delta)<4.f) continue;
            if(lengthSq(delta)<49.f) {
                const Vec3 mid=(start.pos+u.pos)*.5f;
                if(baseDrive(u.design.drive)==1) {
                    // Sign selects the tread on the side of the impact.
                    // Carry a diminishing stain for about ten metres.
                    const auto fwd=normalize(delta);
                    const auto side=Vec3{fwd.z,0,-fwd.x};
                    const auto crossBody=[&](const Effect& e) {
                        if(!e.fallenSoldier() || e.age<.25f || e.age>4.8f) return;
                        const auto d=e.from-mid;
                        const float across=dot(d,side);
                        if(std::abs(across)<4.03f && std::abs(dot(d,fwd))<.5f*length(delta)+1.f &&
                           battle.canSee(0,e.from))
                            start.blood=across<0?-1.f:1.f;
                    };
                    for(const auto& e:battle.remains) crossBody(e);
                    for(const auto& e:battle.effects) crossBody(e);
                }
                stamp(mid,delta,baseDrive(u.design.drive),start.blood);
                start.blood=std::copysign(std::max(0.f,std::abs(start.blood)-length(delta)*.102f),start.blood);
            } else start.blood=0;
            start.pos=u.pos;
        }
    }
    while (!trails.empty() && battle.ticks-trails.front().tick>=
           trailLife+snowLife*std::min(trails.front().snow,battle.weather.snow))
        trails.pop_front();
}
void Client::stepWorld() {
    if(networked) duel->advance(battle); else battle.step();
    if(!networked && !archive.playing) {
        if(training()) trainStep();
        if(!editorTest) tc::archive::autosave(*this);
    }
    if(battle.ticks%6==0) sampleTracks(battle,trails,trailOrigins);
}

void Client::advanceFrame(float elapsed) {
    update(elapsed);
    if(!playing()) {tickBudget=0;return;}
    tickBudget+=double(elapsed)*tickRate*(speedAvailable()?gameSpeed:1);
    while(tickBudget>=1 && playing()) {
        tickBudget-=1;
        tick();
    }
}

void Client::syncPausePanel() {
    if(!networked || !duel->ready) return;
    const bool paused=duel->pauseOwner()>=0 || duel->pauseRequested();
    // A settings or help screen may be open when another player resumes.
    if(panel==Panel::Settings) optionsReturn=paused?Panel::Pause:Panel::None;
    if(panel==Panel::Languages || panel==Panel::Help) previous=paused?Panel::Pause:Panel::None;
    if(paused && panel==Panel::None) {
        cancelDrag();
        hideUI=false;
        panel=Panel::Pause;
    } else if(!paused && panel==Panel::Pause) panel=Panel::None;
}

void Client::tick() {
    if(networked) {
        const bool step=duel->before(*this);
        syncPausePanel();
        if(!step) {
            if(networked) duel->present(*this);
            return;
        }
    }
    if(archive.playing && !archive.stepping) {playFrame();return;}
    if(archive.recording) recordFrame();
    // Defeat turns off autopilot inside stepWorld, even for an exhibition.
    const bool observing=battle.autoplay[0];
    std::array<int,drillCount> owners;
    for(int i=0;i<drillCount;++i) owners[i]=battle.relays[i].owner;
    // Compare only allied ownership and Engineer jobs. Events in unseen
    // hostile districts must not reveal changes behind the fog.
    std::array<bool,citySiteCount> held{},rebuilding{},localCrew{};
    for(int i=0;i<citySiteCount;++i) {
        const auto& site=battle.city[i];
        if(site.depot) held[i]=battle.allied(0,site.owner);
        if(site.bridge && site.worker>=0) if(auto u=battle.find(site.worker)) {
            rebuilding[i]=battle.allied(0,u->team);
            localCrew[i]=u->team==0;
        }
    }
    // Check each pending takeover after damage and ownership changes. An
    // Engineer who finishes this tick may no longer be present afterwards.
    const auto oldWorks=battle.works;
    std::vector<int> captures;
    for(const auto& u:battle.units) if(u.servicing && u.capturing && !u.team)
        captures.push_back(u.repairId);
    stepWorld();
    const bool localRadio=!battle.autoplay[0] && !battle.defeated[0] && battle.winner<0 &&
                          panel==Panel::None && !mainBackground;
    auto report=[&](Line line,Report event) {
        if(localRadio) if(auto tx=radio.report(line,event,clock);tx!=Line::Count) audio.say(tx,false);
    };
    const bool full=battle.capacity[0]>0 && battle.credits[0]>=battle.capacity[0];
    if(radio.outage!=battle.lowPower()) {
        radio.outage=battle.lowPower();
        announce(radio.outage?Line::GridLow:Line::GridUp);
    }
    if(localRadio && battle.ticks==1) {
        if(battle.settings.doctrine[0]==Doctrine::Union) audio.say(Line::UnionRoll,false);
        if(battle.settings.doctrine[0]==Doctrine::Caravan) audio.say(Line::CaravanRoll,false);
    }
    if(full && !radio.storageFull) announce(Line::StorageFull);
    radio.storageFull=full;
    if(impactGuard<=0 && localRadio && battle.baseHitAt[0]==battle.ticks) {
        audio.play(Cue::Warning);
        announce(Line::BaseHit);
        impactGuard=11.f;
    }
    if(placing==Structure::Shipyard && battle.ticks>=nextBerthCheck) {
        berths=battle.berths();
        nextBerthCheck=battle.ticks+15;
    }
    if(!battle.autoplay[0]) {
        // Count actual completions, even if another building fell on this tick.
        Line built=Line::Count;
        for(const auto& b:battle.buildings) if(!b.team && b.completedAt==battle.ticks)
            built=combineBuilds(built,Radio::construction(b.type));
        if(built!=Line::Count) {
            audio.play(Cue::Ready);
            announce(built);
            commandMessage("Construction complete");
        }
        bool claimed=false;
        for(int i=0;i<2;++i) if(oldWorks[i].active && !battle.works[i].active && oldWorks[i].claimant==0)
            claimed=true;
        if(claimed || std::any_of(captures.begin(),captures.end(),[&](int id) {
            const auto* site=battle.building(id);
            return site && !site->team;
        })) {
            audio.play(Cue::Captured);
            report(Line::TechTake,Report::Objective);
            commandMessage("Building captured");
        }
    }
    if(localRadio && battle.ticks%6==0)
        if(auto tx=radio.observe(battle,clock);tx!=Line::Count) audio.say(tx,false);
    // Trigger once on the flight clock, including accelerated games. Sample
    // the same arc as the renderer and never pan toward an unseen endpoint.
    if(!muted) for(const auto& e:battle.effects) {
        if(!e.flybyDue()) continue;
        const auto start=e.trajectory(.24f), end=e.trajectory(.88f);
        if(!battle.canSee(0,start) || !battle.canSee(0,end) || lengthSq(end-start)<18.f*18.f) continue;
        const auto mid=e.trajectory(.56f);
        const float distance=length(mid-camera.focus);
        if(distance>132 || !battle.canSee(0,mid)) continue;
        const auto pan=[&](Vec3 p) {
            return std::clamp(2.f*camera.screen(p).x/std::max(1.f,camera.width-camera.sidebar)-1.f,-.97f,.97f);
        };
        audio.play(Cue::Flyby,pan(start),.84f*(1.f-distance/132.f),{},pan(end));
    }
    // A volley needs one return path per weapon class, not one per gun.
    struct Loudest { Vec3 pos{}; float pan{},volume{}; };
    std::array<Loudest,unsigned(Cue::Count)> shots{};
    for(auto& e:battle.effects) if(e.age==0) {
        // A gun hidden in the dark or inside a jammer stays hidden, but a hit
        // on a visible target is never silent.
        const bool known=battle.allied(0,e.team) || battle.canSee(0,e.from);
        if(!known && !battle.canSee(0,e.to)) continue;
        const Vec3 soundPosition=known?e.from:e.to;
        auto p=camera.screen(soundPosition);
        const float field=std::max(1.f,camera.width-camera.sidebar);
        const float pan=std::clamp(p.x/field*2-1,-.94f,.94f);
        const float distance=length(soundPosition-camera.focus);
        const float volume=.88f/(1+distance*distance/34000.f);
        const auto record=[&](Cue cue) {
            auto& out=shots[unsigned(cue)];
            if(volume>out.volume) out={soundPosition,pan,volume};
        };
        switch(e.kind) {
            case Fx::Refit: case Fx::Spawn:
                if(!e.team && !battle.autoplay[0]) {
                    if(localRadio && e.kind==Fx::Spawn && e.role!=Role::Carrier) {
                        Unit recruit;
                        recruit.role=e.role;
                        recruit.design=e.design;
                        speak(recruit,Call::Ready);
                    }
                    if(e.kind==Fx::Refit)
                        report(baseDrive(e.design.drive)==2?Line::BotReady:Line::CrewRefit,Report::Production);
                    audio.play(Cue::Ready);
                    commandMessage(e.kind==Fx::Refit?"Refit complete":"Reinforcement deployed");
                }
                break;
            case Fx::Service:
                if(clock>=nextServiceSound && volume>.18f) {
                    audio.play(e.phase>0?Cue::Ore:Cue::Weld,pan,.6f*volume);
                    nextServiceSound=clock+.86f;
                }
                break;
            case Fx::Slag: record(Cue::Slag); break;
            case Fx::Arc: record(Cue::Discharge); break;
            case Fx::Sonic: if(known) record(Cue::Sonic); break;
            case Fx::Resonance: case Fx::CounterPing: case Fx::Impact:break;
            case Fx::Bullet:record(Cue::Gun);break;
            case Fx::Laser:audio.play(Cue::Laser,pan,volume);break;
            case Fx::Flame:audio.play(Cue::Flame,pan,volume);break;
            case Fx::Cannon:record(Cue::Shell);break;
            case Fx::Rocket:record(Cue::Rocket);break;
            case Fx::Shell:record(Cue::Heavy);break;
            case Fx::Wreck:
                if(!e.fallenSoldier()) record(e.structure!=Structure::Count?Cue::Collapse:Cue::Explosion);
                break;
            case Fx::Explosion:record(e.phase>0?Cue::Collapse:Cue::Explosion);break;
            default:record(Cue::Explosion);break;
        }
    }
    if(!muted) for(unsigned i=0;i<shots.size();++i) if(const auto& s=shots[i];s.volume>0) {
        const auto reflection=s.volume>.18f?facadeReturn(battle,camera,s.pos):Reflection{};
        audio.play(Cue(i),s.pan,s.volume,reflection);
    }
    for(int i=0;i<citySiteCount;++i) {
        const auto& site=battle.city[i];
        if(site.depot && held[i]!=battle.allied(0,site.owner)) {
            audio.play(held[i]?Cue::Invalid:Cue::Captured);
            // The workshop voice lines refer specifically to a garage.
            if(site.depot==Garage) announce(held[i]?Line::DepotLost:Line::DepotTaken);
            commandMessage(serviceNotice(site.depot,held[i]));
        }
        if(rebuilding[i] && site.open && titan::coverFor(battle.ground())[i].kind==titan::CoverKind::NorthApproach) {
            audio.play(Cue::Ready);
            if(localCrew[i]) report(Line::TechDone,Report::Objective);
            commandMessage("Crossing open");
        }
    }
    for(int i=0;i<drillCount;i++) if(owners[i]!=battle.relays[i].owner) {
        const bool heldNow=battle.allied(0,battle.relays[i].owner);
        if(heldNow==battle.allied(0,owners[i])) continue;
        audio.play(heldNow?Cue::Captured:Cue::Invalid);
        if(battle.relays[i].owner==0) report(Line::InfWin,Report::Objective);
        else if(!heldNow) announce(Line::DrillLost);
        commandMessage(heldNow?"Drill captured":"Drill lost");
    }
    if(battle.winner>=0) {
        reportView={};
        reportSeat=networked?duel->seat:battle.guestLayout;
        if(networked) duel->finish();
        networked=false;
        if(archive.recording) recordFrame(true);
        audio.clearRadio();
        const int mission=battle.settings.mission;
        if(!observing && !archive.playing && !networked && battle.winner==0 &&
           mission>=profile.campaign && mission<=campaignCount && mission<campaignCount) {
            profile.campaign=mission+1;
            if(!profile.file.empty() && !profile.write()) commandMessage("Cannot save settings",true);
        }
        if(!observing) announce(battle.allied(0,battle.winner)?Line::MissionWin:Line::MissionLoss);
        panel=Panel::Result;
        hideUI=false;
        audio.play(battle.allied(0,battle.winner)?Cue::Victory:Cue::Defeat);
    }
    // Audio and victory see only the synchronized tick. Selection and subsequent
    // clicks see all local orders that are still waiting for their turn.
    if(networked) duel->present(*this);
    if(auto site=battle.building(selectedBuilding);(!site || site->team) &&
       !(battle.occupants(selectedBuilding) && battle.shelterOwner(selectedBuilding)==0)) selectedBuilding=-1;
    std::erase_if(selected,[&](int id){return !battle.find(id);});
    for(auto& group:groups) std::erase_if(group,[&](int id){return !battle.find(id);});
}
bool Client::showingFinalBlast() const {
    return panel==Panel::Result && battle.winner>=0 &&
        std::any_of(battle.effects.begin(),battle.effects.end(),[this](const Effect& fx) {
            if(fx.kind!=Fx::Wreck || fx.age>=1.65f) return false;
            return battle.settings.victory==VictoryRule::Headquarters ?
                fx.structure==Structure::HQ : fx.structure!=Structure::Count;
        });
}
void Client::soundscape(float seconds) {
    impactGuard-=seconds;
    if(muted || seconds<=0) return;
    if((ambienceDelay-=seconds)<=0) {
        const bool hangar=mainBackground || panel==Panel::Workshop;
        const bool coastal=!hangar && waterDepth(battle.ground(),camera.focus)>-105;
        const float drift=std::sin(clock*.79f);
        const float level=panel==Panel::Pause?.25f:1.f;
        const auto& sky=battle.weather;
        const float gust=smoothstep(2.f,8.f,length(sky.wind));
        audio.play(hangar?Cue::Hangar:coastal?Cue::Surf:Cue::Wind,drift*.51f,
                   level*(hangar?1.f:coastal?.75f+.25f*gust:.43f+.57f*gust));
        if(!hangar && sky.rain>.01f) audio.play(Cue::Rain,-.36f*drift,level*sky.rain);
        ambienceDelay=coastal?1.86f:2.08f;
    }
    if(!playing() || (mechanicalDelay-=seconds)>0) return;
    mechanicalDelay=.39f;
    // Keep at most one visible source per mechanical layer. This makes a
    // column sound near or far without its loudness scaling with army size.
    struct Emitter { float distance=204.f,pan{},gain{}; };
    std::array<Emitter,unsigned(Cue::Count)> sources{};
    const float width=std::max(1.f,camera.width-camera.sidebar);
    const auto atDepot=[&](int id) {
        return std::any_of(battle.city.begin(),battle.city.end(),[id](const CitySite& site){
            return site.depot && site.depot!=Hospital && site.worker==id;
        });
    };
    for(const auto& u:battle.units) {
        if(!battle.canSeeUnit(0,u)) continue;
        const auto v=camera.screen(u.pos);
        if(v.x<0 || v.y<0 || v.x>width || v.y>camera.height) continue;
        const float d=length(u.pos-camera.focus);
        auto emit=[&](Cue cue,float gain=1.f) {
            auto& source=sources[unsigned(cue)];
            if(d<source.distance) source={d,v.x/width*2-1,gain};
        };
        if(u.servicing || u.refitTicks>0 || (u.crossing>=0 && u.path.empty()) ||
           (u.hp<u.maxHp && atDepot(u.id))) emit(Cue::Weld);
        else if(u.role==Role::Harvester && u.extraction>0 && u.gathering) emit(Cue::Ore);
        else if(mobility(u)==Mobility::Air) emit(Cue::Rotor);
        else if(u.deployment>0 && u.deployment<1) emit(Cue::Hydraulic);
        else if(lengthSq(u.velocity)>4 && !infantry(u.role)) {
            const auto travel=mobility(u);
            const float throttle=std::clamp(length(u.velocity)/std::max(u.speed,1.f),.3f,1.f);
            if(isLand(travel) && baseDrive(u.design.drive)==2) emit(Cue::Hydraulic,throttle);
            else {
                emit(Cue::Engine,.48f+.52f*throttle);
                if(isLand(travel)) {
                    if(baseDrive(u.design.drive)==1) emit(Cue::Treads,.85f*throttle);
                    const float bumps=battle.currentSurface(u.pos)==Surface::Road?.23f:.71f;
                    emit(Cue::Suspension,bumps*throttle);
                }
            }
        }
    }
    for(unsigned i=0;i<sources.size();++i) if(const auto& s=sources[i];s.distance<204)
        audio.play(Cue(i),s.pan,.76f*s.gain*(1.f-s.distance/220.f));
}
void Client::update(float seconds) {
    if(chatting && !chatAvailable()) closeChat();
    if(!networked && duel) duel->flushFinalTurn();
    if(internetLobby.service) {
        if(panel==Panel::Network) pollInternet();
        else internetLobby.service.reset();
    }
    if(lan.active()) {
        const bool waiting=panel==Panel::Connection && networked && !duel->guest &&
                           duel->waiting();
        if(panel!=Panel::Network && !waiting) lan.close();
        else {
            lan.poll();
            lanPage=std::min(lanPage,std::max(0,int(lan.games().size())-1)/lanRows);
        }
    }
    if(qualityScene) {
        if(!quality.restart) {
            qualityScene->advance(1.f/tickRate);
            const auto& test=qualityScene->battle;
            if(test.ticks%6==0) sampleTracks(test,qualityScene->tracks,qualityScene->origins);
        }
    } else if(mainBackground && !inField() && panel!=Panel::Workshop && exhibition) {
        auto& menu=exhibition->battle;
        const int stamp=menu.ticks/6;
        exhibition->advance(seconds);
        if(menu.ticks/6!=stamp) sampleTracks(menu,menuTrails,menuOrigins);
    }
    soundscape(seconds);
    noticeTime-=seconds;
    markerAge+=seconds;
    clock+=seconds;
    // Keep the battle frozen after victory but finish the last explosion.
    // Running Battle::step here would also apply pending impact damage.
    if(panel==Panel::Result && battle.winner>=0) {
        for(auto& fx:battle.effects) fx.age+=seconds;
        battle.retireEffects(seconds);
    }
    camera.sidebar=hideUI?0.f:330*scale();
    if(!refitTarget() || battle.autoplay[0] || battle.winner>=0) refitting=refitPad=-1;
    if(panel!=Panel::None || mapping || panning) camera.scrollSpeed={};
}

// A tile stores a span into the second half of a variable-size GPU buffer.
// The CPU inserts a mark into every tile touched by its shadow or selection ring.
void Client::groundMarks(const Battle& active,const Camera& cam,bool title) {
    for(auto& bucket:tiles) bucket.clear();
    auto insert=[&](Vec4 v,float x,float z){
        for(int j=tile(v.y-z);j<=tile(v.y+z);++j)
            for(int i=tile(v.x-x);i<=tile(v.x+x);++i) tiles[j*groundTiles+i].push_back(v);
    };
    const auto visible=Frustum::fromMatrix(cam.matrix());
    if(!inField() && panel!=Panel::Maps) for(const auto& trail:(qualityScene?qualityScene->tracks:title?menuTrails:trails)) {
        if(!visible.intersects(trail.mid,8.f) || !active.canSee(0,trail.mid)) continue;
        // Segments are shorter than 7 m. Pack each horizontal component
        // inside a 16 m bin carrying either drive type or remaining opacity.
        const float snow=std::min(trail.snow,active.weather.snow);
        const float age=float(active.ticks-trail.tick)/(trailLife+snowLife*snow);
        const float pressure=lerp(std::min(1.f,trail.strength*(trail.drive==1?1.22f:1.f)),1.f,snow);
        const float fade=pressure*(1-smoothstep(.04f,.25f+.75f*pressure,age));
        const float opacity=std::round(31*fade);
        if(opacity<1) continue; // keep the second component positive, unlike range rings
        const float extent=trail.drive==3?1.f:trail.drive==2?2.5f:7.f;
        insert({trail.mid.x,trail.mid.z,100.f+16*trail.drive+trail.delta.x,
                opacity*16.f+trail.delta.z},extent,extent);
        const float stain=std::round(31*std::abs(trail.blood)*
                          (1-smoothstep(.15f,.84f,float(active.ticks-trail.tick)/trailLife)));
        if(stain>0) insert({trail.mid.x,trail.mid.z,100.f+16*(trail.blood<0?4:5)+trail.delta.x,
                            stain*16.f+trail.delta.z},extent,extent);
    }
    // Shore distance is horizontal. Only surface hits disturb the water
    // plane (Y=0), including hits on the superstructure of a vessel.
    for(const auto& hit:active.effects) {
        if((hit.kind!=Fx::Explosion && hit.kind!=Fx::Impact && hit.kind!=Fx::Wreck) ||
           hit.duration<=0 || hit.age>=std::min(1.f,hit.duration) || hit.to.y>=12.f || !visible.intersects(hit.to,19.f) ||
           !active.canSee(0,hit.to) || waterDepth(active.ground(),hit.to)<.45f) continue;
        insert({hit.to.x,hit.to.z,-86.f,hit.age/std::min(1.f,hit.duration)},19.f,19.f);
    }
    // Negative size bands identify craters, old foundations, blood and ore.
    for(const auto& mark:active.scars) {
        if(!visible.intersects(mark.pos,mark.halfX*2) || !active.canSee(0,mark.pos)) continue;
        insert({mark.pos.x,mark.pos.z,(mark.foundation?-200.f:-100.f)-mark.halfX,mark.halfZ},
               mark.halfX*1.62f,mark.halfZ*1.62f);
    }
    // Fine ore discolors the ground of a mineral field until it is worked
    // out. The weight adds two for gems to the share that is left.
    for(size_t i=0;i<active.fields.size();++i) {
        const auto& ore=active.fields[i];
        const int amount=i<active.knownOre.size()?active.knownOre[i]:ore.amount;
        if(amount<=0 || !visible.intersects(ore.pos,12.f) || !active.explored(0,ore.pos)) continue;
        constexpr float radius=6.6f;
        insert({ore.pos.x,ore.pos.z,-400.f-radius,saturate(float(amount)/ore.initial)+(ore.rich?2.f:0.f)},radius*1.4f,radius*1.4f);
    }
    const auto pool=[&](const Effect& e) {
        if(!e.fallenSoldier() || !visible.intersects(e.from,6.f) || !active.canSee(0,e.from)) return;
        // A visible stain starts on impact, then spreads as the body falls.
        const float radius=lerp(1.55f,2.45f,smoothstep(0.f,.55f,e.age));
        const float stain=1-smoothstep(3.9f,e.restLifetime(),e.age);
        if(stain>.01f) insert({e.from.x,e.from.z,-300.f-radius,stain},radius*1.62f,radius*1.62f);
    };
    for(const auto& e:active.effects) pool(e);
    for(const auto& e:active.remains) pool(e);
    for(const auto& a:active.wildlife) {
        const int elapsed=active.ticks-a.deathTick;
        if(a.deathTick<0 || elapsed>=animalTrailTicks || a.aquatic() ||
           !visible.intersects(a.pos,6.f) || !active.canSee(0,a.pos)) continue;
        const float radius=a.stats().scale*lerp(1.f,2.7f,smoothstep(0.f,40.f,float(elapsed)));
        const float stain=1-smoothstep(float(4*tickRate),float(animalTrailTicks),float(elapsed));
        insert({a.pos.x,a.pos.z,-300.f-radius,stain},radius*1.62f,radius*1.62f);
    }
    // Pool of light below each working lamp. The final component carries
    // both the color temperature (warm 100, cool 200) and footprint.
    for(const auto& lamp:world.lights) {
        const float radius=lamp.radius*.44f;
        // The pool lies on the ground, below the elevated bulb.
        if(!visible.intersects(onGround(active.ground(),lamp.position),radius)) continue;
        const float kind=lamp.color.x>lamp.color.z?100.f:200.f;
        insert({lamp.position.x,lamp.position.z,0.f,kind+radius},radius,radius);
    }
    if(active.night) {
        for(int i=0;i<int(active.street.size());++i) if(active.streetLightOn(i)) {
            const auto p=active.street[i].prop.head();
            const auto tone=active.arena==Arena::Polar?200.f:100.f;
            if(visible.intersects(p,23)) insert({p.x,p.z,0,tone+18},18,18);
        }
        // Direction and length of a headlight cone occupy the two spare
        // mark components. Hidden vehicles must never illuminate the fog.
        auto beam=[&](Vec3 p,float yaw,float reach) {
            if(visible.intersects(p,reach))
                insert({p.x,p.z,-85.f,yaw+10.f*reach},reach,reach);
        };
        for(const auto& u:active.units)
            if(!infantry(u.role) && u.role!=Role::Submarine && mobility(u)!=Mobility::Air &&
               active.canSeeUnit(0,u)) beam(u.pos,wrapAngle(u.baseYaw),21);
        if(!active.lowPower()) for(const auto& b:active.buildings)
            if(!b.team && b.progress>=1 && !b.disabled && (b.type==Structure::HQ || b.type==Structure::Factory)) {
                const float sweep=.93f*std::sin(active.time*.46f+.61f*b.id);
                beam(b.pos,sweep+1.6f,55);
                beam(b.pos,sweep-1.6f,55);
            }
    }
    const auto& terrain=coverFor(active.ground());
    for(const auto& c:terrain) {
        const int i=int(&c-terrain.data());
        if(active.coverActive(i,true))
            insert({c.center.x,c.center.z,-c.half.x,c.half.z},c.half.x+10,c.half.z+10);
        else if(!active.city[i].bridge && active.city[i].knownStage==3)
            insert({c.center.x,c.center.z,-200.f-c.half.x,c.half.z},c.half.x+2,c.half.z+2);
    }
    for(auto& b:active.buildings) {
        if(!active.allied(0,b.team) && !active.canSee(0,b.pos)) continue;
        auto h=spec(b.type).half;
        insert({b.pos.x,b.pos.z,-h.x,b.id==selectedBuilding && !title && !hideUI?-h.z:h.z},h.x+10,h.z+10);
        if(b.type==Structure::Refinery && b.progress>=1.f) {
            const auto dock=unloadPoint(b);
            insert({dock.x,dock.z,0.f,20.f+b.team},6,6);
        }
    }
    // Positive radius with a negative tag marks a coverage area. Store it
    // in the ground grid so hills, shorelines and the perspective share it.
    if(!title && !hideUI && panel==Panel::None) {
        const auto* site=active.building(selectedBuilding);
        const auto type=buildingMode()?placing:site?site->type:Structure::Count;
        if(type!=Structure::Count && (spec(type).range>0 || type==Structure::Jammer ||
           type==Structure::RelayPost || type==Structure::CounterBattery) && (!buildingMode() || action(cursor)==None)) {
            const Vec3 point=buildingMode()?buildPoint():site->pos;
            const float radius=type==Structure::CounterBattery?counterRadius:type==Structure::Jammer?jammerRadius:
                               type==Structure::RelayPost?relayPostRadius:active.defenseRange(type);
            const bool blocked=buildingMode() && active.canBuild(type,point);
            const bool low=active.demand[0]>active.power[0] || (!buildingMode() && site && site->disabled);
            insert({point.x,point.z,radius,blocked?-2.f:low?-3.f:-1.f},radius+12,radius+12);
        }
    }
    const auto& chosen=selectionIndex();
    for(auto& u:active.units) {
        if(!active.canSeeUnit(0,u)) continue;
        if(!title && !hideUI && panel==Panel::None && selected.size()==1 &&
           std::binary_search(chosen.begin(),chosen.end(),u.id) && (mobileJammer(u) || counterTruck(u.role))) {
            const float radius=counterTruck(u.role)?counterRadius:mobileJammerRadius;
            insert({u.pos.x,u.pos.z,radius,-1.f},radius+12,radius+12);
        }
        float r=unitSize(u)*modelScale(u)+.85f;
        insert({u.pos.x,u.pos.z,r,!title && !hideUI && std::binary_search(chosen.begin(),chosen.end(),u.id)?float(1+u.team):0.f},r*2,r*2);
        if((mobility(u)==Mobility::Water || mobility(u)==Mobility::Hover ||
            (isLand(mobility(u)) && waterDepth(active.ground(),u.pos)>0)) && lengthSq(u.velocity)>1.f)
            insert({u.pos.x,u.pos.z,0.f,wrapAngle(u.baseYaw)+(u.design.drive==3?12.f:0.f)},22.f,22.f);
    }
    // A swimming animal pushes a wake without drawing a selection halo.
    for(const auto& a:active.wildlife)
        if(a.aquatic() && a.hp>0 && a.speed>1 && active.canSee(0,a.pos) && visible.intersects(a.pos,22))
            insert({a.pos.x,a.pos.z,0.f,wrapAngle(a.yaw)},22.f,22.f);
    frame.ground.resize(tiles.size());
    size_t i=0;
    for(auto& bucket:tiles) {
        auto start=frame.ground.size();
        frame.ground.insert(frame.ground.end(),bucket.begin(),bucket.end());
        frame.ground[i++]={float(start),float(frame.ground.size()),0,0};
    }
    active.packFog(frame.ground);
    // One layout for every renderer, also used by the vegetation depth pass.
    frame.scene.reconnaissance={frame.ground.front().z,frame.ground.front().w,
                                active.weather.wind.x,active.weather.wind.z};
}
void Client::compose() {
    hoverId=!tool && action(cursor)==None?hit(cursor,-1):-1;
    targeting=attackCursor();
    harvesting=bunkering=false;
    frame.overlay.clear();
    hud.vertices=&frame.overlay;
    hud.uiScale=scale();
    hud.pointer=cursor;
    hud.controls.clear();
    hud.collectControls=panel==Panel::Editor || panel==Panel::Archive;
    hud.contact=panel==held.panel && tab==held.tab && (held.action>=0 || clock<clickUntil)?
        held.at:Vec2{-1,-1};
    struct FinishControls {Hud& hud; ~FinishControls(){hud.settle();}} finish{hud};
    const bool browsing=panel==Panel::Maps;
    if(browsing) {
        const LayoutUI layout(*this);
        charts.prepareLandscape(setup,layout.px(layout.landscapeBox()),clock);
        // A first frame (including --capture) has no previous scene to
        // reuse. Subsequent choices keep the menu interactive while loading.
        if(frame.draws.empty()) loadWorld(charts.landscape->ground());
        else if(!prepareMapMesh()) {
            frame.scene.viewport.x=camera.width;
            frame.scene.viewport.y=camera.height;
            drawPanel();
            return;
        }
    } else if(charts.landscape) {
        charts.landscape.reset();
        charts.inspection.reset();
        loadWorld(inField()?charts.field->ground():mainBackground?titan::Ground{battle.arena}:battle.ground());
    }
    frame.draws.clear();
    frame.sprites.clear();
    frame.particles.clear();
    frame.gpuParticles=renderer!=nullptr;
    frame.testingQuality=quality.running();
    frame.minimumScale=profile.prefs.minimumScale;
    auto& scene=frame.scene;
    scene={};
    const auto& prefs=profile.prefs;
    const auto detail=quality.running()?QualityTest::presets[quality.pass]:QualitySettings::read(prefs);
    scene.limits.z=detail.shadows?0.f:1.f;
    scene.limits.w=detail.reflections?0.f:1.f;
    const bool fieldView=inField();
    const bool title=!browsing && !fieldView && mainBackground && panel!=Panel::Workshop && exhibition;
    const bool shop=panel==Panel::Workshop;
    Camera cam=camera;
    cam.sidebar=hideUI?0.f:330*scale();
    if(browsing) {
        const LayoutUI layout(*this);
        const Rect window=layout.px(layout.landscapeBox());
        cam=charts.survey.backdrop(camera.width,camera.height,{window.x+window.w*.5f,window.y+window.h*.5f});
    }
    const auto& active=browsing?*charts.landscape:fieldView?*charts.field:qualityScene?qualityScene->battle:title?exhibition->battle:battle;
    if(fieldView) {
        charts.view.resize(camera.width,camera.height);
        charts.view.sidebar=hideUI?0.f:360*scale();
        cam=charts.view;
    }
    if(title) {cam.turn=0;cam.sidebar=0;cam.focus=qualityScene?qualityScene->focus:exhibition->focus;}
    if(shop) {
        const auto& d=draft.design;
        cam=camera.workshop(d.harvester,baseDrive(d.drive)==2,493*scale(),workshopPresetCount(*this)>0);
        if(!d.harvester && baseDrive(d.drive)==2 && (d.roof==2 || d.roof==3)) cam.focus.y+=.92f;
    }
    scene.view=cam.matrix();
    scene.lens={cam.focus,cam.inverseDistance()};
    daylight(scene,cam,shop);
    scene.eye={cam.eyeDir(),shop?clock:active.time};
    scene.sun.w=float(active.arena);
    if(!shop) {
        const auto& weather=active.weather;
        scene.weather={weather.clouds,active.night?-1.f:weather.sun,weather.snow,weather.water};
        scene.front={weather.drift.x,weather.drift.z,weather.rain,weather.snowfall};
    }
    scene.viewport={cam.width,cam.height,1/cam.ppm(),!hideUI && (fieldView || (!shop && !browsing && buildingMode()))?buildCell:0.f};
    if(shop) {
        frame.ground.clear();
        frame.draws.push_back({studio,Mat4::scale({560,1,560}), {6,0,0,0},false});
        Unit u{};
        u.role=draft.role();
        if(u.role==Role::Harvester) u.cargo=cargoCapacity*2/3;
        // Leave room under the waterline and below the bomb racks in the studio.
        if(u.role==Role::Gunboat) u.pos.y=1.6f;
        if(u.role==Role::Helicopter) {u.pos.y=3.25f;u.bombs=3;}
        u.design=draft.design;
        u.kit=spec(u.design).kit;
        u.yaw=u.baseYaw=spin;
        u.elevation=.45f;
        models.setColors(frame,battle);
        models.drawUnit(frame,world,u,Arena::Pier,clock,true,workshopDoctrine);
        drawWorkshop();
        return;
    }
    groundMarks(active,cam,title || fieldView || browsing);
    const Frustum frustum=Frustum::fromMatrix(scene.view);
    for(auto& chunk:world.chunks) {
        const Vec3 pad=chunk.castsShadow?Vec3{48,48,48}:Vec3{};
        if(!frustum.intersects({chunk.bounds.lo-pad,chunk.bounds.hi+pad})) continue;
        const auto range=chunk.mesh;
        frame.draws.push_back({range,{},{},chunk.castsShadow});
    }
    if(water.indexCount) {
        const bool ocean=active.arena==Arena::Pier;
        const float reach=kLimit+cam.span()+Camera::fieldHeight+128;
        const auto base=Mat4::translation({0,ocean?-4.f:-48.f,0})*Mat4::scale({reach,1,reach});
        frame.draws.push_back({water,base,{ocean?2.f:7.f,0,0,0},false});
    }
    for(int i=0;i<drillCount;++i) {
        auto& r=active.relays[i];
        const bool seen=active.canSee(0,r.pos);
        scene.relays[i]={r.pos.x,r.pos.z,float(seen?r.owner:-1),title || browsing || hideUI || !seen?0:relayRadius};
    }
    models.draw(frame,world,active,cam);
    if(browsing) {
        illuminate(scene,cam,active);
        drawPanel();
        return;
    }
    if(fieldView) {if(!hideUI) drawField();return;}
    if(prefs.colorAssist && !title) {
        // Relation colors are local to the camera. Network seats, scores and
        // saved faction colors keep their original assignments.
        constexpr Paint self{{.015f,.12f,.64f,0},{.80f,.83f,.86f,0},{.08f,.42f,1,0}};
        constexpr Paint ally{{.03f,.63f,.73f,0},{.03f,.04f,.05f,0},{.22f,1,1,0}};
        constexpr Paint rival{{.84f,.33f,.008f,0},{.04f,.03f,.02f,0},{1,.63f,.02f,0}};
        for(int i=0;i<active.settings.players;++i)
            scene.paint[i]=i==0?self:active.allied(0,i)?ally:rival;
    }
    if(buildingMode() && !wallType(placing) && panel==Panel::None && action(cursor)==None) {
        auto p=buildPoint();
        models.preview(frame,placing,p,active.canBuild(placing,p)==nullptr,
                       placing==Structure::Shipyard?active.shipyardYaw(p):0.f,active.settings.doctrine[0]);
    }
    if(detail.effects || detail.reflections) drawDust(active,cam,title,!detail.effects);
    drawEffects(frame,cam,active,world);
    illuminate(scene,cam,active);
    if(detail.effects || detail.reflections) drawWeather(active,cam,!detail.effects);
    if(!detail.effects) scene.limits.x=std::min(scene.limits.x,reducedLamps);
    if(title || panel==Panel::Settings) {
        if(panel!=Panel::Connection) drawFront();
        if(panel!=Panel::Settings && panel!=Panel::Main) drawPanel();
        return;
    }
    if(showingFinalBlast()) return;
    if(!hideUI && panel!=Panel::Connection && panel!=Panel::Maps && panel!=Panel::Network) drawHud();
    if(panel!=Panel::None) {
        hud.controls.clear();
        drawPanel();
    }
    if(chatAvailable() && (!hideUI || panel==Panel::Pause)) drawChat();
}

Rect Client::minimap() const { LayoutUI l(*this);return l.px(l.box(Mini)); }
bool Client::onMap(Vec2 p) const {
    const auto panelBounds=minimap();
    return !hideUI && panelBounds.contains(p) && RadarProjection(camera,panelBounds).contains(p);
}
Vec2 Client::mini(Vec3 p) const {
    return RadarProjection(camera,minimap()).project(p);
}
Vec3 Client::mapPosition(Vec2 p) const {
    const auto worldPoint=RadarProjection(camera,minimap()).unproject(p);
    const float limit=camera.mapLimit;
    return onGround(battle.ground(),{std::clamp(worldPoint.x,-limit,limit),0,
                                  std::clamp(worldPoint.z,-limit,limit)});
}
int Client::wallAt(Vec3 p) const {
    return battle.wallAt(p);
}
Vec3 Client::buildPoint() const {
    auto p=snapBuild(placing,camera.pick(cursor,battle.ground()));
    if(placing==Structure::Shipyard && battle.canBuild(placing,p)) {
        float nearest=14.f;
        const Vec3 raw=p;
        for(auto site:berths) {
            float distance=length(Vec2{site.x-raw.x,site.z-raw.z});
            if(distance<nearest) {nearest=distance;p=site;}
        }
    }
    return onGround(battle.ground(),p);
}
int Client::hit(Vec2 p,int team) const {
    int result=-1;
    float best=1;
    for(auto& u:battle.units) if(team<0 || team==u.team) {
        if(!battle.allied(0,u.team) && !battle.canSeeUnit(0,u)) continue;
        if(!u.team && u.role==Role::Carrier && team==0) continue;
        const Vec3 center=centerOfUnit(u);
        if(camera.clipW(center)<Camera::minW) continue;
        float radius=std::max(12.f*scale(),camera.ppm(center)*(unitSize(u)*modelScale(u)+1.4f));
        const float d=length(camera.screen(center)-p)/radius;
        if(d<best) {result=u.id;best=d;}
    }
    return result;
}
namespace {
// Compare the front of each box in ray height coordinates. The same test
// covers a building facade, the roof and the elevated end of a bridge.
float boxHeight(const Camera::Ray& ray,Vec3 pos,Vec3 half) {
    const auto at=ray.at(0),dir=ray.slope;
    float enter=-1e4f, leave=1e4f;
    for(int i=0;i<3;++i) {
        if(std::abs(dir[i])<.00001f) {
            if(std::abs(pos[i]-at[i])>half[i]) return -1e5f;
            continue;
        }
        const float a=(pos[i]-at[i])/dir[i],r=half[i]/std::abs(dir[i]);
        enter=std::max(enter,a-r);
        leave=std::min(leave,a+r);
    }
    return enter<=leave?leave:-1e5f;
}
}
int Client::hitBuilding(Vec2 p,int team) const {
    float depth=-1e5f;
    int id=-1;
    const auto ray=camera.ray(p);
    for(auto& b:battle.buildings) if(team<0 || team==b.team) {
        if(!battle.allied(0,b.team) && !battle.canSee(0,b.pos)) continue;
        const auto half=spec(b.type).half;
        const float top=boxHeight(ray,b.pos+Vec3{0,half.y,0},half);
        if(top>depth) {id=b.id;depth=top;}
    }
    return id;
}
int Client::hitCity(Vec2 p) const {
    const auto& terrain=coverFor(battle.ground());
    const auto ray=camera.ray(p);
    float depth=-1e5f;
    int id=-1;
    for(int i=0;i<citySiteCount;++i) {
        const auto& site=battle.city[i];
        if(!site.bridge && site.hp<=0) continue;
        const auto& box=terrain[i];
        if(!battle.cityVisible(0,i)) continue;
        auto half=box.half;
        const auto foot=onGround(battle.ground(),box.center);
        half.y=site.open?1.f:std::max(2.f,damagedPlot(battle.ground(),box,site.stage(),site.depot).half.y-foot.y*.5f);
        const float top=boxHeight(ray,foot+Vec3{0,half.y,0},half);
        if(top>depth) {id=i;depth=top;}
    }
    return id;
}

int Client::action(Vec2 p) const {
    LayoutUI l(*this);
    p=p/l.s;
    if(panel==Panel::Connection) {
        if(networked && duel->multipleInvites())
            for(int id:{InvitePrev,InviteNext}) if(l.box(id).contains(p)) return id;
        if(l.box(LeaveLink).contains(p)) return LeaveLink;
        if(duel->canFill() && l.box(StartWithAI).contains(p)) return StartWithAI;
        if(duel->canStartNow() && l.box(StartNow).contains(p)) return StartNow;
        if((!networked || duel->recovering()) && l.box(FinishOffline).contains(p)) return FinishOffline;
        return Block;
    }
    if(panel==Panel::Network) {
        for(int id:{LobbyBack,InternetTab,LocalTab}) if(l.box(id).contains(p)) return id;
        if(internetLobby.busy()) return Block;
        for(int i=1;i<charts.choice.capacity();++i) if(l.box(SeatPick+i).contains(p)) return SeatPick+i;
        for(int id:{HostLan,HostDirect,BrowseLan,LobbyAddress,ConnectDirect,EightHumans,FillClosed})
            if(l.box(id).contains(p)) return id;
        if(!internetLobby.enabled && l.box(LobbyPort).contains(p)) return LobbyPort;
        const int rows=internetLobby.enabled?(internetLobby.service?int(internetLobby.service->rooms().size()):0)
                                            :int(lan.games().size());
        if(rows>lanRows)
            for(int id:{LanPrev,LanNext}) if(l.box(id).contains(p)) return id;
        for(int i=0;i<lanRows && lanPage*lanRows+i<rows;++i)
            if(l.box(LanRow+i).contains(p)) return LanRow+i;
        return Block;
    }
    if(panel==Panel::Editor || panel==Panel::Archive) return Block;
    if(panel==Panel::Main || panel==Panel::Settings) return frontAction(p);
    if(panel==Panel::Maps) {
        if(directSetup()) for(int id:{HostGame,PeerAddress,JoinGame}) if(l.box(id).contains(p)) return editionLocked(id)?Block:id;
        for(int i=0;i<setup.players;++i) if(l.box(DoctrineChoice+i).contains(p)) return DoctrineChoice+i;
        for(int i=1;i<setup.players;++i)
            for(int id:{SkillChoice+i,StyleChoice+i}) if(l.box(id).contains(p)) return id;
        int startHit=Block;
        float nearest=17.f;
        for(int i=0;i<charts.choice.capacity();++i) {
            const float distance=length(l.startMarker(*this,i)-p);
            if(distance<nearest) {nearest=distance;startHit=SwapStart+i;}
        }
        if(startHit!=Block) return startHit;
        if(l.sectorProjection(*this).contains(p) || (charts.inspection && l.landscapeBox().contains(p)))
            return InspectSector;
        for(int i=0;i<Cartography::pageSize && charts.firstCard()+i<int(charts.library.size());i++)
            if(l.box(Change+i).contains(p)) return Change+i;
        if(charts.library.size()>Cartography::pageSize)
            for(int a:{PageBack,PageForward}) if(l.box(a).contains(p)) return a;
        for(int a:{StartMatch,CancelMatch,NetworkSetup,Fewer,More,EditorOpen,MapLeft,MapRight,NightMode,WeatherChoice})
            if(l.box(a).contains(p)) return editionLocked(a)?Block:a;
        for(int i=0;i<formationCount;i++) if(formation(i).players<=charts.choice.capacity() && l.box(Preset+i).contains(p)) return Preset+i;
        for(int i=0;i<2*setup.players;i++) if(l.box(TeamChoice+i).contains(p)) return TeamChoice+i;
        for(int i=0;i<maxPlayers*setup.players;i++) if(l.box(Swatch+i).contains(p)) return Swatch+i;
        return Block;
    }
    if(panel==Panel::Languages) {
        for(int i=0;i<int(Language::Count);++i) if(l.box(LanguageChoice+i).contains(p)) return LanguageChoice+i;
        return Block;
    }
    if(panel==Panel::Workshop) {
        for(int i=0;i<workshopPresetCount(*this);++i)
            if(l.box(WorkshopPreset+i).contains(p)) return WorkshopPreset+i;
        for(int i=0;i<partsAvailable(draft.design);i++) if(l.box(Part+i).contains(p)) return Part+i;
        for(int a:{Name,Save,Back,CopyPlan,DeletePlan,CombatPlan,HarvesterPlan,ShipPlan,AirPlan})
            if((editing>=0 || (a!=CopyPlan && a!=DeletePlan)) && l.box(a).contains(p)) return a;
        return p.x<l.ws?None:Block;
    }
    if(panel==Panel::Help) return Resume;
    if(showingFinalBlast()) return Block;
    if(chatAvailable() && (!hideUI || panel==Panel::Pause) && l.box(OpenChat).contains(p)) return OpenChat;
    if(panel==Panel::Pause || panel==Panel::Result) {
        if(panel==Panel::Result) {
            if(l.box(ReportToggle).contains(p)) return ReportToggle;
            if(!reportView.summary) {
                for(int i=0;i<reportMetrics;++i) if(l.box(ReportTab+i).contains(p)) return ReportTab+i;
                for(int i=0;i<battle.settings.players;++i) if(l.box(ReportRow+i).contains(p)) return ReportRow+i;
            }
        }
        if(!networked && !editorTest && l.box(FrontArchive).contains(p)) return FrontArchive;
        for(int a:{int(Resume),int(Restart),int(Exit),int(Auto),int(ReturnHome),int(OpenSettings)}) {
            if(!pauseEnabled(*this,a)) continue;
            if(l.box(a).contains(p)) return a;
        }
        return Block;
    }
    if(hideUI) return None;
    if(training() && !staging && !archive.playing && l.box(LessonPanel).contains(p)) {
        if(battle.missionProgress<10 && l.box(LessonSkip).contains(p)) return LessonSkip;
        return LessonPanel;
    }
    if(l.showSpeed && l.box(FastForward).contains(p)) return FastForward;
    if(l.box(Mini).contains(p)) return onMap(p*l.s)?Mini:Block;
    for(int a:{Home,ChooseMap,Languages,Help,Pause,Workshop,RepairTool,SellTool,PowerTool})
        if(l.box(a).contains(p)) return a;
    for(int a:{Disembark,SiegeMode,MineDrop,DeployHQ}) if(l.box(a).contains(p) && l.context(*this,a)) return a;
    if(l.showSetup && battle.settings.mission && !training()) {
        if(battle.settings.mission>1 && l.box(MissionPrev).contains(p)) return MissionPrev;
        if(battle.settings.mission<campaignCount && l.box(MissionNext).contains(p)) return MissionNext;
    }
    if(l.showSetup && l.box(SetupGame).contains(p)) return SetupGame;
    if((staging || tool || buildingMode() || attackMode) && l.box(Begin).contains(p))
        return l.showSetup?Begin:Block;
    if(p.y>=l.h-70 && p.x<l.side) {
        for(int i=0;i<10;++i) if(!groups[i].empty() && l.box(Group+i).contains(p)) return Group+i;
        const auto entries=composition();
        for(int i=0;i<int(entries.size());++i)
            if(l.selectionBox(i,int(entries.size())).contains(p)) return SelectedType+entries[i].kind;
    }
    for(int i=0;i<drillCount;i++) if(l.box(DrillGo+i).contains(p)) return DrillGo+i;
    for(int i=0;i<tabCount;i++) if(l.box(Category+i).contains(p)) return Category+i;
    if(tab==Tab::Designs) {
        if(l.box(Refit).contains(p)) return Refit;
        if(l.box(PrevPage).contains(p)) return PrevPage;
        if(l.box(NextPage).contains(p)) return NextPage;
        if(p.x>=l.side && p.y>=catalogTop+40) {
            const DesignCards plans(*this);
            for(int i=0;i<plansPerPage && plans.page*plansPerPage+i<plans.size();++i) {
                if(l.planBox(i).contains(p)) return Card+i;
                if(l.box(Edit+i).contains(p)) return networked?Block:plans.page*plansPerPage+i<int(plans.saved.size())?Edit+i:Card+i;
            }
        }
    } else for(int i=0;i<cardCount(tab,battle.settings.doctrine[0]);i++) if(l.box(Card+i).contains(p)) return Card+i;
    if(p.x>=l.side) return Block;
    return None;
}
void Client::commandMessage(std::string s,bool error) {
    if(error && s=="Insufficient credits") announce(Line::FundsLow);
    notice=std::move(s);
    noticeTime=2;
    if(error) audio.play(Cue::Invalid);
}
void Client::produce(Role role,Design design,std::string planName,int quantity,bool cancel) {
    if(battle.autoplay[0]) { commandMessage("Press Tab to take command"); return; }
    int changed=0;
    for(;changed<quantity;++changed) {
        if(cancel) {
            if(!orders().cancelOrder(role,design,planName)) break;
        } else if(!orders().produce(role,0,design,planName)) break;
    }
    if(!cancel && changed<quantity) {
        auto issue=battle.canProduce(role,0,design,planName);
        commandMessage(issue?issue:"Invalid order",true);
    }
    if(!changed) return;
    if(cancel) { audio.play(Cue::Debit); commandMessage("Order canceled"); }
    else {
        audio.play(Cue::Queue);
        staging=false;
        if(changed==quantity) noticeTime=0;
    }
}
const Unit* Client::refitTarget() const {
    if(tab!=Tab::Designs || selected.size()!=1 || selected.front()!=refitting) return nullptr;
    return battle.find(refitting);
}
void Client::chooseRefit(int pad) {
    const auto* u=selected.size()==1?battle.find(selected.front()):nullptr;
    if(!u || u->team || !isVehicle(u->role) || u->role==Role::Strider) {
        commandMessage("Select a combat vehicle",true);
        return;
    }
    refitting=u->id;
    refitPad=pad;
    tab=Tab::Designs;
    tool=None;
    attackMode=false;
    placing=Structure::Count;
    page=0;
    for(int i=0;i<int(profile.plans.size());++i) {
        auto d=profile.plans[i].design;
        if(!d.platform && !d.harvester && d.drive==u->design.drive && d.hull==u->design.hull && d!=u->design) {
            page=i/plansPerPage;
            break;
        }
    }
    commandMessage(profile.plans.empty()?"No saved designs":"Choose a compatible design");
}
bool Client::tabAvailable(Tab category) const {
    // Construction and the blueprint library are always browsable. For units
    // use the same prerequisites as the padlocks, independent of credits.
    if(category==Tab::Base || category==Tab::Defense || category==Tab::Designs) return true;
    const auto roles=tabRoles(category,battle.settings.doctrine[0]);
    return std::any_of(roles.begin(),roles.end(),[&](Role role){return !battle.techIssue(role,0,cardDesign(role,battle.settings.doctrine[0]));});
}
void Client::orderCard(int i,bool batch,bool cancel) {
    if(battle.autoplay[0]) {commandMessage("Press Tab to take command");return;}
    if(tab!=Tab::Designs) {
        const auto roles=tabRoles(tab,battle.settings.doctrine[0]);
        if(i>=0 && i<int(roles.size())) produce(roles[i],cardDesign(roles[i],battle.settings.doctrine[0]),{},batch?5:1,cancel);
        return;
    }
    const DesignCards plans(*this);
    const int id=plans.page*plansPerPage+i;
    if(id<0 || id>=plans.size() || (!cancel && id>=int(plans.saved.size()))) return;
    const auto& plan=plans[id];
    if(const auto* u=refitTarget();u && !cancel) {
        if(auto issue=orders().refit(u->id,plan.design,plan.name,refitPad)) {
            commandMessage(issue,true);
            return;
        }
        staging=false;
        commandMessage("Refit ordered");
        if(battle.settings.doctrine[0]==Doctrine::Caravan && battle.find(u->refitPad))
            audio.say(Line::CaravanBay,true);
        else speak(*u,Call::Refit);
        audio.play(Cue::Order);
        refitting=refitPad=-1;
        return;
    }
    produce(plan.role(),plan.design,plan.name,batch?5:1,cancel);
}
void Client::focusSquad() {
    if(selectedBuilding>=cityTargetBase && battle.occupants(selectedBuilding)) {
        camera.center(coverFor(battle.ground())[selectedBuilding-cityTargetBase].center);
        return;
    }
    if(auto b=battle.building(selectedBuilding)) {camera.center(b->pos);return;}
    Vec3 sum{};
    int n=0;
    for(int id:selected) if(auto u=battle.find(id)) { sum+=u->pos; n++; }
    camera.center(n?sum/float(n):battle.bases[0]);
}
void Client::selectAll() {
    selected.clear();
    selectedBuilding=-1;
    for(const auto& u:battle.units)
        if(!u.team && u.role!=Role::Carrier && u.role!=Role::Harvester) selected.push_back(u.id);
    if(selected.empty()) for(const auto& u:battle.units)
        if(!u.team && u.role==Role::Harvester) selected.push_back(u.id);
    if(!selected.empty()) speak(selected,Call::Select);
    audio.play(Cue::Select);
}
void Client::prepareSetup() {
    addressFocused=false;
    setup=battle.rematch();
    setup.wildlifeSeed=0; // A new lobby rolls its own seed. Restarts keep the original world.
    setup.mission=0;
    setup.victory=VictoryRule::AllBases;
    resetNetworkSlots();
    arenaChoice=battle.arena;
    charts.choice=charts.active;
    charts.chosenFile=charts.activeFile;
}
void Client::togglePanel(Panel target) {
    if(demoEdition && (target==Panel::Editor || target==Panel::Network || target==Panel::Connection)) return;
    if(editorTest && target==Panel::Maps) {returnToEditor();return;}
    cancelDrag();
    if(panel==target) {panel=previous;return;}
    if(panel!=Panel::Maps && panel!=Panel::Help && panel!=Panel::Languages) previous=panel;
    if(target==Panel::Maps) {prepareSetup();charts.scan();applyMapChoice();}
    panel=target;
}
bool Client::activate(int a) {
    if(panel==Panel::Result) {
        if(a==ReportToggle) {reportView.summary=!reportView.summary;return true;}
        if(a>=ReportTab && a<ReportTab+reportMetrics) {reportView.metric=a-ReportTab;return true;}
        if(a>=ReportRow && a<ReportRow+battle.settings.players) {
            reportView.hidden^=1u<<(a-ReportRow);
            if(reportView.hidden==(1u<<battle.settings.players)-1) reportView.hidden=0;
            return true;
        }
    }
    if(editionLocked(a)) return true;
    if(editorTest && a==ReturnHome) {returnToEditor();return true;}
    if(editorTest && a==FrontArchive) return false;
    if(a==OpenChat && chatAvailable()) {chatKey(VK_RETURN);return true;}
    if(panel==Panel::Network) return lobbyAction(a);
    if(panel==Panel::Connection) {
        if(a==InvitePrev || a==InviteNext) duel->cycleInvite(a==InviteNext);
        if(a==StartWithAI) duel->fillVacancies(*this);
        if(a==StartNow) duel->startNow(*this);
        if(a==FinishOffline && (!networked || duel->recovering())) duel->offline(*this);
        if(a==LeaveLink) {
            lan.close();
            if(networked && !duel->recovering()) duel->disconnect(*this,"Disconnected");
            else goHome(false);
        }
        return true;
    }
    if((a==MissionPrev || a==MissionNext) && staging && !networked && !archive.playing &&
       battle.settings.mission>0 && !training()) {
        const int next=battle.settings.mission+(a==MissionPrev?-1:1);
        if(next>=1 && next<=campaignCount) startMission(next);
        return true;
    }
    if(a==LessonPanel && training()) {
        auto focus=battle.bases[0];
        if(battle.missionProgress==6) focus=battle.relays[1].pos;
        if(battle.missionProgress==8) for(const auto& u:battle.units) {
            if(!u.team && u.role==Role::Tank) {focus=u.pos;break;}
        }
        if(battle.missionProgress==10) focus=battle.bases[1];
        camera.center(focus);
        return true;
    }
    if(a==LessonSkip && training() && !archive.playing) {
        trainStep(true);
        return true;
    }
    if(a==FastForward) {
        if(speedAvailable() && panel==Panel::None) {
            gameSpeed=gameSpeed==4?1:gameSpeed*2;
            audio.play(Cue::Select);
        }
        return true;
    }
    if(networked && (a==SetupGame || a==ChooseMap || a==StartMatch || a==Restart || a==Auto ||
                     (a>=Edit && a<Edit+plansPerPage) ||
                     a==Workshop || a==FrontWorkshop || a==FrontCampaign || a==FrontTraining || a==FrontArchive || a==FrontBattle)) {
        commandMessage("Unavailable in a network game",true);
        return true;
    }
    if(a>=FrontBattle || panel==Panel::Main || panel==Panel::Settings) return frontActivate(a);
    if(panel==Panel::Maps) {
        addressFocused=false;
        if(a==NetworkSetup || (directSetup() && (a==HostGame || a==JoinGame || a==PeerAddress)))
            return lobbyAction(a);
        if(a==InspectSector) {
            const LayoutUI layout(*this);
            const Vec2 p=cursor/layout.s;
            if(layout.landscapeBox().contains(p)) charts.inspection.reset();
            else charts.inspection=layout.sectorProjection(*this).unproject(p);
        } else if(a>=SwapStart && a<SwapStart+charts.choice.capacity()) {
            const int player=a-SwapStart;
            if(charts.swapPlayer==player) charts.swapPlayer=-1;
            else if(charts.swapPlayer<0 || (charts.swapPlayer>=setup.players && player>=setup.players))
                charts.swapPlayer=player;
            else {
                std::swap(setup.positions[player],setup.positions[charts.swapPlayer]);
                charts.swapPlayer=-1;
            }
            audio.play(Cue::Select);
        } else if(a>=Change && a<Change+Cartography::pageSize) {
            charts.select(charts.firstCard()+a-Change);
            applyMapChoice();
        } else if(a==EditorOpen) openEditor();
        else if(a==MapLeft || a==MapRight) {
            charts.cycle(a==MapLeft?-1:1);
            applyMapChoice();
            audio.play(Cue::Select);
        }
        else if(a==PageBack || a==PageForward) {
            const int lastPage=(int(charts.library.size())-1)/Cartography::pageSize*Cartography::pageSize;
            const int next=charts.firstCard()+(a==PageBack?-Cartography::pageSize:Cartography::pageSize);
            charts.select(next<0?lastPage:next>lastPage?0:next);
            applyMapChoice();
            audio.play(Cue::Select);
        }
        else if(a==NightMode) setup.night=!setup.night;
        else if(a==WeatherChoice) setup.weatherMode=WeatherMode((int(setup.weatherMode)+1)%int(WeatherMode::Count));
        else if(a>=Preset && a<Preset+formationCount) {
            auto match=formation(a-Preset);
            if(match.players>charts.choice.capacity()) return true;
            charts.swapPlayer=-1;
            setup.setPlayers(match.players);
            setup.alliance=match.alliance;
            resetNetworkSlots();
        } else if(a>=TeamChoice && a<TeamChoice+2*setup.players) {
            auto& team=setup.alliance[(a-TeamChoice)/2];
            team=(team+maxPlayers+((a-TeamChoice)%2?1:-1))%maxPlayers;
        } else if(a>=Swatch && a<Swatch+maxPlayers*setup.players) {
            auto& color=setup.colors[(a-Swatch)/maxPlayers];
            const int next=(a-Swatch)%maxPlayers;
            // Keep the entire palette a permutation, even for inactive slots.
            auto other=std::find(setup.colors.begin(),setup.colors.end(),next);
            if(other!=setup.colors.end()) std::swap(*other,color);
        } else if(a==Fewer || a==More) {
            const int players=std::clamp(setup.players+(a==More?1:-1),2,charts.choice.capacity());
            if(players==setup.players) return true;
            charts.swapPlayer=-1;
            setup.setPlayers(players);
            resetNetworkSlots();
        }
        else if(a==StartMatch) {
            if(setup.valid()) {
                auto rules=setup;
                rules.wildlifeSeed=std::uint32_t(std::chrono::steady_clock::now().time_since_epoch().count());
                reset(arenaChoice,false,rules,&charts.choice);
                audio.play(Cue::Deploy);
            }
            else audio.play(Cue::Invalid);
        } else if(a==CancelMatch) panel=previous;
        return true;
    }
    const bool buildingTool=a>=RepairTool && a<=PowerTool;
    if((buildingTool || a==AttackMove || a==Stop || (a>=Card && a<Card+cardCount(tab,battle.settings.doctrine[0]))) && battle.autoplay[0]) {
        commandMessage("Press Tab to take command");
        return true;
    }
    if(a==DeployHQ || a==MineDrop) {
        const auto* u=LayoutUI(*this).context(*this,a);
        if(!u) return true;
        const int id=u->id;
        if(a==DeployHQ) {
            // Deployment erases the truck from the active unit list.
            Unit driver;
            driver.id=id;
            driver.role=u->role;
            driver.design=u->design;
            driver.hp=u->hp;
            driver.maxHp=u->maxHp;
            if(const auto* issue=orders().deployVehicle(id)) {commandMessage(issue,true);return true;}
            speak(driver,Call::Deploy);
            std::erase(selected,id);
            selectedBuilding=battle.buildings.back().id;
            for(auto& group:groups) std::erase(group,id);
        } else {
            if(const auto* issue=orders().layMines(selected)) {commandMessage(issue,true);return true;}
            if(const auto* layer=battle.find(battle.mines.back().source)) speak(*layer,Call::Mine);
        }
        staging=attackMode=false;
        placing=Structure::Count;
        tool=None;
        noticeTime=0;
        audio.play(Cue::Order);
        return true;
    }
    if(a==Disembark || a==SiegeMode) {
        if(battle.autoplay[0]) {commandMessage("Press Tab to take command");return true;}
        const auto* unit=LayoutUI(*this).context(*this,a);
        if(!unit) return true;
        bool ok=false;
        if(a==SiegeMode) {
            ok=orders().toggleSiege(selected);
            if(ok) speak(*unit,unit->deploying?Call::Deploy:Call::Pack);
        } else if(selected.empty()) {
            ok=exitShelter();
            if(ok) speak(selected,Call::Unload);
        } else {
            // A blocked landing craft may be part of a successful group
            // order. Only a transport that actually unloaded should reply.
            std::vector<std::pair<int,int>> loaded;
            for(int id:selected) if(auto* ship=battle.find(id);ship && passengerCount(*ship))
                loaded.emplace_back(id,passengerCount(*ship));
            ok=orders().unload(selected);
            if(ok) for(auto [id,before]:loaded) {
                if(auto* ship=battle.find(id);ship && passengerCount(*ship)<before) {
                    speak(*ship,Call::Unload);
                    break;
                }
            }
        }
        if(ok) {
            staging=false;
            attackMode=false;
            placing=Structure::Count;
            tool=None;
            audio.play(Cue::Select);
        } else commandMessage(a==Disembark?"No landing space":"Invalid order",true);
        return true;
    }
    if(a==Refit) {
        if(battle.autoplay[0]) commandMessage("Press Tab to take command");
        else if(refitTarget()) {refitting=refitPad=-1;noticeTime=0;}
        else chooseRefit();
        return true;
    }
    if(buildingTool) {
        refitting=refitPad=-1;
        tool=tool==a?None:a;
        attackMode=false;
        placing=Structure::Count;
        noticeTime=0;
        cancelDrag();
        audio.play(Cue::Select);
        return true;
    }
    if(a==AttackMove || a==Stop || a==All || (a>=Category && a<Edit+plansPerPage)) tool=None;
    if(a>=LanguageChoice && a<LanguageChoice+int(Language::Count)) chooseLanguage(Language(a-LanguageChoice));
    else if(a>=Group && a<Group+10) key('0'+a-Group,false,false);
    else if(panel==Panel::Workshop && a>=WorkshopPreset && a<WorkshopPreset+3) {
        workshopDoctrine=mainBackground?Doctrine(a-WorkshopPreset):battle.settings.doctrine[0];
        draft.design=workshopPresetDesign(draft.design.platform,workshopDoctrine);
        confirmDelete=typing=false;
        audio.play(Cue::Select);
    }
    else if(a>=SelectedType && a<WorkshopPreset) {
        selectType(a-SelectedType,false);
        if(!selected.empty()) speak(selected,Call::Select);
        audio.play(Cue::Select);
    }
    else if(a>=Part && a<Part+partsAvailable(draft.design)) {
        draft.design=changePart(draft.design,a-Part,workshopDoctrine);
        confirmDelete=typing=false;
        audio.play(Cue::Select);
    }
    else if(a>=DrillGo && a<DrillGo+drillCount) camera.center(battle.relays[a-DrillGo].pos);
    else if(a>=Category && a<Category+tabCount) {
        refitting=refitPad=-1;
        tab=Tab(a-Category);
        attackMode=false;
        placing=Structure::Count;
    } else if(a>=Edit && a<Edit+plansPerPage) {
        const int index=DesignCards(*this).page*plansPerPage+a-Edit;
        if(index<int(profile.plans.size())) openWorkshop(index);
    }
    else if(a>=Card && a<Card+cardCount(tab,battle.settings.doctrine[0])) {
        int i=a-Card;
        if(!tabRoles(tab,battle.settings.doctrine[0]).empty() || tab==Tab::Designs) orderCard(i);
        else {
            auto type=cardStructure(tab,i,battle.settings.doctrine[0]);
            if(auto msg=battle.techIssue(type)) {commandMessage(msg,true);return true;}
            if(spec(type).cost>battle.credits[0]) {commandMessage("Insufficient credits",true);return true;}
            wallAnchor=-1;
            placing=placing==type?Structure::Count:type;
            if(placing==Structure::Shipyard) {
                berths=battle.berths();
                nextBerthCheck=battle.ticks+15;
                // Keep one available slip in view when selecting the yard,
                // even on maps where the starting camera faces inland.
                auto visible=[&](Vec3 site) {
                    const auto p=camera.screen(site);
                    const float margin=std::min(95.f*scale(),camera.width*.13f);
                    return p.x>margin && p.x<camera.width-camera.sidebar-margin &&
                           p.y>margin && p.y<camera.height-165*scale();
                };
                if(!berths.empty() && std::none_of(berths.begin(),berths.end(),visible))
                    camera.center(berths.front());
            }
            attackMode=false;
            audio.play(Cue::Select);
        }
    } else switch(a) {
        case Block:break;
        case Begin:staging=false;break;
        case SetupGame:case ChooseMap:togglePanel(Panel::Maps);break;
        case Languages:togglePanel(Panel::Languages);break;
        case Help:togglePanel(Panel::Help);break;
        case Pause:
            if(networked && !duel->setPaused(true)) {syncPausePanel();break;}
            cancelDrag();
            panel=Panel::Pause;
            break;
        case Resume:
            if(networked && panel==Panel::Pause) {
                if(canResume() && duel->setPaused(false)) syncPausePanel();
                break;
            }
            if(panel==Panel::Result && training() && battle.winner==0) goHome(false);
            else if(panel==Panel::Result && battle.settings.mission>0 && battle.winner==0)
                startMission(battle.settings.mission+1);
            else if(panel==Panel::Result) togglePanel(Panel::Maps);
            else panel=panel==Panel::Help?previous:Panel::None;
            break;
        case Restart:restart(false);break;
        case Auto:restart(true);break;
        case Exit:quit=true;break;
        case Home:camera.center(battle.bases[0]);break;
        case Center:focusSquad();break;
        case AttackMove:placing=Structure::Count;attackMode=!attackMode;break;
        case Stop:
            if(rallyProducer() && orders().clearRally(selectedBuilding)) commandMessage("Rally point cleared");
            else if(!selected.empty()) {
                orders().stop(selected);
                speak(selected,Call::Stop);
            }
            attackMode=false;
            audio.play(Cue::Order);
            break;
        case All:selectAll();break;
        case Workshop:openWorkshop();break;
        case CombatPlan:case HarvesterPlan:case ShipPlan:case AirPlan:
            if(draft.design.platform!=(a==ShipPlan?1:a==AirPlan?2:0)) {
                draft.design={};
                draft.design.platform=a==ShipPlan?1:a==AirPlan?2:0;
            }
            draft.design.harvester=a==HarvesterPlan;
            if(draft.design.harvester) {
                draft.design.drive=baseDrive(draft.design.drive);
                draft.design.left=draft.design.right=draft.design.roof=0;
            }
            if(!mainBackground && partFaction(draft.design)<0) workshopDoctrine=battle.settings.doctrine[0];
            confirmDelete=typing=false;
            audio.play(Cue::Select);
            break;
        case Name:typing=replaceName=true;confirmDelete=false;break;
        case Save:savePlan();break;
        case CopyPlan:savePlan(true);break;
        case DeletePlan:removePlan();break;
        case Back:panel=mainBackground?Panel::Main:Panel::None;typing=false;break;
        case PrevPage:case NextPage: {
            const DesignCards plans(*this);
            page=std::clamp(plans.page+(a==PrevPage?-1:1),0,std::max(0,plans.size()-1)/plansPerPage);
            break;
        }

        default:return false;
    }
    return true;
}
// Cursor feedback and the eventual command must resolve the same target,
// including overlapping radar icons and enemies outside radar coverage.
Client::Aim Client::aim(Vec2 p,bool map,bool demolish) const {
    if(!map) {
        if(auto u=battle.find(hit(p,-1));u && !battle.allied(0,u->team)) return {centerOfUnit(*u),u->id};
        if(auto u=battle.find(hit(p,0));u && u->hp<u->maxHp) {
            Aim target{centerOfUnit(*u),-1,u->id};
            if(support(target)==Support::RepairUnit) return target;
        }
        auto b=battle.building(hitBuilding(p,-1));
        if(b && !battle.allied(0,b->team)) return {b->pos,b->id};
        if(!b && hit(p,-1)<0) {
            if(int i=hitCity(p);i>=0) {
                const auto point=onGround(battle.ground(),coverFor(battle.ground())[i].center);
                if(!battle.city[i].open) return {point,-1,-1,i};
                if(demolish) return {point,cityTargetBase+i};
            }
            // Deliberate fire only, except for a predator already charging.
            for(int i=0;i<int(battle.wildlife.size());++i) {
                const auto& a=battle.wildlife[i];
                if(a.hp<=0 || (!demolish && !(a.predator() && a.threat>=0)) || !battle.canSee(0,a.pos)) continue;
                if(length(camera.screen(a.aim())-p)<=std::max(9.f*scale(),camera.ppm()*(a.aquatic()?4.f:2.6f)))
                    return {a.aim(),animalTargetBase+i};
            }
            if(demolish) {
                const auto ray=camera.ray(p);
                float best=-1e5f;
                int index=-1;
                for(int i=0;i<int(battle.street.size());++i) {
                    const auto& s=battle.street[i];
                    if(s.hp<=0 || !battle.canSee(0,s.prop.pos)) continue;
                    auto half=s.prop.half;
                    half.x=std::max(half.x,1.7f);
                    half.z=std::max(half.z,1.7f);
                    const float top=boxHeight(ray,s.prop.pos+Vec3{0,half.y,0},half);
                    if(top>best) {best=top;index=i;}
                }
                if(index>=0) return {battle.street[index].prop.pos,streetTargetBase+index};
            }
        }
        return {camera.pick(p,battle.ground()),-1,b?b->id:-1};
    }
    Aim result{mapPosition(p)};
    float closest=1.e6f;
    const RadarProjection radar(camera,minimap());
    auto consider=[&](Vec3 pos,float radius,int enemy=-1,int friendly=-1,int city=-1) {
        const float distance=length(radar.project(pos)-p)/scale();
        if(distance>radius || distance>=closest) return;
        closest=distance;
        result={pos,enemy,friendly,city};
    };
    for(int i=0;i<citySiteCount;++i) {
        const auto& site=battle.city[i];
        if(!((site.depot || site.owner>=0) && site.hp>0) && !(site.bridge && !site.open)) continue;
        // A friendly shelter under a minimap click is terrain, not a boarding order.
        if(!site.depot && !site.bridge && battle.allied(0,site.owner)) continue;
        const auto& box=coverFor(battle.ground())[i];
        auto point=box.center;
        if(site.bridge && box.kind==CoverKind::NorthApproach && i+1<citySiteCount)
            point=lerp(point,coverFor(battle.ground())[i+1].center,.5f);
        if(battle.cityVisible(0,i)) consider(point,site.depot?6.f:4.f,-1,-1,i);
    }
    for(const auto& r:battle.relays) if(battle.explored(0,r.pos)) consider(r.pos,9.f);
    for(const auto& field:battle.fields) if(field.amount && battle.canSee(0,field.pos)) consider(field.pos,2.f);
    for(const auto& b:battle.buildings) {
        const bool hq=b.type==Structure::HQ;
        const bool enemy=!battle.allied(0,b.team);
        if(!enemy && bunker(b.type)) continue;
        if(enemy && (!battle.canSee(0,b.pos) || (!hq && !battle.radar[0] && !battle.defeated[0]))) continue;
        consider(b.pos,hq?6.f:3.f,enemy?b.id:-1,b.team?-1:b.id);
    }
    for(const auto& u:battle.units) {
        if(u.team) {
            if(battle.allied(0,u.team)) consider(u.pos,3.f);
            else if((battle.radar[0] || battle.defeated[0]) && battle.canSeeUnit(0,u)) consider(u.pos,3.f,u.id);
        } else if(u.hp<u.maxHp && length(radar.project(u.pos)-p)<3.f*scale() &&
                  support({u.pos,-1,u.id})==Support::RepairUnit) {
            consider(u.pos,3.f,-1,u.id);
        }
    }
    return result;
}
Client::Support Client::support(const Aim& target) const {
    if(target.friendly<0 && target.enemy<0) return Support::None;
    const auto* site=battle.building(target.enemy>=0?target.enemy:target.friendly);
    const auto* vehicle=target.friendly<0?nullptr:battle.find(target.friendly);
    if(!site && !vehicle) return Support::None;
    for(int id:selected) if(auto u=battle.find(id)) {
        if(vehicle && canService(*u,*vehicle)) return Support::RepairUnit;
        if(site && u->role==Role::Engineer && site->progress>=1) {
            if(site->team) return battle.allied(0,site->team) || battle.occupants(site->id)?Support::None:Support::Capture;
            if(site->hp<site->maxHp) return Support::RepairBuilding;
        }
    }
    return Support::None;
}
const Mineral* Client::oreAt(Vec3 p) const {
    if(!battle.canSee(0,p)) return nullptr;
    const float h=.5f*buildCell;
    for(const auto& field:battle.fields) if(field.amount>0) {
        const auto d=p-field.pos;
        if(d.x>=-h && d.x<h && d.z>=-h && d.z<h) return &field;
    }
    return nullptr;
}
Vec3 Client::movePoint(Vec2 p,bool map,Vec3 destination) const {
    for(int i=0;i<2;++i) {
        const auto& yard=battle.works[i];
        if(!yard.active || !battle.canSee(0,yard.pos)) continue;
        const auto box=worksLot(yard,i);
        const auto label=camera.screen(yard.pos+Vec3{0,2*box.half.y+6.f,0});
        if(map ? length(destination-yard.pos)<19.f :
           boxHeight(camera.ray(p),box.center,box.half)>-1e5f ||
           (std::abs(p.x-label.x)<68*scale() && std::abs(p.y-label.y)<14*scale()))
            return yard.pos;
    }
    if(!map) for(const auto& r:battle.relays) {
        if(!battle.explored(0,r.pos)) continue;
        auto label=camera.screen(r.pos+relayLabel)-Vec2{0,13*scale()};
        if(length(p-label)<20*scale()) destination=r.pos;
    }
    destination.x=std::clamp(destination.x,-camera.mapLimit+6.f,camera.mapLimit-6.f);
    destination.z=std::clamp(destination.z,-camera.mapLimit+6.f,camera.mapLimit-6.f);
    return onGround(battle.ground(),destination);
}
const Mineral* Client::harvestTarget(const Aim& pick) const {
    if(pick.enemy>=0 || pick.friendly>=0 || pick.city>=0 || battle.winner>=0) return nullptr;
    for(int id:selected) if(auto u=battle.find(id);u && !u->team && u->role==Role::Harvester)
        return oreAt(movePoint(cursor,onMap(cursor),pick.point));
    return nullptr;
}
bool Client::canCommand() const {
    if(selected.empty() || battle.autoplay[0] || tool || buildingMode() || panel!=Panel::None ||
       dragging || panning || mapping || cursor.x<0 || cursor.y<0 ||
       cursor.x>=camera.width || cursor.y>=camera.height) return false;
    const int button=action(cursor);
    return button==None || button==Mini;
}
int Client::bunkerTarget(Vec2 p) const {
    // Converting the truck is irreversible. Only a sole selection can deploy on itself.
    if(selected.size()!=1 || panel!=Panel::None || tool || buildingMode() || attackMode ||
       panning || mapping || battle.autoplay[0] || battle.defeated[0] || battle.winner>=0) return -1;
    const auto* u=battle.find(selected.front());
    if(!u || u->team || u->role!=Role::BunkerTruck || action(p)!=None) return -1;
    return hit(p,-1)==u->id?u->id:-1;
}
int Client::entryTarget(const Aim& pick) const {
    const int id=pick.city>=0?cityTargetBase+pick.city:pick.friendly;
    if(id<0 || !battle.seats(id) || battle.shelterOwner(id)>0) return -1;
    // Keep repair and garrison hints in sync with the right-click action.
    // An empty seat is useful for a squad, but a lone engineer should repair.
    const bool repair=pick.friendly>=0 && support(pick)==Support::RepairBuilding;
    if(repair && battle.occupants(id)>=battle.seats(id)) return -1;
    for(int soldier:selected) if(auto* u=battle.find(soldier);u && !u->team && infantry(u->role) &&
                                 (!repair || u->role!=Role::Engineer)) return id;
    return -1;
}
bool Client::exitShelter() {
    const auto it=battle.garrisons.find(selectedBuilding);
    if(it==battle.garrisons.end() || battle.shelterOwner(selectedBuilding)!=0) return false;
    std::vector<int> crew;
    for(auto& u:it->second) crew.push_back(u.id);
    if(!orders().evacuate(selectedBuilding)) return false;
    selectedBuilding=-1;
    std::erase_if(crew,[&](int id){return !battle.find(id);});
    selected=std::move(crew);
    return true;
}
bool Client::attackCursor() const {
    if(!canCommand()) return false;
    const auto pick=aim(cursor,onMap(cursor),attackMode);
    if(pick.city>=0) {
        const auto& site=battle.city[pick.city];
        if(site.bridge || battle.allied(0,site.owner) || (!attackMode && (site.depot || site.owner<0))) return false;
    } else if(pick.enemy<0 || (!attackMode && support(pick)==Support::Capture)) return false;
    const auto* enemy=battle.find(pick.enemy);
    const bool airborne=enemy && mobility(*enemy)==Mobility::Air;
    return std::any_of(selected.begin(),selected.end(),[&](int id) {
        const auto* u=battle.find(id);
        return u && u->range>0 && (!airborne || canAttackAir(*u)) &&
            (u->role!=Role::Tempest || validArcTarget(enemy,battle.ticks));
    });
}
const Building* Client::rallyProducer() const {
    if(!selected.empty() || battle.autoplay[0] || battle.defeated[0]) return nullptr;
    const auto* site=battle.building(selectedBuilding);
    return site && !site->team && canRally(*site)?site:nullptr;
}
void Client::order(Vec2 p,bool engage,bool ctrl,bool append) {
    if(!engage && !ctrl && bunkerTarget(p)>=0) {activate(DeployHQ);return;}
    attackMode=false;
    if(battle.autoplay[0]) { commandMessage("Press Tab to take command");return; }
    const bool map=onMap(p);
    if(const auto* site=rallyProducer()) {
        // Use the terrain under the pointer. Radar icons should never turn
        // a future movement order into an attack on a moving target.
        if(!map && hitBuilding(p,0)==site->id) {
            if(orders().clearRally(site->id)) commandMessage("Rally point cleared");
            else commandMessage("Right-click to set a rally point");
        } else {
            auto point=map?mapPosition(p):camera.pick(p,battle.ground());
            if(auto why=orders().setRally(site->id,point)) {commandMessage(why,true);return;}
            marker=site->rally;
            markerAge=0;
            markerTeam=0;
            staging=false;
            commandMessage("Rally point set");
        }
        audio.play(Cue::Order);
        return;
    }
    if(selected.empty() && battle.occupants(selectedBuilding)) {
        const int from=selectedBuilding;
        if(!exitShelter()) {commandMessage("No landing space",true);return;}
        staging=false;
        speak(selected,Call::Unload);
        audio.play(Cue::Select);
        if(!map && (hitBuilding(p,0)==from || (from>=cityTargetBase && hitCity(p)==from-cityTargetBase))) return;
        const auto dest=map?mapPosition(p):camera.pick(p,battle.ground());
        if(const auto* issue=orders().move(selected,dest,engage,formationMode)) {commandMessage(issue,true);return;}
        marker=dest;markerAge=0;markerTeam=0;
        return;
    }
    if(selected.empty()) {commandMessage("Select a unit first",true);return;}
    // Mixed selections can include bystanders. Resolve the speaker from
    // the accepted simulation order so a helper speaks for its own work.
    const auto responder=[&](auto accepts)->const Unit* {
        for(int id:selected) if(auto* u=battle.find(id);u && !u->team && accepts(*u)) return u;
        return nullptr;
    };
    const auto attackReply=[&](int target) {
        if(auto* u=responder([&](const Unit& v){return v.focus==target || v.returnTarget==target;}))
            speak(*u,Call::Attack);
    };
    auto pick=aim(p,map,engage);
    if(!engage && !map) if(int id=entryTarget(pick);id>=0) {
        if(!orders().enter(selected,id)) {
            commandMessage(battle.occupants(id)>=battle.seats(id)?"Garrison full":"Cannot board",true);
            return;
        }
        if(auto* u=responder([&](const Unit& v){return v.boarding==id;})) speak(*u,Call::Garrison);
        staging=false;
        marker=pick.city>=0?pick.point:battle.building(id)->pos;
        markerAge=0;markerTeam=0;
        audio.play(Cue::Order);
        return;
    }
    // With no boarding order, crossing a neutral or friendly facade must
    // behave like a ground click. Only an explicit attack demolishes a home.
    if(!engage && pick.city>=0) {
        const auto& site=battle.city[pick.city];
        if(!site.bridge && !site.depot && (site.owner<0 || battle.allied(0,site.owner)))
            pick={map?mapPosition(p):camera.pick(p,battle.ground())};
    }
    auto destination=pick.point;
    const bool hostile=pick.enemy>=0;
    if(!engage && !map) if(const auto* transport=battle.find(hit(p,0));
       transport && transportCapacity(transport->role) && std::any_of(selected.begin(),selected.end(),[&](int id){
           const auto* u=battle.find(id);
           return u && infantry(u->role) && !includes(selected,transport->id);
       })) {
        if(!orders().embark(selected,transport->id)) {commandMessage("Cannot board",true);return;}
        if(auto* u=responder([&](const Unit& v){return v.boarding==transport->id;})) speak(*u,Call::Board);
        staging=false;
        marker=transport->pos;markerAge=0;markerTeam=0;
        audio.play(Cue::Select);
        return;
    }
    if(!engage && pick.friendly>=0) if(auto pad=battle.building(pick.friendly);
        pad && pad->type==Structure::Repair && !pad->team && pad->progress>=1) {
        const auto* u=selected.size()==1?battle.find(selected.front()):nullptr;
        if(u && isVehicle(u->role) && u->role!=Role::Strider && (ctrl || u->hp>=u->maxHp)) {
            chooseRefit(pad->id);
            return;
        }
        if(std::any_of(selected.begin(),selected.end(),[&](int id) {
            const auto* v=battle.find(id);return v && unitSize(*v)>2 && v->hp<v->maxHp;
        })) {
            if(const auto* why=orders().queueRepair(selected,pad->id)) {commandMessage(why,true);return;}
            if(auto* vehicle=responder([&](const Unit& v){return v.repairPad==pad->id;}))
                speak(*vehicle,Call::Service);
            staging=false;
            marker=pad->pos;markerAge=0;markerTeam=0;
            commandMessage("Repair queue");
            audio.play(Cue::Select);
            return;
        }
    }
    // A normal click prioritizes support. An explicit attack-move can
    // still focus fire when an engineer is part of the selected group.
    const auto task=engage?Support::None:support(pick);
    if(pick.city>=0) {
        const auto& site=battle.city[pick.city];
        if(site.depot && !engage) {
            if(auto issue=orders().approachDepot(selected,pick.city)) {commandMessage(issue,true);return;}
            if(auto* u=responder([&](const Unit& v){
                return canClaim(site.depot,v) && !v.path.empty();
            })) speak(*u,Call::Move);
        } else if(!(engage && !site.bridge?orders().attack(selected,cityTargetBase+pick.city,append):
                    orders().cityOrder(selected,pick.city))) {
            commandMessage(site.bridge?"Rebuild crossing":"Invalid order",true);
            return;
        } else if(site.bridge) {
            if(auto* u=responder([](const Unit& v){return v.crossing>=0;})) speak(*u,Call::Rebuild);
        } else attackReply(cityTargetBase+pick.city);
        destination=onGround(battle.ground(),destination);
    } else if(task!=Support::None) {
        const int id=hostile?pick.enemy:pick.friendly;
        if(!orders().repair(selected,id)) {
            commandMessage("No route",true);
            return;
        }
        if(auto* helper=responder([&](const Unit& v){return v.repairId==id;}))
            speak(*helper,helper->capturing?Call::Capture:helper->role==Role::Medic?Call::Heal:Call::Repair);
        if(auto site=battle.building(id)) destination=site->pos;
    } else if(hostile) {
        if(!orders().attack(selected,pick.enemy,append)) {
            commandMessage("Invalid order",true);
            return;
        }
        attackReply(pick.enemy);
        if(auto u=battle.find(pick.enemy)) destination=centerOfUnit(*u);
    } else {
        destination=movePoint(p,map,destination);
        bool assigned=false;
        if(auto field=oreAt(destination)) {
            assigned=orders().harvest(selected,field->pos);
            if(assigned) destination=field->pos;
        }
        if(assigned) {
            if(auto* u=responder([](const Unit& v){return v.role==Role::Harvester;})) speak(*u,Call::Gather);
        } else {
            const auto command=append?March::Queue:March::Replace;
            if(auto reason=orders().move(selected,destination,engage,formationMode,command)) {
                commandMessage(reason,true);
                return;
            }
            if(auto* u=responder([&](const Unit& v){
                return v.nextScan==battle.ticks && !v.path.empty() && v.attackMove==engage;
            })) speak(*u,engage?Call::AttackMove:Call::Move);
        }
    }
    if(append && responder([](const Unit& u){return !u.orders.empty();})) commandMessage("Order queued");
    staging=false;
    marker=destination;
    markerAge=0;
    markerTeam=engage?-1:0;
    if(pick.city>=0 && !battle.city[pick.city].depot && !battle.city[pick.city].bridge) markerTeam=-1;
    if(hostile) {
        if(auto u=battle.find(pick.enemy)) markerTeam=u->team;
        else if(auto site=battle.building(pick.enemy)) markerTeam=site->team;
    }
    audio.play(Cue::Order);
}
void Client::pointer(Vec2 p) {
    // Movement transfers focus to a menu item. A stationary mouse must
    // never obscure the item that Enter will actually activate.
    if(panel==Panel::Main && (p.x!=cursor.x || p.y!=cursor.y)) {
        const int id=frontAction(p/scale());
        if(id>=FrontBattle && id<=FrontResume) focusMenu=id-FrontBattle;
    }
    if(inField() && dragging && p.x<camera.width-charts.view.sidebar && p.x>=0 && p.y>=0 && p.y<camera.height)
        fieldClick(p/scale(),false);
    if(mapping) camera.center(mapPosition(p));
    if(panning) camera.drag(last,p,dragHeight);
    if(spinning) spin-=(p.x-last.x)*.009f;
    last=cursor=p;
}
int Client::toolTarget() const {
    // Match the highlighted target even when it overlaps a factory exit.
    if(tool==RepairTool) if(auto u=battle.find(hit(cursor,0)))
        return u->id;
    return hitBuilding(cursor,-1);
}
const char* Client::toolIssue(int id) const {
    if(tool==RepairTool) if(auto u=battle.find(id);u && !u->team)
        return u->hp>=u->maxHp?"Full health":nullptr;
    const auto site=battle.building(id);
    if(!site || site->team) return tool==RepairTool?"Choose a building or vehicle":"Choose your building";
    if(site->progress<1) return "Under construction";
    if(tool==RepairTool && !site->repairing && site->hp>=site->maxHp) return "Full health";
    if(tool==SellTool && battle.occupants(id)) return "Unload first";
    if(tool==SellTool && site->builder<0) return "Cannot sell this site";
    if(tool==SellTool && !battle.saleValue(id)) return "Keep one headquarters";
    if(tool==PowerTool && spec(site->type).power>=0) return "No power demand";
    return nullptr;
}
void Client::press(int button,bool shift,bool ctrl) {
    held.action=-1;
    clickUntil=0;
    if(button==0 && !archive.playing) {
        const int id=action(cursor);
        // Editor gestures and the replay browser have their own hit tests.
        // Capture their button faces only, leaving brush strokes immediate.
        if(panel==Panel::Editor || panel==Panel::Archive) {
            for(auto i=hud.controls.rbegin();i!=hud.controls.rend();++i)
                if(i->contains(cursor)) {held={panel,tab,id,cursor,shift,ctrl,*i};return;}
        } else if(id!=None && id!=Block && id!=Mini && id!=InspectSector) {
            held={panel,tab,id,cursor,shift,ctrl,{}};
            return;
        }
    }
    dispatchPress(button,shift,ctrl);
}
void Client::dispatchPress(int button,bool shift,bool ctrl) {
    if(panel==Panel::Archive) {tc::archive::click(*this,button);return;}
    if(panel==Panel::Connection) {
        if(button==0) activate(action(cursor));
        return;
    }
    if(networked && !duel->ready) return;
    if(archive.playing) {
        if(button==0 && action(cursor)==Mini) {mapping=true;camera.center(mapPosition(cursor));}
        if(button==2) {dragHeight=camera.pick(cursor,battle.ground()).y;panning=true;}
        return;
    }
    if(archive.recording) archive.dirty=true;
    if(panel==Panel::Editor) {if(button<2) editorClick(cursor/scale(),button==1);return;}
    const int a=action(cursor);
    if(a==LessonPanel || a==LessonSkip) {
        if(button==0) activate(a);
        return;
    }
    if(a==OpenChat) {
        if(button==0) activate(a);
        return;
    }
    if(chatting) {
        // Clicking outside dismisses the composer. Let pause controls,
        // especially Leave match, respond to the same click.
        closeChat();
        if(panel==Panel::None && a!=Pause) return;
    }
    if(panel==Panel::Workshop) {
        if(button==0) {
            if(a!=Name) typing=false;
            if(a==None) spinning=true;
            else activate(a);
        }
        return;
    }
    if(button==1 && panel==Panel::None && (buildingMode() || attackMode || tool)) {
        tool=None;
        placing=Structure::Count;
        attackMode=false;
        return;
    }
    if(button!=0 || a!=None || shift || attackMode || tool || buildingMode()) lastUnit=-1;
    if(panel==Panel::None && tool==RepairTool && button!=2 && (a!=None || button!=0)) {
        tool=None;
        if(a==RepairTool || button!=0) return;
    }
    if(panel==Panel::None && button==1 && refitTarget()) {
        refitting=refitPad=-1;
        noticeTime=0;
        return;
    }
    if(panel==Panel::None && (button==1 || (button==0 && ctrl)) && a>=Card && a<Card+cardCount(tab,battle.settings.doctrine[0]) &&
       (!tabRoles(tab,battle.settings.doctrine[0]).empty() || tab==Tab::Designs)) {
        tool=None;
        orderCard(a-Card,ctrl,button==1);
        return;
    }
    if(button==0 && a>=Group && a<Group+10 && shift) {key('0'+a-Group,false,true);return;}
    if(button==0 && activate(a)) return;
    if(panel!=Panel::None) return;

    if(a!=None && a!=Mini) return;
    if(button==2) {
        dragHeight=camera.pick(cursor,battle.ground()).y;
        panning=true;
        return;
    }
    if(button==0 && a==Mini && !attackMode) {mapping=true;camera.center(mapPosition(cursor));return;}
    if(button==0 && tool) {
        const int id=toolTarget();
        const auto issue=toolIssue(id);
        const int operation=tool;
        if(operation==RepairTool) tool=None;
        if(issue) {commandMessage(issue,true);return;}
        if(auto unit=battle.find(id);operation==RepairTool && unit) {
            const char* error=orders().sendToRepair(id);
            if(error) {
                // In the absence of a reachable site, dispatch one idle field crew.
                const Unit* helper=nullptr;
                for(auto& u:battle.units) if(canService(u,*unit) && u.repairId<0 && u.crossing<0 && u.path.empty() &&
                    (!helper || length(u.pos-unit->pos)<length(helper->pos-unit->pos))) helper=&u;
                if(!helper || !orders().repair({helper->id},id)) {commandMessage(error,true);return;}
                speak(*helper,Call::Repair);
            } else speak(*unit,Call::Service);
        } else {
            const bool ok=operation==RepairTool?orders().toggleRepair(id):
                operation==SellTool?orders().sell(id):orders().togglePower(id);
            if(!ok) {commandMessage("Invalid order",true);return;}
            if(operation==PowerTool && battle.settings.doctrine[0]==Doctrine::Union)
                if(const auto* site=battle.building(id);site && site->type==Structure::Factory)
                    audio.say(site->disabled?Line::UnionPower:Line::UnionForge,true);
            if(operation==SellTool && id==selectedBuilding) selectedBuilding=-1;
        }
        if(!shift) tool=None;
        staging=false;
        noticeTime=0;
        audio.play(Cue::Order);
        return;
    }
    if(button==0 && buildingMode()) {
        auto p=buildPoint();
        if(wallType(placing)) {
            const int existing=wallAt(p);
            if(existing>=0) wallAnchor=existing;
            else {
                if(auto why=battle.wallPlan(wallAnchor,p).issue) {commandMessage(why,true);return;}
                const int placed=orders().extendWall(wallAnchor,p);
                if(placed<0) {commandMessage("Invalid order",true);return;}
                wallAnchor=placed;
                audio.play(Cue::Queue);
                staging=false;
            }
            noticeTime=0;
            return;
        }
        if(auto why=battle.canBuild(placing,p)) {commandMessage(why,true);return;}
        if(orders().build(placing,p)) {
            staging=false;
            noticeTime=0;
            if(!shift) placing=Structure::Count;
            else if(placing==Structure::Shipyard) berths=battle.berths();
            audio.play(Cue::Queue);
        }
        return;
    }
    if(button==1 || (button==0 && attackMode)) {
        order(cursor,attackMode || (shift && !ctrl),ctrl,shift);
        return;
    }
    bunkerPress=!shift && !ctrl?bunkerTarget(cursor):-1;
    dragging=true;
    origin=cursor;
}
const std::vector<int>& Client::selectionIndex() const {
    if(std::is_sorted(selected.begin(),selected.end())) return selected;
    orderedSelection=selected;
    std::sort(orderedSelection.begin(),orderedSelection.end());
    return orderedSelection;
}

std::vector<Client::Selection> Client::composition() const {
    std::vector<Selection> result;
    if(selected.empty()) return result;
    const auto& chosen=selectionIndex();
    for(const auto& u:battle.units) if(!u.team && std::binary_search(chosen.begin(),chosen.end(),u.id)) {
        const int kind=unitClass(u);
        auto it=std::find_if(result.begin(),result.end(),[&](const Selection& entry){return entry.kind==kind;});
        if(it==result.end()) {
            result.push_back({kind,0,&u});
            it=result.end()-1;
        }
        it->count++;
        it->hp+=u.hp;
        it->maxHp+=u.maxHp;
    }
    return result;
}
void Client::selectType(int kind,bool allVisible) {
    selectedBuilding=-1;
    tool=None;
    attackMode=false;
    placing=Structure::Count;
    if(!allVisible) {
        std::erase_if(selected,[&](int id) {
            const auto* u=battle.find(id);
            return !u || unitClass(*u)!=kind;
        });
        return;
    }
    selected.clear();
    for(const auto& u:battle.units) if(!u.team && u.role!=Role::Carrier && unitClass(u)==kind) {
        const auto center=centerOfUnit(u);
        if(camera.clipW(center)<Camera::minW) continue;
        const auto p=camera.screen(center);
        if(p.x>=0 && p.y>=0 && p.x<camera.width-camera.sidebar && p.y<camera.height)
            selected.push_back(u.id);
    }
}
void Client::keepHarvestersSeparate() {
    // Clicks, rectangles and saved groups can all select multiple trucks.
    // Only a mixed selection risks diverting them from their routes.
    auto truck=[&](int id) {
        const auto* u=battle.find(id);
        return u && u->role==Role::Harvester;
    };
    if(selected.size()>1 && !std::all_of(selected.begin(),selected.end(),truck))
        std::erase_if(selected,truck);
}
void Client::release(int button,bool shift) {
    if(!button && held.action>=0) {
        const auto click=held;
        held.action=-1;
        if(click.panel==panel && click.tab==tab && click.action==action(cursor) &&
           (!click.region.w || click.region.contains(cursor))) {
            dispatchPress(0,click.shift,click.ctrl);
            // Fast clicks can begin and end between frames. Leave the key
            // depressed briefly on controls that stay on the same screen.
            if(click.panel==panel && click.tab==tab) clickUntil=clock+.095f;
        }
        return;
    }
    if(panel==Panel::Archive) {cancelDrag();return;}
    if(archive.playing) {cancelDrag();return;}
    if(archive.recording) archive.dirty=true;
    if(!button && dragging && panel==Panel::None) {
        const bool click=length(cursor-origin)<6*scale();
        // Let drags and modified clicks keep their ordinary selection semantics.
        if(click && !shift && bunkerPress>=0 && bunkerTarget(cursor)==bunkerPress) {
            cancelDrag();
            lastUnit=-1;
            activate(DeployHQ);
            return;
        }
        if(!shift) selected.clear();
        selectedBuilding=-1;
        const int id=click?hit(cursor,0):-1;
        const auto retained=selected.size();
        const int first=retained?selected.front():-1;
        if(click) {
            if(id>=0) {
#ifdef __APPLE__
                using namespace std::chrono;
                const auto now=duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
                constexpr int interval=500, distance=4;
#else
                const auto now=GetTickCount64();
                const auto interval=GetDoubleClickTime();
                const int distance=GetSystemMetrics(SM_CXDOUBLECLK);
#endif
                if(!shift && id==lastUnit && now-lastUnitClick<=interval &&
                   length(cursor-lastUnitAt)<=std::max(7.f*scale(),float(distance))) {
                    selectType(unitClass(*battle.find(id)),true);
                    lastUnit=-1;
                } else {
                    if(includes(selected,id)) std::erase(selected,id);
                    else selected.push_back(id);
                    lastUnit=shift?-1:id;
                    lastUnitClick=now;
                    lastUnitAt=cursor;
                }
            } else if(!shift) {
                lastUnit=-1;
                selectedBuilding=hitBuilding(cursor,0);
                if(auto b=battle.building(selectedBuilding)) {
                    if(b->type==Structure::HQ || productionTab(b->type)!=Tab::Base) tab=productionTab(b->type);
                } else if(const int i=hitCity(cursor);i>=0 && !battle.city[i].owner && battle.occupants(cityTargetBase+i)) {
                    selectedBuilding=cityTargetBase+i;
                }
            }
        } else {
            lastUnit=-1;
            for(const auto& u:battle.units) {
                if(u.team || u.role==Role::Carrier) continue;
                const auto center=centerOfUnit(u);
                if(camera.clipW(center)<Camera::minW) continue;
                const auto p=camera.screen(center);
                if((p.x-origin.x)*(p.x-cursor.x)>0 || (p.y-origin.y)*(p.y-cursor.y)>0) continue;
                if(!retained || !includes(selected,u.id)) selected.push_back(u.id);
            }
        }
        keepHarvestersSeparate();
        if(click) {
            if(id>=0 && includes(selected,id)) speak(*battle.find(id),Call::Select);
        } else if(!selected.empty()) {
            // Shift adds only the new recruits. Replacing a convoy with
            // soldiers also removes the old prefix during filtering.
            const auto start=selected.front()==first?retained:0;
            if(selected.size()>start) speak(std::span<const int>(selected).subspan(start),Call::Select);
        }
        if(!selected.empty() || selectedBuilding>=0) audio.play(Cue::Select);
    }
    cancelDrag();
}
void Client::loseFocus() {
    qualityInterrupted();
    clickUntil=0;
    cancelDrag();
    closeChat();
    if(networked) return;
    if(archive.playing) archive.paused=true;
    else if(playing() && !battle.autoplay[0]) panel=Panel::Pause;
}

void Client::cancelDrag() {
    // Win32 also reports capture loss after a successful button release.
    // Cancel an outstanding hold, preserving any completed click animation.
    held.action=-1;
    panning=mapping=dragging=spinning=false;
    bunkerPress=-1;
    if(!charts.terrainStroke.empty()) {
        charts.terrainStroke.clear();
        if(inField()) rebuildField();
    }
}
void Client::chatKey(int k) {
    if(!chatting) {
        cancelDrag();
        camera.scrollSpeed={};
        hideUI=false;
        chatting=true;
    } else if(k==VK_ESCAPE) closeChat();
    else if(k==VK_RETURN) {
        if(chatDraft.find_first_not_of(' ')==std::string::npos || duel->say(chatDraft)) closeChat();
        else chatError=true;
    } else if(k==VK_BACK && !chatDraft.empty()) {
        auto i=chatDraft.size()-1;
        while(i && (chatDraft[i]&0xc0)==0x80) --i;
        chatDraft.resize(i);
        chatError=false;
    }
}
void Client::key(int k,bool ctrl,bool shift) {
    if(panel==Panel::Archive) {tc::archive::key(*this,k);return;}
    lastUnit=-1;
    if(panel==Panel::Settings && bindingPage && bindingEdit>=0) {bindingKey(k);return;}
    if(k==VK_F12) {screenshot=true;return;}
    if(panel==Panel::Settings && quality.open()) {frontKey(k);return;}
    if(chatAvailable() && (chatting || k==VK_RETURN)) {chatKey(k);return;}
    if(panel==Panel::Network) {lobbyKey(k);return;}
    if(panel==Panel::Connection) {
        if(networked && (k==VK_LEFT || k==VK_RIGHT)) duel->cycleInvite(k==VK_RIGHT);
        if(k==VK_ESCAPE) activate(LeaveLink);
        if(k==VK_RETURN && (!networked || duel->recovering())) activate(FinishOffline);
        return;
    }
    if(networked) {
        if(!duel->ready) {
            if(k==VK_ESCAPE) duel->disconnect(*this,"Disconnected");
            return;
        }
        if(k==VK_F2 || k==VK_TAB || k==VK_F4 || (k=='R' && panel==Panel::Pause)) {
            commandMessage("Unavailable in a network game",true);
            return;
        }
    }
    if(panel==Panel::Maps && k==VK_ESCAPE && charts.swapPlayer>=0) {
        charts.swapPlayer=-1;
        return;
    }
    if(panel==Panel::Maps && addressFocused && directSetup()) {
        if(k==VK_ESCAPE || k==VK_TAB) addressFocused=false;
        else if(k==VK_RETURN) activate(JoinGame);
        else lobbyKey(k);
        return;
    }
    if(panel==Panel::None) k=(ctrl && k=='A')?'G':profile.prefs.actionFor(k);
    if(!editorTest && archiveKey(k,shift)) return;
    if(archive.recording) archive.dirty=true;
    if(showingFinalBlast()) return;
    if(panel==Panel::Editor) {editorKey(k,ctrl);return;}
    if(frontKey(k)) return;
    if(panel==Panel::Workshop) {
        if(k==VK_ESCAPE) activate(Back);
        else if(k==VK_RETURN) savePlan();
        else if(typing && k==VK_BACK) {
            if(replaceName) draft.name.clear();
            else if(!draft.name.empty()) {
                auto i=draft.name.size()-1;
                while(i && (draft.name[i]&0xc0)==0x80) --i;
                draft.name.resize(i);
            }
            replaceName=false;
        }
        else if(k==VK_LEFT || k==VK_RIGHT) spin+=k==VK_LEFT?.25f:-.25f;
        return;
    }
    if(k=='M') { audio.mute(muted=!muted); commandMessage(muted?"Audio muted":"Audio on");return; }
    if(k==VK_F3) {reportFPS=!reportFPS;return;}
    if(k==VK_ESCAPE && panel==Panel::None && refitTarget()) {
        refitting=refitPad=-1;
        noticeTime=0;
        return;
    }
    if(panel==Panel::Result && (k==VK_LEFT || k==VK_RIGHT)) {
        reportView.summary=false;
        reportView.metric=(reportView.metric+reportMetrics+(k==VK_LEFT?-1:1))%reportMetrics;
        return;
    }
    if(k==VK_RETURN && panel==Panel::Result) {activate(Resume);return;}
    if(k==VK_ESCAPE || k==VK_SPACE) {
        if(panel==Panel::Result) {
            if(k==VK_ESCAPE) togglePanel(Panel::Maps);
            else activate(Resume);
            return;
        }
        if(panel==Panel::Pause) {activate(Resume);return;}
        if(panel!=Panel::None) {panel=previous;return;}
        if(attackMode || buildingMode() || tool) {tool=None;attackMode=false;placing=Structure::Count;return;}
        if(k==VK_SPACE && staging) {staging=false;return;}
        activate(Pause);return;
    }
    if(k==VK_F2) {togglePanel(Panel::Maps);return;}
    if(k==VK_F1 && (mainBackground || battle.winner<0)) {togglePanel(Panel::Help);return;}
    if(k==VK_F6) {togglePanel(Panel::Languages);return;}
    if(panel==Panel::Maps) {
        if(k>='1' && k<'1'+Cartography::pageSize) activate(Change+k-'1');
        else if(k=='E') activate(EditorOpen);
        else if(k=='N') activate(NetworkSetup);
        else if(ctrl && (k==VK_LEFT || k==VK_RIGHT)) activate(k==VK_LEFT?PageBack:PageForward);
        else if(k==VK_LEFT || k==VK_RIGHT) activate(k==VK_LEFT?MapLeft:MapRight);
        if(k==VK_RETURN) activate(StartMatch);
        return;
    }
    if(panel!=Panel::None) {
        if(k=='R' && (panel==Panel::Pause||panel==Panel::Result)) restart(false);
        return;
    }
    if(k>='0' && k<='9') {
        auto& group=groups[k-'0'];
        if(ctrl) group=selected;
        else {
            std::erase_if(group,[&](int id){return !battle.find(id);});
            if(group.empty()) { commandMessage("Group is empty");return; }
            tool=None;
            attackMode=false;
            placing=Structure::Count;
            if(selected==group) focusSquad();
            if(!shift) selected.clear();
            selectedBuilding=-1;
            for(auto id:group) if(!includes(selected,id)) selected.push_back(id);
            keepHarvestersSeparate();
            if(!selected.empty()) speak(selected,Call::Select);
        }
        audio.play(Cue::Select);
        return;
    }
    if(k==VK_F4) openWorkshop();
    if(k=='Z') produce(Role::Brawler);
    if(k=='X') produce(Role::Flanker);
    if(k=='C') produce(Role::Marksman);
    if(k=='V') produce(Role::Artillery);
    if(k=='Q' || k=='E') {
        Vec3 pivot=camera.pick(camera.origin(),battle.ground());
        camera.turn=(camera.turn+(k=='Q'?3:1))%4;
        camera.center(pivot);
    }
    if(k=='H') camera.center(battle.bases[0]);
    if(k=='F') focusSquad();
    if(k=='G') selectAll();
    if(k=='U') activate(Disembark);
    if(k=='R') activate(SiegeMode);
    if(k=='N') activate(MineDrop);
    if(k=='J') activate(DeployHQ);
    if(!ctrl && !battle.autoplay[0] && battle.winner<0) {
        if(k=='L') {
            formationMode=Formation((int(formationMode)+1)%4);
            commandMessage(formationName(formationMode));
        }
        if(k=='K') {
            for(int id:selected) if(auto u=battle.find(id);u && !u->team && u->range>0) {
                const auto next=Stance((int(u->stance)+1)%3);
                if(orders().setStance(selected,next)) commandMessage(stanceName(next));
                return;
            }
            commandMessage("Select a unit first",true);
        }
        if(k=='P') {
            if(!canCommand()) { commandMessage(selected.empty()?"Select a unit first":"Invalid order",true);return; }
            const bool map=onMap(cursor);
            const auto dest=movePoint(cursor,map,map?mapPosition(cursor):camera.pick(cursor,battle.ground()));
            if(auto why=orders().move(selected,dest,true,formationMode,March::Patrol)) {
                commandMessage(why,true);
                return;
            }
            attackMode=staging=false;
            marker=dest;markerAge=0;markerTeam=0;
            speak(selected,Call::Move);
            audio.play(Cue::Order);
            commandMessage("Patrol");
        }
    }
    if(k=='T') activate(AttackMove);
    if(k=='B') activate(Stop);
    if(k==VK_F5) {refitting=refitPad=-1;hideUI=!hideUI;tool=None;placing=Structure::Count;attackMode=false;}
    if(k==VK_TAB && !battle.defeated[0]) {
        refitting=refitPad=-1;
        tool=None;
        attackMode=false;
        placing=Structure::Count;
        battle.autoplay[0]=!battle.autoplay[0];
        if(battle.autoplay[0]) for(auto& u:battle.units) if(u.team==0) {
            u.clearOrders();
            u.stance=Stance::Defensive;
            u.focus=-1;
            u.lane=-1;
        }
        staging=false;
        if(!battle.autoplay[0]) {selectAll();commandMessage("Manual control");}
        else {selected.clear();selectedBuilding=-1;audio.clearRadio();}
    }
}

void Client::chooseLanguage(Language value) {
    profile.language=value;
    panel=previous;
    if(!profile.write()) commandMessage("Cannot save designs",true);
}
void Client::openWorkshop(int index) {
    if(networked) {commandMessage("Unavailable in a network game",true);return;}
    cancelDrag();
    tool=None;
    placing=Structure::Count;
    attackMode=false;
    editing=index;
    typing=confirmDelete=false;
    spin=.06f;
    noticeTime=0;
    if(index>=0) draft=profile.plans.at(index);
    else if(!mainBackground && training() && battle.missionProgress==4)
        draft={"TC-"+std::to_string(profile.plans.size()+1),{2,0,0,0,0}};
    else {
        draft={"TC-"+std::to_string(profile.plans.size()+1),{2,1,1,0,0}};
        if(!mainBackground && selected.size()==1)
            if(auto u=battle.find(selected.front());u && ((isVehicle(u->role) && u->role!=Role::Strider) ||
                u->role==Role::Harvester || u->role==Role::Gunboat || u->role==Role::Helicopter))
                draft.design=u->design;
    }
    const int faction=partFaction(draft.design);
    workshopDoctrine=mainBackground && faction>=0?Doctrine(faction):battle.settings.doctrine[0];
    // Foreign plans remain saved but must not expose another side's exclusive parts.
    if(!mainBackground && faction>=0 && faction!=int(workshopDoctrine)) {
        if(draft.design.platform==1) draft.design.left=navalWeapon(workshopDoctrine);
        else {
            if(draft.design.drive>=4) draft.design.drive=signature(workshopDoctrine).drive;
            if(draft.design.roof>=3) draft.design.roof=signature(workshopDoctrine).roof;
        }
        editing=-1;
        draft.name="TC-"+std::to_string(profile.plans.size()+1);
    }
    panel=Panel::Workshop;
}
void Client::character(wchar_t ch) {
    const bool chat=chatting && chatAvailable();
    const bool name=typing && (panel==Panel::Workshop || panel==Panel::Editor || panel==Panel::Archive);
    if((!chat && !name) || ch<32 || ch==127) return;
    char data[4]{};
#ifdef __APPLE__
    if(ch>0xffff || (ch>=0xd800 && ch<=0xdfff)) return;
    int n=0;
    if(ch<0x80) data[n++]=char(ch);
    else {
        if(ch<0x800) data[n++]=char(0xc0|(ch>>6));
        else {
            data[n++]=char(0xe0|(ch>>12));
            data[n++]=char(0x80|((ch>>6)&63));
        }
        data[n++]=char(0x80|(ch&63));
    }
#else
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,&ch,1,data,4,nullptr,nullptr);
#endif
    if(!n || !Hud::supports(std::string_view(data,n))) return;
    if(chat) {
        if(chatDraft.size()+n<=Duel::chatLimit) {
            chatDraft.append(data,n);
            chatError=false;
        }
        return;
    }
    auto& label=panel==Panel::Archive?archive.browser.name:panel==Panel::Editor?charts.draft.name:draft.name;
    if(replaceName) label.clear();
    replaceName=false;
    if(std::count_if(label.begin(),label.end(),[](unsigned char c){return (c&0xc0)!=0x80;})<22)
        label.append(data,n);
}
void Client::savePlan(bool duplicate) {
    if(draft.name.find_first_not_of(' ')==std::string::npos) draft.name="TC-"+std::to_string(profile.plans.size()+1);
    Profile next=profile;
    const int index=duplicate || editing<0 ? int(next.plans.size()):editing;
    if(index==int(next.plans.size())) {
        auto plan=draft;
        plan.name=next.uniqueName(draft.name);
        next.plans.push_back(std::move(plan));
    } else {
        auto& plan=next.plans[index];
        plan.name.clear(); // Do not count this entry as a duplicate of itself.
        plan.name=next.uniqueName(draft.name);
        plan.design=draft.design;
    }
    if(!next.write()) {commandMessage("Cannot save designs",true);return;}
    profile=std::move(next);
    page=index/plansPerPage;
    editing=index;
    tab=Tab::Designs;
    panel=mainBackground?Panel::Main:Panel::None;
    audio.play(Cue::Ready);
    if(training() && !mainBackground && battle.missionProgress==4 &&
       !draft.design.platform && !draft.design.harvester && !battle.partIssue(draft.design)) trainStep(true);
    commandMessage("Design saved");
}
void Client::removePlan() {
    if(editing<0) return;
    if(!confirmDelete) {confirmDelete=true;return;}
    Profile next=profile;
    next.plans.erase(next.plans.begin()+editing);
    if(!next.write()) {commandMessage("Cannot save designs",true);return;}
    profile=std::move(next);
    page=std::min(page,std::max(0,int(profile.plans.size())-1)/plansPerPage);
    panel=mainBackground?Panel::Main:Panel::None;
    commandMessage("Design removed");
}
#include "training.inc"
} // namespace tc
