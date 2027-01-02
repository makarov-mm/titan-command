#include "client.hpp"
#include "keys.hpp"
#include "developed.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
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
        if(i==0) {
            for(int x=-500;x<200 && map.terrain.empty();x+=10)
                map.paint(TerrainTool::Water,{float(x),0,-200});
            check(!map.terrain.empty(),"create a custom inlet");
        }
        map.rich[0][9]=!map.rich[0][9];
        auto rules=preset(i%2?8:2);
        rules.night=true;
        rules.weatherMode=WeatherMode(i%int(WeatherMode::Count));
        rules.wildlifeSeed=0xf043ffa0u+unsigned(i);
        rules.doctrine[0]=Doctrine::Caravan;
        Battle before,after;
        SectorMap read;
        before.reset(arena,rules,&map);
        before.autoplay[0]=true;
        for(int tick=0;tick<45;++tick) before.step();
        // The old effect sentinel for a vehicle shares the new station's
        // in-memory ordinal. Both kinds must survive the same snapshot.
        const auto p=before.bases[0];
        auto target=std::find_if(before.units.begin(),before.units.end(),[](auto& u){return !humanInfantry(u.role);});
        check(target!=before.units.end(),"mechanical unit for stun");
        target->stunnedUntil=before.ticks+42;
        before.effects.push_back({Fx::Slag,p,p,0,.7f,slagLifetime,Role::Crucible});
        before.effects.push_back({Fx::Arc,p,p,0,.12f,.32f,Role::Tempest});
        Effect front{Fx::Sonic,p,p+Vec3{0,0,52},0,.33f,.54f,Role::Resonator};
        front.sonicHits[0]=501;
        before.effects.push_back(front);
        before.effects.push_back({Fx::CounterPing,p,p,0,.7f,counterSeconds});
        before.effects.push_back({Fx::Wreck,p,p,0,0,2,Role::Grenadier,Structure::CounterBattery});
        before.effects.push_back({Fx::Spawn,p,p,0,0,2,Role::Listener});
        before.effects.push_back({Fx::Wreck,p,p,0,0,2,Role::Rifleman,Structure::RelayPost});
        before.effects.push_back({Fx::Wreck,p,p,0,0,2,Role::Custom,Structure::Count,signature(Doctrine::Caravan)});
        before.effects.push_back({Fx::Service,p,p,0,0,.42f,Role::Custom});
        const auto bytes=archive::encode(before,map);
        check(!bytes.empty(),"encode a running match");
        check(archive::decode(bytes,after,read),"read a snapshot");
        check(!after.wildlife.empty() && after.wildlife.size()==before.wildlife.size() &&
              after.settings.wildlifeSeed==rules.wildlifeSeed &&
              after.wildlife.front().pos==before.wildlife.front().pos,"restore wildlife and seed");
        check(read.terrain==map.terrain &&
              (map.terrain.empty() || after.currentSurface(map.terrain[0].pos())==Surface::Water),
              "restore the authored shore before rebuilding the live match");
        check(after.night && after.settings.weatherMode==rules.weatherMode && after.settings.doctrine==rules.doctrine && read.rich==map.rich &&
              read.name==map.name,"restore authored layer and settings");
        const auto n=after.effects.size();
        check(n>=9 && after.effects[n-9].role==Role::Crucible && after.effects[n-9].age==.7f &&
              after.effects[n-8].role==Role::Tempest && after.find(target->id) &&
              after.find(target->id)->stunnedUntil==after.ticks+42,"electric and thermal state");
        check(n>=7 && after.effects[n-7].kind==Fx::Sonic && after.effects[n-7].role==Role::Resonator &&
              after.effects[n-7].sonicHits==front.sonicHits,"preserve wave contact history");
        check(n>=6 && after.effects[n-6].kind==Fx::CounterPing && after.effects[n-6].age==.7f &&
              after.effects[n-5].role==Role::Grenadier && after.effects[n-5].structure==Structure::CounterBattery &&
              after.effects[n-4].role==Role::Listener && after.effects[n-2].role==Role::Custom,
              "counter-battery contacts and stable legacy role tags");
        check(n>=3 && after.effects[n-3].structure==Structure::RelayPost &&
              after.effects[n-2].structure==Structure::Count &&
              after.effects[n-2].design==signature(Doctrine::Caravan) &&
              after.effects.back().kind==Fx::Service,"faction wrecks and repairs");
        check(archive::encode(after,read)==bytes,"lossless first round trip");
        if(i==0) {
            before.effects.push_back({Fx::Laser,p,p,0,.05f,.16f,Role::LaserBot});
            before.effects.push_back({Fx::Laser,p,p,0,.05f,.24f,Role::Custom,Structure::Count,signature(Doctrine::Standard)});
            check(archive::decode(archive::encode(before,map),after,read) && after.effects.size()==n+1 &&
                  after.effects.back().role==Role::LaserBot,"discard only the legacy designator beam");
            before.effects.pop_back();
        }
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
    auto old=b;
    for(auto& site:old.city) {
        if(site.depot==Hospital) site.depot=Garage;
        if(site.depot==DryDock) site={};
    }
    check(archive::decode(archive::encode(old,map),copy,chart),"read old workshop flags");
    for(int i=0;i<citySiteCount;++i)
        check(copy.city[i].depot==b.city[i].depot && copy.city[i].hp==b.city[i].hp,"migrate service lots");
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
    auto badHealth=[&](auto& entity, float low) {
        const auto hp=entity.hp;
        entity.hp=low;
        reject("reject health below minimum");
        entity.hp=entity.maxHp+1;
        reject("reject health above maximum");
        entity.hp=hp;
    };
    badHealth(b.units.front(),0);
    badHealth(b.buildings.front(),0);
    badHealth(b.city[0],-1);
    auto& depot=b.city[0].depot;
    const auto saved=depot;
    depot=depot?NoService:Garage;
    reject("reject depot flag inconsistent with map");
    depot=saved;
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

    auto& squad=b.garrisons.at(fort.id);
    for(auto& u:b.garrisons.at(shelters[1])) {u.team=0;squad.push_back(u);}
    b.garrisons.erase(shelters[1]);
    const auto evacuee=squad.back();
    const auto legacy=archive::encode(b,map);
    check(archive::decode(legacy,copy,chart) && copy.occupants(fort.id)==5 &&
          copy.find(evacuee.id) && copy.find(evacuee.id)->hp==evacuee.hp && copy.passable(copy.find(evacuee.id)->pos),
          "return excess legacy bunker crew to open ground without injury");
    developed(b,Arena::Pier);
    b.credits[0]=1700;
    for(auto& site:b.buildings) if(!site.team && site.type==Structure::Factory) {
        site.queue.push_back({Role::Bastion,spec(Role::Bastion).design,.6f,{},0,450});
        site.queue.push_back({Role::AtlasLauncher,spec(Role::AtlasLauncher).design,.1f,{},1,spec(Role::AtlasLauncher).cost});
    }
    b.settings.doctrine[0]=Doctrine::Union;
    const auto orders=archive::encode(b,map);
    check(archive::decode(orders,copy,chart) && copy.credits[0]==1700+450 &&
          copy.queue[0].size()==1 && copy.queue[0].front()==Role::AtlasLauncher,
          "refund obsolete faction orders while retaining temporarily locked production");
}

