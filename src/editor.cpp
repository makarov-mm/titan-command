#include "keys.hpp"
#include "edition.hpp"
#include "layout_ui.hpp"
#include "map_roster.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
namespace fs=std::filesystem;
namespace {
enum Tool { Starts, Drills, Ore, Grade, Lots };
constexpr const char* labels[]={"Starting positions","Drills","Minerals","Rich minerals","City blocks"};
enum Control { NameBox, Layer2, Layer8, ToolBase, Undo=ToolBase+5, Redo, Field, SaveMap, SaveCopy, Test, Check, Sky, Light, Leave };
constexpr float span=660.f;
constexpr Rect chart{30,56,span,span};
Rect control(int id) {
    switch(id) {
        case NameBox: return {734,93,522,48};
        case Layer2: return {734,166,253,45};
        case Layer8: return {997,166,259,45};
        case Undo: return {734,550,254,40};
        case Redo: return {998,550,258,40};
        case Field: return {734,495,254,43};
        case Test: return {998,495,258,43};
        case Sky: return {918,49,194,36};
        case Light: return {1120,49,136,36};
        case SaveMap: return {734,606,254,51};
        case SaveCopy: return {998,606,258,51};
        case Check: return {734,669,254,47};
        case Leave: return {998,669,258,47};
        default: return {734,232+(id-ToolBase)*48.f,522,42};
    }
}
Vec2 boardOrigin(const Client& c) { return {c.camera.width/c.scale()/2-644,c.camera.height/c.scale()/2-374}; }
Vec3 unproject(Vec2 p,const SectorMap& map) {
    const float width=2*sectorLimit(map.compact);
    return {((p.x-chart.x)/span-.5f)*width,0,((p.y-chart.y)/span-.5f)*width};
}
int plot(const SectorMap& map,Vec3 p) {
    const auto& lots=coverFor(map.arena);
    for(int i=0;i<citySiteCount;++i) {
        const auto& b=lots[i];
        const int north=b.kind==CoverKind::SouthApproach?i-1:i;
        if(!map.editableLot(north) || std::abs(p.x-b.center.x)>b.half.x+5 ||
            std::abs(p.z-b.center.z)>b.half.z+5) continue;
        return north;
    }
    return -1;
}
std::span<Vec3> markers(Client::Cartography& e) {
    if(e.mode==Starts) return e.draft.starts;
    if(e.mode==Drills) return e.draft.drills;
    return std::span<Vec3>{e.draft.ore[e.layer]}.first(e.draft.deposits());
}
void moveMarker(SectorMap& map,const Client::Cartography& e,Vec3 p) {
    if(e.mode==Starts) map.starts[e.selected]=p;
    else if(e.mode==Drills) map.drills[e.selected]=p;
    else map.ore[e.layer][e.selected]=p;
}
int nearest(Client::Cartography& e,Vec3 p) {
    const auto sites=markers(e);
    int found=-1;
    float best=27*sectorLimit(e.draft.compact)/kLimit;
    for(int i=0;i<int(sites.size());++i) {
        if(e.mode==Starts && !e.draft.hasPad(i)) continue;
        const float d=length(Vec2{sites[i].x-p.x,sites[i].z-p.z});
        if(d<best) {best=d;found=i;}
    }
    return found;
}
}

void Client::Cartography::choose(Arena a,int compact) {
    // Network sessions and missions identify a layout by its built-in ID.
    // Modified files with a familiar filename are local skirmishes instead.
    chosenFile.clear();
    choice=stockMap(a,compact);
}

