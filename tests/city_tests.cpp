#include "battle.hpp"
#include "developed.hpp"
#include "arena/district.hpp"
#include "mech/skeleton.hpp"
#include <algorithm>
#include <cstdio>
#include <memory>
#include <cstdlib>

namespace {
using namespace tc;
void check(bool ok,const char* what) {
    if(!ok) {
        std::fprintf(stderr,"City test failed: %s\n",what);
        std::exit(EXIT_FAILURE);
    }
}
void advance(Battle& b,int n) {
    while(n-->0) b.step();
}

Unit soldier(int id,Role role,Vec3 p,int team=0) {
    Unit u;
    u.id=id; u.team=team; u.role=role; u.pos=p;
    u.speed=spec(role).speed;
    u.hp=u.maxHp=spec(role).hp;
    u.range=spec(role).range;
    return u;
}
void editedGround() {
    // Pier has no stock height field. A sloping test patch catches accidental
    // conversion to the flat template even when the chassis origin is correct.
    auto layer=std::make_shared<titan::TerrainLayer>(Arena::Pier);
    auto& mesh=layer->mesh;
    constexpr int mid=titan::Terrain::cells/2;
    for(int z=-6;z<=6;++z) for(int x=-6;x<=6;++x)
        mesh.grid[mid+z][mid+x]=9.f+.7f*x;
    mesh.peak=14;
    const titan::Ground ground{Arena::Pier,layer.get()};
    titan::RigInput input;
    input.arena=ground;
    input.pos=titan::onGround(ground,{});
    for(int drive:{0,1,2}) {
        input.kit.drive=static_cast<decltype(input.kit.drive)>(drive);
        const auto pose=titan::animateRig(0,input);
        if(drive==2) {
            const auto up=pose.parts[titan::mech::Crawler].col[1].xyz();
            check(length(up-titan::groundNormal(ground,input.pos,3.5f))<.001f,
                  "tracks follow a slope painted on a flat map");
        } else for(auto foot:{titan::mech::ShoeL,titan::mech::ShoeR}) {
            const auto p=titan::transformPoint(pose.parts[foot],{});
            check(std::abs(p.y-titan::groundHeight(ground,p))<.001f,
                  "both planted feet touch the edited surface");
        }
    }

    // Isolate the height contract from brush placement restrictions.
    // The box extends from sea level to the absolute roof height.
    Battle b;
    b.reset(Arena::Pier);
    b.landform=layer;
    constexpr float floor=9.f,roof=floor+16;
    auto& lot=mesh.cover[0];
    lot={{0,roof*.5f,0},{10,roof*.5f,8},titan::CoverKind::Tenement};
    auto& house=b.city[0];
    house={};
    house.hp=house.maxHp=870;
    const auto levels=titan::blockLevels(ground,lot,0);
    check(levels.floors==4 && levels.podium==floor+.75f && levels.roof==roof &&
          b.seats(cityTargetBase)==4,"floor count and garrison use local ground");
    BattleFixture::rebuildObstacles(b);
    house.incoming=620;
    BattleFixture::settleCityDamage(b);
    const auto damaged=titan::blockLevels(ground,lot,2);
    check(house.stage()==2 && damaged.floors==1 && damaged.roof>floor &&
          BattleFixture::obstacleRoof(b,0)==damaged.roof,"ruin still provides cover on a hill");
    BattleFixture::rebuildObstacles(b);
    check(BattleFixture::obstacleRoof(b,0)==damaged.roof,"rebuilt cover retains the same height");
}
void houses(Arena map) {
    Battle b;
    b.reset(map);
    b.units.clear();
    b.autoplay={};
    int block=-1;
    Vec3 door{},outside{},inside{};
    const auto& lots=titan::coverFor(map);
    for(int i=0;i<citySiteCount;++i) {
        const auto& box=lots[i];
        const int cap=b.seats(cityTargetBase+i);
        if(b.city[i].depot || box.kind!=titan::CoverKind::Tenement) {
            check(!cap,"no boarding of repair depots or scenery");
            continue;
        }
        check(cap>=4 && cap<=8,"shipped residential lots match the field guide");
        if(block>=0 || std::abs(box.center.x)>350 || std::abs(box.center.z)>350) continue;
        for(Vec3 dir:{Vec3{1,0,0},Vec3{-1,0,0},Vec3{0,0,1},Vec3{0,0,-1}}) {
            const auto face=box.center+dir*std::abs(dot(box.half,dir));
            const auto a=onGround(map,face+dir*6),z=onGround(map,face+dir*39);
            if(!b.traversable(a,z)) continue;
            door=a;outside=z;inside=onGround(map,face+dir*32);block=i;
            break;
        }
    }
    check(block>=0,"street next to residential lot");
    const int id=cityTargetBase+block;
    b.units={soldier(101,Role::Rifleman,inside)};
    b.updateSight();
    check(b.cityOrder({101},block),"approach a house");
    check(b.shelterOwner(id)<0 && b.find(101),"walking does not claim ownership");
    b.stop({101});
    check(b.find(101)->boarding<0 && b.enter({101},id),"cancel and resume");
    advance(b,7*tickRate);
    check(b.occupants(id)==1 && !b.find(101) && b.shelterOwner(id)==0,"claim by reaching the door");
    {
        auto scout=soldier(199,Role::Custom,door,1);
        scout.design=signature(Doctrine::Standard);
        scout.range=spec(scout.design).range;
        scout.target=id;
        scout.ready[2]=b.ticks+1;
        b.units.push_back(scout);
        b.updateSight();
        check(b.designated(1,id),"designator can mark a hostile garrison");
        b.units.pop_back();
    }
    b.units.push_back(soldier(201,Role::Engineer,outside,1));
    b.updateSight();
    check(!b.enter({201},id,1),"enemies cannot board an occupied house");
    advance(b,30);
    check(b.find(201)->hp==spec(Role::Engineer).hp,"no range bonus from a roof");
    b.units.back().pos=inside;
    advance(b,30);
    check(b.find(201)->hp<spec(Role::Engineer).hp && b.garrisons.at(id).front().damageDealt>0,
          "normal weapon damage and experience from a window");
    b.units.clear();
    check(b.evacuate(id) && b.find(101) && b.find(101)->damageDealt>0 &&
          b.shelterOwner(id)<0 && b.passable(b.find(101)->pos),"leave with identity and experience");
    b.units.clear();
    std::vector<int> squad;
    const int count=b.seats(id);
    for(int j=0;j<count+1;++j) {
        squad.push_back(300+j);
        b.units.push_back(soldier(300+j,infantryRoles[j%infantryCount],door,1));
    }
    b.updateSight();
    check(b.enter(squad,id,1),"opponent takes vacant building");
    b.step();
    check(b.occupants(id)==count && b.units.size()==1 && !b.evacuate(id),"capacity and authority");
    b.units={soldier(500,Role::Tank,inside)};
    b.updateSight();
    advance(b,2*tickRate);
    check(b.city[block].hp<b.city[block].maxHp && b.occupants(id)==count,
          "automatic retaliation hits the house only");
    b.units.clear();
    b.dealDamage(-1,0,id,5000);
    b.step();
    check(!b.seats(id) && b.shelterOwner(id)<0 && b.garrisons.empty() && int(b.units.size())==count,
          "collapse releases every occupant");
    for(int j=0;j<count;++j) {
        const auto* u=b.find(300+j);
        check(u && b.passable(u->pos) && u->hp==.85f*u->maxHp,"survive collapse with small injury");
        for(const auto& v:b.units) if(v.id!=u->id) check(length(v.pos-u->pos)>3,"scatter on separate ground");
    }
}
void claimWorks(Arena map) {
    Battle b;
    b.reset(map);
    b.autoplay={};
    for(int i=0;i<2;++i) {
        const auto& yard=b.works[i];
        check(yard.active && !b.passable(yard.pos),"reserve both neutral production sites");
        const auto at=onGround(map,yard.pos+Vec3{22,0,0});
        const auto other=onGround(map,yard.pos-Vec3{22,0,0});
        check(b.passable(at) && b.passable(other),"clear capture approaches");
        b.units={soldier(101,Role::Engineer,at)};
        advance(b,2*tickRate);
        check(yard.claimant==0 && yard.heldTicks>0,"patrol starts claim");
        b.units.push_back(soldier(102,Role::Engineer,other,1));
        b.step();
        check(!yard.heldTicks && yard.active,"opposition interrupts capture");
        b.units.pop_back();
        if(i==0) {
            auto ai=std::make_unique<Battle>(b);
            ai->autoplay[0]=true;
            ai->power[0]=ai->demand[0];
            for(int t=0;t<claimTicks;++t) ai->updateWorks();
            check(!ai->works[0].active && ai->buildings.back().disabled && !ai->lowPower(0),
                  "an incidental AI claim does not overload the grid");
        }
        advance(b,claimTicks);
        const auto& claimed=b.buildings.back();
        check(!yard.active && claimed.builder==-1 && claimed.type==worksType(i) && claimed.team==0 &&
              !victoryTarget(claimed,b.settings.victory) && !b.sell(claimed.id),"usable non-victory site cannot be sold");
        check(b.produce(i?Role::Helicopter:Role::Tank),"orders accepted at captured facility");
        check(b.cancel(claimed.id),"order cancellation after capture");
    }
}
void utilities(Arena map) {
    Battle b;
    b.reset(map);
    b.autoplay={};
    check(b.street.size()>=5 && b.street.size()%5==0,"utility run on each map");
    const auto& pole=b.street.front().prop;
    check(pole.cableTo==1 && b.streetLightOn(3),"lamp draws power from an intact span");
    b.units={soldier(101,Role::Tank,onGround(map,pole.pos+Vec3{-pole.side*10,0,9}))};
    b.updateSight();
    check(b.attack({101},streetTargetBase),"demolish visible utility pole");
    advance(b,tickRate*4);
    check(!b.street.front().hp && !b.streetLightOn(3) && b.street[1].hp>0 &&
          !b.attack({101},streetTargetBase),"power loss cuts local light and drops dead target");
    const auto p=b.street[2].prop.pos+Vec3{0,1.1f,0};
    b.effects.push_back({Fx::Shell,p,p,0,0,.01f});
    b.step();
    check(!b.street[2].hp && b.street[2].knownGone,"indirect fire damages wrecks");
    b.units.front().pos=b.bases[0];
    b.updateSight();
    check(!b.canSee(0,b.street[4].prop.pos) && !b.attack({101},streetTargetBase+4),"street furniture cannot be targeted through fog");
}
void streetFight() {
    Battle b;
    b.reset(Arena::Wind);
    b.autoplay={};
    b.units.clear();
    const auto& lots=titan::coverFor(b.arena);
    int block=-1;
    Vec3 street{},wall{};
    for(int i=0;i<citySiteCount && block<0;++i) {
        const auto& box=lots[i];
        if(!b.seats(cityTargetBase+i) || std::max(box.half.x,box.half.z)<24.f) continue;
        const Vec3 axis=box.half.x>box.half.z?Vec3{1,0,0}:Vec3{0,0,1};
        for(float sign:{1.f,-1.f}) {
            wall=box.center+axis*(sign*dot(box.half,axis));
            street=onGround(b.arena,wall+axis*(sign*22));
            if(b.traversable(street,onGround(b.arena,wall+axis*(sign*6)))) {block=i;break;}
        }
    }
    check(block>=0,"street facing the end of a long apartment row");
    const auto center=lots[block].center;
    const int id=cityTargetBase+block;
    // Keep the two existing building slots so the obstacle index stays valid.
    auto& turret=b.buildings[0];
    auto& jammer=b.buildings[1];
    turret.type=Structure::Turret;
    turret.pos=street;
    jammer.type=Structure::Jammer;
    jammer.pos=onGround(b.arena,center+(center-street));
    b.city[block].owner=1;
    b.garrisons[id]={soldier(101,Role::Rifleman,wall,1),soldier(102,Role::Rifleman,wall,1)};
    b.updateSight();
    check(!b.canSee(0,center) && b.jammed(0,center) && b.canSee(0,wall) &&
          b.cityVisible(0,block) && b.cityAt(wall)==block && !b.canSee(0,jammer.pos),
          "a visible facade identifies a garrison without revealing the street behind it");
    b.step();
    check(turret.target==id && b.city[block].hp<b.city[block].maxHp && b.city[block].lastThreat==b.ticks,
          "a turret returns fire through local sight even when the center is jammed");
    b.units={soldier(300,Role::Tank,street)};
    check(b.attack({300},id),"explicit attack uses the same facade check");
    turret.pos=b.bases[0];
    b.units.front().pos=turret.pos;
    b.updateSight();
    check(!b.cityVisible(0,block) && b.cityAt(wall)<0 && !b.attack({300},id),
          "a remembered facade cannot be targeted");

    // Pack the streets around all twelve evacuation rings, leaving the
    // rubble itself open. Resolve collapse before ordinary unit separation.
    b.units.clear();
    int next=500;
    for(int x=-80;x<=80;x+=8) for(int z=-80;z<=80;z+=8) {
        const auto p=onGround(b.arena,center+Vec3{float(x),0,float(z)});
        if(std::abs(x)<lots[block].half.x && std::abs(z)<lots[block].half.z) continue;
        b.units.push_back(soldier(next++,Role::Tank,p));
    }
    b.city[block].incoming=b.city[block].hp;
    BattleFixture::settleCityDamage(b);
    for(int survivor:{101,102}) {
        const auto* u=b.find(survivor);
        check(u && b.passable(u->pos),"emergency exit reaches open ground");
        for(const auto& other:b.units) if(other.id!=survivor)
            check(std::hypot(u->pos.x-other.pos.x,u->pos.z-other.pos.z)>=9.99f,
                  "emergency exits reserve both ground traffic and earlier survivors");
    }
}
void bunkers() {
    Battle b;
    developed(b);
    b.autoplay={};
    b.units.clear();
    check(b.produce(Role::BunkerTruck),"factory accepts bunker truck");
    advance(b,13*tickRate);
    check(b.units.size()==1 && b.units.front().role==Role::BunkerTruck,"factory delivers bunker truck");
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units={soldier(301,Role::BunkerTruck,{})};
    auto& truck=b.units.front();
    for(float x=-250;x<250 && b.deployIssue(301);x+=20)
        for(float z=-220;z<220 && b.deployIssue(301);z+=20) {
            truck.pos={x,0,z};
            b.updateSight();
        }
    const auto p=truck.pos;
    check(!b.deployIssue(301) && b.canBuild(Structure::Bunker,p) && b.canBuild(Structure::FieldBunker,p),
          "only a truck can deploy away from a base");
    const auto wallet=b.credits[0];
    truck.hp*=.5f;
    check(!b.deployVehicle(301) && !b.find(301) && b.deployIssue(301) && b.credits[0]==wallet,
          "one-way conversion without additional cost");
    const auto field=b.buildings.back();
    check(field.type==Structure::FieldBunker && b.seats(field.id)==5 && field.hp==field.maxHp*.5f &&
          b.canBuild(Structure::Bunker,p+Vec3{30,0,0}),"field bunker is not a base expansion");
    bool placed=false;
    for(int i=-4;i<=4 && !placed;++i) for(int j=-4;j<=4 && !placed;++j)
        placed=b.build(Structure::Bunker,b.bases[0]+Vec3{10.f*i,0,10.f*j});
    check(placed && !b.seats(b.buildings.back().id),"base bunker requires construction");
    advance(b,11*tickRate);
    const auto fort=b.buildings.back();
    check(b.seats(fort.id)==5 && fort.maxHp>field.maxHp,"permanent bunker stronger");
    auto door=p;
    for(Vec3 dir:{Vec3{1,0,0},Vec3{-1,0,0},Vec3{0,0,1},Vec3{0,0,-1}})
        if(b.passable(p+dir*10)) door=p+dir*10;
    b.units={soldier(302,Role::Rocketeer,door)};
    b.updateSight();
    check(b.enter({302},field.id),"board deployed truck");
    b.step();
    check(b.occupants(field.id)==1 && !b.sell(field.id),"no accidental sale of occupants");
    b.units={soldier(321,Role::Helicopter,door+Vec3{0,24,0},1)};
    b.updateSight();
    advance(b,10);
    check(b.find(321)->hp<spec(Role::Helicopter).hp,"garrisoned rocketeer can engage aircraft");
    b.units.clear();
    b.dealDamage(-1,1,field.id,4000);
    b.step();
    check(!b.building(field.id) && b.find(302) && b.find(302)->hp<spec(Role::Rocketeer).hp,
          "destroyed field fortification releases survivors");
}
void exercise(Arena map) {
    Battle b;
    b.reset(map);
    b.autoplay={};
    const auto& lots=titan::coverFor(map);
    int house=-1,ramp=-1,total=0;
    for(int i=0;i<citySiteCount;++i) {
        if(lots[i].kind==titan::CoverKind::Tenement && !b.city[i].depot) house=i;
        if(lots[i].kind==titan::CoverKind::NorthApproach) {
            ++total;
            check(b.city[i].bridge && b.city[i+1].bridge,"missing span");
            ramp=i;
        }
    }
    check(house>=0 && total==4,"sector cover");
    const auto& box=lots[house];
    auto& site=b.city[house];
    b.units.resize(1);
    auto& gun=b.units.front();
    gun.pos=onGround(map,box.center+Vec3{0,0,box.half.z+6});
    b.updateSight();
    check(b.cityAt(box.center)==house && !b.passable(box.center),"initial house");
    check(!b.cityOrder({gun.id},-1) && !b.cityOrder({gun.id},citySiteCount),"invalid site");
    const float roof=2*box.half.y-.8f;
    const Vec3 from{box.center.x-box.half.x-1,roof,box.center.z};
    const Vec3 to{box.center.x+box.half.x+1,roof,box.center.z};
    check(!b.visible(from,to),"upper floors block fire");
    check(!b.cityOrder({gun.id},house),"a normal vehicle order cannot demolish an empty house");
    check(b.attack({gun.id},cityTargetBase+house),"explicit demolition order");
    int observed=0;
    for(int i=0;i<tickRate*22 && site.hp>0;++i) {
        b.step();
        observed|=1<<site.stage();
        if(site.hp>0) check(!b.passable(box.center),"damaged houses still obstruct movement");
        if(site.stage()==1) check(b.visible(from,to),"missing upper floor no longer blocks fire");
    }
    check(observed==15 && site.hp==0 && site.knownStage==3,"demolition progression");
    check(b.passable(box.center) && b.cityAt(box.center)<0 && !b.coverActive(house,true),
          "cleared footprint");
    check(std::any_of(b.effects.begin(),b.effects.end(),[](auto& e){
        return e.kind==Fx::Explosion && e.phase==3;
    }),"collapse effects");
    check(!b.cityOrder({gun.id},house),"collapsed site untargetable");
    b.reset(map);
    b.autoplay={};
    b.units.clear();
    auto& target=b.city[house];
    b.effects.push_back({Fx::Shell,box.center,box.center,0,0,.01f});
    b.step();
    check(target.hp==target.maxHp-180,"indirect fire damages tenements");
    // Give only seat 1 sight of the demolition, regardless of map spawn.
    std::fill(b.sight.begin(),b.sight.end(),std::uint8_t{2});
    check(!b.canSee(0,box.center) && b.canSee(1,box.center),"remote demolition fixture");
    target.incoming=target.hp;
    BattleFixture::settleCityDamage(b);
    b.updateSight();
    check(std::any_of(b.effects.begin(),b.effects.end(),[](const auto& e) {
        return e.kind==Fx::Explosion && e.phase==3 && e.team==-1;
    }),"host visibility suppressed a remote collapse");

    const auto north=lots[ramp].center, south=lots[ramp+1].center;
    const auto a=onGround(map,north-Vec3{0,0,14}), d=onGround(map,south+Vec3{0,0,14});
    check(!b.traversable(a,d) && !b.passable(south),"broken crossing");
    Unit engineer;
    engineer.id=222;
    engineer.team=0;
    engineer.pos=a;
    engineer.role=Role::Engineer;
    engineer.hp=engineer.maxHp=190;
    engineer.speed=9;
    b.units={engineer};
    b.updateSight();
    check(b.cityAt(north)==ramp && b.cityOrder({engineer.id},ramp+1) && b.units.front().path.empty(),
          "begin restoration from the near bank after a click on the far fragment");
    advance(b,2*tickRate);
    auto& left=b.city[ramp];
    auto& right=b.city[ramp+1];
    check(left.progress>.23f && left.progress==right.progress,"paired repairs");
    b.stop({engineer.id});
    b.step();
    check(left.progress==0 && !left.open,"stop interrupts");
    check(b.cityOrder({engineer.id},ramp),"resume order");
    advance(b,tickRate);
    Unit enemy=engineer;
    enemy.team=1;
    enemy.id++;
    enemy.pos=d;
    enemy.role=Role::Submarine;
    b.units.push_back(enemy);
    const auto progress=left.progress;
    b.step();
    check(!b.canSeeUnit(0,b.units.back()) && !left.contested && left.progress>progress,
          "no hidden submarine contact from a bridge repair");
    b.units.back().role=Role::Engineer;
    b.step();
    check(left.contested && left.progress==0,"hostile patrol interrupts work");
    b.units.pop_back();
    advance(b,tickRate);
    b.units.front().incoming=1000;
    b.step();
    check(!left.open && !right.open && left.progress==0,"dead engineer cannot finish");
    b.units={engineer};
    b.units.front().pos=onGround(map,a-Vec3{0,0,24});
    b.updateSight();
    check(b.passable(b.units.front().pos) && b.cityOrder({engineer.id},ramp) &&
          !b.units.front().path.empty(),"route engineer to ramp");
    advance(b,14*tickRate);
    check(left.open && right.open && !left.contested,"restore crossing");
    check(b.traversable(a,d) && b.traversable(d,a,Mobility::Hover) && b.passable(north) &&
          b.passable(south) && b.cityAt(south)<0,"new direct route");
    check(b.find(engineer.id) && b.find(engineer.id)->crossing<0,"crew survives repair");
    check(left.hp==crossingHealth && right.hp==crossingHealth,"restored plates have health");
    b.units={soldier(301,Role::Tank,a),soldier(302,Role::Tank,onGround(map,north)),
             soldier(303,Role::Engineer,onGround(map,south))};
    b.updateSight();
    check(b.attack({301},cityTargetBase+ramp),"attack open crossing");
    advance(b,tickRate);
    check(left.hp<crossingHealth && left.hp==right.hp,"paired ramp damage");
    b.dealDamage(-1,0,cityTargetBase+ramp+1,1000);
    b.step();
    check(!left.open && !right.open && !left.hp && !right.hp && !b.traversable(a,d),
          "both ruined ramps obstruct travel again");
    for(const auto& u:b.units) check(b.passable(u.pos,mobility(u)),"survivors moved off collapsed deck");
    b.units={engineer};
    b.updateSight();
    check(b.cityOrder({engineer.id},ramp),"repair again after sabotage");
    advance(b,9*tickRate);
    check(left.open && right.open && b.traversable(a,d),"second engineering pass restores passage");
    b.reset(map);
    check(!b.city[ramp].open && b.city[house].hp==site.maxHp,"reset restores city");
}
}
int main() {
    editedGround();
    for(int i=0;i<titan::arenaCount;++i) claimWorks(Arena(i));
    for(int i=0;i<titan::arenaCount;++i) utilities(Arena(i));
    streetFight();
    bunkers();
    for(int i=0;i<titan::arenaCount;++i) houses(Arena(i));
    for(int i=0;i<titan::arenaCount;++i) exercise(Arena(i));
    std::puts("Garrison fire, evacuation, bunker deployment, urban demolition and route openings passed.");
}
