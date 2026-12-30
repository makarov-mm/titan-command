// Training is a local skirmish. Its checkpoint stores the current objective
// in the same field that holds campaign drill timers.
namespace {
enum Lesson { PowerUp, Refine, Delivery, Factory, DesignRig, ProduceRig,
              Drill, Fortify, Service, Defend, Assault };
bool schoolSite(const Battle& b,Structure type) {
    for(const auto& site:b.buildings)
        if(!site.team && site.type==type && site.progress>=1 && site.hp>0 && !site.disabled) return true;
    return false;
}
int rigCard(const Client& c) {
    for(int offset=0;offset<plansPerPage;++offset) {
        const int first=c.editing>=0 && c.editing/plansPerPage==c.page?c.editing%plansPerPage:0;
        const int i=(first+offset)%plansPerPage;
        const int index=c.page*plansPerPage+i;
        if(index>=int(c.profile.plans.size())) continue;
        const auto d=c.profile.plans[index].design;
        if(!d.platform && !d.harvester && !c.battle.partIssue(d)) return i;
    }
    return -1;
}
const Unit* practiceTank(const Battle& b) {
    for(const auto& u:b.units) if(!u.team && u.role==Role::Tank) return &u;
    return nullptr;
}
}

void Client::startTraining() {
    auto rules=preset(2);
    rules.compact=2;
    rules.mission=trainingMission;
    rules.weatherMode=WeatherMode::Clear;
    rules.difficulty[1]=Difficulty::Easy;
    rules.victory=VictoryRule::Headquarters;
    charts.chosenFile.clear();
    reset(compactArena(2),false,rules);
    battle.autoplay[1]=false;
    staging=false;
    tc::archive::autosave(*this,true);
    audio.play(Cue::Deploy);
}

void Client::trainStep(bool skip) {
    auto& b=battle;
    if(!training() || b.winner>=0 || archive.playing || networked) return;
    auto& step=b.missionProgress;
    if(step<PowerUp || step>=Assault) return;
    if(!skip) {
        switch(step) {
        case PowerUp: if(!schoolSite(b,Structure::Power)) return; break;
        case Refine: if(!schoolSite(b,Structure::Refinery)) return; break;
        case Delivery: return; // A credit from the unloading bay advances this step.
        case Factory: if(!schoolSite(b,Structure::Factory)) return; break;
        case DesignRig: return; // savePlan confirms a usable land design.
        case ProduceRig:
            if(std::none_of(b.units.begin(),b.units.end(),[](const Unit& u) {
                return !u.team && u.role==Role::Custom && !u.planName.empty();
            })) return;
            break;
        case Drill:
            if(std::none_of(b.relays.begin(),b.relays.end(),[](const Relay& r){return r.owner==0;})) return;
            break;
        case Fortify:
            if(std::none_of(b.garrisons.begin(),b.garrisons.end(),[](const auto& pair) {
                return !pair.second.empty() && !pair.second.front().team;
            })) return;
            break;
        case Service:
            if(const auto* tank=practiceTank(b);tank && tank->hp<tank->maxHp) return;
            break;
        case Defend:
            if(std::any_of(b.units.begin(),b.units.end(),[](const Unit& u) {
                return u.team==1 && u.role==Role::Rifleman;
            })) return;
            break;
        default: return;
        }
    }
    ++step;
    if(archive.recording) archive.dirty=true;
    if(step==Service) {
        // Keep the drill above the automatic recovery threshold.
        for(auto& u:b.units) if(!u.team && u.role==Role::Tank) {
            u.hp=std::min(u.hp,.65f*u.maxHp);
            camera.center(u.pos);
            break;
        }
    }
    if(step==Defend) b.trainingRaid();
    if(step==Assault) audio.say(Line::CrewClear);
    if(step==ProduceRig) audio.say(Line::BotReady);
    audio.play(Cue::Ready);
}