void Client::Cartography::scan() {
    library.clear();
    auto collect=[&](const fs::path& folder,bool installed) {
        if(folder.empty()) return;
        const auto first=library.size();
        std::error_code ec;
        fs::directory_iterator it(folder,ec);
        for(int n=0;!ec && it!=fs::directory_iterator{} && n<2048 && library.size()-first<256;it.increment(ec),++n) {
            const auto& file=*it;
            std::error_code err;
            if(file.path().extension()!=".tcmap" || !fs::is_regular_file(file.symlink_status(err))) continue;
            auto map=SectorMap::read(file.path());
            if(!map || !Hud::supports(map->name)) continue;
            const bool stock=installed && file.path().filename()==stockFilename(*map) &&
                             *map==stockMap(map->arena,map->compact);
            library.push_back({std::move(*map),stock?fs::path{}:file.path()});
        }
        // Keep the original eight cards on page one. Additional stock maps
        // follow by filename, including variants of the same landscape.
        std::sort(library.begin()+first,library.end(),[](const Entry& a,const Entry& b) {
            if(a.path.empty() && b.path.empty()) {
                return stockIndex(a.data.arena,a.data.compact)<stockIndex(b.data.arena,b.data.compact);
            }
            return a.path<b.path;
        });
    };
    if constexpr(!demoEdition) {
        collect(templates,true);
        if(user!=templates) collect(user,false);
    }
    // The demo always uses the built-in layouts. The same list lets a
    // full installation with no readable map files keep playing.
    if(library.empty()) {
        for(int i=0;i<int(Arena::Industrial);++i) library.push_back({stockMap(Arena(i)),{}});
        for(int cap:{2,4}) library.push_back({stockMap(compactArena(cap),cap),{}});
        for(int i=int(Arena::Industrial);i<arenaCount;++i) library.push_back({stockMap(Arena(i)),{}});
    }
    // A checkpoint carries the map itself, never a path from another computer.
    // Prefer a known file when the user has several identical copies.
    auto match=library.end();
    if(!chosenFile.empty()) match=std::find_if(library.begin(),library.end(),[&](const Entry& e){
        return e.path==chosenFile;
    });
    if(match==library.end()) match=std::find_if(library.begin(),library.end(),[&](const Entry& e){
        return e.data==choice;
    });
    select(match==library.end()?0:int(match-library.begin()));
}

void Client::Cartography::select(int index) {
    if(index<0 || index>=int(library.size())) return;
    newLandscape=true;
    inspection.reset();
    current=index;
    swapPlayer=-1;
    choice=library[index].data;
    chosenFile=library[index].path;
}

namespace {
Vec3 landmark(const SectorMap& map,const Skirmish& rules,bool custom) {
    // Prefer a visible edit on a variant, even if it shares a stock biome.
    if(!map.terrain.empty()) return map.terrain.back().pos();
    for(auto it=map.pieces.rbegin();it!=map.pieces.rend();++it)
        for(int p=0;p<rules.players;++p)
            if(rules.startIndex(p)==it->pad) return it->pos;
    for(int i=0;i<citySiteCount;++i)
        if(map.altered[i]) return coverFor(map.arena)[i].center;
    if(custom) {
        const auto stock=stockMap(map.arena,map.compact);
        for(int i=0;i<drillCount;++i)
            if(map.drills[i]!=stock.drills[i]) return map.drills[i];
        const auto layer=rules.oreLayer();
        for(int i=0;i<map.deposits();++i)
            if(map.ore[layer][i]!=stock.ore[layer][i] || map.rich[layer][i]!=stock.rich[layer][i])
                return map.ore[layer][i];
        for(int p=0;p<rules.players;++p) {
            const auto pad=rules.startIndex(p);
            if(map.starts[pad]!=stock.starts[pad]) return map.starts[pad];
        }
    }
    if(map.compact==2) return {-147,0,66};
    if(map.compact==4) return {137,0,-40};
    // Ground coordinates, in Arena order. Leave headroom for tall landmarks.
    constexpr Vec3 sites[]={
        {217,0,69},{-100,0,198},{189,0,4},{182,0,13},{-191,0,47},{-207,0,-8},
        {-239,0,383},{262,0,332},{191,0,347},{-192,0,262},{414,0,92},{113,0,272},
        {238,0,338},{20,0,91},{-198,0,351},{445,0,-410},{-323,0,122}
    };
    static_assert(std::size(sites)==titan::arenaCount);
    return sites[int(map.arena)];
}
}

