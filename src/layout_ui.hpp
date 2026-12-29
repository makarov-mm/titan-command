#pragma once
#include "client.hpp"
#include <span>

namespace tc {
inline constexpr const char* maps[]={"Pier 07","Red Canyon","Polar Station","Jungle Ruins","Wind Cape","Sahara",
    "Industrial Wasteland","Autumn Frontier","Flooded District","Concrete Jungle","Breadbasket","Archipelago"};
static_assert(std::size(maps)==titan::arenaCount);
inline constexpr const char* weatherNames[]={"Dynamic weather","Clear skies","Rain","Snow"};
static_assert(std::size(weatherNames)==int(WeatherMode::Count));
inline constexpr const char* drives[]={"Wheels","Tracks","Legs","Hover"};
inline constexpr const char* parts[]={"Drive","Hull","Left weapon","Right weapon","Roof weapon"};
inline constexpr int unitColumns=4, plansPerPage=2*unitColumns;
inline constexpr float cardPitch=308.f/unitColumns, portraitSize=cardPitch-6, unitCaption=16.f;
inline constexpr int tabCount=int(Tab::Count);
inline constexpr float catalogTop=395.f;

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
                                wallFor(doctrine),fortFor(doctrine),Structure::LaserTower};
        return types[i];
    }
    return Structure(i);
}
constexpr Design cardDesign(Role role,Doctrine doctrine) {
    return role==Role::Custom?signature(doctrine):Design{};
}
struct Roster {
    std::array<Role,5> infantry;
    std::array<Role,15> vehicles;
    std::array<Role,4> naval,air;
    constexpr explicit Roster(Doctrine side):
        infantry{Role::Rifleman,heavyInfantry(side),Role::Engineer,Role::Medic,specialistBot(side)},
        vehicles{Role::Tank,Role::Brawler,Role::Flanker,Role::Marksman,Role::FlameTank,Role::Artillery,
                 deployableFor(side),Role::Strider,Role::Harvester,Role::RepairTruck,Role::APC,Role::Minelayer,
                 Role::Crawler,Role::BunkerTruck,Role::Custom},
        naval{Role::Gunboat,escortFor(side),Role::Submarine,Role::LandingCraft},
        air{aircraftFor(side),Role::Bomber,Role::Dropship,Role::Carrier} {}
};
inline constexpr Roster rosters[]{Roster(Doctrine::Standard),Roster(Doctrine::Union),Roster(Doctrine::Caravan)};
constexpr std::span<const Role> tabRoles(Tab tab,Doctrine d=Doctrine::Standard) {
    const auto& roster=rosters[int(d)];
    switch(tab) {
        case Tab::Infantry: return roster.infantry;
        case Tab::Vehicles: return roster.vehicles;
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
        case Tab::Defense: return d==Doctrine::Standard?7:6;
        case Tab::Designs: return plansPerPage;
        default: return int(tabRoles(tab).size());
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
    OptFPS, OptPan, OptMouse, OptMaster, OptBattle, OptVoices, OptInterface, OptAmbience, OptMusic
};
inline constexpr int optionCount=int(OptMusic)+1;
enum FrontAction { FrontBattle=500, FrontWorkshop, FrontSettings, FrontHelp, FrontQuit, FrontCampaign, FrontResume,
                  ReturnHome, OpenSettings, OptionsBack, OptionsReset, OptionLeft=520, OptionRight=536,
                  SkillChoice=550, StyleChoice=560, DoctrineChoice=570 };
static_assert(OptionLeft+optionCount<=OptionRight && OptionRight+optionCount<=SkillChoice);
enum Action { None, Block, Mini, ChooseMap, Help, Pause, Begin, AttackMove, Stop, All, Center,
              Resume, Restart, Exit, Auto, Languages, Workshop, PrevPage, NextPage,
              Name, Save, CopyPlan, DeletePlan, Back, Home, CombatPlan, HarvesterPlan, ShipPlan, AirPlan, FastForward,
              Change=30, DrillGo=40, Category=50, Card=60, Edit=86, Part=94, LanguageChoice=110,
              RepairTool=120, SellTool, PowerTool, SetupGame, StartMatch, CancelMatch, Fewer, More,
              Refit=129, Preset=130, VictoryBases=135, VictoryHQ, EditorOpen, MapLeft, MapRight, TeamChoice=140, Swatch=160,
              NightMode=224, Disembark=225, SiegeMode, MineDrop, DeployHQ, Group=230, SelectedType=240, WorkshopPreset=410, HostGame=460, PeerAddress, JoinGame, FinishOffline, LeaveLink,
              NetworkSetup, LobbyBack, HostLan, BrowseLan, HostDirect, ConnectDirect, LobbyAddress, LobbyPort,
              LanPrev, LanNext, LanRow, SeatPick=480, EightHumans=488, FillClosed, StartWithAI, StartNow, OpenChat=497, WeatherChoice, PageBack=448, PageForward, SwapStart=440 };
// Pause actions keep the same slots in local and shared games. Use the
// same permission check for rendering and hit testing.
inline bool pauseEnabled(const Client& c,int id) {
    if(id==Resume) return c.canResume();
    return !c.networked || (id!=Restart && id!=Auto);
}
inline constexpr int lanRows=4;
static_assert(int(LanRow)+lanRows<=SeatPick && SeatPick+maxPlayers<=EightHumans &&
              StartNow<OpenChat && int(OpenChat)<int(FrontBattle));
inline constexpr const char* formations[]={"1v1","2v2","1v3","Free for all","4v4"};
inline constexpr int formationCount=int(std::size(formations));
static_assert(Preset+formationCount<=VictoryBases && VictoryHQ<TeamChoice);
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
    bool showSetup,platform,combat,paused,showSpeed;
    std::array<int,4> orderRow{};
    int groupCount{};
    std::array<int,10> groupOrder{};
    explicit LayoutUI(const Client& c):w(c.camera.width/c.scale()),h(c.camera.height/c.scale()),s(c.scale()),
        side(w-330),mid(side/2),ws(w-493),tab(c.tab),
        showSetup(c.staging && !c.tool && !c.buildingMode() && !c.attackMode),platform(c.draft.design.platform!=0),
        combat(!platform && !c.draft.design.harvester) {
        paused=c.panel==Panel::Pause;
        showSpeed=c.speedAvailable();
        int row=0;
        for(int a:{SiegeMode,Disembark,MineDrop,DeployHQ})
            if(context(c,a)) orderRow[a-Disembark]=row++;
        // 1 through 9, then 0, with no gaps for unassigned groups.
        for(int i=1;i<=10;i++) if(!c.groups[i%10].empty()) groupOrder[i%10]=groupCount++;
    }
    Rect sectorBox() const {return {w/2-617,h/2-256,592,300};}
    Vec2 startMarker(const Client& c,int player) const {
        Camera view;
        view.turn=1;
        view.mapLimit=sectorLimit(c.charts.choice.compact);
        return RadarProjection(view,sectorBox()).project(c.charts.choice.starts[c.setup.startIndex(player)]);
    }
    Rect px(Rect r) const { return {r.x*s,r.y*s,r.w*s,r.h*s}; }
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
    Rect box(int a) const {
        const float fx=std::max(57.f,w*.072f);
        if(a>=LanRow && a<LanRow+lanRows) return {w/2-78,h/2-178+(a-LanRow)*77.f,606,70};
        if(a>=SeatPick && a<SeatPick+maxPlayers)
            return {w/2-541+(a-SeatPick)%4*105.f,h/2-3+(a-SeatPick)/4*58.f,99,52};
        if(a>=FrontBattle && a<=FrontCampaign) {
            const int pos=a==FrontCampaign?1:a==FrontBattle?0:a-FrontBattle+1;
            return {fx,h/2-44.f+57.f*pos,364,52};
        }
        if(a>=DoctrineChoice && a<DoctrineChoice+maxPlayers)
            return {w/2+11,h/2-151+(a-DoctrineChoice)*49.f,92,38};
        if(a==FrontResume) return {fx,h/2-100.f,364,55};
        if(a==ReturnHome || a==OpenSettings) return {w/2+(a==ReturnHome?-214.f:9.f),h/2+201,205,44};
        if(a==OptionsBack || a==OptionsReset) return {w/2+(a==OptionsBack?288.f:-514.f),h/2+217,226,47};
        if((a>=OptionLeft && a<OptionLeft+optionCount) || (a>=OptionRight && a<OptionRight+optionCount)) {
            const bool next=a>=OptionRight;
            const int row=a-(next?OptionRight:OptionLeft);
            const float top=h/2-177;
            if(row>=OptMaster) return {w/2+(next?473.f:238.f),top+52*(row-OptMaster),41,42};
            constexpr float spacing=OptMaster==8?46.f:52.f;
            return {w/2+(next?-63.f:-298.f),top+spacing*row,41,42};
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
            case ChooseMap:return {16,16,269,58};
            case Languages:return {side-171-(showSpeed?72.f:0.f),16,52,44};
            case Help:return {side-113-(showSpeed?72.f:0.f),16,45,44};
            case FastForward:return {side-134,16,66,44};
            case Pause:return {side-62,16,45,44};
            case Begin:return {mid-(showSetup?276:174),h-158,348,39.f};
            case SetupGame:return {mid+82,h-158,194,39.f};
            case StartMatch:return {w/2+429,h/2+268,188,54};
            case CancelMatch:return {w/2+85,h/2+268,138,54};
            case NetworkSetup:return {w/2+233,h/2+268,186,54};
            case LobbyBack:return {w/2+326,h/2-327,202,43};
            case EightHumans:return {w/2-541,h/2+121,200,40};
            case FillClosed:return {w/2-333,h/2+121,206,40};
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
            case VictoryBases:return {w/2-409,h/2+265,211,39};
            case VictoryHQ:return {w/2-190,h/2+265,256,39};
            case EditorOpen:return {w/2-193,h/2-322,168,50};
            case WeatherChoice:return {w/2+5,h/2-325,188,41};
            case NightMode:return {w/2+203,h/2-325,140,41};
            case PageBack: return {w/2-617,h/2+49,48,30};
            case PageForward: return {w/2-73,h/2+49,48,30};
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
            case Save:return {ws+32,h-91,264,57};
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
            if(!tabRoles(tab).empty())
                return {side+14+(i%unitColumns)*cardPitch,catalogTop+(i/unitColumns)*(portraitSize+unitCaption+4),
                        portraitSize,portraitSize+unitCaption};
            const int cols=tab==Tab::Defense?3:4;
            const float stride=308.f/cols;
            return {side+14+(i%cols)*stride,catalogTop+(i/cols)*stride,stride-6,stride-6};
        }
        if(a>=Edit && a<Edit+plansPerPage) {
            auto r=planBox(a-Edit);
            return {r.x,r.y+r.h,r.w,28};
        }
        if(a>=Group && a<Group+10) return {16+groupOrder[a-Group]*49.f,h-60,44,44};
        if(a>=Change && a<Change+Client::Cartography::pageSize)
            return {w/2-617+299.f*((a-Change)%2),h/2+82+42.f*((a-Change)/2),293,37};
        if(a>=Preset && a<Preset+formationCount) {
            // Reserve room for the translated four-player free-for-all label.
            const int i=a-Preset;
            return {w/2+5+102.f*i+(i>3?110.f:0.f),h/2-256,i==3?204.f:94.f,43};
        }
        if(a>=TeamChoice && a<TeamChoice+2*maxPlayers)
            return {w/2+108+(a-TeamChoice)%2*42.f,h/2-151+(a-TeamChoice)/2*49.f,42,38};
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
    Rect planBox(int i) const {
        return {side+14+(i%unitColumns)*cardPitch,catalogTop+40+(i/unitColumns)*(portraitSize+34),
                portraitSize,portraitSize};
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
