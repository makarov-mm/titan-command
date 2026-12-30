#include "developed.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace {
using namespace tc;
void check(bool pass,const char* what) {
    if(!pass) {
        std::fprintf(stderr,"Vision and resources: %s\n",what);
        std::exit(EXIT_FAILURE);
    }
}
Unit scout(int id,int owner,Vec3 p) {
    Unit u;
    u.id=id; u.team=owner; u.role=Role::Flanker; u.pos=p; u.hp=u.maxHp=820; u.range=50;
    return u;
}
void launchBearings() {
    Battle b;
    b.settings=preset(4);
    b.settings.alliance[3]=2;
    const Vec3 origin{-160,0,10},receiver{160,0,10};
    b.units={scout(1,0,origin),scout(2,1,origin+Vec3{0,0,65})};
    Building station;
    station.type=Structure::CounterBattery;
    station.team=2;station.hp=station.maxHp=1550;station.progress=1;station.pos=receiver;
    b.buildings={station};
    const auto contacts=[&] {
        b.effects.clear();
        b.updateSight();
        BattleFixture::spotterShot(b);
        std::erase_if(b.effects,[](const Effect& e){return e.kind!=Fx::CounterPing;});
        return b.effects.size();
    };
    check(contacts()==1 && !b.canSeeUnit(2,b.units[0]) && !b.explored(3,origin),
          "bearing at maximum range never grants vision");
    const auto& ping=b.effects.front();
    check(b.allied(3,ping.team) && !b.allied(0,ping.team) && !b.allied(1,ping.team) &&
          ping.from==origin && ping.shooter<0,"only detector allies get a location, no unit ID");
    b.units[0].pos.x-=1;
    for(int t=0;t<4*tickRate;t++) BattleFixture::effectsTick(b);
    check(b.effects.size()==1 && b.effects.front().from==origin,"launch bearing cannot track retreat");
    for(int t=0;t<tickRate+1;t++) BattleFixture::effectsTick(b);
    check(b.effects.empty() && contacts()==0,"bearing expires after five seconds, out of range");
    b.units[0].pos=origin;
    b.buildings[0].disabled=true;
    check(contacts()==0,"station manually disabled");
    b.buildings[0].disabled=false;
    b.demand[2]=30;
    check(contacts()==0,"station brownout");
    b.demand[2]=0;
    b.buildings[0].progress=.8f;
    check(contacts()==0,"incomplete station");
    b.buildings.clear();
    auto truck=scout(3,3,receiver);
    truck.range=0;
    truck.role=Role::Listener;
    b.units.push_back(truck);
    check(contacts()==0,"packed antenna");
    check(!b.toggleSiege({truck.id}),"cannot deploy an allied bearing finder");
    b.units.back().deploying=true;
    for(int t=0;t<siegeTicks-1;t++) BattleFixture::siegeTick(b,b.units.back());
    check(contacts()==0,"antenna still lifting");
    BattleFixture::siegeTick(b,b.units.back());
    check(contacts()==1 && !b.canSee(3,receiver-Vec3{170,0,0}),"Listener has no extended sight");
    b.units.back().role=Role::Surveyor;
    check(contacts()==1 && b.canSee(3,receiver-Vec3{170,0,0}),"Surveyor combines radar and launch bearings");
    b.buildings={station};
    check(contacts()==1,"overlapping allies share a single marker");
    Building noise=station;
    noise.team=0;noise.type=Structure::Jammer;
    b.buildings.push_back(noise);
    check(contacts()==0,"jammed receivers");
    b.buildings.back().pos=origin;
    check(contacts()==0,"jammed launch point");
    b.buildings.back().team=2;
    check(contacts()==1,"friendly jammer does not interfere");
    b.settings.alliance[0]=2;
    check(contacts()==0,"allied artillery is excluded");
}