void Client::Cartography::prepareLandscape(const Skirmish& setup,Rect window,float clock) {
    if(!landscape) {
        landscape=std::make_unique<Battle>();
        newLandscape=true;
    }
    auto& scene=*landscape;
    auto& rules=scene.settings;
    if(newLandscape || rules.players!=setup.players || rules.positions!=setup.positions ||
       rules.doctrine!=setup.doctrine) {
        // The lobby may temporarily have only one team. That must not cause
        // Battle::reset to fall back to a two-player, full-size stock layout.
        auto preview=setup;
        preview.alliance=Skirmish{}.alliance;
        scene.reset(choice.arena,preview,&choice);
        scene.autoplay.fill(false);
        scene.sight.clear();
        scene.knownOre.clear();
        for(auto& u:scene.units) if(u.role==Role::Submarine) u.revealedUntil=1;
        overview=landmark(choice,setup,!chosenFile.empty());
        newLandscape=false;
    }
    rules.colors=setup.colors;
    rules.night=scene.night=setup.night;
    rules.weatherMode=setup.weatherMode;
    scene.weather=weatherAt(choice.arena,0,setup.weatherMode);
    scene.time=clock;
    survey=Camera::landscape(onGround(scene.ground(),inspection.value_or(overview)),window.w,window.h,
                             sectorLimit(choice.compact));
}

void Client::Cartography::cycle(int direction) {
    const int total=int(library.size());
    if(total) select((current+direction+total)%total);
}

bool Client::Cartography::save(bool copy) {
    if(demoEdition || user.empty() || !draft.valid() || !Hud::supports(draft.name)) return false;
    std::error_code ec;
    fs::create_directories(user,ec);
    if(ec) return false;
    fs::path file=chosenFile;
    if(copy || !writable()) {
        if(std::count_if(library.begin(),library.end(),[&](const Entry& e){
            return !e.path.empty() && e.path.parent_path()==user;
        })>=256) return false;
        // The user-facing title is never interpreted as a filesystem path.
        for(int i=1;i<=2048;++i) {
            file=user/("sector-"+std::to_string(i)+".tcmap");
            if(!fs::exists(file,ec) && !ec) break;
            if(ec || i==2048) return false;
        }
    }
    if(file.parent_path()!=user || file.extension()!=".tcmap") return false;
    auto tmp=file;
    tmp+="."+std::to_string(processId())+".tmp";
    if(fs::exists(tmp,ec) || ec) return false;
    if(draft.save(tmp)) {
        fs::rename(tmp,file,ec);
        if(!ec) {
            choice=draft;
            chosenFile=file;
            scan();
            return true;
        }
    }
    fs::remove(tmp,ec);
    return false;
}
Skirmish Client::Cartography::rules(const Skirmish& setup) const {
    if(draft.compact || layer==setup.oreLayer()) return setup;
    auto preview=preset(layer?std::max(3,setup.players):2);
    preview.colors=setup.colors;
    preview.doctrine=setup.doctrine;
    preview.tactic=setup.tactic;
    preview.difficulty=setup.difficulty;
    preview.night=setup.night;
    preview.weatherMode=setup.weatherMode;
    preview.victory=setup.victory;
    return preview;
}

