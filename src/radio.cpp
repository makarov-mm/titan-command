#include "client.hpp"

#include <algorithm>
#include <initializer_list>

namespace tc {
namespace {
enum class Speaker { Infantry, Technician, Crew, Machine, Medic, Pilot };
constexpr std::array impatient{Line::InfMore,Line::TechJoke,Line::CrewJoke,
                               Line::BotJoke,Line::MedJoke,Line::AirJoke};

Speaker speaker(const Unit& u) {
    if(u.role==Role::Medic) return Speaker::Medic;
    if(u.role==Role::Engineer || u.role==Role::RepairTruck || u.role==Role::Harvester)
        return Speaker::Technician;
    if(robotInfantry(u.role) || u.role==Role::Strider || u.role==Role::Brawler ||
       u.role==Role::Marksman || (u.role==Role::Custom && baseDrive(u.design.drive)==2))
        return Speaker::Machine;
    if(infantry(u.role)) return Speaker::Infantry;
    if(mobility(u)==Mobility::Air) return Speaker::Pilot;
    return Speaker::Crew;
}

bool readyForRadio(const Battle& b) {
    return !b.autoplay[0] && !b.defeated[0] && b.winner<0;
}
} // namespace

Line Radio::pick(const Unit& u,Call call) {
    using enum Line;
    const auto voice=speaker(u);
    if(call==Call::Repeat) return impatient[int(voice)];
    // Keep each voice's variations independent of the simulation RNG.
    auto choose=[&](std::initializer_list<Line> lines) {
        auto& next=variant[int(voice)][int(call)];
        Line result=lines.begin()[next++%lines.size()];
        if(result==lastLine && lines.size()>1) result=lines.begin()[next++%lines.size()];
        return result;
    };
    const bool ready=call==Call::Ready;
    const bool low=u.hp<=.3f*u.maxHp;
    switch(voice) {
    case Speaker::Infantry: {
        const bool rockets=u.role==Role::Rocketeer;
        switch(call) {
        case Call::Ready:return rockets?InfRocket:InfReady;
        case Call::Select:return choose({rockets?InfRocket:InfHere,InfOrders,InfReady,InfBoots});
        case Call::Stop:return InfStop;
        case Call::Attack:return choose({rockets?InfLaunch:InfFire,InfAim,InfAttack});
        case Call::AttackMove:return choose({InfAdvance,InfOnIt});
        case Call::Garrison:return InfDoor;
        case Call::Board:return InfBoard;
        case Call::Unload:return InfOut;
        case Call::Hurt:return low?InfHelp:InfHit;
        default:return choose({InfMove,InfMarch,InfOnIt,InfRun});
        }
    }
    case Speaker::Technician: {
        const auto intro=u.role==Role::Engineer?TechHere:u.role==Role::Harvester?TechRig:TechCrane;
        switch(call) {
        case Call::Ready:return intro;
        case Call::Select:return choose({intro,TechOrder,u.role==Role::Harvester?TechYes:TechReady});
        case Call::Stop:return TechStop;
        case Call::Gather:return choose({TechDig,TechOre,TechGo});
        case Call::Repair:return choose({TechFix,TechWeld});
        case Call::Rebuild:return TechBridge;
        case Call::Capture:return TechCapture;
        case Call::Garrison:return TechShelter;
        case Call::Board:return TechBoard;
        case Call::Hurt:return u.role==Role::Harvester?TechHelp:TechHit;
        default:return choose({TechMove,TechGo,TechYes});
        }
    }
    case Speaker::Medic:
        switch(call) {
        case Call::Ready:return MedReady;
        case Call::Select:return choose({MedHere,MedWhere,MedReady});
        case Call::Stop:return MedStop;
        case Call::Heal:return choose({MedAid,MedBandage,MedCare});
        case Call::Garrison:return MedHouse;
        case Call::Board:return MedBoard;
        case Call::Unload:return MedOut;
        case Call::Hurt:return low?MedLow:MedHit;
        default:return choose({MedMove,MedRun,MedYes});
        }
    case Speaker::Machine: {
        const auto intro=u.role==Role::GunnerBot?BotAmmo:u.role==Role::FlameBot?BotHot:
                         u.role==Role::LaserBot?BotLaser:BotOnline;
        switch(call) {
        case Call::Ready:return choose({intro,BotReady});
        case Call::Select:return choose({intro,BotAwait,BotScan,BotArmed});
        case Call::Stop:return BotStop;
        case Call::Attack:return choose({BotAttack,BotFire,BotYes});
        case Call::AttackMove:return BotAdvance;
        case Call::Garrison:return BotHouse;
        case Call::Board:return BotBoard;
        case Call::Unload:return BotExit;
        case Call::Service:return BotFix;
        case Call::Refit:return BotRefit;
        case Call::Hurt:return BotDamage;
        default:return choose({BotMove,BotGo,BotYes,BotStep});
        }
    }
    case Speaker::Pilot:
        switch(call) {
        case Call::Ready:return choose({AirReady,AirClear});
        case Call::Select:return choose({AirHere,AirPilot,AirAck});
        case Call::Stop:return AirStop;
        case Call::Attack:return choose({AirAim,AirEngage});
        case Call::AttackMove:return u.range>0?AirEngage:AirFly;
        case Call::Unload:return AirLanding;
        case Call::Hurt:return AirHit;
        default:return choose({AirFly,AirGo,AirAck});
        }
    case Speaker::Crew: {
        const bool ship=mobility(u)==Mobility::Water;
        const bool sub=u.role==Role::Submarine;
        const auto intro=sub?CrewSub:ship?CrewNav:
            u.role==Role::Bastion || u.role==Role::Artillery?CrewGuns:
            u.role==Role::Tank || specialistTank(u.role) || u.role==Role::FlameTank?CrewTank:CrewTruck;
        switch(call) {
        case Call::Ready:case Call::Select:
            if(ready) return intro;
            return ship?choose({intro,CrewHere,CrewYes}):choose({intro,CrewHere,CrewEngine,CrewYes,CrewStandBy});
        case Call::Stop:return ship?CrewStop:choose({CrewStop,CrewStopping,CrewHold});
        case Call::Attack:
            if(ship) return choose({sub?CrewTorpedo:CrewTarget,CrewFire,sub?CrewTarget:CrewAttack});
            return choose({CrewTarget,CrewFire,CrewLocked,CrewAttack,CrewOpenFire});
        case Call::AttackMove:if(u.range>0) return CrewAdvance; break;
        case Call::Move:
            if(u.range>0 && u.hurt>0 && u.hp<=.55f*u.maxHp && !u.path.empty() &&
               lengthSq(u.path.back()-u.pos)>18*18) return choose({CrewPullBack,CrewCover});
            break;
        case Call::Mine:return CrewMine;
        case Call::Pack:return CrewPack;
        case Call::Deploy:return u.role==Role::Crawler?CrewBase:u.role==Role::BunkerTruck?CrewBunker:CrewDeploy;
        case Call::Unload:return CrewOut;
        case Call::Service:case Call::Refit:return CrewFix;
        case Call::Hurt:return low?CrewLow:CrewHit;
        default:break;
        }
        return ship?choose({CrewSail,CrewYes,CrewGo}):choose({CrewMove,CrewEnRoute,CrewGo,CrewAdvanceNow,CrewForward,CrewCopy,CrewYes,CrewPush});
    }
    }
    return Count;
}

Line Radio::reply(const Unit& u,Call call,float now) {
    if(u.team || call==Call::Count || u.role==Role::Carrier) return Line::Count;
    if(call==Call::Ready) return report(pick(u,call),Report::Production,now);
    if(u.hp<=0) return Line::Count;
    if(call==Call::Select) {
        repeated=u.id==lastId && now-lastSelect<1.6f ? repeated+1 : 1;
        lastSelect=now;
        lastId=u.id;
        if(repeated>=5 && now>=nextJoke) {
            call=Call::Repeat;
            nextJoke=now+35;
            repeated=0;
        } else if(now<nextSelect || now<nextInput) return Line::Count;
        nextSelect=now+1;
    } else {
        repeated=0;
        if(now<nextInput) return Line::Count;
        nextInput=now+.3f;
        nextSelect=now+.55f;
    }
    quietUntil=now+2.2f;
    return lastLine=pick(u,call);
}

Line Radio::report(Line line,Report event,float now) {
    // Drop stale reports instead of building a narration queue in a firefight.
    constexpr float spacing[]{1.9f,10.f,12.f,7.f,28.f,7.f,4.f,24.f,14.f};
    static_assert(std::size(spacing)==int(Report::Count));
    if(line==Line::Count || event==Report::Count || now<quietUntil || now<nextReport[int(event)])
        return Line::Count;
    nextReport[int(event)]=now+spacing[int(event)];
    quietUntil=now+(event==Report::Rescue?1.9f:2.7f);
    return lastLine=line;
}

Line Radio::construction(Structure site) {
    using enum Line;
    constexpr std::array lines{
        BuildHQ,BuildPower,BuildRefinery,BuildBarracks,BuildFactory,BuildSilo,BuildRadar,BuildPad,
        BuildPort,BuildAir,BuildTech,BuildReactor,BuildJammer,
        BuildGun,BuildGun,BuildGun,BuildGun,BuildWall,BuildBunker,BuildBunker,
        BuildMany,BuildMany,BuildMany,BuildGun,BuildGun,BuildGun,BuildWall,BuildBunker,BuildBunker,BuildRadar
    };
    static_assert(lines.size()==unsigned(Structure::Count));
    return unsigned(site)<lines.size() ? lines[unsigned(site)] : Count;
}

Line Radio::dispatch(Line line,float now) {
    // These are actionable events even when a unit has just replied.
    if(line<Line::BuildHQ || line>Line::MissionLoss) return Line::Count;
    if(line==Line::FundsLow) {
        if(now<nextFunds) return Line::Count;
        nextFunds=now+10.f;
    } else if(line==Line::StorageFull) {
        if(now<nextStorage) return Line::Count;
        nextStorage=now+35.f;
    } else if(line==Line::BaseHit) {
        if(now<nextAlarm) return Line::Count;
        nextAlarm=now+22.f;
    }
    quietUntil=std::max(quietUntil,now+2.7f);
    return lastLine=line;
}

void Client::announce(Line line) {
    if(mainBackground || panel!=Panel::None || battle.autoplay[0]) return;
    if(line!=Line::MissionWin && line!=Line::MissionLoss && !readyForRadio(battle)) return;
    if(auto tx=radio.dispatch(line,clock);tx!=Line::Count) audio.say(tx,false);
}

Line Radio::observe(const Battle& b,float now) {
    if(!readyForRadio(b)) return Line::Count;
    // Sample only our units. Track edges (a new hit, pickup, delivery, etc.)
    // even during silence, so an old report cannot resurface ten seconds later.
    Line candidate=Line::Count;
    auto event=Report::Count;
    auto offer=[&](Line line,Report kind) {
        if(kind<event && now>=nextReport[int(kind)]) { candidate=line; event=kind; }
    };
    for(const auto& u:b.units) {
        if(u.team || u.hp<=0) continue;
        auto& state=watches[u.id];
        const bool first=!state.seen;
        const bool low=u.hp<=(speaker(u)==Speaker::Machine?.30f:.50f)*u.maxHp;
        bool surrounded=false;
        if(speaker(u)==Speaker::Crew && u.range>0) {
            // Evaluate only crews actually taking fire. Require three visible
            // armed attackers, with at least two on opposite sides.
            if(u.hurt>.05f) {
                int count=0;
                Vec3 firstDir{};
                bool opposite=false;
                for(const auto& v:b.units) {
                    const auto d=v.pos-u.pos;
                    if(b.allied(0,v.team) || v.range<=0 || lengthSq(d)>65*65 || lengthSq(d)<1 ||
                       !b.canSeeUnit(0,v)) continue;
                    if(!count++) firstDir=normalize(d);
                    else if(dot(firstDir,normalize(d))<-.42f) opposite=true;
                    if(count>=3 && opposite) { surrounded=true; break; }
                }
            }
            if(surrounded && !state.surrounded)
                offer(ringCycle++%2?Line::CrewFlank:Line::CrewRing,Report::Encircled);
            if(b.ticks-u.lastKillTick<6 && u.lastKillTick>state.seen)
                offer(killCycle++%2?Line::CrewClear:Line::CrewKill,Report::Kill);
        }
        state.surrounded=surrounded;
        // A second damage edge lets the crew answer even after the initial
        // half-health report. Re-arm only after substantial repairs.
        if(u.hp>.45f*u.maxHp) state.emergency=false;
        if(!state.emergency && u.hp<=.25f*u.maxHp && u.hurt>0 &&
           speaker(u)==Speaker::Crew && isLand(mobility(u))) {
            state.emergency=true;
            static constexpr std::array calls{Line::CrewPenetration,Line::CrewEvade,Line::CrewTurretFire};
            const unsigned options=(u.role==Role::Tank || specialistTank(u.role) || u.role==Role::FlameTank)?3:2;
            const auto start=emergencyCycle++%options;
            offer(calls[start]==lastLine?calls[(start+1)%options]:calls[start],Report::Emergency);
        } else if(!surrounded && low && !state.critical && u.hurt>0) offer(pick(u,Call::Hurt),Report::Damage);
        state.critical=low;
        state.seen=b.ticks;
        if(u.role==Role::Carrier) {
            const bool carrying=!u.passengers.empty();
            const auto* pad=b.building(u.repairPad);
            // A second vehicle may be behind us. Report a hold only after
            // lingering near this pad longer than an unobstructed approach.
            if(!carrying || !pad || state.pad!=u.repairPad || lengthSq(u.pos-pad->pos)>45*45)
                state.nearPadSince=0;
            else if(!state.nearPadSince) state.nearPadSince=b.ticks;
            const bool waiting=state.nearPadSince && b.ticks-state.nearPadSince>=2*tickRate;
            if(first && !carrying && u.rescueTarget>=0)
                offer((rescueCycle++%2)?Line::AirRescue:Line::AirSOS,Report::Rescue);
            else if(carrying && !state.loaded)
                offer(rescueCycle%2?Line::AirLift:Line::AirReturn,Report::Rescue);
            else if(waiting && !state.holding) offer(Line::AirWait,Report::Rescue);
            else if(!carrying && state.loaded)
                offer(state.pad>=0 && b.building(state.pad)?Line::AirDown:Line::AirEmergency,Report::Rescue);
            state.loaded=carrying;
            state.holding=waiting;
            state.pad=u.repairPad;
        } else if(u.role==Role::Harvester) {
            if(!state.rich && u.richCargo>0) offer(Line::TechRich,Report::Mining);
            if(!state.full && u.cargo>=cargoCapacity) offer(Line::TechFull,Report::Mining);
            state.rich=u.richCargo>0;
            state.full=u.cargo>=cargoCapacity;
        } else if(bomber(u)) {
            // A salvo is over in less than a second. Alternate between
            // reporting the first release and reporting the return flight.
            if(state.bombs>u.bombs) {
                if(!state.announceReload && u.bombs) offer(Line::AirBomb,Report::Sortie);
                if(!u.bombs) {
                    if(state.announceReload) offer(Line::AirReload,Report::Sortie);
                    state.announceReload=!state.announceReload;
                }
            }
            state.bombs=u.bombs;
        }
    }
    std::erase_if(watches,[&](const auto& entry){return entry.second.seen!=b.ticks;});
    return report(candidate,event,now);
}

void Client::speak(std::span<const int> ids,Call call) {
    for(int id:ids) if(auto* u=battle.find(id);u && !u->team && u->role!=Role::Carrier) {
        speak(*u,call);
        return;
    }
}
void Client::speak(const Unit& u,Call call) {
    if(mainBackground || panel!=Panel::None || !readyForRadio(battle)) return;
    const auto line=radio.reply(u,call,clock);
    if(line==Line::Count) return;
    const bool joke=std::find(impatient.begin(),impatient.end(),line)!=impatient.end();
    audio.say(line,joke || (call!=Call::Ready && call!=Call::Select));
}
} // namespace tc