void reportHistory() {
    const auto map=stockMap(Arena::Blossom);
    Battle game,restored;
    SectorMap chart;
    game.reset(map.arena,preset(8,2),&map);
    game.autoplay.fill(true);
    for(int tick=0;tick<reportInterval+13;++tick) game.step();
    const auto data=archive::encode(game,map);
    check(archive::decode(data,restored,chart) && restored.history.size()==2 &&
          restored.history.back().tick==reportInterval && restored.history.back().byColor[0].totals.spent>0 &&
          data==archive::encode(restored,chart),"save the report including previous samples and spending");
    for(int tick=0;tick<reportInterval;++tick){game.step();restored.step();}
    check(restored.history.size()==3 && archive::encode(restored,chart)==archive::encode(game,map),
          "restored match continues the same report");
    restored.history.back().tick=0;
    check(archive::encode(restored,chart).empty(),"refuse unordered history");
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

void paidOrders() {
    Battle b,copy;
    SectorMap chart;
    developed(b);
    const auto map=stockMap(b.arena);
    const int initial=b.credits[0],current=spec(Role::Flanker).cost;
    const auto factory=std::find_if(b.buildings.begin(),b.buildings.end(),[](const Building& site){
        return !site.team && site.type==Structure::Factory;
    });
    check(factory!=b.buildings.end(),"missing test factory");
    const int id=factory->id,buildingPrice=b.saleValue(id);
    check(buildingPrice>0 && b.produce(Role::Flanker) && factory->queue.front().paid==current &&
          b.credits[0]==initial-current,"record the actual Flanker payment");
    // A migrated order at the old price can share a queue with a new one.
    factory->queue.front().paid=90;
    b.credits[0]+=current-90;
    check(b.produce(Role::Flanker),"queue another Flanker");
    const auto bytes=archive::encode(b,map);
    check(!bytes.empty() && archive::decode(bytes,copy,chart),"read mixed-price production");
    check(copy.cancelOrder(Role::Flanker) && copy.credits[0]==initial-90 &&
          copy.cancel(id) && copy.credits[0]==initial && !copy.cancel(id),
          "return each payment exactly once, newest first");
    check(archive::decode(bytes,copy,chart) && copy.saleValue(id)==buildingPrice+90+current &&
          copy.sell(id) && copy.credits[0]==initial+buildingPrice,
          "sell the last factory and refund both original payments");
    for(int invalid:{-1,0,1000000000}) {
        factory->queue.front().paid=invalid;
        check(archive::encode(b,map).empty(),"reject invalid production payments");
    }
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
        for(auto name:{"saves","replays","autosaves"}) {
            auto sub=dir/name;
            for(auto& item:fs::directory_iterator(sub,ec))
                if(item.path().extension()==".tcsave" || item.path().extension()==".tcreplay")
                    fs::remove(item.path(),ec);
            fs::remove(sub,ec);
        }
        for(auto name:{"cut.tcmap","other.tcmap","sector.tcmap","copy.tcmap"}) fs::remove(dir/name,ec);
        fs::remove(dir/"maps"/"sector-3.tcmap",ec);
        fs::remove(dir/"maps",ec);
        fs::remove(dir/"blueprints.txt",ec);
        fs::remove(dir/"blueprints.txt.bak",ec);
        fs::remove(dir,ec);
    }
};
// Use two independent profile roots. Keep the first one untouched as the
// user's backup and exercise the real browser and file decoders in the second.
void portableUpgrade() {
    Temp backup,updated;
    const auto original=backup.dir/"blueprints.txt";
    const auto installed=updated.dir/"blueprints.txt";
    // A pre-adaptive profile has no resolution floor and no voices record.
    const std::string legacy="\xef\xbb\xbfTITAN-COMMAND 1\r\nuk\r\n"
        "options 74 31 62 45 100 1 0 57\r\nview 0 95 1 60 1 1 0 1\r\ncampaign 7\r\n"
        "2 1 1 0 0 \"Ranger\"\r\n3 1 0 0 0 \"Руда\" harvester\r\n";
    check(bool(std::ofstream(original,std::ios::binary)<<legacy),"create legacy profile");
    const auto mapFile=fs::path("maps")/"sector-3.tcmap";
    auto map=stockMap(Arena::Pier);
    map.name="East Basin";
    map.rich[0][0]=!map.rich[0][0];
    check(fs::create_directory(backup.dir/"maps") && map.save(backup.dir/mapFile),"back up a custom map");
    auto player=std::make_unique<Client>();
    player->audio.mute(true);
    player->profile.read(original);
    player->charts.user=backup.dir/"maps";
    player->charts.chosenFile=backup.dir/mapFile;
    player->reset(map.arena,false,preset(2),&map);
    player->staging=false;
    player->tick();
    player->key(VK_F7,false,false);
    check(player->notice=="Battle saved","create portable checkpoint");
    const auto checkpoint=archive::encode(player->battle,map);
    player->key(VK_F9,false,false);
    for(int i=0;i<12;++i) player->tick();
    player->key(VK_F9,false,false);
    check(player->notice=="Replay saved","create portable recording");
    const auto end=archive::encode(player->battle,map);
    player.reset();

    const auto onlyFile=[&](const char* folder) {
        auto it=fs::directory_iterator(backup.dir/folder);
        check(it!=fs::directory_iterator{},"missing file in backup");
        const auto relative=fs::path(folder)/it->path().filename();
        check(++it==fs::directory_iterator{},"ambiguous backup");
        return relative;
    };
    const auto save=onlyFile("saves"),film=onlyFile("replays");
    for(const auto& file:{mapFile,save,film}) {
        fs::create_directories((updated.dir/file).parent_path());
        check(fs::copy_file(backup.dir/file,updated.dir/file),"copy user data to updated installation");
    }
    check(fs::copy_file(original,installed),"copy old preferences");
    auto next=std::make_unique<Client>();
    Client& c=*next;
    c.audio.mute(true);
    c.profile.read(installed);
    const auto plans=c.profile.plans;
    check(c.profile.campaign==7 && c.profile.language==Language::Ukrainian && c.profile.prefs.music==57 &&
          !c.profile.prefs.edgePan && c.profile.prefs.fpsLimit==60 &&
          c.profile.prefs.minimumScale==Preferences{}.minimumScale && plans.size()==2 &&
          plans[0].name=="Ranger" && plans[1].name=="Руда" && plans[1].role()==Role::Harvester,
          "upgrade a profile without the resolution floor");
    c.profile.prefs.minimumScale=70;
    check(c.profile.write(),"save updated preferences");
    c.profile.read(installed);
    check(c.profile.plans==plans && c.profile.campaign==7 && c.profile.prefs.minimumScale==70 &&
          c.profile.language==Language::Ukrainian,"settings update preserves the campaign and Workshop");
    c.charts.user=updated.dir/"maps";
    c.reset(Arena::Polar,false);
    c.staging=false;
    const auto key=[&](int k) {c.key(k,false,false);};
    key(VK_F8);
    check(c.charts.activeFile==updated.dir/mapFile && c.charts.active==map &&
          archive::encode(c.battle,map)==checkpoint,"restore the map from the new root");
    key(VK_F11);
    check(c.archive.playing && c.archive.playback==updated.dir/film,"open relocated replay");
    for(int i=0;i<15 && !c.archive.ended;++i) c.tick();
    check(c.archive.ended && archive::encode(c.battle,map)==end,"play relocated replay to its final state");
    key(VK_ESCAPE);
    c.tick();
    const auto adjacent=archive::encode(c.battle,map);
    key(VK_F7);
    check(c.notice=="Battle saved","create adjacent save after upgrade");

    const auto damaged=updated.dir/save;
    fs::resize_file(damaged,9);
    fs::last_write_time(damaged,fs::file_time_type::clock::now()+std::chrono::hours(1));
    key(VK_F8);
    check(c.notice=="Load failed" && archive::encode(c.battle,map)==adjacent,"failed quick load preserves live state");
    c.panel=Panel::Pause;
    archive::open(c);
    auto& browser=c.archive.browser;
    check(browser.files.size()==2 && browser.files[0].file==damaged && !browser.files[0].valid &&
          browser.files[1].valid,"isolate unreadable save in the library");
    const auto neighbor=browser.files[1].file;
    c.pointer(Vec2{c.camera.width,c.camera.height}*.5f+Vec2{191,269}*c.scale());
    c.press(0,false);
    c.release(0,false);
    check(browser.dialog==archive::Browser::Dialog::ConfirmDelete,"confirm damaged save deletion");
    key(VK_RETURN);
    check(!fs::exists(damaged) && browser.files.size()==1 && browser.files[0].file==neighbor &&
          browser.files[0].valid,"only the damaged entry was removed");
    key(VK_ESCAPE);
    key(VK_F8);
    check(c.archive.checkpoint==neighbor && archive::encode(c.battle,map)==adjacent,"neighbor still loads");
    check(fs::copy_file(backup.dir/save,damaged),"restore one save from the untouched backup");
    fs::last_write_time(damaged,fs::file_time_type::clock::now()+std::chrono::hours(1));
    key(VK_F8);
    check(c.archive.checkpoint==damaged && archive::encode(c.battle,map)==checkpoint &&
          c.charts.activeFile==updated.dir/mapFile,"restored checkpoint loads independently");
    c.profile.read(installed);
    check(c.profile.campaign==7 && c.profile.plans==plans && SectorMap::read(updated.dir/mapFile)==map &&
          fs::exists(neighbor) && fs::exists(updated.dir/film),"restore keeps unrelated user data");
    std::ifstream in(original,std::ios::binary);
    check(std::string(std::istreambuf_iterator<char>(in),{})==legacy,"original profile stays untouched");
}

