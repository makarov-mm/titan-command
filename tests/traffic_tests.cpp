#include "developed.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

// Situations in which an order used to be accepted and then never completed.
namespace {
using namespace tc;
void require(bool ok,const char* why) {
    if(!ok) {std::fprintf(stderr,"Traffic: %s\n",why);std::exit(EXIT_FAILURE);}
}
void run(Battle& b,int ticks) {
    for(int i=0;i<ticks;++i) b.step();
}
Unit recruit(Battle& b,Role role,int id,Vec3 p,int team=0) {
    Unit u;
    u.role=role;
    u.id=id;
    u.team=team;
    u.pos=onGround(b.arena,p);
    const auto& bp=spec(role);
    u.hp=u.maxHp=bp.hp;
    u.speed=bp.speed;
    u.range=bp.range;
    u.kit=bp.kit;
    u.design=bp.design;
    return u;
}
float gap(Vec3 a,Vec3 b) {return std::hypot(a.x-b.x,a.z-b.z);}

// Trucks used to press against each other at the passing place of a refinery
// or in a single-file approach until the end of the match.
void trucks(Arena arena,bool walled) {
    Battle b;
    developed(b,arena);
    b.autoplay={};
    std::erase_if(b.units,[](const Unit& u){return u.team!=0 || u.role!=Role::Harvester;});
    const auto bay=unloadPoint(*std::find_if(b.buildings.begin(),b.buildings.end(),[](const Building& s){
        return !s.team && s.type==Structure::Refinery;
    }));
    if(walled) {
        b.credits[0]=100000;
        for(const float side:{-15.f,15.f})
            require(b.build(Structure::Power,bay+Vec3{side,0,12}),"narrow approach");
    }
    for(int i=0;i<4;++i) {
        auto truck=recruit(b,Role::Harvester,1000+i,bay+Vec3{0,0,10.f+9.f*i});
        truck.gathering=truck.returning=true;
        truck.cargo=cargoCapacity;
        b.units.push_back(truck);
    }
    struct Track {Vec3 pos; int since,cargo;};
    std::vector<Track> tracks(b.units.size());
    int loads=0;
    for(int i=0;i<200*tickRate;++i) {
        b.step();
        b.capacity[0]=1000000;
        for(std::size_t k=0;k<tracks.size();++k) {
            const auto& u=b.units[k];
            auto& t=tracks[k];
            loads+=t.cargo>0 && !u.cargo;
            t.cargo=u.cargo;
            if(gap(u.pos,t.pos)>2 || u.path.empty() || length(u.velocity)==0) t={u.pos,i,u.cargo};
            require(i-t.since<8*tickRate,"trucks pass each other");
        }
    }
    require(loads>=20,"five trucks share one receiving bay");
}

// Separate orders to one point end with a parked group.
void sharedDestination() {
    Battle b;
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units.clear();
    const auto center=b.bases[0]+Vec3{0,0,b.bases[0].z<0?70.f:-70.f};
    for(int i=0;i<8;++i)
        b.units.push_back(recruit(b,i%3?Role::Tank:Role::Rifleman,100+i,center+Vec3{(i-4)*12.f,0,34.f}));
    b.updateSight();
    for(int i=0;i<8;++i) require(!b.move({100+i},center),"individual move order");
    run(b,40*tickRate);
    for(const auto& u:b.units)
        require(u.path.empty() && length(u.velocity)==0 && gap(u.pos,center)<40.f,"crowded destination");
}

// The front vehicle is initially closer to either flank's destination.
// Assignment by straight-line distance used to send it across the ranks.
void formationOrder() {
    Battle b;
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units.clear();
    Vec3 center{};
    bool found=false;
    for(int z=-300;z<=300 && !found;z+=30) for(int x=-300;x<=300 && !found;x+=30) {
        center={float(x),0,float(z)};
        found=true;
        for(float dx:{-11.f,0.f,11.f})
            found&=b.traversable(center+Vec3{dx,0,-40},center+Vec3{dx,0,40});
    }
    require(found,"formation test lane");
    for(int i:{1,0,2}) {
        auto u=recruit(b,Role::Tank,100+i,center+Vec3{(i-1)*11.f,0,i==1?-18.f:-38.f});
        if(i==2) {
            u.role=Role::Custom;
            u.design={3,0,1,0,0};
            u.kit=spec(u.design).kit;
        }
        b.units.push_back(u);
    }
    const std::vector<int> ids{102,100,101};
    require(!b.move(ids,center+Vec3{0,0,30},false,Formation::Line),"mixed line");
    require(!b.move(ids,center-Vec3{0,0,30},false,Formation::Line,March::Queue),"return line");
    for(const auto& u:b.units) {
        require(!u.path.empty() && u.orders.size()==1,"all three units have both orders");
        require(std::abs(u.path.back().x-u.pos.x)<.01f && std::abs(u.orders.front().point.x-u.pos.x)<.01f,
                "tanks and hovercraft preserve separate files in both directions");
    }

    // A faster hull closing on its leader must slow down. Contact never
    // lends the rear tank's engine power to the one at the front.
    b.units={recruit(b,Role::Tank,104,center-Vec3{0,0,29}),
             recruit(b,Role::Tank,105,center-Vec3{0,0,18})};
    b.units[0].speed=28;
    b.units[1].speed=8;
    require(!b.move({104,105},center+Vec3{0,0,30},false,Formation::Column),"column move");
    require(b.units[1].path.back().z>b.units[0].path.back().z,"leader keeps the front slot");
    for(int i=0;i<2*tickRate;++i) {
        const auto start=b.units[1].pos;
        b.step();
        const auto& lead=b.units[1];
        require(gap(start,lead.pos)<lead.speed*1.15f/tickRate+.001f,"rear tank pushed its leader");
        require(lead.pos.z-b.units[0].pos.z>2*unitRadius-.01f,"following distance");
    }
    run(b,12*tickRate);
    for(const auto& u:b.units) require(u.path.empty(),"column arrives");

    // Simulate a tank making less than two metres of real progress.
    // Orders every half second must not postpone the first 1.25 s timeout.
    for(bool engage:{false,true}) {
        const auto start=center-Vec3{0,0,20},goal=center+Vec3{0,0,30};
        b.units={recruit(b,Role::Tank,106,start)};
        b.units.front().speed=.25f;
        const int began=b.ticks;
        for(int i=0;i<2*tickRate;++i) {
            if(i%(tickRate/2)==0) require(!b.move({106},goal,engage),"refresh march");
            b.step();
        }
        const auto& u=b.units.front();
        const int stalled=began+5*tickRate/4;
        require(u.detours==1 && u.stalledAt==stalled && gap(u.waypoint,start)<.01f,
                "repeated move must preserve the stall clock and progress marker");
        const auto next=center-Vec3{0,0,34};
        require(!b.move({106},next,engage,Formation::Box,March::Queue) &&
                u.orders.size()==1 && u.detours==1 && u.stalledAt==stalled,
                "appending a later leg must not change the active leg");
        require(!b.move({106},next,engage) && u.orders.empty() && !u.detours &&
                !u.detourUntil && u.stalledAt==b.ticks && gap(u.waypoint,u.pos)<.01f,
                "replacing the active leg with the queued destination resets traffic history");
    }
}

void bridgeTraffic() {
    Battle b;
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units.clear();
    const auto& lots=titan::coverFor(b.ground());
    for(int i=0;i+1<citySiteCount;++i) {
        if(lots[i].kind!=titan::CoverKind::NorthApproach) continue;
        b.city[i].open=b.city[i+1].open=true;
        b.city[i].hp=b.city[i+1].hp=crossingHealth;
        BattleFixture::rebuildObstacles(b);
        const auto center=titan::crossing::center(lots[i]);
        const auto a=center-Vec3{0,0,24},d=center+Vec3{0,0,24};
        if(!b.traversable(a,d)) continue;
        b.units={recruit(b,Role::Tank,100,a),recruit(b,Role::Tank,101,d)};
        require(!b.move({100},d) && !b.move({101},a),"opposing bridge traffic");
        bool seen[2]{};
        for(int tick=0;tick<10*tickRate;++tick) {
            b.step();
            for(int j:{0,1}) {
                const auto& u=b.units[j];
                require(!u.detours && !u.squeezeUntil && b.passable(u.pos),"no forced passing on a restored deck");
                if(std::abs(u.pos.z-center.z)>2) continue;
                seen[j]=true;
                require((u.pos.x-center.x)*(j?1.f:-1.f)>unitRadius,"opposite bridge lanes");
            }
        }
        require(seen[0] && seen[1] && gap(b.units[0].pos,d)<.1f && gap(b.units[1].pos,a)<.1f,
                "both vehicles crossed and regained the ordered destination");
        return;
    }
    require(false,"restored crossing fixture");
}

// Two tanks meet nose to nose between two rows of foundations.
void narrowLane() {
    Battle b;
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units.clear();
    const float side=titan::coasts[int(b.arena)].side;
    const auto lane=b.bases[0]-Vec3{20*side,0,0};
    b.credits[0]=100000;
    require(b.build(Structure::Refinery,b.bases[0]-Vec3{40*side,0,0}),"second row");
    run(b,30*tickRate);
    b.units.clear();
    b.units.push_back(recruit(b,Role::Tank,100,lane+Vec3{0,0,-34}));
    b.units.push_back(recruit(b,Role::Tank,101,lane+Vec3{0,0,34}));
    b.updateSight();
    require(!b.move({100},lane+Vec3{0,0,40}) && !b.move({101},lane+Vec3{0,0,-40}),"opposing columns");
    run(b,60*tickRate);
    require(gap(b.find(100)->pos,lane+Vec3{0,0,40})<14 && gap(b.find(101)->pos,lane+Vec3{0,0,-40})<14,
            "both vehicles leave a single-file lane");
}

// Synthetic wall rows isolate traffic from the cost, visibility and
// construction radius of the structures that form a choke point.
void addWall(Battle& b,Vec3 p) {
    Building w;
    w.id=11000+int(b.buildings.size());
    w.type=Structure::Wall;
    w.pos=p;
    w.hp=w.maxHp=spec(w.type).hp;
    w.progress=1;
    b.buildings.push_back(w);
}

void crossingColumns(int count) {
    Battle b;
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units.clear();
    const float side=titan::coasts[int(b.arena)].side;
    const auto lane=b.bases[0]-Vec3{20*side,0,0};
    b.credits[0]=100000;
    require(b.build(Structure::Refinery,b.bases[0]-Vec3{40*side,0,0}),"second bank");
    run(b,30*tickRate);
    b.units.clear();
    for(float z:{-20.f,20.f}) for(int x=-6;x<=6;++x)
        if(x) addWall(b,lane+Vec3{x*10.f,0,z});
    BattleFixture::rebuildObstacles(b);
    std::vector<int> groups[2];
    for(int s:{0,1}) for(int i=0;i<count;++i) {
        const auto start=lane+Vec3{(i%5-2)*11.f,0,(36.f+11.f*(i/5))*(s?1:-1)};
        require(b.passable(start),"column assembled on clear ground");
        const int id=100+s*count+i;
        b.units.push_back(recruit(b,Role::Tank,id,start));
        groups[s].push_back(id);
    }
    b.updateSight();
    for(int s:{0,1})
        require(!b.move(groups[s],lane+Vec3{0,0,s?-59.f:59.f}),"orders through the choke");
    run(b,75*tickRate);
    for(const auto& u:b.units) {
        const float direction=u.id>=100+count?-1.f:1.f;
        require(b.passable(u.pos) && (u.pos.z-lane.z)*direction>25 && u.path.empty(),
                "all vehicles clear the gate before parking");
    }
}

void blockedDestination() {
    Battle b;
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units.clear();
    const auto goal=b.bases[0]+Vec3{30,0,-30};
    for(float x:{-10.f,10.f}) addWall(b,goal+Vec3{x,0,-10});
    addWall(b,goal+Vec3{0,0,-20});
    BattleFixture::rebuildObstacles(b);
    const auto start=goal+Vec3{0,0,45};
    b.units.push_back(recruit(b,Role::Tank,100,start));
    require(!b.move({100},goal),"move to an open courtyard entrance");
    run(b,tickRate/2);
    addWall(b,goal);
    BattleFixture::rebuildObstacles(b);
    require(!BattleFixture::connected(b,start,goal+Vec3{0,0,-10}),"closed courtyard");
    run(b,10*tickRate);
    const auto& u=b.units.front();
    require(u.path.empty() && b.passable(u.pos) && gap(u.pos,goal)<=12 && u.pos.z>goal.z,
            "a newly covered destination is approached from the accessible side");
}

void parallelExits(bool rally) {
    Battle b;
    developed(b);
    b.autoplay={};
    b.units.clear();
    b.credits[0]=100000;
    const float dir=b.bases[0].z<0?1.f:-1.f;
    require(b.build(Structure::Factory,b.bases[0]+Vec3{0,0,40*dir}),"two active factories");
    run(b,20*tickRate);
    const auto flag=BattleFixture::slot(b,b.bases[0]+Vec3{0,0,100*dir});
    b.credits[0]=100000;
    for(int i=0;i<orderLimit;++i) require(b.produce(Role::Tank),"full production batch");
    const auto paid=b.credits[0];
    int lines=0;
    for(auto& site:b.buildings) if(site.type==Structure::Factory && !site.team) {
        if(rally) require(!b.setRally(site.id,flag),"shared rally point");
        require(site.queue.size()==orderLimit/2,"balanced batches");
        ++lines;
        // Compress production to stress consecutive departures, with no free
        // time between jobs for the preceding vehicle to drive off.
        for(auto& job:site.queue) job.progress=1;
    }
    require(lines==2,"two parallel production lines");
    run(b,30*tickRate);
    require(!b.pending(Role::Tank) && b.count(0)==orderLimit && b.credits[0]==paid,
            "both gates keep working until every paid vehicle launches");
    for(const auto& u:b.units) require(b.passable(u.pos),"no deployment inside a building");
}

// Computer bases keep their doors and lanes open.
void baseLayout(Arena arena) {
    Battle b;
    auto options=preset(2);
    options.difficulty.fill(Difficulty::VeryHard);
    options.tactic[1]=Tactic::Fortress;
    b.reset(arena,options);
    b.autoplay[0]=true;
    int stuck[2]{};
    for(int i=0;i<200*tickRate && b.winner<0;++i) {
        b.step();
        for(const auto& site:b.buildings) {
            if(site.type!=Structure::Factory || site.queue.empty()) continue;
            int& wait=stuck[site.team];
            wait=site.queue.front().progress>=1?wait+1:0;
            require(wait<25*tickRate,"factory door stays open");
        }
    }
    for(int t=0;t<2;++t) {
        if(b.defeated[t]) continue;
        const auto muster=b.bases[t]+Vec3{0,0,b.bases[t].z<0?160.f:-160.f};
        const auto target=BattleFixture::slot(b,muster);
        for(const auto& u:b.units) {
            if(u.team!=t || !isLand(mobility(u)) || u.onPad || u.repairPad>=0) continue;
            require(b.passable(u.pos,mobility(u)) && BattleFixture::connected(b,u.pos,target,mobility(u)),"no unit is walled in");
        }
    }
}

void fireLanes() {
    Battle b;
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units.clear();
    const auto left=b.bases[0]+Vec3{0,0,-40};
    require(b.build(Structure::Silo,left),"left silo");
    const auto from=left+Vec3{5,0,11};
    const auto to=from-Vec3{0,0,35};
    auto arm=[&] {
        b.units={recruit(b,Role::Custom,100,from),recruit(b,Role::Minelayer,101,to,1)};
        auto& u=b.units[0];
        u.design.roof=2; // jammer, no roof rockets
        u.yaw=titan::kPi<float>;
        b.updateSight();
        require(b.attack({100},101),"attack past silo");
    };
    arm();
    run(b,tickRate);
    require(!b.units[0].ready[0] && b.units[0].ready[1] && b.units[0].pos==from &&
            b.units[1].hp<b.units[1].maxHp,"rotate in place and use the clear arm through cooldowns");

    b.units.clear();
    const auto right=left+Vec3{10,0,0};
    require(b.build(Structure::Silo,right),"right silo");
    arm();
    require(b.passable(from) && b.passable(to) && BattleFixture::clearFire(b,b.units[0],b.units[1]),
            "the hull sees through the gap between two silos");
    require(!b.move({100},from+Vec3{20,0,0},true),"attack-move along the near side");
    b.step();
    require(b.units[0].velocity.x>0 && b.units[0].target<0,"blocked weapons do not halt an attack-move");
    arm();
    run(b,6*tickRate);
    require(gap(b.units[0].pos,from)>1 && b.units[1].hp<b.units[1].maxHp,
            "move out of the blocked firing lane and resume fire");

    // The turret is within its firing tolerance but still traversing.
    // The hull and muzzle both see the target past the corner. Only
    // the short segment from hull to muzzle clips the silo.
    for(Role role:{Role::Tank,Role::GunnerBot,Role::FlameBot,Role::LaserBot,
                   Role::Bastion,Role::FlameTank,Role::Submarine,
                   Role::Gunboat,Role::Corvette,Role::Brawler}) {
        const auto corner=right+Vec3{3.69f,0,4.35f};
        const auto victim=role==Role::Brawler?Role::Helicopter:Role::Minelayer;
        b.units={recruit(b,role,100,corner),recruit(b,victim,101,corner+Vec3{22,0,-24},1)};
        auto& gun=b.units[0];
        gun.baseYaw=gun.yaw=std::atan2(.6f,.8f);
        require(BattleFixture::clearFire(b,gun,b.units[1]),"center aim clears the silo corner");
        b.effects.clear();
        BattleFixture::blockedShot(b);
        require(b.effects.empty() && !b.units[1].incoming && gun.ready==std::array<int,3>{},
                "a muzzle through a corner cannot fire or start reloading");
        gun.pos.x+=8;
        b.units[1].pos.x+=8;
        BattleFixture::blockedShot(b);
        require(!b.effects.empty() && b.units[1].incoming>0,"gun fires after clearing the corner");
    }
}

// A pitched barrel clears the slope that its level projection would hit.
void slopes() {
    Battle b;
    b.reset(Arena::Desert);
    b.autoplay={};
    int tried=0;
    unsigned seed=7;
    const auto unit=[&] {
        seed=seed*1664525u+1013904223u;
        return float(seed>>8)/float(1u<<24);
    };
    for(int i=0;i<4000 && tried<160;++i) {
        const Vec3 p=onGround(b.arena,{(unit()*2-1)*470,0,(unit()*2-1)*470});
        const float angle=unit()*6.2831853f,distance=14+unit()*44;
        const Vec3 q=onGround(b.arena,p+Vec3{std::sin(angle)*distance,0,-std::cos(angle)*distance});
        if(std::abs(q.x)>480 || std::abs(q.z)>480 || std::abs(p.y-q.y)<3.5f || !b.passable(p) || !b.passable(q)) continue;
        b.units.clear();
        b.effects.clear();
        b.units.push_back(recruit(b,Role::Bastion,100,p));
        b.units.push_back(recruit(b,Role::Harvester,101,q,1));
        b.units.back().hp=b.units.back().maxHp=1.e6f;
        b.updateSight();
        if(b.unitRange(b.units[0])<distance+1 ||
           !BattleFixture::clearFire(b,b.units[0],b.units[1])) continue;
        ++tried;
        b.attack({100},101);
        const float before=b.units[1].hp;
        run(b,5*tickRate);
        require(b.find(101) && b.find(101)->hp<before,"Bastion fires on a slope");
    }
    require(tried>=40,"enough sloped firing positions");
}

// The refusal used to reveal a submerged boat to the other commander.
void hiddenVessel() {
    Battle b;
    std::vector<Vec3> sites;
    for(int i=0;i<titan::arenaCount && sites.empty();++i) {
        b.reset(Arena(i));
        b.autoplay={};
        b.units.clear();
        b.credits[0]=100000;
        for(auto& drill:b.relays) drill.owner=0;
        b.updateSight();
        sites=b.berths(0);
    }
    require(!sites.empty(),"free berth");
    b.units.push_back(recruit(b,Role::Submarine,100,b.launchPoint(sites.front()),1));
    b.updateSight();
    require(!b.canSeeUnit(0,b.units[0]),"boat stays submerged");
    require(!b.canBuild(Structure::Shipyard,sites.front()),"placement keeps the secret");
    b.units[0].revealedUntil=b.ticks+tickRate;
    require(b.canBuild(Structure::Shipyard,sites.front()),"visible boat blocks the channel");
}

void damagedHeadquarters() {
    Battle b;
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units.clear();
    Vec3 site{};
    for(int x=-5;x<=5;++x) {
        site=b.bases[0]+Vec3{x*10.f,0,-80};
        b.units.assign(1,recruit(b,Role::Crawler,100,site));
        b.updateSight();
        if(!b.deployIssue(100)) break;
    }
    b.units[0].hp*=.25f;
    require(!b.deployHQ(100),"damaged crawler can deploy");
    const auto& hq=b.buildings.back();
    require(std::abs(hq.hp-.25f*hq.maxHp)<1,"deployment keeps battle damage");
}

// The defeat of a post's owner must not restart another player's capture.
void depotHandover() {
    Battle b;
    b.reset(Arena::Pier,preset(3));
    b.autoplay={};
    b.units.clear();
    int post=-1;
    for(int i=0;i<citySiteCount;++i) if(b.city[i].depot) {post=i;break;}
    require(post>=0,"repair post");
    b.city[post].owner=2;
    const auto center=titan::coverFor(b.arena)[post].center;
    b.units.push_back(recruit(b,Role::Tank,100,BattleFixture::slot(b,center+Vec3{26,0,0})));
    run(b,3*tickRate);
    const float progress=b.city[post].progress;
    require(b.city[post].capturing==0 && progress>.4f,"capture in progress");
    for(auto& site:b.buildings) if(site.team==2) site.incoming=site.hp;
    b.step();
    require(b.defeated[2] && b.city[post].progress>=progress && b.city[post].capturing==0,"capture survives");
}
} // namespace

int main() {
    formationOrder();
    bridgeTraffic();
    parallelExits(false);
    parallelExits(true);
    for(int i=0;i<titan::arenaCount;++i) {
        trucks(Arena(i),false);
        trucks(Arena(i),true);
        baseLayout(Arena(i));
    }
    sharedDestination();
    narrowLane();
    crossingColumns(10);
    crossingColumns(20);
    blockedDestination();
    fireLanes();
    slopes();
    hiddenVessel();
    damagedHeadquarters();
    depotHandover();
    std::puts("Traffic checks passed");
}