void reconnaissance() {
    Battle b;
    b.settings=preset(4,2);
    const Vec3 origin{4,0,4}, edge{100,0,4}, remote{412,0,4};
    b.units={scout(1,1,origin),scout(2,2,remote),scout(3,0,{-412,0,4})};
    b.fields={{edge,190,200},{remote,120,150}};
    b.updateSight();
    check(b.canSee(0,edge) && b.canSee(1,edge) && !b.explored(2,edge),"shared sight");
    check(!b.explored(0,remote) && b.fog(0,remote)==1 && b.fog(3,remote)==0,"shroud");
    check(!b.attack({3},2),"cannot target a hidden unit");
    check(b.knownOre[0]==190 && b.knownOre[1]==-1,"unseen deposits");
    std::vector<titan::Vec4> marks(4096);
    b.packFog(marks);
    const int n=b.sightSide;
    check(marks.front().z==4096 && marks.front().w==n && marks.size()==4096+(n*n+3)/4,"packed sight grid");
    auto at=[&](int i){return marks[4096+i/4][i%4];};
    check(at(0)==1 && at(n*(n/2)+n/2)==0,"shroud and clear sample");
    bool softened=false;
    for(int i=0;i<n*n;++i) {
        check(at(i)>=0 && at(i)<=1,"display fog range");
        softened|=at(i)>0 && at(i)<1;
    }
    check(softened,"soft edge");
    std::vector<titan::Vec4> repeat(4111);
    b.packFog(repeat);
    check(repeat.front().z==4111 && repeat.size()==4111+(n*n+3)/4,"cached fog follows variable marks");
    for(int i=0;i<n*n;++i) check(repeat[4111+i/4][i%4]==at(i),"repeat fog values");
    Battle moved=b;
    moved.units[0].pos={204,0,4};
    moved.updateSight();
    repeat.resize(4096);
    moved.packFog(repeat);
    const int nowVisible=n*(n/2)+n/2+25;
    check(at(nowVisible)==1 && repeat[4096+nowVisible/4][nowVisible%4]==0,"same tick sight update invalidates fog");
    b.units[0].pos={-412,0,48};
    b.fields[0].amount=76;
    b.updateSight();
    check(!b.canSee(0,edge) && b.explored(0,edge) && b.knownOre[0]==190,"last known state");
    b.ticks+=2*tickRate;
    check(b.fog(0,edge)==0,"terrain grace period");
    b.ticks+=tickRate;
    check(b.fog(0,edge)>0 && b.fog(0,edge)<.64f,"fading memory");
    b.ticks+=2*tickRate;
    check(b.fog(1,edge)==.64f,"shared memory");
    b.units[0].pos=origin;
    b.units[1].pos=edge;
    b.updateSight();
    check(b.knownOre[0]==76 && b.attack({3},2),"reacquisition");
    Building site;
    site.team=2;site.type=Structure::Jammer;site.hp=1220;site.progress=1;site.pos=edge;
    b.buildings={site};
    b.updateSight();
    check(b.fog(0,edge)==1 && b.jammed(1,edge) && !b.jammed(3,edge),"immediate enemy blackout");
    check(b.canSee(0,origin) && !b.attack({3},2),"local visual override and target masking");
    b.demand[2]=40;
    b.updateSight();
    check(b.canSee(0,edge),"brownout stops interference");
    b.power[2]=100;
    b.buildings[0].disabled=true;
    b.updateSight();
    check(b.canSee(0,edge),"disabled jammer");
    b.buildings.clear();
    auto& enemy=b.units[1];
    enemy.role=Role::Custom; enemy.design.roof=2;
    b.updateSight();
    check(!b.canSee(1,edge),"vehicle jammer");
    enemy.role=Role::Gunboat; enemy.design={1,0,2,0,0,false,1};
    b.updateSight();
    check(b.jammed(0,edge),"ship jammer");
    b.units[0].pos={60,0,4};
    b.updateSight();
    check(b.canSee(0,edge),"nearby allied scout burns through");
    b.units[0].pos={-412,0,48};
    b.updateSight();
    check(b.fog(0,edge)==1,"no grace through interference");
    enemy.hp=0;
    b.updateSight();
    check(b.explored(0,edge) && !b.canSee(0,edge),"restore memory after jammer dies");
    b.reset(Arena::Pier);
    check(std::string_view(b.canBuild(Structure::Silo,b.bases[1]))=="Build near your base or a held drill",
          "placement must not disclose hidden buildings");
    check(!b.explored(0,b.bases[1]) && b.lastSeen.size()==2*n*n,"new game discards old sight");
}
void sectorRadar() {
    // The central Voronoi cell can end before 240 m on Flooded District.
    // Test its actual boundary and long-range coverage on every outer sector.
    for(int map=0;map<titan::arenaCount;++map) for(int id=0;id<drillCount;++id) {
        Battle b;
        b.reset(Arena(map),preset(4,2));
        b.autoplay={};
        const auto scoutId=b.units.front().id;
        b.units.clear();
        // Keep only the simulation state needed to test capture and coverage.
        b.buildings.clear();
        auto& rig=b.relays[id];
        b.units.push_back(scout(scoutId,0,rig.pos+Vec3{10,0,0}));
        rig.capturing=0;
        rig.progress=1.f-1.f/(5*tickRate);
        b.step();
        check(rig.owner==0,"drill capture");
        Vec3 remote{};
        float far=0;
        for(int z=-596;z<600;z+=8) for(int x=-596;x<600;x+=8) {
            Vec3 p{float(x),0,float(z)};
            auto dist=[&](const Relay& r) {
                const auto dx=p.x-r.pos.x,dz=p.z-r.pos.z;
                return dx*dx+dz*dz;
            };
            auto closest=std::min_element(b.relays.begin(),b.relays.end(),
                [&](const Relay& a,const Relay& c){return dist(a)<dist(c);});
            if(dist(rig)<180*180) continue;
            const bool inSector=&*closest==&rig;
            check(b.canSee(0,p)==inSector && b.canSee(1,p)==inSector && !b.canSee(2,p),
                  "same-tick sector scan, boundary and allied sharing");
            if(inSector && dist(rig)>far) {far=dist(rig);remote=p;}
        }
        check(far>180*180,"sector extends beyond scout sight");
        if(id!=2) check(far>240*240,"long range sector sight");
        b.units.clear();
        b.updateSight();
        check(b.canSee(1,remote),"garrison not required after capture");
        Building jammer;
        jammer.team=3; jammer.pos=remote; jammer.type=Structure::Jammer;
        jammer.hp=100; jammer.progress=1;
        b.buildings.push_back(jammer);
        b.updateSight();
        check(b.fog(0,remote)==1 && !b.canSee(1,remote),"enemy jammer defeats drill radar");
        b.buildings.clear();
        b.updateSight();
        check(b.fog(0,remote)==0,"drill coverage resumes immediately");
        rig.owner=2;
        b.updateSight();
        check(b.canSee(3,remote) && !b.canSee(0,remote) && b.explored(0,remote),"recapture and retained terrain");
    }
}
void resources() {
    Battle b;
    for(int map=0;map<titan::arenaCount;++map) for(int players:{2,8}) {
        b.reset(Arena(map),preset(players));
        check(b.fields.size()==24*40,"deposit size");
        int rich=0;
        for(int i=0;i<24;++i) {
            rich+=b.fields[i*40].rich;
            int sum=0;
            for(int j=0;j<40;++j) {
                const auto& cell=b.fields[i*40+j];
                check(cell.deposit==i && cell.rich==b.fields[i*40].rich,"uniform seam");
                check(cell.initial==cell.amount && cell.amount==(j<8?200:j<20?150:j<30?100:40),
                      "sparse skirt and dense center");
                sum+=cell.amount;
            }
            check(sum==4800,"seam budget");
        }
        check(rich==(players==2?6:4),"rich seam count");
    }
    developed(b,Arena::Pier);
    b.autoplay={};
    b.units={b.units[6]};
    auto& u=b.units.front();
    auto& f=b.fields.front();
    f.rich=true;
    u.field=0; u.gathering=true; u.pos=f.pos; u.cargo=219;
    b.step();
    check(u.cargo==220 && u.richCargo==1 && f.amount==f.initial-1,"mixed load");
    u.path.clear();u.dock=b.buildings[2].id;u.pos=unloadPoint(b.buildings[2]);u.returning=true;
    b.credits[0]=b.capacity[0]-1;
    b.step();
    check(u.partialCredit==1 && u.cargo==220 && b.credits[0]==b.capacity[0],"last credit of silo space");
    b.credits[0]-=400;
    for(int i=0;i<44;++i) b.step();
    check(u.partialCredit==0 && !u.richCargo && !u.cargo && b.credits[0]==b.capacity[0]-400+221,
          "exact payment after freeing storage");
}
}
int main() {
    launchBearings();
    reconnaissance();
    sectorRadar();
    resources();
    std::puts("Vision, jamming and rich ore checks passed.");
}
