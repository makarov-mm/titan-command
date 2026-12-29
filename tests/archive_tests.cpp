#include "client.hpp"
#include "keys.hpp"
#include "developed.hpp"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
using namespace tc;
namespace fs=std::filesystem;
void check(bool valid,const char* why) {
    if(!valid) throw std::runtime_error(why);
}

void roundTrip() {
    for(int i=0;i<titan::arenaCount;++i) {
        const auto arena=Arena(i);
        auto map=stockMap(arena);
        map.name="Archive test";
        map.rich[0][9]=!map.rich[0][9];
        auto rules=preset(i%2?8:2);
        rules.night=true;
        rules.weatherMode=WeatherMode(i%int(WeatherMode::Count));
        rules.doctrine[0]=Doctrine::Caravan;
        Battle before,after;
        SectorMap read;
        before.reset(arena,rules,&map);
        before.autoplay[0]=true;
        for(int tick=0;tick<45;++tick) before.step();
        const auto bytes=archive::encode(before,map);
        check(!bytes.empty(),"encode a running match");
        check(archive::decode(bytes,after,read),"read a snapshot");
        check(after.night && after.settings.weatherMode==rules.weatherMode && after.settings.doctrine==rules.doctrine && read.rich==map.rich &&
              read.name==map.name,"restore authored layer and settings");
        check(archive::encode(after,read)==bytes,"lossless first round trip");
        for(int tick=0;tick<45;++tick){before.step();after.step();}
        check(archive::encode(before,map)==archive::encode(after,read),"deterministic continuation");
        const auto tick=after.ticks;
        auto corrupt=bytes;
        corrupt.back()^=1;
        check(!archive::decode(corrupt,after,read) && after.ticks==tick,"damaged snapshot is atomic");
        check(!archive::decode(std::span(bytes).first(bytes.size()/2),after,read),"truncated snapshot");
        before.units.front().field=1000000;
        check(!archive::decode(archive::encode(before,map),after,read) && after.ticks==tick,
              "reject invalid cross references even with a valid checksum");
    }
}

void placedRoster() {
    for(int cap:{0,2,4}) {
        const auto map=stockMap(cap?compactArena(cap):Arena::Pier,cap);
        auto rules=preset(2);
        rules.compact=cap;
        std::swap(rules.positions[0],rules.positions[map.capacity()-1]);
        Battle before,after;
        SectorMap read;
        before.reset(map.arena,rules,&map);
        const auto bytes=archive::encode(before,map);
        check(!bytes.empty() && archive::decode(bytes,after,read) && read==map &&
              after.settings.positions==rules.positions && after.settings.compact==cap &&
              archive::encode(after,read)==bytes,"snapshot lost map size or pad order");
        for(int i=0;i<rules.players;++i)
            check(lengthSq(after.startingPoint(i)-before.bases[i])<.01f,"restored wrong starting point");
        before.settings.positions[0]=before.settings.positions[1];
        check(archive::encode(before,map).empty(),"duplicate start in snapshot");
    }
}