void Client::Cartography::remember() {
    isolated.reset();
    if(history.size()==64) history.pop_front();
    history.push_back(draft);
    redo.clear();
}
void Client::Cartography::restore(bool forward) {
    auto& from=forward?redo:history;
    if(from.empty()) return;
    isolated.reset();
    auto title=draft.name;
    (forward?history:redo).push_back(std::move(draft));
    draft=std::move(from.back());
    from.pop_back();
    draft.name=std::move(title);
    selected=-1;
    message=nullptr;
}
bool Client::Cartography::edit(Vec3 point) {
    message=nullptr;
    auto next=draft;
    if(mode==Lots) {
        const int lot=plot(draft,point);
        if(lot<0) return false;
        next.altered.flip(lot);
    } else {
        const int pick=nearest(*this,point);
        if(mode==Grade) {
            if(pick<0) return false;
            next.rich[layer][pick]=!next.rich[layer][pick];
        } else if(selected<0) {
            selected=pick;
            return pick>=0;
        } else {
            point.y=0;
            moveMarker(next,*this,snapBuild(Structure::Silo,point));
        }
    }
    // Permit map edits while the title field is empty.
    const auto title=next.name;
    next.name="draft";
    if(!next.valid()) return false;
    next.name=title;
    remember();
    draft=std::move(next);
    selected=-1;
    return true;
}
void Client::applyMapChoice() {
    arenaChoice=charts.choice.arena;
    const int cap=charts.choice.compact;
    if(setup.compact==cap) return;
    setup.compact=cap;
    setup.positions=Skirmish{}.positions;
    if(cap) {
        const auto defaults=preset(cap,cap/2);
        setup.players=cap;
        setup.alliance=defaults.alliance;
    }
    resetNetworkSlots();
}
void Client::restart(bool demo) {
    if(training()) { startTraining(); return; }
    charts.chosenFile=charts.activeFile;
    reset(battle.arena,demo,battle.rematch(),&charts.active);
    if(!demo && battle.settings.mission) tc::archive::autosave(*this,true);
}
std::string_view Client::mapTitle() const {
    const auto& map=charts.active;
    if(!charts.activeFile.empty()) return map.name;
    if(map.compact) {
        static const auto duelName=stockMap(compactArena(2),2).name;
        static const auto squadName=stockMap(compactArena(4),4).name;
        return map.name==(map.compact==2?duelName:squadName)?t(map.name):std::string_view(map.name);
    }
    return map.name==titan::arenaCodes[int(battle.arena)]?t(maps[int(battle.arena)]):std::string_view(map.name);
}
void Client::openEditor() {
    if(demoEdition) return;
    auto& e=charts;
    e.draft=e.choice;
    if(e.chosenFile.empty()) e.draft.name=std::string(e.choice.compact?t(e.choice.name):t(maps[int(e.draft.arena)]))+" II";
    e.layer=setup.oreLayer();
    e.history.clear(); e.redo.clear(); e.message=nullptr; e.discard=false;
    e.owner=e.paletteMode=e.brush=0;
    e.isolated.reset();
    e.mode=Starts; e.selected=-1;
    panel=Panel::Editor;
    typing=replaceName=false;
    cancelDrag();
}
void Client::EditorSession::exchange(Client& c) {
    using std::swap;
    swap(game,c.battle); swap(maps,c.charts); swap(setup,c.setup);
    swap(archive,c.archive); swap(exhibition,c.exhibition);
    swap(selected,c.selected); swap(groups,c.groups); swap(tab,c.tab);
    swap(selectedBuilding,c.selectedBuilding); swap(formation,c.formationMode);
    swap(trails,c.trails); swap(origins,c.trailOrigins);
    swap(menuTrails,c.menuTrails); swap(menuOrigins,c.menuOrigins);
    swap(previous,c.previous); swap(arena,c.arenaChoice); swap(slots,c.networkSlots);
    swap(title,c.mainBackground); swap(resume,c.canContinue); swap(staging,c.staging);
    swap(hideUI,c.hideUI); swap(speed,c.gameSpeed); swap(page,c.page);
    swap(seat,c.reportSeat); swap(cam,c.camera);
}

void Client::returnToEditor() {
    if(!editorTest) return;
    cancelDrag();
    const auto width=camera.width,height=camera.height;
    editorTest->exchange(*this);
    editorTest.reset();
    panel=Panel::Editor;
    camera.resize(width,height);
    loadWorld(inField()?charts.field->ground():mainBackground?titan::Ground{battle.arena}:battle.ground());
    typing=replaceName=attackMode=false;
    markerAge=2; noticeTime=0;
    tool=None; placing=Structure::Count;
    refitting=refitPad=lastUnit=-1;
    berths.clear(); nextBerthCheck=0;
    radio={}; audio.clearRadio(); audio.menu(mainBackground);
}

