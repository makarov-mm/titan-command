#include "battle.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace tc {
namespace {
constexpr int N=Battle::sightSide, sightCells=N*N;
constexpr float pitch=2*titan::kLimit/N;
int cell(float x) {return std::clamp(int((x+titan::kLimit)/pitch),0,N-1);}
int indexOf(Vec3 p) {return cell(p.z)*N+cell(p.x);}

template<class Emit>
void eachJammer(const Battle& battle,Emit emit) {
    for(const auto& site:battle.buildings)
        if(site.type==Structure::Jammer && site.hp>0 && site.progress>=1 &&
           !site.disabled && !battle.lowPower(site.team)) emit(site.team,site.pos,jammerRadius);
    for(const auto& u:battle.units) if(u.hp>0 && mobileJammer(u))
        emit(u.team,u.pos,mobileJammerRadius);
}

// Rasterize in runs, including cells touched by a sensor on the boundary.
void disk(std::vector<unsigned char>& bits,Vec3 p,float radius,unsigned char viewers) {
    const float x=(p.x+titan::kLimit)/pitch-.5f,z=(p.z+titan::kLimit)/pitch-.5f;
    const float r=radius/pitch+.48f;
    for(int row=std::max(0,int(std::ceil(z-r))); row<=std::min(N-1,int(z+r)); ++row) {
        const float reach=std::sqrt(std::max(0.f,r*r-(row-z)*(row-z)));
        const int lo=std::max(0,int(std::ceil(x-reach))), hi=std::min(N-1,int(x+reach));
        for(int col=lo;col<=hi;++col) bits[row*N+col]|=viewers;
    }
}
}
// The nearest drill is fixed for the duration of a match. Its visibility
// changes only when the owner or the observing alliance changes.
void Battle::seedDrillSight(std::vector<unsigned char>& bits,
                            const std::array<unsigned char,maxPlayers>& friends) {
    std::array<unsigned char,drillCount> viewers{};
    bool uplink=false;
    for(int j=0;j<drillCount;++j) if(relays[j].owner>=0) {
        viewers[j]=friends[relays[j].owner];
        uplink=true;
    }
    if(!uplink) {
        bits.assign(sightCells,0);
        return;
    }
    if(drillSector.empty()) {
        drillSector.resize(sightCells);
        drillCoverage.clear();
        for(int z=0;z<N;++z) for(int x=0;x<N;++x) {
            const float px=(x+.5f)*pitch-titan::kLimit,pz=(z+.5f)*pitch-titan::kLimit;
            float best=10*titan::kLimit*titan::kLimit;
            for(int j=0;j<drillCount;++j) {
                const float dx=relays[j].pos.x-px,dz=relays[j].pos.z-pz;
                const float d=dx*dx+dz*dz;
                if(d<best) {
                    best=d;
                    drillSector[z*N+x]=static_cast<unsigned char>(j);
                }
            }
        }
    }
    if(drillCoverage.empty() || viewers!=drillViewers) {
        drillViewers=viewers;
        drillCoverage.resize(sightCells);
        for(int i=0;i<sightCells;++i) drillCoverage[i]=viewers[drillSector[i]];
    }
    bits=drillCoverage;
}
void Battle::updateSight() {
    // Stamp previously visible cells when they disappear. No timers run in
    // wall time and previously scouted ground survives a temporary blackout.
    if(lastSeen.empty()) lastSeen.assign(settings.players*sightCells,-1);
    std::array<unsigned char,maxPlayers> friends{};
    for(int a=0;a<settings.players;++a)for(int b=0;b<settings.players;++b)
        if(allied(a,b)) friends[a]|=static_cast<unsigned char>(1<<b);
    // A fallen commander still shares the surviving allies' sensors. Only
    // after the entire alliance falls can they observe the other armies.
    if(winner<0 && settings.players>2) {
        unsigned living=0;
        for(int p=0;p<settings.players;++p) if(!defeated[p]) living|=1u<<p;
        unsigned char viewers=0;
        for(int p=0;p<settings.players;++p) if(!(friends[p]&living))
            viewers|=static_cast<unsigned char>(1u<<p);
        if(viewers) for(auto& mask:friends) mask|=viewers;
    }
    interference.assign(sightCells,0);
    bool active=false;
    eachJammer(*this,[&](int owner,Vec3 p,float radius) {
        disk(interference,p,radius,static_cast<unsigned char>(~friends[owner]));
        active=true;
    });
    auto& current=sightBuffer;
    auto& close=closeBuffer;
    seedDrillSight(current,friends);
    if(active) close.assign(sightCells,0);
    packedAt=-1;
    for(const auto& site:buildings) if(site.hp>0 && !wallType(site.type)){
        const bool online=site.progress>=1 && !site.disabled;
        const bool antenna=online && site.type==Structure::Radar && radar[site.team];
        const float radius=antenna?202.f:!online?42.f:site.type==Structure::HQ?157.f:
            site.type==Structure::RelayPost && !lowPower(site.team)?relayPostRadius:
            std::max(94.f,spec(site.type).range+30.f);
        disk(current,site.pos,radius,friends[site.team]);
        if(active)disk(close,site.pos,38,friends[site.team]);
    }
    for(const auto& [id,crew]:garrisons) {
        const auto box=shelterBox(id);
        const auto mask=friends[crew.front().team];
        disk(current,box.center,110.f,mask);
        if(active) disk(close,box.center,68.f,mask);
    }
    std::vector<Unit*> submarines;
    for(auto& u:units) if(u.hp>0){
        if(u.role==Role::Submarine) {
            u.sonarContacts=0;
            submarines.push_back(&u);
        }
        const float visual=u.role==Role::Surveyor && u.deployment>=1?surveyRadius:
            u.role==Role::Custom && u.design.drive==4?184.f:u.role==Role::Submarine?sonarRange:
            u.role==Role::Helicopter?143.f:u.role==Role::Gunboat?127.f:
            u.role==Role::Flanker?151.f:u.role==Role::Harvester?92.f:110.f;
        disk(current,u.pos,std::max(visual,unitRange(u)+20.f),friends[u.team]);
        if(active)disk(close,u.pos,68,friends[u.team]);
    }
    // Sonar is a contact on one hull, not a way to uncover the entire
    // sea. Rebuild the masks each tick so a lost escort cannot spot for us.
    for(size_t i=0;i<submarines.size();++i) for(size_t j=0;j<i;++j) {
        auto& a=*submarines[i];
        auto& b=*submarines[j];
        if(allied(a.team,b.team) || lengthSq(a.pos-b.pos)>sonarRange*sonarRange) continue;
        a.sonarContacts|=friends[b.team];
        b.sonarContacts|=friends[a.team];
    }
    for(int i=0;i<citySiteCount;++i) if(city[i].depot && city[i].hp>0 && city[i].owner>=0)
        disk(current,titan::coverFor(ground())[i].center,76,friends[city[i].owner]);
    if(active) for(int i=0;i<sightCells;++i) {
        interference[i]&=static_cast<unsigned char>(~close[i]);
        current[i]&=static_cast<unsigned char>(~interference[i]);
    }
    // Shared terrain extends beyond a compact battlefield. Keep those
    // margins dark even when a drill reveals an entire sector.
    if(settings.compact) {
        const int inset=int(std::round((titan::kLimit-sectorLimit(settings.compact))/pitch));
        for(int row=0;row<N;++row) {
            auto begin=current.begin()+row*N;
            if(row<inset || row>=N-inset) std::fill_n(begin,N,std::uint8_t{});
            else {
                std::fill_n(begin,inset,std::uint8_t{});
                std::fill_n(begin+N-inset,inset,std::uint8_t{});
            }
        }
    }
    // Most of the map is unchanged between ticks. Skip identical blocks
    // without examining each of the eight commanders' visibility bits.
    if(!sight.empty()) for(int start=0;start<sightCells;start+=32) {
        const int n=std::min(32,sightCells-start);
        if(std::memcmp(sight.data()+start,current.data()+start,n)==0) continue;
        for(int i=start;i<start+n;++i) {
            unsigned lost=sight[i]&~current[i];
            while(lost) {
                lastSeen[std::countr_zero(lost)*sightCells+i]=ticks;
                lost&=lost-1;
            }
        }
    }
    sight.swap(current);
    knownOre.resize(fields.size(),-1);
    for(size_t i=0;i<fields.size();i++) if(canSee(0,fields[i].pos)) knownOre[i]=fields[i].amount;
}

