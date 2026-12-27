#include <windows.h>
#include "layout_ui.hpp"
#include "arena/arena.hpp"
#include "world/materials.hpp"
#include <unordered_set>

namespace tc {
void drawEffects(Hud& hud,const Camera& camera,const Battle& battle);
namespace {
bool includes(const std::vector<int>& ids, int id) { return std::find(ids.begin(),ids.end(),id)!=ids.end(); }
int tile(float coordinate) {return std::clamp(int((coordinate+120)/15),0,15);}
}
void Client::reset(Arena arena,bool demo) {
    const bool load=world.chunks.empty() || arena!=battle.arena;
    battle.reset(arena);
    battle.autoplay[0]=demo;
    if(load && renderer) {
        world={};
        buildArena(world,arena);
        MeshBuilder plane;
        plane.quad({-560,0,560},{560,0,560},{560,0,-560},{-560,0,-560});
        studio={world.mesh.indexCount(),plane.mesh.indexCount()};
        world.mesh.append(plane.mesh);
        water=arena==Arena::Pier?studio:MeshRange{};
        models.build(world);
        renderer->upload(world.mesh);
        world.mesh={};
    }
    cancelDrag();
    groups={};
    selected.clear();
    if(!demo) for(auto& u:battle.units) if(u.team==0 && isVehicle(u.role)) selected.push_back(u.id);
    camera.turn=demo?0:1;
    camera.span=demo?234.f:183.f;
    camera.sidebar=330*scale();
    camera.center(demo?Vec3{}:Vec3{0,0,73});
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
void Client::tick() {
    int owners[]={battle.relays[0].owner,battle.relays[1].owner,battle.relays[2].owner};
    int before=0,after=0;
    for(auto& b:battle.buildings) if(!b.team && b.progress>=1) ++before;
    battle.step();
    if(placing==Structure::Shipyard && battle.ticks>=nextBerthCheck) {
        berths=battle.berths();
        nextBerthCheck=battle.ticks+15;
    }
    for(auto& b:battle.buildings) if(!b.team && b.progress>=1) ++after;
    if(after>before && !battle.autoplay[0]) {audio.play(Cue::Ready);commandMessage("Construction complete");}
    if(!battle.building(selectedBuilding)) selectedBuilding=-1;
    std::erase_if(selected,[&](int id){return !battle.find(id);});
    for(auto& e:battle.effects) if(e.age==0) {
        auto p=camera.screen(e.from);
        const float pan=std::clamp(p.x/camera.width*2-1,-1.f,1.f);
        float volume=(p.x<0||p.y<0||p.x>camera.width||p.y>camera.height)?.14f:.6f;
        switch(e.kind) {
            case Fx::Spawn: if(!e.team && !battle.autoplay[0]) {audio.play(Cue::Ready);commandMessage("Reinforcement deployed");} break;
            case Fx::Bullet:audio.play(Cue::Gun,pan,volume);break;
            case Fx::Laser:audio.play(Cue::Laser,pan,volume);break;
            case Fx::Shell:case Fx::Rocket:audio.play(Cue::Shell,pan,volume);break;
            default: audio.play(Cue::Explosion,pan,volume);break;
        }
    }
    for(int i=0;i<3;i++) if(owners[i]!=battle.relays[i].owner) {
        const int team=battle.relays[i].owner;
        audio.play(team?Cue::Invalid:Cue::Captured);
        commandMessage(team?"Drill lost":"Drill captured");
    }
    if(battle.winner>=0) {
        panel=Panel::Result;
        hideUI=false;
        audio.play(battle.winner?Cue::Defeat:Cue::Victory);
    }
}
void Client::update(float seconds) {
    noticeTime-=seconds;
    markerAge+=seconds;
    clock+=seconds;
    camera.sidebar=hideUI?0.f:330*scale();
    hoverId=action(cursor)==None?hit(cursor,-1):-1;
}

// A tile stores a span into the second half of a variable-size GPU buffer.
// The CPU inserts a mark into every tile touched by its shadow or selection ring.
void Client::groundMarks() {
    for(auto& bucket:tiles) bucket.clear();
    auto insert=[&](Vec4 v,float x,float z){
        for(int j=tile(v.y-z);j<=tile(v.y+z);++j)
            for(int i=tile(v.x-x);i<=tile(v.x+x);++i) tiles[j*16+i].push_back(v);
    };
    for(auto& c:coverFor(battle.arena))
        insert({c.center.x,c.center.z,-c.half.x,c.half.z},c.half.x+10,c.half.z+10);
    for(auto& b:battle.buildings) {
        auto h=spec(b.type).half;
        insert({b.pos.x,b.pos.z,-h.x,b.id==selectedBuilding && !hideUI?-h.z:h.z},h.x+10,h.z+10);
    }
    std::unordered_set<int> chosen(selected.begin(),selected.end());
    for(auto& u:battle.units) {
        float r=unitSize(u)+.85f;
        insert({u.pos.x,u.pos.z,r,!hideUI && chosen.contains(u.id)?float(1+u.team):0.f},r*2,r*2);
        if((mobility(u)==Mobility::Water || mobility(u)==Mobility::Hover) && lengthSq(u.velocity)>1.f)
            insert({u.pos.x,u.pos.z,0.f,wrapAngle(u.baseYaw)+(u.design.drive==3?12.f:0.f)},22.f,22.f);
    }
    frame.ground.resize(tiles.size());
    size_t i=0;
    for(auto& bucket:tiles) {
        auto start=frame.ground.size();
        frame.ground.insert(frame.ground.end(),bucket.begin(),bucket.end());
        frame.ground[i++]={float(start),float(frame.ground.size()),0,0};
    }
}
void Client::compose() {
    frame.draws.clear();
    frame.overlay.clear();
    hud.vertices=&frame.overlay;
    auto& scene=frame.scene;
    scene={};
    const bool shop=panel==Panel::Workshop;
    Camera cam=camera;
    cam.sidebar=hideUI?0.f:330*scale();
    if(shop) {
        cam.sidebar=493*scale();
        cam.focus={0,5,0};
        cam.span=std::max(32.f,22.f*cam.width/cam.height);
        cam.turn=1;
    }
    scene.view=cam.matrix();
    Vec3 sun=shop?normalize(Vec3{.32f,1.12f,-.69f}):normalize(Vec3{-.79f,1.14f,.38f});
    float width=shop?19.f:185.f;
    scene.light=orthographicReversed(width,width,2.f,630.f)*viewMatrix(sun*310.f,-sun,{0,1,0});
    scene.eye={cam.eyeDir(),shop?clock:battle.time};
    scene.sun={sun,float(battle.arena)};
    scene.viewport={cam.width,cam.height,1/cam.ppm(),float(!shop && buildingMode())};
    if(shop) {
        frame.ground.clear();
        frame.draws.push_back({studio,{}, {6,0,0,0},false});
        Unit u{};
        u.role=Role::Custom;
        u.design=draft.design;
        u.kit=spec(u.design).kit;
        u.yaw=u.baseYaw=spin;
        u.elevation=.45f;
        models.drawUnit(frame,world,u,Arena::Pier,clock);
        drawWorkshop();
        return;
    }
    groundMarks();
    if(water.indexCount) frame.draws.push_back({water,Mat4::translation({0,-4,0}),{2,0,0,0},false});
    const Frustum frustum=Frustum::fromMatrix(scene.view);
    for(auto& chunk:world.chunks) {
        if(!chunk.castsShadow && !frustum.intersects(chunk.bounds)) continue;
        auto range=chunk.lods[camera.span>270 && chunk.lods[1].indexCount?1:0];
        frame.draws.push_back({range,{},{},chunk.castsShadow});
    }
    for(int i=0;i<3;++i) {
        auto& r=battle.relays[i];
        scene.relays[i]={r.pos.x,r.pos.z,float(r.owner),hideUI?0:relayRadius};
    }
    models.draw(frame,world,battle,cam);
    if(buildingMode() && panel==Panel::None && action(cursor)==None) {
        auto p=buildPoint();
        models.preview(frame,placing,p,battle.canBuild(placing,p)==nullptr,
                       placing==Structure::Shipyard?battle.shipyardYaw(p):0.f);
    }
    drawEffects(hud,cam,battle);
    if(!hideUI) drawHud();
    if(panel!=Panel::None) drawPanel();
}

Rect Client::minimap() const { LayoutUI l(*this);return l.px(l.box(Mini)); }
Vec2 Client::mini(Vec3 p) const {
    Rect r=minimap();
    return {r.x+(.5f+p.x/(2*kLimit))*r.w,r.y+(.5f+p.z/(2*kLimit))*r.h};
}
Vec3 Client::mapPosition(Vec2 p) const {
    Rect r=minimap();
    return onGround(battle.arena,{(saturate((p.x-r.x)/r.w)-.5f)*2*kLimit,0,(saturate((p.y-r.y)/r.h)-.5f)*2*kLimit});
}
Vec3 Client::buildPoint() const {
    auto p=camera.pick(cursor,battle.arena);
    p.x=2*std::round(p.x/2);
    p.z=2*std::round(p.z/2);
    if(placing==Structure::Shipyard && battle.canBuild(placing,p)) {
        float nearest=14.f;
        const Vec3 raw=p;
        for(auto site:berths) {
            float distance=length(Vec2{site.x-raw.x,site.z-raw.z});
            if(distance<nearest) {nearest=distance;p=site;}
        }
    }
    return onGround(battle.arena,p);
}
int Client::hit(Vec2 p,int team) const {
    int result=-1;
    float best=1;
    for(auto& u:battle.units) if(team<0 || team==u.team) {
        float radius=std::max(12*scale(),camera.ppm()*(unitSize(u)+1.4f));
        const float d=length(camera.screen(centerOfUnit(u))-p)/radius;
        if(d<best) {result=u.id;best=d;}
    }
    return result;
}
int Client::hitBuilding(Vec2 p,int team) const {
    float depth=-1e5f;
    int id=-1;
    const auto at=camera.atHeight(p,0),dir=camera.eyeDir();
    for(auto& b:battle.buildings) if(team<0 || team==b.team) {
        auto half=spec(b.type).half;
        auto pos=b.pos+Vec3{0,half.y,0};
        float enter=-1e4f, leave=1e4f;
        for(int i=0;i<3;++i) {
            const float a=(pos[i]-at[i])/dir[i],r=half[i]/std::abs(dir[i]);
            enter=std::max(enter,a-r);
            leave=std::min(leave,a+r);
        }
        if(enter<=leave && leave>depth) {id=b.id;depth=leave;}
    }
    return id;
}
const Building* Client::busyBuilding() const {
    if(auto b=battle.building(selectedBuilding);b && !b->queue.empty()) return b;
    for(auto& b:battle.buildings) if(!b.team && !b.queue.empty()) return &b;
    return nullptr;
}
int Client::action(Vec2 p) const {
    LayoutUI l(*this);
    p=p/l.s;
    if(panel==Panel::Maps) {
        for(int i=0;i<arenaCount;i++) if(l.box(Change+i).contains(p)) return Change+i;
        return Block;
    }
    if(panel==Panel::Languages) {
        for(int i=0;i<int(Language::Count);++i) if(l.box(LanguageChoice+i).contains(p)) return LanguageChoice+i;
        return Block;
    }
    if(panel==Panel::Workshop) {
        for(int i=0;i<12;i++) if(l.box(Part+i).contains(p)) return Part+i;
        for(int a:{Name,Save,Back,CopyPlan,DeletePlan})
            if((editing>=0 || (a!=CopyPlan && a!=DeletePlan)) && l.box(a).contains(p)) return a;
        return p.x<l.ws?None:Block;
    }
    if(panel==Panel::Help) return Resume;
    if(panel==Panel::Pause || panel==Panel::Result) {
        for(int a:{Resume,Restart,Exit,Auto}) if(l.box(a).contains(p)) return a;
        return Block;
    }
    if(hideUI) return None;
    for(int a:{Mini,Home,ChooseMap,Languages,Help,Pause,AttackMove,Stop,All,Center,Workshop,Queue})
        if(l.box(a).contains(p)) return a;
    if(staging && !buildingMode() && !attackMode && l.box(Begin).contains(p)) return Begin;
    for(int i=0;i<3;i++) if(l.box(DrillGo+i).contains(p)) return DrillGo+i;
    for(int i=0;i<4;i++) if(l.box(Category+i).contains(p)) return Category+i;
    if(tab==Tab::Designs) {
        if(l.box(PrevPage).contains(p)) return PrevPage;
        if(l.box(NextPage).contains(p)) return NextPage;
        for(int i=0;i<plansPerPage && page*plansPerPage+i<int(profile.plans.size());++i) {
            if(l.planBox(i).contains(p)) return Card+i;
            if(l.box(Edit+i).contains(p)) return Edit+i;
        }
    } else for(int i=0;i<(tab==Tab::Defense?3:10);i++) if(l.box(Card+i).contains(p)) return Card+i;
    if(p.x>l.side || (p.y>l.h-101 && std::abs(p.x-l.mid)<420)) return Block;
    return None;
}
void Client::commandMessage(std::string s,bool error) {
    notice=std::move(s);
    noticeTime=2;
    if(error) audio.play(Cue::Invalid);
}
void Client::produce(Role role,Design design,std::string planName) {
    if(battle.autoplay[0]) { commandMessage("Press Tab to take command"); return; }
    if(auto msg=battle.canProduce(role,0,design)) {commandMessage(msg,true);return;}
    if(battle.produce(role,0,design,std::move(planName))) {
        audio.play(Cue::Queue);
        staging=false;
        noticeTime=0;
    }
}
void Client::focusSquad() {
    if(auto b=battle.building(selectedBuilding)) {camera.center(b->pos);return;}
    Vec3 sum{};
    int n=0;
    for(int id:selected) if(auto u=battle.find(id)) { sum+=u->pos; n++; }
    camera.center(n?sum/float(n):battle.bases[0]);
}
void Client::selectAll() {
    selected.clear();
    selectedBuilding=-1;
    for(auto& u:battle.units) if(!u.team && u.role!=Role::Harvester) selected.push_back(u.id);
    audio.play(Cue::Select);
}
void Client::togglePanel(Panel target) {
    cancelDrag();
    if(panel==target) {panel=previous;return;}
    if(panel!=Panel::Maps && panel!=Panel::Help && panel!=Panel::Languages) previous=panel;
    panel=target;
}
bool Client::activate(int a) {
    if((a==AttackMove || a==Stop || a==Queue || (a>=Card && a<Card+10)) && battle.autoplay[0]) {
        commandMessage("Press Tab to take command");
        return true;
    }
    if(a>=LanguageChoice && a<LanguageChoice+int(Language::Count)) chooseLanguage(Language(a-LanguageChoice));
    else if(a>=Part && a<Part+12) {
        const int i=a-Part;
        auto& d=draft.design;
        int* settings[]={&d.hull,&d.left,&d.right,&d.roof};
        if(i<4) d.drive=i;
        else *settings[(i-4)/2]=i%2;
        confirmDelete=typing=false;
        audio.play(Cue::Select);
    }
    else if(a>=DrillGo && a<DrillGo+3) camera.center(battle.relays[a-DrillGo].pos);
    else if(a>=Change && a<Change+arenaCount) reset(Arena(a-Change));
    else if(a>=Category && a<Category+4) {
        tab=Tab(a-Category);
        attackMode=false;
        placing=Structure::Count;
    } else if(a>=Edit && a<Edit+plansPerPage) openWorkshop(page*plansPerPage+a-Edit);
    else if(a>=Card && a<Card+10) {
        int i=a-Card;
        if(tab==Tab::Designs) {
            int id=page*plansPerPage+i;
            if(id<int(profile.plans.size())) {
                const auto& plan=profile.plans[id];
                produce(Role::Custom,plan.design,plan.name);
            }
        } else if(tab==Tab::Units) produce(Role(i));
        else {
            auto type=Structure(i+(tab==Tab::Defense?10:0));
            if(spec(type).cost>battle.credits[0]) {commandMessage("Insufficient credits",true);return true;}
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
        case ChooseMap:togglePanel(Panel::Maps);break;
        case Languages:togglePanel(Panel::Languages);break;
        case Help:togglePanel(Panel::Help);break;
        case Pause:panel=Panel::Pause;break;
        case Resume:
            if(panel==Panel::Result) togglePanel(Panel::Maps);
            else panel=panel==Panel::Help?previous:Panel::None;
            break;
        case Restart:reset(battle.arena);break;
        case Auto:reset(battle.arena,true);break;
        case Exit:quit=true;break;
        case Home:camera.center(battle.bases[0]);break;
        case Center:focusSquad();break;
        case AttackMove:placing=Structure::Count;attackMode=!attackMode;break;
        case Stop:battle.stop(selected);attackMode=false;audio.play(Cue::Order);break;
        case All:selectAll();break;
        case Workshop:openWorkshop();break;
        case Name:typing=replaceName=true;confirmDelete=false;break;
        case Save:savePlan();break;
        case CopyPlan:savePlan(true);break;
        case DeletePlan:removePlan();break;
        case Back:panel=Panel::None;typing=false;break;
        case PrevPage:page=std::max(0,page-1);break;
        case NextPage:if((page+1)*plansPerPage<int(profile.plans.size())) ++page;break;
        case Queue:
            if(auto b=busyBuilding()) {
                camera.center(b->pos);
                selected.clear();
                selectedBuilding=b->id;
            }
            break;
        default:return false;
    }
    return true;
}
void Client::order(Vec2 p,bool engage) {
    attackMode=false;
    if(battle.autoplay[0]) { commandMessage("Press Tab to take command");return; }
    if(selected.empty()) {commandMessage("Select a unit first",true);return;}
    const bool map=!hideUI && minimap().contains(p);
    int target=map?-1:hit(p,1);
    auto structure=battle.building(map?-1:hitBuilding(p,-1));
    marker=map?mapPosition(p):camera.pick(p,battle.arena);
    if(map) for(auto& b:battle.buildings)
        if(length(mini(b.pos)-p)<8*scale()) structure=&b;
    bool hostile=target>=0 || (structure && structure->team);
    if(target>=0) {
        battle.attack(selected,target);
        marker=centerOfUnit(*battle.find(target));
    } else if(structure && structure->team) {
        battle.attack(selected,structure->id);
        marker=structure->pos;
    } else if(structure && battle.repair(selected,structure->id)) {
        marker=structure->pos;
    } else {
        for(const auto& r:battle.relays) {
            auto label=camera.screen(r.pos+Vec3{0,11,0})-Vec2{0,13*scale()};
            if((map && length(p-mini(r.pos))<10*scale()) || (!map && length(p-label)<20*scale())) marker=r.pos;
        }
        marker.x=std::clamp(marker.x,-114.f,114.f);
        marker.z=std::clamp(marker.z,-114.f,114.f);
        marker=onGround(battle.arena,marker);
        bool assigned=false;
        for(auto& field:battle.fields) if(field.amount && length(field.pos-marker)<10) {
            assigned=battle.harvest(selected,field.pos);
            if(assigned) marker=field.pos;
            break;
        }
        if(!assigned) if(auto reason=battle.move(selected,marker,engage)) {
            commandMessage(reason,true);
            return;
        }
    }
    staging=false;
    markerAge=0;
    markerTeam=hostile?1:engage?-1:0;
    audio.play(Cue::Order);
}
void Client::pointer(Vec2 p) {
    if(mapping) camera.center(mapPosition(p));
    if(panning) camera.pan(last-p);
    if(spinning) spin+=(p.x-last.x)*.009f;
    last=cursor=p;
}
void Client::press(int button,bool shift) {
    const int a=action(cursor);
    if(panel==Panel::Workshop) {
        if(button==0) {
            if(a!=Name) typing=false;
            if(a==None) spinning=true;
            else activate(a);
        }
        return;
    }
    if(button==1 && panel==Panel::None && (buildingMode() || attackMode)) {
        placing=Structure::Count;
        attackMode=false;
        return;
    }
    if(button==0 && activate(a)) return;
    if(panel!=Panel::None) return;
    if(a==Queue && button==1 && !battle.autoplay[0]) {
        if(auto b=busyBuilding();b && battle.cancel(b->id)) commandMessage("Order canceled");
        return;
    }
    if(a!=None && a!=Mini) return;
    if(button==2) { panning=true; return; }
    if(button==0 && a==Mini && !attackMode) {mapping=true;camera.center(mapPosition(cursor));return;}
    if(button==0 && buildingMode()) {
        auto p=buildPoint();
        if(auto why=battle.canBuild(placing,p)) {commandMessage(why,true);return;}
        if(battle.build(placing,p)) {
            staging=false;
            noticeTime=0;
            if(!shift) placing=Structure::Count;
            else if(placing==Structure::Shipyard) berths=battle.berths();
            audio.play(Cue::Queue);
        }
        return;
    }
    if(button==1 || (button==0 && attackMode)) {order(cursor,shift||attackMode);return;}
    dragging=true;
    origin=cursor;
}
void Client::release(int button,bool shift) {
    if(!button && dragging && panel==Panel::None) {
        if(!shift) selected.clear();
        selectedBuilding=-1;
        if(length(cursor-origin)<6*scale()) {
            int id=hit(cursor,0);
            if(id>=0) {
                if(includes(selected,id)) std::erase(selected,id);
                else selected.push_back(id);
            } else if(!shift) {
                selectedBuilding=hitBuilding(cursor,0);
                if(auto b=battle.building(selectedBuilding)) {
                    if(b->type==Structure::HQ) tab=Tab::Base;
                    else for(int i=0;i<10;i++) if(producer(Role(i))==b->type) tab=Tab::Units;
                }
            }
        } else {
            for(auto& u:battle.units) if(!u.team && !includes(selected,u.id)) {
                Vec2 p=camera.screen(centerOfUnit(u));
                if((p.x-origin.x)*(p.x-cursor.x)<=0 && (p.y-origin.y)*(p.y-cursor.y)<=0)
                    selected.push_back(u.id);
            }
        }
        if(!selected.empty() || selectedBuilding>=0) audio.play(Cue::Select);
    }
    cancelDrag();
}
void Client::cancelDrag() { panning=mapping=dragging=spinning=false; }
void Client::key(int k,bool ctrl,bool shift) {
    if(k==VK_F12) {screenshot=true;return;}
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
        else if(k==VK_LEFT || k==VK_RIGHT) spin+=k==VK_LEFT?-.25f:.25f;
        return;
    }
    if(k=='M') { audio.mute(muted=!muted); commandMessage(muted?"Audio muted":"Audio on");return; }
    if(k==VK_F3) {reportFPS=!reportFPS;return;}
    if(k==VK_ESCAPE || k==VK_SPACE) {
        if(panel==Panel::Result) {togglePanel(Panel::Maps);return;}
        if(panel!=Panel::None) {panel=panel==Panel::Pause?Panel::None:previous;return;}
        if(attackMode || buildingMode()) {attackMode=false;placing=Structure::Count;return;}
        if(k==VK_SPACE && staging) {staging=false;return;}
        cancelDrag();panel=Panel::Pause;return;
    }
    if(k==VK_F2) {togglePanel(Panel::Maps);return;}
    if(k==VK_F1 && battle.winner<0) {togglePanel(Panel::Help);return;}
    if(k==VK_F6) {togglePanel(Panel::Languages);return;}
    if(panel==Panel::Maps && k>='1' && k<='6') {reset(Arena(k-'1'));return;}
    if(panel!=Panel::None) {
        if(k=='R' && (panel==Panel::Pause||panel==Panel::Result)) reset(battle.arena);
        return;
    }
    if(k>='0' && k<='9') {
        auto& group=groups[k-'0'];
        if(ctrl) group=selected;
        else {
            std::erase_if(group,[&](int id){return !battle.find(id);});
            if(group.empty()) { commandMessage("Group is empty");return; }
            if(selected==group) focusSquad();
            if(!shift) selected.clear();
            selectedBuilding=-1;
            for(auto id:group) if(!includes(selected,id)) selected.push_back(id);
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
        Vec3 pivot=camera.pick(camera.origin(),battle.arena);
        camera.turn=(camera.turn+(k=='Q'?3:1))%4;
        camera.center(pivot);
    }
    if(k=='H') camera.center(battle.bases[0]);
    if(k=='F') focusSquad();
    if(k=='G' || (ctrl && k=='A')) selectAll();
    if(k=='T') activate(AttackMove);
    if(k=='B') activate(Stop);
    if(k==VK_F5) {hideUI=!hideUI;placing=Structure::Count;}
    if(k==VK_TAB) {
        attackMode=false;
        placing=Structure::Count;
        battle.autoplay[0]=!battle.autoplay[0];
        if(battle.autoplay[0]) for(auto& u:battle.units) if(u.team==0) {
            u.focus=-1;
            u.lane=-1;
        }
        staging=false;
        if(!battle.autoplay[0]) {selectAll();commandMessage("Manual control");}
        else {selected.clear();selectedBuilding=-1;camera.center({});camera.span=233;}
    }
}

void Client::chooseLanguage(Language value) {
    profile.language=value;
    panel=previous;
    if(!profile.write()) commandMessage("Cannot save designs",true);
}
void Client::openWorkshop(int index) {
    cancelDrag();
    placing=Structure::Count;
    attackMode=false;
    editing=index;
    typing=confirmDelete=false;
    spin=.06f;
    noticeTime=0;
    if(index>=0) draft=profile.plans.at(index);
    else {
        draft={"TC-"+std::to_string(profile.plans.size()+1),{2,1,1,0,0}};
        if(selected.size()==1)
            if(auto u=battle.find(selected.front());u && isVehicle(u->role)) draft.design=u->design;
    }
    panel=Panel::Workshop;
}
void Client::character(wchar_t ch) {
    if(panel!=Panel::Workshop || !typing || ch<32 || ch==127) return;
    char data[4]{};
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,&ch,1,data,4,nullptr,nullptr);
    if(!n || !Hud::supports(std::string_view(data,n))) return;
    if(replaceName) draft.name.clear();
    replaceName=false;
    if(std::count_if(draft.name.begin(),draft.name.end(),[](unsigned char c){return (c&0xc0)!=0x80;})<22)
        draft.name.append(data,n);
}
void Client::savePlan(bool duplicate) {
    if(draft.name.find_first_not_of(' ')==std::string::npos) draft.name="TC-"+std::to_string(profile.plans.size()+1);
    Profile next=profile;
    const int index=duplicate || editing<0 ? int(next.plans.size()):editing;
    if(index==int(next.plans.size())) {
        if(std::any_of(next.plans.begin(),next.plans.end(),[&](auto& p){return p.name==draft.name;}))
            draft.name+=" #"+std::to_string(index+1);
        next.plans.push_back(draft);
    } else next.plans[index]=draft;
    if(!next.write()) {commandMessage("Cannot save designs",true);return;}
    profile=std::move(next);
    page=index/plansPerPage;
    tab=Tab::Designs;
    panel=Panel::None;
    audio.play(Cue::Ready);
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
    panel=Panel::None;
    commandMessage("Design removed");
}
} // namespace tc