void Client::previewEditor(bool launch) {
    if(demoEdition || panel!=Panel::Editor || networked || archive.playing || editorTest) return;
    auto& e=charts;
    cancelDrag();
    typing=replaceName=e.discard=false;
    e.selected=-1;
    e.message=nullptr;
    auto map=e.draft;
    if(map.name.empty()) map.name="Preview";
    auto rules=e.rules(setup);
    rules.mission=0;
    if(!map.valid() || !rules.valid()) {
        e.message="Invalid position";
        audio.play(Cue::Invalid);
        return;
    }
    if(!launch) {
        auto check=std::make_unique<Battle>();
        check->reset(map.arena,rules,&map);
        // Probe the protected opening formation in front of each HQ.
        // Dormant pads and their starting structures are absent in play.
        const auto gate=[&](int player) {
            const auto start=check->startingPoint(player);
            return start+Vec3{0,0,start.z<0?30.f:-30.f};
        };
        unsigned isolated=0;
        for(int i=1;i<rules.players;++i)
            if(!check->landConnected(gate(0),gate(i))) isolated|=1u<<i;
        e.isolated=isolated;
        audio.play(isolated?Cue::Invalid:Cue::Select);
        return;
    }
    // Keep the entire unsaved draft, field camera and live battle in memory.
    // The test gets its own match, empty archive session and no map file.
    editorTest=std::make_unique<EditorSession>();
    editorTest->cam=camera;
    editorTest->exchange(*this);
    reset(map.arena,false,rules,&map);
    staging=false;
}

std::string Client::routeReport() const {
    if(!charts.isolated) return {};
    if(!*charts.isolated) return std::string(t("All starts connected by land"));
    std::string text(t("No land route from player 1 to"));
    for(int i=1;i<maxPlayers;++i)
        if(*charts.isolated&(1u<<i)) text+=" "+std::to_string(i+1);
    return text;
}

void Client::editorSky(bool night) {
    if(night) setup.night=!setup.night;
    else setup.weatherMode=WeatherMode((int(setup.weatherMode)+1)%int(WeatherMode::Count));
    if(inField()) rebuildField();
}