void Battle::traceLaunch(const Unit& shooter) {
    // Snapshot one origin per listening alliance. Only the ground position
    // survives in the event stream, never the shooter's identity or course.
    // Close visual contact overrides fog jamming but cannot repair a radio
    // link. Sample the raw fields once per launch, only if a receiver exists.
    struct Field { int owner; Vec3 pos; float radius; };
    std::vector<Field> fieldsInUse;
    bool sampled=false;
    const auto near=[](Vec3 a,Vec3 b,float r) {
        const Vec3 delta=a-b;
        return delta.x*delta.x+delta.z*delta.z<=r*r;
    };
    unsigned heard=0;
    const auto listen=[&](int owner,Vec3 receiver) {
        const unsigned side=1u<<settings.alliance[owner];
        if((heard&side) || allied(owner,shooter.team)) return;
        if(!near(receiver,shooter.pos,counterRadius)) return;
        if(!sampled) {
            eachJammer(*this,[&](int team,Vec3 p,float r){fieldsInUse.push_back({team,p,r});});
            sampled=true;
        }
        for(const auto& emitter:fieldsInUse)
            if(!allied(owner,emitter.owner) && (near(emitter.pos,receiver,emitter.radius) ||
               near(emitter.pos,shooter.pos,emitter.radius))) return;
        heard|=side;
        effects.push_back({Fx::CounterPing,shooter.pos,shooter.pos,owner,0,counterSeconds});
    };
    for(const auto& site:buildings)
        if(site.type==Structure::CounterBattery && site.hp>0 && site.progress>=1 &&
           !site.disabled && !lowPower(site.team)) listen(site.team,site.pos);
    for(const auto& truck:units)
        if(counterTruck(truck.role) && truck.hp>0 && truck.deployment>=1 && truck.deploying)
            listen(truck.team,truck.pos);
}