int Client::lessonTarget() const {
    const auto building=[&](Structure type) {
        const auto group=type==Structure::Bunker?Tab::Defense:Tab::Base;
        if(tab!=group) return Category+int(group);
        for(int i=0;i<cardCount(group);++i)
            if(cardStructure(group,i,Doctrine::Standard)==type) return Card+i;
        return int(None);
    };
    switch(battle.missionProgress) {
    case PowerUp: return building(Structure::Power);
    case Refine: return building(Structure::Refinery);
    case Factory: return building(Structure::Factory);
    case DesignRig: return Workshop;
    case ProduceRig:
        if(tab!=Tab::Designs) return Category+int(Tab::Designs);
        if(const int i=rigCard(*this);i>=0) return Card+i;
        return Workshop;
    case Drill: return DrillGo+1;
    case Fortify: if(!schoolSite(battle,Structure::Bunker)) return building(Structure::Bunker);break;
    case Service: return schoolSite(battle,Structure::Repair)?int(RepairTool):building(Structure::Repair);
    case Defend: return Category+int(Tab::Defense);
    case Assault: return Mini;
    }
    return None;
}

void Client::drawTraining() {
    constexpr const char* tasks[]={
        "Place a power plant near your headquarters.",
        "Build a refinery. Leave the striped bay clear.",
        "Watch your Harvester unload its first crystals.",
        "Build a factory to assemble vehicles.",
        "Open the Workshop and save a combat walker.",
        "Order your blueprint from Designs. Wait for rollout.",
        "Select tanks, click B, then right-click inside the ring.",
        "Build a bunker. Select infantry and right-click it.",
        "Build a repair pad. Click the wrench, then the marked tank.",
        "Stop the incoming riflemen. Use your bunker and tanks.",
        "Click this briefing to locate the enemy HQ. Destroy it."
    };
    static_assert(std::size(tasks)==Assault+1);
    const int step=std::clamp(battle.missionProgress,0,int(Assault));
    const LayoutUI ui(*this);
    const float s=ui.s;
    const auto box=ui.box(LessonPanel),skip=ui.box(LessonSkip);
    hud.rect(ui.px(box),chrome::panel);
    const auto lineText=[&](Rect r,float size,std::string_view text,Ink ink,float align) {
        const float width=hud.measure(size,text,true);
        if(width>r.w) size*=r.w/width;
        hud.text((r.x+align*r.w)*s,(r.y+.5f*(r.h-size))*s,size*s,text,ink,align,true);
    };
    const auto title=std::string(t("Training"))+"    "+std::to_string(step+1)+" / "+std::to_string(std::size(tasks));
    lineText({box.x+14,box.y+5,box.w-128,28},16,title,ice,0);
    lineText({box.x+14,box.y+37,box.w-28,32},18,t(tasks[step]),white,0);
    if(step<Assault) {
        hud.rect(ui.px(skip),chrome::button(skip.contains(cursor/s)));
        lineText({skip.x+4,skip.y,skip.w-8,skip.h},15,t("Skip"),white,.5f);
    }
    const auto focus=lessonTarget();
    if(focus!=None && !buildingMode()) hud.outline(ui.px(ui.box(focus)),ice,2*s);
    const auto point=[&](Vec3 pos) {
        const auto p=camera.screen(pos);
        if(p.x<20*s || p.x>(ui.side-20)*s || p.y<78*s || p.y>camera.height-30*s) return;
        const float r=(21+3*std::sin(clock*4))*s;
        hud.ring(p,r,5*s,chrome::well);
        hud.ring(p,r,2*s,ice);
    };
    if(step==Service) { if(const auto* tank=practiceTank(battle)) point(tank->pos); }
    if(step==Delivery) for(const auto& u:battle.units) if(!u.team && u.role==Role::Harvester) point(u.pos);
    if(step==Fortify) for(const auto& site:battle.buildings)
        if(!site.team && site.type==Structure::Bunker && site.progress>=1) point(site.pos);
    if(step==Drill) point(battle.relays[1].pos);
    if(step==Assault) point(battle.bases[1]);
}