void authoredObjects() {
    Temp temp;
    auto player=std::make_unique<Client>();
    auto& c=*player;
    c.audio.mute(true);
    c.profile.file=temp.dir/"profile";
    auto map=stockMap(compactArena(2),2);
    auto rules=preset(2);
    rules.compact=2;
    rules.weatherMode=WeatherMode::Rain;
    std::swap(rules.positions[0],rules.positions[1]);
    const auto place=[&](MapPiece piece) {
        for(int z=-20;z<=20;++z) for(int x=-20;x<=20;++x) {
            piece.pos=snapBuild(piece.unit?Structure::Silo:Structure(piece.kind),{x*buildCell,0,z*buildCell});
            if(!map.accepts(piece)) continue;
            map.pieces.push_back(piece);
            return;
        }
        throw std::runtime_error("no legal test plot for an authored object");
    };
    place({rules.startIndex(0),false,int(Structure::Power),{}});
    place({rules.startIndex(1),true,int(Role::Medic),{}});
    check(map.valid(),"valid map with authored objects");
    const auto at=[](Vec3 pos,const MapPiece& p) {return pos.x==p.pos.x && pos.z==p.pos.z;};
    const auto verify=[&] {
        check(c.charts.active==map && c.battle.settings.positions==rules.positions &&
              c.battle.settings.weatherMode==WeatherMode::Rain,"TCS4 map, forecast and pad order");
        check(std::count_if(c.battle.buildings.begin(),c.battle.buildings.end(),[&](const Building& b){
            return b.type==Structure::Power && b.team==0 && b.progress==1 && at(b.pos,map.pieces[0]);
        })==1,"one authored power plant on its assigned pad");
        check(std::count_if(c.battle.units.begin(),c.battle.units.end(),[&](const Unit& u){
            return u.role==Role::Medic && u.team==1 && at(u.pos,map.pieces[1]);
        })==1,"one authored medic on its assigned pad");
    };
    c.reset(map.arena,false,rules,&map);
    verify();
    c.staging=false;
    for(auto& u:c.battle.units) if(u.role==Role::Medic) u.incoming=u.hp;
    c.battle.autoplay.fill(false);
    c.battle.step();
    const auto saved=archive::encode(c.battle,map);
    check(!saved.empty(),"encode TCS4 snapshot");
    c.key(VK_F7,false,false);
    c.reset(Arena::Pier,false);
    c.key(VK_F8,false,false);
    check(c.charts.active==map && archive::encode(c.battle,c.charts.active)==saved &&
          std::none_of(c.battle.units.begin(),c.battle.units.end(),[](const Unit& u){return u.role==Role::Medic;}),
          "TCS4 load keeps the authored layer separate from live casualties");
    c.restart(false);
    verify();
}