void restoreInvariants() {
    Battle b,copy;
    SectorMap chart;
    const auto map=stockMap(Arena::Pier);
    b.reset(map.arena,preset(2),&map);
    const auto initial=archive::encode(b,map);
    check(archive::decode(initial,copy,chart),"read valid two-player roster");
    auto reject=[&](const char* why) {
        // Encode each malformed state normally so it has a valid checksum.
        const auto bytes=archive::encode(b,map);
        check(!bytes.empty() && !archive::decode(bytes,copy,chart),why);
    };
    std::swap(b.units[0],b.units[1]);
    reject("reject unordered unit IDs");
    std::swap(b.units[0],b.units[1]);
    std::swap(b.buildings[0],b.buildings[1]);
    reject("reject unordered building IDs");
    std::swap(b.buildings[0],b.buildings[1]);
    check(archive::encode(copy,chart)==initial,"invalid roster changed current match");

    bool placed=false;
    for(int i=-4;i<=4 && !placed;++i) for(int j=-4;j<=4 && !placed;++j)
        placed=b.build(Structure::Bunker,b.bases[0]+Vec3{10.f*i,0,10.f*j});
    check(placed,"place bunker for archive test");
    auto& fort=b.buildings.back();
    fort.hp=fort.maxHp;
    fort.progress=1;
    int house=0;
    while(house<citySiteCount && !b.seats(cityTargetBase+house)) ++house;
    check(house<citySiteCount,"find residential building");
    b.city[house].owner=1;
    const int shelters[]={fort.id,cityTargetBase+house};
    // The local bunker and enemy house each hold a squad. Boarding order
    // may differ from ID order and must survive a save and reload.
    std::erase_if(b.units,[&](const Unit& u) {
        if(u.role!=Role::Rifleman) return false;
        auto& crew=b.garrisons[shelters[u.team]];
        crew.insert(crew.begin(),u);
        return true;
    });
    const auto occupied=archive::encode(b,map);
    check(archive::decode(occupied,copy,chart) && archive::encode(copy,chart)==occupied,
          "round trip two occupied shelters");
    for(int team=0;team<2;++team) {
        const int id=shelters[team];
        check(copy.shelterOwner(id)==team && copy.occupants(id)==3,"shelter owner and crew");
        auto& crew=b.garrisons.at(id);
        crew.back().team=1-team;
        reject("reject mixed garrison even when the first soldier belongs to the owner");
        for(auto& u:crew) u.team=1-team;
        reject("reject an entire squad belonging to the wrong shelter owner");
        for(auto& u:crew) u.team=team;
    }
    check(archive::encode(copy,chart)==occupied,"invalid crew changed current match");
}

void deploymentHistory() {
    // Older TCS1 records end after map memory. Use the same no-trailer
    // path with an edited start to check restoration from the map layer.
    auto map=stockMap(Arena::Pier);
    map.starts[0].x-=10;
    check(map.valid(),"edited start");
    Battle b,copy;
    SectorMap chart;
    b.reset(map.arena,preset(8,4),&map);
    const auto original=b.bases;
    check(lengthSq(original[0]-startPoint(map.arena,8,0))>1,"start must differ from template");
    for(int tick=0;tick<45;++tick) b.step();
    const auto legacy=archive::encode(b,map);
    check(!legacy.empty() && archive::decode(legacy,copy,chart) && !copy.guestLayout &&
          archive::encode(copy,chart)==legacy,"read original snapshot without guest marker");
    check(lengthSq(copy.startingPoint(0)-original[0])<.01f,"reconstruct authored start");

    // Seat one is the byte written by the original guest handover.
    // Later guests use the same trailer and leave unrelated starts alone.
    for(int seat=1;seat<maxPlayers;++seat) {
        b.guestLayout=static_cast<std::uint8_t>(seat);
        const auto guest=archive::encode(b,map);
        check(!guest.empty() && guest!=legacy && archive::decode(guest,copy,chart) &&
              copy.guestLayout==seat && copy.autoplay==b.autoplay && archive::encode(copy,chart)==guest,
              "guest continuation preserves AI roster and seat order");
        for(int i=0;i<maxPlayers;++i) {
            copy.bases[i]={};
            const int slot=i==0?seat:i==seat?0:i;
            check(lengthSq(copy.startingPoint(i)-original[slot])<.01f,"public raid destination");
        }
    }
    b.guestLayout=maxPlayers;
    check(archive::encode(b,map).empty(),"out-of-roster guest seat");
    check(archive::decode(legacy,copy,chart) && !copy.guestLayout,"legacy save clears guest order");
    b.reset(map.arena);
    check(!b.guestLayout && lengthSq(b.startingPoint(0)-b.bases[0])<.01f,"new match resets seats");
}