static void saveEditor(Client& c,bool copy) {
    if(!c.charts.save(copy)) {
        c.charts.message="Cannot save map";
        c.audio.play(Cue::Invalid);
        return;
    }
    c.closeField();
    c.arenaChoice=c.charts.choice.arena;
    c.panel=Panel::Maps;
    c.audio.play(Cue::Select);
}
void Client::editorKey(int k,bool ctrl) {
    if(k==VK_F5 || k==VK_F8) {previewEditor(k==VK_F5);return;}
    auto& e=charts;
    if(inField()) {
        cancelDrag();
        if(k==VK_ESCAPE && e.selected>=0) {e.selected=-1;return;}
        if(ctrl && (k=='Z' || k=='Y')) {e.restore(k=='Y');rebuildField();}
        else if(k=='Q' || k=='E') e.view.turn=(e.view.turn+(k=='E'?1:3))%4;
        else if(k==VK_ESCAPE || k==VK_TAB) closeField();
        else if(ctrl && k=='S') saveEditor(*this,!e.writable());
        else if(k>='1' && k<'1'+e.draft.capacity()) e.owner=k-'1';
        return;
    }
    if(ctrl && k=='S') typing=false;
    if(typing) {
        if(k==VK_ESCAPE || k==VK_RETURN) typing=false;
        if(k==VK_BACK) {
            auto& name=e.draft.name;
            if(replaceName) name.clear();
            else if(!name.empty()) {
                size_t at=name.size()-1;
                while(at && (static_cast<unsigned char>(name[at])&0xc0)==0x80) --at;
                name.resize(at);
            }
            replaceName=false;
        }
        return;
    }
    int id=-1;
    if(k==VK_ESCAPE && e.selected>=0) {e.selected=-1;e.message=nullptr;return;}
    if(k==VK_ESCAPE) id=Leave;
    else if(ctrl && k=='Z') id=Undo;
    else if(ctrl && k=='Y') id=Redo;
    else if(k=='6' || k==VK_TAB) id=Field;
    else if(ctrl && k=='S') id=e.writable()?SaveMap:SaveCopy;
    else if(k>='1' && k<='5') id=ToolBase+(k-'1');
    else if(k=='M') audio.mute(muted=!muted);
    if(id>=0) {
        auto r=control(id);
        editorClick(boardOrigin(*this)+Vec2{r.x+1,r.y+1},false);
    }
}
void Client::editorClick(Vec2 p,bool right) {
    auto& e=charts;
    if(inField()) {fieldClick(p,right);return;}
    p=p-boardOrigin(*this);
    typing=false;
    e.message=nullptr;
    const bool confirm=e.discard;
    e.discard=false;
    if(right) {e.selected=-1;return;}
    if(chart.contains(p)) {
        const bool ok=e.edit(unproject(p,e.draft));
        if(!ok) e.message="Invalid position";
        audio.play(ok?Cue::Select:Cue::Invalid);
        return;
    }
    for(int i=NameBox;i<=Leave;++i) {
        if(!control(i).contains(p)) continue;
        e.selected=-1;
        switch(i) {
        case Test:case Check:previewEditor(i==Test);return;
        case Sky:case Light:editorSky(i==Light);break;
        case NameBox:typing=replaceName=true;break;
        case Layer2:case Layer8:if(e.draft.compact) return; e.layer=i-Layer2;e.isolated.reset();break;
        case Leave:
            if(!confirm && (!e.history.empty() || e.draft.name!=(e.chosenFile.empty()?
                std::string(e.choice.compact?t(e.choice.name):t(maps[int(e.draft.arena)]))+" II":e.choice.name))) e.discard=true;
            else panel=Panel::Maps;
            break;
        case Undo:case Redo:e.restore(i==Redo);break;
        case Field:openField();break;
        case SaveMap:case SaveCopy:
            if(i==SaveMap && !e.writable()) return;
            saveEditor(*this,i==SaveCopy);
            return;
        default:e.mode=i-ToolBase;break;
        }
        audio.play(Cue::Select);
        return;
    }
}
void Client::drawEditor() {
    auto& e=charts;
    const auto& m=e.draft;
    const Vec2 offset=boardOrigin(*this);
    const float s=scale();
    const auto mouse=cursor/s-offset;
    const Ink border=rgb(0x415159),light=rgb(0xb1bfc0),dark=rgb(0x090f10);
    auto xy=[&](Vec2 v){return (v+offset)*s;};
    auto px=[&](Rect r){return Rect{(r.x+offset.x)*s,(r.y+offset.y)*s,r.w*s,r.h*s};};
    auto fit=[&](Rect r,float size,std::string_view text,Ink color,float align=.5f) {
        const auto w=hud.measure(size,text,true);
        if(w>r.w) size*=r.w/w;
        hud.text((offset.x+r.x+r.w*align)*s,(offset.y+r.y+(r.h-size)*.5f)*s,size*s,text,color,align);
    };
    auto button=[&](int id,std::string_view title,bool hot=false) {
        auto r=control(id);
        const bool over=r.contains(mouse);
        const bool locked=(id==Undo && e.history.empty()) || (id==Redo && e.redo.empty());
        hud.control(px(r),locked?chrome::disabled:hot?chrome::primary(over):chrome::button(over));
        fit({r.x+10,r.y,r.w-20,r.h},19,title,locked?chrome::muted:hot?dark:white);
    };
    hud.rect({0,0,camera.width,camera.height},rgb(0x080c0f,199));
    hud.panel(px({0,0,1288,748}));
    hud.outline(px({0,0,1288,748}),border,s);
    hud.rect(px({710,0,1,748}),border);
    fit({30,7,450,44},22,std::string("TC  /  ")+std::string(t(maps[int(m.arena)])),ice,0);
    const auto point=unproject(mouse,m);
    const auto extent=sectorLimit(m.compact);
    const auto scaleMap=span/(2*extent);
    const auto project=[&](Vec3 p) {
        return Vec2{chart.x+span*.5f+p.x*scaleMap,chart.y+span*.5f+p.z*scaleMap};
    };
    const auto coord=snapBuild(Structure::Silo,point);
    if(chart.contains(mouse)) fit({490,7,200,44},17,"X "+std::to_string(int(coord.x))+"   Z "+std::to_string(int(coord.z)),chrome::hint,1);
    auto uv=Hud::terrainUV(m.arena);
    const float crop=.5f*(1.f-extent/kLimit);
    hud.image(px(chart),{uv.x+crop*uv.w,uv.y+crop*uv.h,uv.w*extent/kLimit,uv.h*extent/kLimit},white);
    hud.terrainMarks(xy(project({})),{s*scaleMap,0},{0,s*scaleMap},extent,m.terrain);
    for(int i=1;i<12;++i) {
        const float gap=span*i/12;
        hud.rect(px({chart.x+gap,chart.y,1,span}),rgb(0xbad1d1,27));
        hud.rect(px({chart.x,chart.y+gap,span,1}),rgb(0xbad1d1,27));
    }
    const auto& lots=coverFor(m.arena);
    int hoverLot=e.mode==Lots && chart.contains(mouse)?plot(m,point):-1;
    for(int i=0;i<citySiteCount;++i) {
        const auto& lot=lots[i];
        if(!m.visibleLot(i)) continue;
        const Vec2 p=project(lot.center);
        const float w=lot.half.x*scaleMap,h=lot.half.z*scaleMap;
        const int north=lot.kind==CoverKind::SouthApproach?i-1:i;
        const Rect r=px({p.x-w,p.y-h,w*2,h*2});
        const bool base=lot.kind==CoverKind::Local;
        const bool bridge=lot.kind==CoverKind::NorthApproach;
        const auto service=m.depot(i);
        const Ink ink=service?serviceInk(service):base?rgb(0x39464b):m.altered[north]?red:north==hoverLot?white:
            bridge || north!=i?rgb(0x70c7a6):e.mode==Lots?ice:rgb(0x768487);
        if(bridge) {
            const auto middle=project(titan::crossing::center(lot));
            const Vec2 arm{titan::crossing::reach*scaleMap,0};
            hud.line(xy(middle-arm),xy(middle+arm),s*2*titan::crossing::halfCut*scaleMap,rgb(0x18272b));
            hud.line(xy(p),xy(project(lots[i+1].center)),s*4,ink);
        }
        hud.rect(r,ink);
        hud.outline(r,dark,s);
        if(service) serviceMarker(hud,xy(p),11*s,service,ink);
    }
    for(int i=0;i<m.deposits();++i) {
        const auto p=xy(project(m.ore[e.layer][i]));
        const Ink ink=m.rich[e.layer][i]?rgb(0xd19cfa):gold;
        hud.circle(p,s*9,dark); hud.circle(p,s*7,ink);
        if(m.rich[e.layer][i]) hud.circle(p,s*3,dark);
    }
    for(int i=0;i<drillCount;++i) {
        auto p=project(m.drills[i]);
        hud.rect(px({p.x-10,p.y-10,20,20}),dark);
        hud.outline(px({p.x-10,p.y-10,20,20}),rgb(0x72e7c2),s*1.6f);
        fit({p.x-10,p.y-10,20,20},14,std::string(1,char('A'+i)),white);
    }
    const auto rules=e.rules(setup);
    for(const auto& item:m.pieces) {
        const auto p=xy(project(item.pos));
        Ink ink=dim;
        for(int j=0;j<rules.players;++j) if(rules.startIndex(j)==item.pad) ink=faction(rules.colors[j]);
        if(item.unit) hud.circle(p,s*3,ink);
        else hud.rect({p.x-s*4,p.y-s*4,s*8,s*8},ink);
    }
    for(int i=0;i<maxPlayers;++i) {
        if(!m.hasPad(i)) continue;
        const auto p=project(m.starts[i]);
        const int count=rules.players;
        int player=-1;
        for(int j=0;j<count;++j) if(rules.startIndex(j)==i) player=j;
        const bool active=player>=0;
        hud.circle(xy(p),s*13,dark);
        hud.circle(xy(p),s*11,active?faction(setup.colors[player]):border);
        if(active && (e.isolated.value_or(0)&(1u<<player))) hud.ring(xy(p),s*17,2*s,red);
        fit({p.x-11,p.y-11,22,22},16,active?std::to_string(player+1):"-",active?dark:white);
    }
    bool invalid=false;
    if(e.mode!=Lots) {
        const int hover=nearest(e,point);
        if(hover>=0) hud.ring(xy(project(markers(e)[hover])),15*s,2*s,white);
        if(e.selected>=0) {
            const auto p=xy(project(markers(e)[e.selected]));
            hud.ring(p,17*s,2*s,chrome::hint);
            if(chart.contains(mouse)) {
                const auto ghost=xy(project(coord));
                auto preview=m;
                preview.name="draft";
                moveMarker(preview,e,coord);
                invalid=!preview.valid();
                const Ink ink=invalid?red:rgb(0x9fe5bc);
                hud.line(p,ghost,1.5f*s,ink); hud.ring(ghost,12*s,2*s,ink);
            }
        }
    }
    hud.outline(px(chart),border,2*s);
    fit({734,10,350,36},26,t("Map editor"),white,0);
    fit({1095,10,161,36},15,"TCMAP  /  0"+std::to_string(m.formatVersion()),dim,1);
    fit({734,59,175,32},16,t("Map name"),ice,0);
    button(Sky,t(weatherNames[int(setup.weatherMode)]));
    button(Light,t(setup.night?"Night":"Daylight"));
    hud.recess(px(control(NameBox)));
    hud.outline(px(control(NameBox)),typing?chrome::hint:border,s);
    fit({750,93,490,48},21,m.name+(typing?"_":""),typing?chrome::hint:white,0);
    if(m.compact) {
        fit(control(Layer2),19,m.compact==2?"1 vs 1":"2 vs 2",white);
        const auto meters=std::to_string(int(2*extent));
        fit(control(Layer8),19,meters+" x "+meters+" m",ice);
    } else {
        button(Layer2,"1 vs 1",e.layer==0);
        button(Layer8,"3 - 8   /   "+std::string(t("Players")),e.layer==1);
    }
    const Ink colors[]={palette[0],rgb(0x72e7c2),gold,rgb(0xd19cfa),ice};
    for(int i=0;i<5;++i) {
        const auto r=control(ToolBase+i);
        const bool hot=e.mode==i;
        const auto ink=colors[i];
        hud.control(px(r),hot?chrome::selected:chrome::button(r.contains(mouse)));
        fit({r.x+9,r.y,40,r.h},16,"0"+std::to_string(i+1),chrome::hint);
        fit({r.x+61,r.y,400,r.h},19,t(labels[i]),hot?white:light,0);
        const auto p=xy({r.x+r.w-26,r.y+r.h*.5f});
        if(i==1 || i==4) hud.rect({p.x-6*s,p.y-6*s,12*s,12*s},ink);
        else {hud.circle(p,7*s,ink);if(i==3) hud.circle(p,3*s,dark);}
    }
    const char* hint=invalid?"Invalid position":e.message?e.message:e.mode==Lots?"Toggle a house or a crossing":e.mode==Grade?
        "Click a deposit to change its grade":e.selected<0?"Select a marker on the map":"Click a new position";
    if(!invalid && !e.message && e.selected<0 && e.isolated)
        fit({734,466,522,25},16,routeReport(),*e.isolated?red:ice,0);
    else fit({734,466,522,25},16,t(hint),invalid || e.message?red:ice,0);
    button(Field,std::string(t("Field editor"))+"    /    Tab");
    button(Test,std::string(t("Test map"))+"    /    F5");
    button(Check,std::string(t("Check routes"))+"    /    F8");
    button(Undo,std::string(t("Undo"))+"    /    "+std::string(t("Ctrl + Z")));
    button(Redo,std::string(t("Redo"))+"    /    "+std::string(t("Ctrl + Y")));
    if(!e.writable()) {
        hud.control(px(control(SaveMap)),chrome::disabled);
        fit(control(SaveMap),16,t("Read only"),dim);
    } else button(SaveMap,t("Save changes"),true);
    button(SaveCopy,t("Save as new"),!e.writable());
    button(Leave,t(e.discard?"Discard changes?":"Back"),e.discard);
}
#include "field_editor.inc"
} // namespace tc