void customMapIdentity() {
    Temp temp;
    auto player=std::make_unique<Client>();
    auto& c=*player;
    c.audio.mute(true);
    c.profile.file=temp.dir/"profile";
    c.profile.language=Language::German;
    c.charts.templates=temp.dir;
    const auto file=temp.dir/"sector.tcmap";
    auto map=stockMap(compactArena(2),2);
    check(map.save(temp.dir/"cut.tcmap"),"install compact template");
    map.name="Factory";
    check(c.t(map.name)!=map.name,"custom title matches a translated UI key");
    auto variant=map;
    variant.rich[0][0]=!variant.rich[0][0];
    check(variant.save(temp.dir/"other.tcmap") && map.save(file),"same title, different resources");
    auto rules=preset(2);
    rules.compact=2;
    c.charts.chosenFile=file;
    c.reset(map.arena,false,rules,&map);
    c.staging=false;
    c.key(VK_F7,false,false);
    c.reset(Arena::Pier,false);
    c.staging=false;
    c.key(VK_F9,false,false);
    c.tick();
    c.key(VK_F9,false,false);
    c.key(VK_F8,false,false);
    check(c.charts.active==map && c.charts.activeFile==file && c.mapTitle()==map.name,
          "quick load matches content rather than terrain or title");
    c.key(VK_F2,false,false);
    check(c.panel==Panel::Maps && c.charts.chosenFile==file && c.charts.choice==map,
          "quick load preserves the custom setup card");
    c.key(VK_F2,false,false);
    check(map.save(temp.dir/"copy.tcmap"),"second identical file before replay");
    c.key(VK_F11,false,false);
    check(c.archive.playing && c.battle.arena==Arena::Pier && c.charts.activeFile.empty(),
          "a different replay opens on its own map");
    c.key(VK_ESCAPE,false,false);
    check(c.charts.active==map && c.charts.activeFile==file && c.charts.chosenFile==file,
          "leaving replay restores the original file among identical maps");
    check(fs::remove(file) && fs::remove(temp.dir/"copy.tcmap"),"simulate a portable checkpoint");
    c.key(VK_F8,false,false);
    check(c.charts.active==map && c.charts.activeFile.empty() && c.mapTitle()==map.name,
          "missing local map keeps its embedded custom title verbatim");
    check(map.save(file),"reinstall user map after loading");
    c.key(VK_F2,false,false);
    check(c.charts.chosenFile==file && c.charts.choice==map,"F2 finds the newly reinstalled map");
}