void yard() {
    Battle b,copy;
    SectorMap chart;
    developed(b);
    b.autoplay.fill(false);
    check(b.produce(Role::Tank),"start a factory job");
    for(int i=0;i<60;++i)b.step();
    b.units.front().orders.push_back({b.bases[0],-1,false});
    b.units.front().stance=Stance::Hold;
    b.units.front().planName="Scout 42";
    b.stats[0].income=337;
    b.missionProgress=63;
    b.mines.push_back({b.bases[0],0,b.units.front().id,500});
    const auto bytes=archive::encode(b,stockMap(b.arena));
    check(!bytes.empty() && archive::decode(bytes,copy,chart),"read a developed yard");
    check(copy.pending(Role::Tank)==1 && copy.mines.size()==1 && copy.missionProgress==63 &&
          copy.stats[0].income==337 && copy.units.front().orders.size()==1 &&
          copy.units.front().planName=="Scout 42","orders, progress and scores");
    check(archive::encode(copy,chart)==bytes,"all fields preserved");
}

struct Temp {
    fs::path dir=fs::temp_directory_path()/("titan-archive-"+std::to_string(processId())+
        "-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Temp(){check(fs::create_directory(dir),"private test directory");}
    ~Temp(){
        std::error_code ec;
        for(auto name:{"saves","replays"}) {
            auto sub=dir/name;
            for(auto& item:fs::directory_iterator(sub,ec))
                if(item.path().extension()==".tcsave" || item.path().extension()==".tcreplay")
                    fs::remove(item.path(),ec);
            fs::remove(sub,ec);
        }
        fs::remove(dir,ec);
    }
};
void controls(int compact) {
    Temp temp;
    auto player=std::make_unique<Client>();
    Client& c=*player;
    c.profile.file=temp.dir/"profile";
    c.audio.mute(true);
    auto options=preset(2);
    options.compact=compact;
    if(compact) std::swap(options.positions[0],options.positions[1]);
    c.reset(compact?compactArena(compact):Arena::Pier,false,options);
    c.staging=false;
    c.groups[4]=c.selected;
    c.camera.turn=2;
    if(compact) c.camera.focus={500,0,-500};
    for(int i=0;i<10;++i)c.tick();
    const auto saved=archive::encode(c.battle,c.charts.active);
    c.key(VK_F7,false,false);
    check(c.notice=="Battle saved","quick save");
    c.tick();
    c.groups[4].clear();
    c.key(VK_F8,false,false);
    check(c.notice=="Battle loaded" && c.camera.turn==2 && !c.groups[4].empty() &&
          archive::encode(c.battle,c.charts.active)==saved,"quick load");
    if(compact) {
        const auto limit=sectorLimit(compact);
        check(c.camera.focus==Vec3{limit,0,-limit} && c.battle.settings.positions==options.positions,
              "compact checkpoint camera bounds and starting pads");
    }
    c.key(VK_F9,false,false);
    check(c.archive.recording,"begin recording");
    for(int i=0;i<35;++i)c.tick();
    c.key('G',false,false);
    c.battle.credits[0]=42;
    for(int i=0;i<140;++i)c.tick();
    c.key(VK_F9,false,false);
    const auto recorded=archive::encode(c.battle,c.charts.active);
    c.tick();
    const auto resume=archive::encode(c.battle,c.charts.active);
    c.key(VK_F11,false,false);
    check(c.archive.playing && c.battle.ticks==10,"enter replay");
    c.key(VK_SPACE,false,false);
    c.tick();
    check(c.battle.ticks==10,"paused replay");
    c.key(VK_SPACE,false,false);
    c.key('4',false,false);
    c.tick();
    check(c.battle.ticks==14,"fast playback");
    for(int i=0;i<50;++i)c.tick();
    check(c.archive.ended && archive::encode(c.battle,c.charts.active)==recorded,
          "replay reaches the exact last frame");
    c.key(VK_ESCAPE,false,false);
    check(!c.archive.playing && archive::encode(c.battle,c.charts.active)==resume,
          "leaving playback restores the previous match");
    c.duel=std::make_unique<Duel>();
    c.duel->ready=true;
    c.networked=true;
    c.key(VK_F8,false,false);
    check(archive::encode(c.battle,c.charts.active)==resume,"no quick load during a network game");
}
} // namespace
int main() try {
    roundTrip();
    placedRoster();
    restoreInvariants();
    deploymentHistory();
    yard();
    controls(0);
    controls(2);
    std::puts("Snapshots, quick saves and replay checks passed.");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"Archive failure: %s\n",e.what());
    return 1;
}
