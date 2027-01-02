#pragma once
#include "client.hpp"
#include "edition.hpp"
#include <span>

namespace tc {
inline constexpr const char* maps[]={"Pier 07","Red Canyon","Polar Station","Jungle Ruins","Wind Cape","Sahara",
    "Industrial Wasteland","Autumn Frontier","Flooded District","Concrete Jungle","Breadbasket","Archipelago",
    "Blossom Pass","Giza Plateau","Timberland","Icebreaker","Pripyat"};
static_assert(std::size(maps)==titan::arenaCount);
inline constexpr const char* weatherNames[]={"Dynamic weather","Clear skies","Rain","Snow"};
static_assert(std::size(weatherNames)==int(WeatherMode::Count));
inline constexpr const char* drives[]={"Wheels","Tracks","Legs","Hover"};
inline constexpr const char* parts[]={"Drive","Hull","Left weapon","Right weapon","Roof weapon"};
inline constexpr int unitColumns=4, plansPerPage=2*unitColumns;
inline constexpr float cardPitch=308.f/unitColumns, portraitSize=cardPitch-6, unitCaption=16.f;
inline constexpr int tabCount=int(Tab::Count);
inline constexpr float catalogTop=395.f;

inline Ink serviceInk(ServiceKind kind) {
    return kind==Hospital?rgb(0x65d4a0):kind==DryDock?rgb(0x71b9dd):rgb(0xcfd4d8);
}
// Use the same symbols in the editor, on the radar and over city blocks.
inline void serviceMarker(Hud& g,Vec2 p,float radius,ServiceKind kind,Ink color) {
    const float k=radius/13.f;
    const Vec2 x{radius,0},y{0,radius};
    g.tri(p-x,p-y,p+x,chrome::panel);
    g.tri(p-x,p+x,p+y,chrome::panel);
    if(kind==Garage) {
        g.wrench(p+Vec2{3,-3}*k,.42f*k,color);
    } else if(kind==DryDock) {
        auto mark=[&](Vec2 a,Vec2 b){g.line(p+a*k,p+b*k,2.1f*k,color);};
        g.circle(p-Vec2{0,6}*k,2.8f*k,color);
        g.circle(p-Vec2{0,6}*k,1.1f*k,chrome::panel);
        mark({0,-4},{0,7});
        mark({-4,-2},{4,-2});
        for(float sign:{-1.f,1.f}) {
            mark({0,7},{sign*5,3});
            mark({sign*5,3},{sign*5,0});
        }
    } else {
        g.rect({p.x-2*k,p.y-7*k,4*k,14*k},color);
        g.rect({p.x-7*k,p.y-2*k,14*k,4*k},color);
    }
}

// A renamed or deleted blueprint can still have paid orders. Keep its old
// card reachable for cancellation until the last matching job leaves.
struct DesignCards {
    const std::vector<Plan>& saved;
    std::vector<Plan> retired;
    int page;
    explicit DesignCards(const Client& c):saved(c.profile.plans) {
        if(!c.refitTarget()) {
            for(const auto& site:c.battle.buildings) if(!site.team) {
                for(const auto& job:site.queue) {
                    if(job.planName.empty()) continue;
                    const auto same=[&](const Plan& p){return p.name==job.planName && p.design==job.design;};
                    if(!std::any_of(saved.begin(),saved.end(),same) && !std::any_of(retired.begin(),retired.end(),same))
                        retired.push_back({job.planName,job.design});
                }
            }
        }
        page=std::min(c.page,std::max(0,size()-1)/plansPerPage);
    }
    int size() const {return int(saved.size()+retired.size());}
    const Plan& operator[](int i) const {
        return i<int(saved.size())?saved[i]:retired[i-saved.size()];
    }
};

inline constexpr int baseCards=int(Structure::Turret);
constexpr Structure cardStructure(Tab tab,int i,Doctrine doctrine) {
    if(tab==Tab::Base && i==baseCards) return factionBuilding(doctrine);
    if(tab==Tab::Defense) {
        const Structure types[]{Structure::Turret,Structure::Cannon,defenseFor(doctrine),Structure::FlameTurret,
                                wallFor(doctrine),fortFor(doctrine),Structure::CounterBattery,Structure::LaserTower};
        return types[i];
    }
    return Structure(i);
}
constexpr Design cardDesign(Role role,Doctrine doctrine) {
    return role==Role::Custom?signature(doctrine):Design{};
}
struct Roster {
    std::array<Role,5> infantry;
    std::array<Role,17> vehicles;
    std::array<Role,4> naval,air;
    constexpr explicit Roster(Doctrine side):
        infantry{Role::Rifleman,heavyInfantry(side),Role::Engineer,Role::Medic,specialistBot(side)},
        vehicles{Role::Tank,Role::Brawler,Role::Flanker,Role::Marksman,Role::FlameTank,Role::Artillery,
                 deployableFor(side),Role::Strider,Role::Harvester,Role::RepairTruck,Role::APC,Role::Minelayer,
                 Role::Crawler,Role::BunkerTruck,Role::Custom,
                 side==Doctrine::Caravan?Role::Tempest:Role::Listener,specialistTank(side)},
        naval{Role::Gunboat,escortFor(side),Role::Submarine,Role::LandingCraft},
        air{aircraftFor(side),Role::Bomber,Role::Dropship,Role::Carrier} {}
};
inline constexpr Roster rosters[]{Roster(Doctrine::Standard),Roster(Doctrine::Union),Roster(Doctrine::Caravan)};
constexpr std::span<const Role> tabRoles(Tab tab,Doctrine d=Doctrine::Standard) {
    const auto& roster=rosters[int(d)];
    switch(tab) {
        case Tab::Infantry: return roster.infantry;
        case Tab::Vehicles: return std::span{roster.vehicles}.first(roster.vehicles.size()-(d==Doctrine::Caravan));
        case Tab::Naval: return roster.naval;
        case Tab::Air: return roster.air;
        default: return {};
    }
}
constexpr Tab productionTab(Structure type) {
    switch(type) {
        case Structure::Barracks: return Tab::Infantry;
        case Structure::Factory: return Tab::Vehicles;
        case Structure::Shipyard: return Tab::Naval;
        case Structure::Helipad: return Tab::Air;
        default: return Tab::Base;
    }
}
constexpr int cardCount(Tab tab,Doctrine d=Doctrine::Standard) {
    switch(tab) {
        case Tab::Base: return baseCards+1;
        case Tab::Defense: return d==Doctrine::Standard?8:7;
        case Tab::Designs: return plansPerPage;
        default: return int(tabRoles(tab,d).size());
    }
}
// Each preset must be available exactly once, independent of Role numbering.
static_assert([] {
    for(auto d:{Doctrine::Standard,Doctrine::Union,Doctrine::Caravan}) {
        std::array<int,int(Role::Custom)+1> seen{};
        for(int i=0;i<tabCount;++i)
            for(Role r:tabRoles(Tab(i),d)) ++seen[int(r)];
        for(int i=0;i<=int(Role::Custom);++i) if(seen[i]!=int(availableTo(d,Role(i)))) return false;
    }
    return true;
}());
inline constexpr const char* difficulties[]={"Easy","Normal","Hard","Very Hard"};
static_assert(std::size(difficulties)==int(Difficulty::Count));
inline constexpr const char* tactics[]={"Balanced tactics","Fortress","Economy","Rush"};
enum OptionRow {
    OptLanguage, OptDisplay, OptGraphics, OptRays,
#ifdef __APPLE__
    OptMSAA,
#endif
    OptMinimum, OptShadows, OptReflections, OptLimit, OptFPS, OptScale, OptAssist,
    OptPan, OptMouse, OptEdge, OptDetail, OptMaster, OptBattle, OptVoices, OptSubtitles, OptInterface, OptAmbience, OptMusic
};
inline constexpr int optionCount=int(OptMusic)+1;
enum FrontAction { FrontBattle=500, FrontWorkshop, FrontSettings, FrontHelp, FrontQuit, FrontCampaign, FrontTraining, FrontArchive, FrontResume,
                  ReturnHome, OpenSettings, OptionsBack, OptionsReset, QualityStart, QualityAccept, QualityCancel,
                  OptionLeft=600, OptionRight=632,
                  OptionKeys=664, BindingFirst=665,
                  ReportTab=520, ReportRow=528, ReportToggle=536,
                  SkillChoice=550, StyleChoice=560, DoctrineChoice=570 };
static_assert(OptionLeft+optionCount<=OptionRight && OptionRight+optionCount<=OptionKeys && BindingFirst+bindingCount<700);
inline constexpr int reportMetrics=8;
static_assert(ReportTab+reportMetrics<=ReportRow && ReportRow+maxPlayers<=ReportToggle);
inline constexpr int frontRows=FrontResume-FrontBattle;
inline constexpr int menuOrder[]={FrontBattle,FrontTraining,FrontCampaign,FrontWorkshop,FrontArchive,
                                  FrontSettings,FrontHelp,FrontQuit,FrontResume};
static_assert(std::size(menuOrder)==frontRows+1);
enum Action { None, Block, Mini, ChooseMap, Help, Pause, Begin, AttackMove, Stop, All, Center,
              Resume, Restart, Exit, Auto, Languages, Workshop, PrevPage, NextPage,
              Name, Save, CopyPlan, DeletePlan, Back, Home, CombatPlan, HarvesterPlan, ShipPlan, AirPlan, FastForward,
              Change=30, DrillGo=40, Category=50, Card=60, Edit=86, Part=94, LanguageChoice=110,
              RepairTool=120, SellTool, PowerTool, SetupGame, StartMatch, CancelMatch, Fewer, More,
              Refit=129, Preset=130, EditorOpen=137, MapLeft, MapRight, TeamChoice=140, Swatch=160,
              NightMode=224, Disembark=225, SiegeMode, MineDrop, DeployHQ, Group=230, SelectedType=240, WorkshopPreset=410, MissionPrev=456, MissionNext, LessonPanel=459, HostGame=460, PeerAddress, JoinGame, FinishOffline, LeaveLink,
              NetworkSetup, LobbyBack, HostLan, BrowseLan, HostDirect, ConnectDirect, LobbyAddress, LobbyPort,
              LanPrev, LanNext, LanRow, SeatPick=480, EightHumans=488, FillClosed, StartWithAI, StartNow, InvitePrev, InviteNext, OpenChat=497, WeatherChoice, LessonSkip, PageBack=448, PageForward, InspectSector, SwapStart=440, InternetTab=700, LocalTab };
inline constexpr bool editionLocked(int action) {
    return demoEdition && (action==FrontCampaign || action==MissionPrev || action==MissionNext ||
        action==EditorOpen || action==NetworkSetup || action==HostGame || action==PeerAddress || action==JoinGame);
}

// Pause actions keep the same slots in local and shared games. Use the
// same permission check for rendering and hit testing.
inline bool pauseEnabled(const Client& c,int id) {
    if(id==Resume) return c.canResume();
    return !c.networked || (id!=Restart && id!=Auto);
}
inline constexpr int lanRows=4;
static_assert(int(LanRow)+lanRows<=SeatPick && SeatPick+maxPlayers<=EightHumans &&
              InviteNext<OpenChat && int(OpenChat)<int(FrontBattle));
inline constexpr const char* formations[]={"1v1","2v2","1v3","Free for all","4v4"};
inline constexpr int formationCount=int(std::size(formations));
static_assert(Preset+formationCount<=EditorOpen && MapRight<TeamChoice);
inline Skirmish formation(int index) {
    switch(index) {
        case 1:return preset(4,2);
        case 2:{
            auto match=preset(4);
            match.alliance[2]=match.alliance[3]=1;
            return match;
        }
        case 3:return preset(4);
        case 4:return preset(8,4);
        default:return preset(2);
    }
}
static_assert(maxPlayers==int(std::size(palette)));
static_assert(FastForward<Change && Category+tabCount<=Card && Edit+plansPerPage<=Part && Part+15<=LanguageChoice && Swatch+maxPlayers*maxPlayers<=Group);
static_assert([] {
    for(int i=0;i<tabCount;++i) if(Card+cardCount(Tab(i))>Edit) return false;
    return true;
}());
inline int partsAvailable(Design d) {return d.platform?5:d.harvester?6:15;}
inline int workshopPresetCount(const Client& c) {
    if(c.draft.design.harvester) return 0;
    return c.mainBackground?3:c.draft.design.platform?0:1;
}
inline Role workshopPresetRole(int platform,Doctrine side) {
    return platform==1?escortFor(side):platform==2?aircraftFor(side):Role::Custom;
}
inline Design workshopPresetDesign(int platform,Doctrine side) {
    return platform?spec(workshopPresetRole(platform,side)).design:signature(side);
}
inline Design changePart(Design d,int k,Doctrine doctrine) {
    if(k==13) d.drive=signature(doctrine).drive;
    else if(k==14) d.roof=signature(doctrine).roof;
    else if(d.platform) {
        if(k<2) d.drive=k;
        else d.left=d.platform==1 && k==3?navalWeapon(doctrine):k-2;
    } else {
        if(k<4) d.drive=k;
        else if(k<6) d.hull=k-4;
        else if(k<8) d.left=k-6;
        else if(k<10) d.right=k-8;
        else d.roof=k-10;
    }
    return d;
}
inline constexpr float driveY=259.f, partPitch=78.f;
struct LayoutUI {
    float w,h,s,side,mid,ws;
    Tab tab;
    Doctrine doctrine;
    bool results,showSetup,platform,combat,paused,showSpeed,showQuality,testing,resume,editingPlan;
    std::array<int,4> orderRow{};
    int groupCount{};
    std::array<int,10> groupOrder{};
    explicit LayoutUI(const Client& c):w(c.camera.width/c.scale()),h(c.camera.height/c.scale()),s(c.scale()),
        side(w-330),mid(side/2),ws(w-493),tab(c.tab),doctrine(c.battle.settings.doctrine[0]),
        showSetup(c.staging && !c.tool && !c.buildingMode() && !c.attackMode),platform(c.draft.design.platform!=0),
        combat(!platform && !c.draft.design.harvester) {
        results=c.panel==Panel::Result;
        paused=c.panel==Panel::Pause || results;
        showSpeed=c.speedAvailable();
        showQuality=c.mainBackground && !c.bindingPage && !c.networked;
        testing=c.quality.running();
        resume=c.canContinue || c.archive.savedMatch;
        editingPlan=c.editing>=0;
        int row=0;
        for(int a:{SiegeMode,Disembark,MineDrop,DeployHQ})
            if(context(c,a)) orderRow[a-Disembark]=row++;
        // 1 through 9, then 0, with no gaps for unassigned groups.
        for(int i=1;i<=10;i++) if(!c.groups[i%10].empty()) groupOrder[i%10]=groupCount++;
    }
    Rect reportPanel() const { return {w/2-636,h/2-270,854,540}; }
    Rect reportPlot() const { return {reportPanel().x+76,h/2-102,560,270}; }
    Rect sectorBox() const {return {w/2-617,h/2-256,592,234};}
    Rect landscapeBox() const {return {w/2-333,h/2+15,308,222};}
    RadarProjection sectorProjection(const Client& c) const {
        Camera view;
        view.turn=1;
        view.mapLimit=sectorLimit(c.charts.choice.compact);
        return RadarProjection(view,sectorBox());
    }
    Vec2 startMarker(const Client& c,int player) const {
        return sectorProjection(c).project(c.charts.choice.starts[c.setup.startIndex(player)]);
    }
    Rect px(Rect r) const { return {r.x*s,r.y*s,r.w*s,r.h*s}; }
    void drawPadlock(Hud& hud,Vec2 p,Ink ink,Ink cutout=chrome::well) const {
        hud.ring((p+Vec2{0,-2})*s,3.8f*s,1.8f*s,ink);
        hud.rect(px({p.x-5.5f,p.y-1,11,7}),ink);
        hud.rect(px({p.x-1,p.y,2,4}),cutout);
    }
    const Unit* context(const Client& c,int a) const {
        if(c.battle.autoplay[0] || c.battle.defeated[0]) return nullptr;
        if(a==Disembark && c.selected.empty() && c.battle.shelterOwner(c.selectedBuilding)==0) {
            const auto group=c.battle.garrisons.find(c.selectedBuilding);
            if(group!=c.battle.garrisons.end()) return &group->second.front();
        }
        for(int id:c.selected) if(const auto* u=c.battle.find(id);u && !u->team) {
            if(a==MineDrop && u->role==Role::Minelayer) return u;
            if(a==DeployHQ && deploymentType(u->role)!=Structure::Count) return u;
            if(a==SiegeMode && canEntrench(*u)) return u;
            if(a==Disembark && transportCapacity(u->role) && passengerCount(*u)) return u;
        }
        return nullptr;
    }
    float menuLeft() const {return std::clamp(w*.083f,80.f,240.f);}
    float menuTop() const {return std::max(193.f,(h-(frontRows+int(resume))*60.f)*.5f+63.f);}
    Rect box(int a) const {
        if(results) {
            const auto bar=reportPanel();
            if(a==ReportToggle) return {bar.x+671,bar.y+14,161,39};
            if(a>=ReportTab && a<ReportTab+reportMetrics)
                return {bar.x+21+102.f*(a-ReportTab),bar.y+68,98,42};
            if(a>=ReportRow && a<ReportRow+maxPlayers)
                return {bar.x+658,bar.y+153+40.f*(a-ReportRow),175,37};
            const float left=w/2+254;
            if(a==FrontArchive) return {left,h/2+15,362,45};
            if(a==Resume || a==Restart || a==Auto || a==Exit || a==ReturnHome || a==OpenSettings) {
                const int row=a==Resume || a==Restart?0:a==Auto || a==Exit?1:2;
                const bool right=a==Restart || a==Exit || a==OpenSettings;
                return {left+(right?187.f:0.f),h/2+83+59.f*row,175,44};
            }
        }
        if(a>=LanRow && a<LanRow+lanRows) return {w/2-78,h/2-178+(a-LanRow)*77.f,606,70};
        if(a>=SeatPick && a<SeatPick+maxPlayers)
            return {w/2-541+(a-SeatPick)%4*105.f,h/2-3+(a-SeatPick)/4*58.f,99,52};
        if(a==FrontArchive && paused) return {w/2-214,h/2+15,428,45};
        if(a>=FrontBattle && a<=FrontResume) {
            const int pos=int(std::find(std::begin(menuOrder),std::end(menuOrder),a)-std::begin(menuOrder));
            const int row=a==FrontResume?0:pos+int(resume);
            return {menuLeft(),menuTop()+60.f*row,252,54};
        }
        if(a==MissionPrev || a==MissionNext) return {mid+(a==MissionPrev?-365.f:315.f),h-246,50,48};
        if(a==LessonPanel) return {16,80,std::min(560.f,mid*2-32),76};
        if(a==LessonSkip) return {box(LessonPanel).w-78,85,84,28};
        if(a>=DoctrineChoice && a<DoctrineChoice+maxPlayers)
            return {w/2+11,h/2-151+(a-DoctrineChoice)*49.f,92,38};
        if(a==ReturnHome || a==OpenSettings) return {w/2+(a==ReturnHome?-214.f:9.f),h/2+201,205,44};
        if(a==QualityCancel && testing) return {w/2+170,30,166,43};
        if(a==QualityAccept || a==QualityCancel)
            return {w/2+(a==QualityAccept?20.f:-325.f),h/2+163,305,46};
        if(a==OptionsBack || a==OptionsReset || a==OptionKeys || a==QualityStart) {
            if(showQuality) {
                const int idx=a==OptionsReset?0:a==OptionKeys?1:a==QualityStart?2:3;
                return {w/2-514+260*float(idx),h/2+299,248,46};
            }
            return {w/2+(a==OptionsBack?288.f:a==OptionsReset?-514.f:-145.f),h/2+299,a==OptionKeys?290.f:226.f,46};
        }
        if(a>=BindingFirst && a<BindingFirst+bindingCount) {
            const int i=a-BindingFirst;
            return {w/2+(i<11?-514.f:22.f),h/2-233+47.f*(i%11),492,42};
        }
        if((a>=OptionLeft && a<OptionLeft+optionCount) || (a>=OptionRight && a<OptionRight+optionCount)) {
            const bool next=a>=OptionRight;
            const int row=a-(next?OptionRight:OptionLeft);
            const float top=h/2-233;
            if(row>=OptPan) return {w/2+(next?473.f:238.f),top+47*(row-OptPan),41,42};
            return {w/2+(next?-63.f:-298.f),top+43*row,41,42};
        }
        if(a>=SkillChoice && a<SkillChoice+maxPlayers)
            return {w/2+198,h/2-151+(a-SkillChoice)*49.f,98,38};
        if(a>=StyleChoice && a<StyleChoice+maxPlayers)
            return {w/2+302,h/2-151+(a-StyleChoice)*49.f,113,38};
        switch(a) {
            case MineDrop:case DeployHQ:case Disembark:case SiegeMode:
                return {side-198,h-116.f-orderRow[a-Disembark]*44.f,180,39};
            case Home:return {side+13,11,166,35};
            case Mini:return {side+14,52,302,179};
            case ChooseMap:return {16,16,254,48};
            case Languages:return {side-171-(showSpeed?72.f:0.f),16,52,44};
            case Help:return {side-113-(showSpeed?72.f:0.f),16,45,44};
            case FastForward:return {side-134,16,66,44};
            case Pause:return {side-62,16,45,44};
            case Begin:return {mid-(showSetup?276:174),h-158,348,39.f};
            case SetupGame:return {mid+82,h-158,194,39.f};
            case StartMatch:return {w/2+429,h/2+268,188,54};
            case CancelMatch:return {w/2+85,h/2+268,138,54};
            case NetworkSetup:return {w/2+233,h/2+268,186,54};
            case LocalTab:return {w/2-89,h/2-327,192,43};
            case InternetTab:return {w/2+111,h/2-327,192,43};
            case LobbyBack:return {w/2+326,h/2-327,202,43};
            case EightHumans:return {w/2-541,h/2+121,200,40};
            case FillClosed:return {w/2-333,h/2+121,206,40};
            case InvitePrev:return {w/2-260,h/2-184,40,44};
            case InviteNext:return {w/2+220,h/2-184,40,44};
            case StartWithAI:return {w/2-260,h/2+57,184,49};
            case StartNow:return {w/2-69,h/2+57,110,49};
            case HostLan:return {w/2-541,h/2+181,200,51};
            case HostDirect:return {w/2-333,h/2+181,206,51};
            case BrowseLan:return {w/2+316,h/2-249,212,48};
            case LanPrev:return {w/2+193,h/2-244,38,38};
            case LanNext:return {w/2+263,h/2-244,38,38};
            case LobbyAddress:return {w/2-78,h/2+182,279,50};
            case LobbyPort:return {w/2+211,h/2+182,103,50};
            case ConnectDirect:return {w/2+325,h/2+182,203,50};
            case EditorOpen:return {w/2-193,h/2-322,168,50};
            case WeatherChoice:return {w/2+5,h/2-325,188,41};
            case NightMode:return {w/2+203,h/2-325,140,41};
            case PageBack: return {w/2-617,h/2-19,48,30};
            case PageForward: return {w/2-73,h/2-19,48,30};
            case HostGame:return {w/2+21,h/2+64,145,48};
            case PeerAddress:return {w/2+184,h/2+64,252,48};
            case JoinGame:return {w/2+454,h/2+64,147,48};
            case FinishOffline:return {w/2-260,h/2+57,296,49};
            case LeaveLink:return {w/2+48,h/2+57,212,49};
            case MapLeft:return {w/2-617,h/2-322,43,50};
            case MapRight:return {w/2-247,h/2-322,43,50};
            case Fewer:return {w/2+471,h/2-325,44,41};
            case More:return {w/2+573,h/2-325,44,41};
            case RepairTool: case SellTool: case PowerTool:return {side+12+(a-RepairTool)*104.f,302,98,36};
            case Resume: return {w/2-214,h/2+83,205,44};
            case Restart:return {w/2+9,h/2+83,205,44};
            case Exit:return {w/2+9,h/2+142,205,44};
            case Auto:return {w/2-214,h/2+142,205,44};
            case OpenChat:return paused?Rect{16,h-58,240,46}:box(Workshop);
            case Workshop:return {side+14,h-58,302,46};
            case PrevPage:return {side+14,catalogTop,39,34};
            case NextPage:return {w-53,catalogTop,39,34};
            case Refit:return {w-159,catalogTop,100,34};
            case Name:return {ws+32,116,427,49};
            case CombatPlan:case HarvesterPlan:case ShipPlan:case AirPlan:
                return {ws+32+(a-CombatPlan)*108.f,177,104,41};
            case Save:return {ws+32,h-91,editingPlan?264.f:427.f,57};
            case CopyPlan:return {ws+308,h-91,151,57};
            case DeletePlan:return {ws+32,h-150,427,40};
            case Back:return {27,24,226,48};
        }
        if(a>=Category && a<Category+tabCount) {
            constexpr float pitch=308.f/tabCount;
            return {side+12+(a-Category)*pitch,345,pitch-2,42};
        }
        if(a>=Card && a<Card+cardCount(tab)) {
            const int i=a-Card;
            if(tab==Tab::Designs) return planBox(i);
            if(!tabRoles(tab).empty()) {
                // Only Standard has a fifth column. Keep all four rows
                // above Workshop, including at the largest HUD scale.
                const int cols=cardCount(tab,doctrine)>4*unitColumns?5:unitColumns;
                const float pitch=308.f/cols;
                const float art=std::min(portraitEdge(),pitch-6);
                return {side+14+(i%cols)*pitch+(pitch-6-art)*.5f,
                        catalogTop+(i/cols)*(art+unitCaption+4),art,art+unitCaption};
            }
            const int cols=tab==Tab::Defense?3:4;
            const float pitch=308.f/cols;
            const int rows=(cardCount(tab)+cols-1)/cols;
            const float stride=std::min(pitch,(h-61-catalogTop)/rows);
            return {side+14+(i%cols)*pitch+(pitch-stride)*.5f,catalogTop+(i/cols)*stride,stride-6,stride-6};
        }
        if(a>=Edit && a<Edit+plansPerPage) {
            auto r=planBox(a-Edit);
            return {r.x,r.y+r.h,r.w,28};
        }
        if(a>=Group && a<Group+10) return {16+groupOrder[a-Group]*49.f,h-60,44,44};
        if(a>=Change && a<Change+Client::Cartography::pageSize)
            return {w/2-617,h/2+15+28.f*(a-Change),272,26};
        if(a>=Preset && a<Preset+formationCount) {
            // Reserve room for the translated four-player free-for-all label.
            const int i=a-Preset;
            return {w/2+5+102.f*i+(i>3?110.f:0.f),h/2-256,i==3?204.f:94.f,43};
        }
        if(a>=TeamChoice && a<TeamChoice+2*maxPlayers)
            return {w/2+108+(a-TeamChoice)%2*56.f,h/2-151+(a-TeamChoice)/2*49.f,28,38};
        if(a>=Swatch && a<Swatch+maxPlayers*maxPlayers)
            return {w/2+422+(a-Swatch)%maxPlayers*24.f,h/2-151+(a-Swatch)/maxPlayers*49.f,24,38};
        if(a>=DrillGo && a<DrillGo+drillCount)
            return {mid-22+46.f*((a-DrillGo)-(drillCount-1)*.5f),18,44,44};
        if(a>=WorkshopPreset && a<WorkshopPreset+3)
            return {ws*.5f-365.f+(a-WorkshopPreset)*245.f,h-177,240,54};
        if(a>=Part && a<Part+15) {
            const int k=a-Part;
            const int row=platform?(k<2?0:1):k==13 || k<4?0:k<10?k/2-1:4;
            const int col=platform?(k<2?k:k-2):k==13?4:k==14?3:k<4?k:k<10?k%2:k-10;
            if(k==13 || k==14) return {ws+320,driveY+row*partPitch,138,43};
            const float cell=platform?(k<2?216.f:144.f):row==0?(combat?72.f:108.f):row==4?96.f:216.f;
            return {ws+32+col*cell,driveY+row*partPitch,cell-6,43};
        }
        if(a>=LanguageChoice && a<LanguageChoice+int(Language::Count))
            return {w/2-169,h/2-172+55.f*(a-LanguageChoice),338,48};
        return {};
    }
    float portraitEdge() const {
        // Leave two pixels before Workshop plus the row's four-pixel gap.
        // Round down once for both the production queue and saved plans.
        return std::min(portraitSize,std::floor((h-60-catalogTop)*.25f)-unitCaption-4);
    }
    Rect planBox(int i) const {
        const float art=portraitEdge();
        return {side+14+(i%unitColumns)*cardPitch+(portraitSize-art)*.5f,
                catalogTop+40+(i/unitColumns)*(art+34),art,art};
    }
    Rect selectionBox(int i,int n) const {
        const float left=groupCount?28+49.f*groupCount:16;
        const float width=side-left-16;
        const float pitch=std::min(57.f,width/std::max(n,1));
        const float x=std::max(left,mid-n*pitch*.5f);
        return {x+pitch*i,h-11-pitch,pitch-5,pitch-5};
    }
};
} // namespace tc