void archiveBrowser() {
    Temp temp;
    auto player=std::make_unique<Client>();
    auto& c=*player;
    c.audio.mute(true);
    c.camera.resize(1390,820);
    c.profile.file=temp.dir/"profile";
    c.startMission(1);
    const auto automatic=temp.dir/"autosaves";
    const auto start=automatic/"op-1-start.tcsave";
    check(fs::is_regular_file(start),"campaign opening checkpoint");
    c.staging=false;
    const auto manual=archive::encode(c.battle,c.charts.active);
    c.panel=Panel::Pause;
    archive::open(c);
    auto& b=c.archive.browser;
    using Dialog=archive::Browser::Dialog;
    const auto key=[&](int k) {c.key(k,false,false);};
    const auto click=[&](float x,float y) {
        const auto center=Vec2{c.camera.width,c.camera.height}*.5f;
        c.pointer(center+Vec2{x-576,y-351}*c.scale());
        c.press(0,false);
        c.release(0,false);
    };
    check(c.panel==Panel::Archive && b.files.size()==1 && b.files[0].automatic &&
          b.files[0].valid && !b.files[0].date.empty() && b.files[0].mission==1 &&
          !b.files[0].marks.empty() && b.files[0].doctrine==Doctrine::Union,
          "campaign details and tactical preview");
    click(500,620);
    check(c.typing && b.dialog==Dialog::Save,"save dialog");
    for(wchar_t ch:std::wstring_view(L"База/1Я")) c.character(ch);
    key(VK_BACK);
    check(b.name=="База/1","UTF-8 editing");
    key(VK_RETURN);
    check(!c.typing && b.files.size()==2 && b.files[b.index].valid &&
          b.files[b.index].label=="База/1" && b.files[b.index].file.parent_path()==temp.dir/"saves",
          "named save cannot create a path");
    const auto named=b.files[b.index].file;
    c.battle.credits[0]=42;
    key(VK_RETURN);
    check(b.dialog==Dialog::ConfirmLoad && c.battle.credits[0]==42,"ask before replacing a battle");
    key(VK_ESCAPE);
    check(b.dialog==Dialog::None && c.panel==Panel::Archive && c.battle.credits[0]==42,"cancel load");
    click(987,620);
    click(679,395);
    check(c.panel==Panel::None && archive::encode(c.battle,c.charts.active)==manual,
          "load exact selection from pause");
    key(VK_F9);
    for(int i=0;i<tickRate+1;++i) c.tick();
    key(VK_F9);
    c.panel=Panel::Pause;
    const auto resumed=archive::encode(c.battle,c.charts.active);
    archive::open(c);
    key(VK_TAB);
    check(b.film && b.files.size()==1 && b.files[0].valid && b.files[0].seconds==1,
          "preview replay and duration");
    key(VK_RETURN);
    check(c.archive.playing && !c.battle.ticks,"play selected replay");
    key(VK_ESCAPE);
    check(c.panel==Panel::Pause && archive::encode(c.battle,c.charts.active)==resumed,
          "replay restores the paused battle");
    archive::open(c);
    if(b.files[b.index].file!=named) key(VK_DOWN);
    check(b.files[b.index].file==named,"selected named save");
    click(767,620);
    check(b.dialog==Dialog::ConfirmDelete && fs::exists(named),"delete requires confirmation");
    click(404,400);
    check(fs::exists(named) && b.dialog==Dialog::None,"cancel delete");
    click(767,620);
    click(647,396);
    check(!fs::exists(named) && fs::exists(start) && b.files.size()==1,"delete just the selected file");
    key(VK_ESCAPE);
    check(c.panel==Panel::Pause,"back to pause");
    c.startMission(2);
    check(fs::exists(automatic/"op-2-start.tcsave") && fs::exists(start),"next mission retains first checkpoint");
    c.staging=false;
    constexpr int period=5*60*tickRate;
    c.battle.ticks=period;
    c.networked=true;
    archive::autosave(c);
    c.networked=false;
    c.archive.playing=true;
    archive::autosave(c);
    c.archive.playing=false;
    check(!fs::exists(automatic/"op-2-1.tcsave"),"no autosave in network matches or replays");
    for(int i=1;i<=4;++i) {
        c.battle.ticks=i*period;
        archive::autosave(c);
    }
    check(std::distance(fs::directory_iterator(automatic),fs::directory_iterator{})==5,
          "mission autosaves rotate independently of initial checkpoints");
    c.battle.ticks=0;
    key(VK_F8);
    check(c.battle.ticks==4*period,"quick load selects newest automatic checkpoint");
    for(int i=0;i<3;++i) key(VK_F7);
    c.goHome(false);
    archive::open(c);
    check(c.panel==Panel::Archive && b.files.size()==8 && b.index==0,"library from main menu");
    key(VK_RIGHT);
    check(b.index==6 && b.files[6].valid,"next page");
    key(VK_LEFT);
    check(b.index==0,"previous page");
    key(VK_ESCAPE);
    check(c.panel==Panel::Main,"return to main menu");
    check(c.archive.savedMatch && !c.canContinue,"disk continuation offered on fresh menu");
    c.battle.ticks=0;
    archive::continueLatest(c);
    check(c.battle.ticks==4*period && !c.mainBackground,"restore latest save from title");
}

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
    if(compact) c.finishSession();
    else c.key(VK_F9,false,false);
    check(!c.archive.recording && c.notice=="Replay saved","finalize replay on stop or exit");
    const auto recorded=archive::encode(c.battle,c.charts.active);
    c.tick();
    const auto resume=archive::encode(c.battle,c.charts.active);
    c.key(VK_F11,false,false);
    check(c.archive.playing && c.battle.ticks==10,"enter replay");
    c.loseFocus();
    c.loseFocus();
    check(c.archive.paused && c.playing() && c.panel==Panel::None,"focus loss uses the replay pause");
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
    reportHistory();
    deploymentHistory();
    paidOrders();
    yard();
    authoredObjects();
    customMapIdentity();
    portableUpgrade();
    archiveBrowser();
    controls(0);
    controls(2);
    std::puts("Snapshots, quick saves and replay checks passed.");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"Archive failure: %s\n",e.what());
    return 1;
}