bool Battle::canSee(int team,Vec3 p) const {
    // Model fixtures have no deployed sector or sight grid.
    return sight.empty() || (team>=0 && team<settings.players && (sight[indexOf(p)]&(1<<team)));
}
// A garrison can fire from any facade. A sensor that reaches a wall can
// identify the building without revealing the ground or units behind it.
bool Battle::cityVisible(int team,int index) const {
    if(index<0 || index>=citySiteCount || team<0 || team>=settings.players) return false;
    const auto& box=titan::coverFor(ground())[index];
    if(canSee(team,box.center)) return true;
    if(box.kind!=titan::CoverKind::Tenement || city[index].depot) return false;
    const int left=cell(box.center.x-box.half.x),right=cell(box.center.x+box.half.x);
    const int top=cell(box.center.z-box.half.z),bottom=cell(box.center.z+box.half.z);
    const int mask=1<<team;
    for(int x=left;x<=right;++x)
        if((sight[top*N+x]|sight[bottom*N+x])&mask) return true;
    for(int z=top+1;z<bottom;++z)
        if((sight[z*N+left]|sight[z*N+right])&mask) return true;
    return false;
}
bool Battle::canSeeUnit(int team,const Unit& u) const {
    if(u.hp<=0 || team<0 || team>=settings.players) return false;
    if(allied(team,u.team)) return true;
    if(!canSee(team,u.pos)) return false;
    return u.role!=Role::Submarine || ticks<u.revealedUntil || (u.sonarContacts&(1<<team));
}
bool Battle::jammed(int team,Vec3 p) const {
    return !interference.empty() && team>=0 && team<settings.players && (interference[indexOf(p)]&(1<<team));
}
bool Battle::explored(int team,Vec3 p) const {
    return canSee(team,p) || (team>=0 && team<settings.players && !jammed(team,p) &&
                              lastSeen[team*sightCells+indexOf(p)]>=0);
}
namespace {
float dimming(int age) {
    // Retain a clean ground image for 2 s and lose contrast over the next 3 s.
    return .64f*titan::smoothstep(2.f*tickRate,5.f*tickRate,float(age));
}
}
float Battle::fog(int team,Vec3 p) const {
    if(canSee(team,p)) return 0;
    if(!explored(team,p)) return 1;
    return dimming(ticks-lastSeen[team*sightCells+indexOf(p)]);
}
void Battle::packFog(std::vector<titan::Vec4>& ground) const {
    if(ground.empty() || sight.empty()) return;
    // The unused two components of the first tile point past all variable
    // length marks. Four cells per record, shared by terrain and minimap.
    const size_t start=ground.size();
    ground.front().z=float(start);
    ground.front().w=N;
    if(packedAt==ticks && !packedFog.empty()) {
        ground.insert(ground.end(),packedFog.begin(),packedFog.end());
        return;
    }
    packedFog.resize((sightCells+3)/4);
    // Filter the presentation only. Targeting and exploration keep sharp limits.
    std::array<float,sightCells> raw,pass;
    for(int i=0;i<sightCells;++i) {
        raw[i]=(sight[i]&1)?0.f:(interference[i]&1)||lastSeen[i]<0?1.f:dimming(ticks-lastSeen[i]);
    }
    const auto smooth=[](const auto& a,int base,int stride,int p) {
        const auto read=[&](int d){return a[base+stride*std::clamp(p+d,0,N-1)];};
        return (read(-2)+read(2)+4*(read(-1)+read(1))+6*read(0))*(1.f/16);
    };
    for(int z=0;z<N;++z) for(int x=0;x<N;++x) pass[z*N+x]=smooth(raw,z*N,1,x);
    for(int z=0;z<N;++z) for(int x=0;x<N;++x) {
        const int i=z*N+x;
        packedFog[i/4][i%4]=smooth(pass,x,N,z);
    }
    packedAt=ticks;
    ground.insert(ground.end(),packedFog.begin(),packedFog.end());
}
} // namespace tc
