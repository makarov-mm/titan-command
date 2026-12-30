// Build an offline field manual. Check mode compares the complete document
// except for native JPEG bytes, which differ between the two operating systems.
#include "catalog_image.hpp"
#include "catalog_notes.hpp"
#include "catalog_sites.hpp"
#include "i18n.hpp"
#include "mech/skeleton.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace tc::catalog {
using std::string;
using std::string_view;

string read(const char* path) {
    std::ifstream file(path,std::ios::binary);
    if(!file) throw std::runtime_error(string("Cannot read ")+path);
    string text{std::istreambuf_iterator<char>(file),{}};
    std::erase(text,'\r');
    return text;
}

string escape(string_view text) {
    string html;
    for(char c:text) {
        if(c=='&') html+="&amp;";
        else if(c=='<') html+="&lt;";
        else if(c=='>') html+="&gt;";
        else if(c=='"') html+="&quot;";
        else html+=c;
    }
    return html;
}

string number(float n) {
    std::ostringstream s;
    s<<std::fixed<<std::setprecision(2)<<n;
    auto text=s.str();
    while(text.ends_with('0')) text.pop_back();
    if(text.ends_with('.')) text.pop_back();
    return text;
}

// The faction filter uses a set of seat-independent doctrine IDs. For
// example, "01" includes Standard and Foundry Union but excludes Caravan.
constexpr const char* factions[]{"Standard","Foundry Union","Caravan"};
constexpr string_view allSides="012";

template<class T>
string owners(T item) {
    string access;
    for(int i=0;i<int(std::size(factions));++i)
        if(availableTo(Doctrine(i),item)) access+=char('0'+i);
    if(access.empty()) throw std::runtime_error("No faction can use "+string(spec(item).name));
    return access;
}
int firstSide(string_view sides) {
    if(sides.empty()) throw std::runtime_error("Missing faction");
    return sides.front()-'0';
}

string_view russianName(string_view name) {
    if(name=="Bridge") return "Мост";
    return tr(name,Language::Russian);
}

// Probe the same technology checks as the sidebar by removing each completed
// facility in isolation. Keep all three teams on the same initial map.
class Technology {
    Battle battle;
public:
    Technology() {
        auto setup=preset(3);
        for(int i=0;i<3;i++) setup.doctrine[i]=Doctrine(i);
        battle.reset(Arena::Pier,setup);
        battle.buildings.clear();
        for(int i=0;i<int(Structure::Count);++i) if(baseBuilding(Structure(i))) {
            for(int t=0;t<3;++t) {
                auto& b=battle.buildings.emplace_back();
                b.team=t;
                b.type=Structure(i);
                b.hp=b.progress=1;
            }
        }
    }
    void tank(Blueprint& bp,int team) const {
        for(const auto& u:battle.units) if(u.role==Role::Tank && u.team==team) {
            bp.hp=u.maxHp;
            bp.speed=u.speed;
            return;
        }
        throw std::runtime_error("Starting Line tank missing");
    }
    template<class Test>
    string list(int side,Test test,Structure first=Structure::Count) {
        const int team=std::max(0,side);
        if(const auto* why=test(battle,team)) throw std::runtime_error(string("Unexpected prerequisite: ")+why);
        string required;
        if(first!=Structure::Count) required=spec(first).name;
        for(auto& site:battle.buildings) {
            if(site.team!=team || site.type==first) continue;
            site.disabled=true;
            if(test(battle,team)) {
                if(!required.empty()) required+=" + ";
                required+=spec(site.type).name;
            }
            site.disabled=false;
        }
        return required;
    }
};

enum class Kind { Building, Unit, Site, Part };
constexpr string_view prefix="data:image/jpeg;base64,";
struct Manual {
    Technology tech;
    WorldData world;
    Models models;
    bool write;
    int rows{},groups{},parts{};
    std::ostringstream html;

    explicit Manual(bool generate):write(generate) {
        if(write) models.build(world);
    }

    void section(const char* id,const char* name,Kind kind) {
        if(groups++) end();
        const bool workshop=kind==Kind::Part;
        html<<"<section id=\""<<id<<"\" data-family=\""<<(workshop?"workshop":"field")<<"\">\n"
            <<"<h2>"<<escape(name)<<"</h2>\n<div class=\"scroll\"><table aria-label=\""<<escape(name)
            <<"\"><thead><tr><th scope=\"col\">Model</th>";
        const auto head=[&](const char* title,const char* key) {
            html<<"<th scope=\"col\" data-key=\""<<key<<"\">"<<title<<"</th>";
        };
        head(kind==Kind::Building?"Structure":kind==Kind::Site?(string_view(id)=="wildlife"?"Animal":"Site"):workshop?"Part":"Unit","name");
        if(kind!=Kind::Site) head("Credits","credits");
        head("HP","health");
        if(kind!=Kind::Site) {
            if(!workshop) head("Build · s","time");
            if(kind==Kind::Building) {
                head("Grid","grid");
                head("Power","power");
            } else head("Speed · m/s","speed");
            head("Range · m","range");
        }
        html<<"<th scope=\"col\" lang=\"en\">Description</th><th scope=\"col\" lang=\"ru\">Описание</th>"
            <<"</tr></thead><tbody>\n";
    }
    void end() {html<<"</tbody></table></div></section>\n";}

    void start(string_view name,string_view sides,string_view required,const string& image,string_view ru={}) {
        ++rows;
        if(ru.empty()) ru=russianName(name);
        html<<"<tr data-side=\""<<sides<<"\"><td class=\"picture\"><img loading=\"lazy\" width=\"96\" height=\"96\" alt=\""
            <<escape(name)<<"\" src=\""<<prefix<<image<<"\"></td><th scope=\"row\"><strong>"<<escape(name)<<"</strong>";
        if(name!=ru) html<<"<span lang=\"ru\">"<<escape(ru)<<"</span>";
        if(sides!=allSides) {
            string label;
            for(char side:sides) {
                if(!label.empty()) label+=" / ";
                label+=factions[side-'0'];
            }
            html<<"<span class=\"faction\">"<<label<<"</span>";
        }
        if(!required.empty()) html<<"<small>"<<escape(required)<<"</small>";
        html<<"</th>";
    }
    void finish(Notes text) {
        if(text.en.empty() || text.ru.empty()) throw std::runtime_error("Missing English or Russian field notes");
        html<<"<td class=\"note\" lang=\"en\">"<<escape(text.en)<<"</td>"
            <<"<td class=\"note\" lang=\"ru\">"<<escape(text.ru)<<"</td></tr>\n";
    }
    void cell(const string& value) {html<<"<td>"<<escape(value)<<"</td>";}
    void stat(float value) {cell(value>0?number(value):"—");}

    void building(Structure type) {
        const auto& bp=spec(type);
        const auto access=owners(type);
        const bool conversion=type==Structure::FieldBunker;
        const auto required=conversion?string("Deploy a Bunker truck"):
            "Requires "+tech.list(firstSide(access),[&](const Battle& b,int t){return b.techIssue(type,t);});
        string image;
        if(write) {
            Frame frame;
            models.preview(frame,type,{},true,bp.range>0?1.90f:0.f,Doctrine(firstSide(access)));
            image=capture<352>(world,frame,true);
        }
        start(bp.name,access,required,image);
        cell(std::to_string(conversion?0:bp.cost));
        stat(bp.hp);
        cell(number(bp.buildTime));
        const auto size=std::to_string(footprint(type));
        cell(size+"×"+size);
        cell((bp.power>0?"+":"")+std::to_string(bp.power));
        stat(bp.range);
        finish(notes(type));
    }

    Frame pose(Role role,const Blueprint& bp,Doctrine team) {
        Frame frame;
        Unit u;
        u.role=escort(role)?Role::Gunboat:role==Role::Bomber?Role::Helicopter:role;
        u.design=bp.design;
        u.kit=bp.kit;
        u.hp=u.maxHp=bp.hp;
        u.cargo=cargoCapacity;
        u.bombs=3;
        u.phase=.54f;
        u.elevation=.74f;
        if(u.design.roof==3) u.target=0;
        if(role==Role::AtlasLauncher) { u.deployment=1.f; u.baseYaw=-.25f; }
        if(counterTruck(role)) u.deployment=1.f;
        models.drawUnit(frame,world,u,Arena::Pier,.57f,true,team);
        return frame;
    }

    void unit(Role role,string_view access,Design design={}) {
        const int team=firstSide(access);
        auto bp=orderType(role,design);
        if(role==Role::Tank) tech.tank(bp,team);
        const auto required=tech.list(team,[&](const Battle& b,int t){return b.techIssue(role,t,design);},producer(role));
        string image;
        if(write) image=capture<352>(world,pose(role,bp,Doctrine(team)),false);
        start(bp.name,access,required,image);
        cell(std::to_string(bp.cost));
        stat(bp.hp);
        stat(bp.buildTime);
        stat(bp.speed);
        stat(bp.range);
        finish(role==Role::Custom?notes(Doctrine(team)):notes(role));
    }

    void field() {
        for(bool base:{true,false}) {
            section(base?"base":"defenses",base?"Base buildings":"Defenses & fortifications",Kind::Building);
            for(int i=0;i<int(Structure::Count);++i) if(baseBuilding(Structure(i))==base) building(Structure(i));
        }
        for(const auto site:{Structure::Barracks,Structure::Factory,Structure::Shipyard,Structure::Helipad}) {
            if(site==Structure::Barracks) section("infantry","Infantry & bots",Kind::Unit);
            if(site==Structure::Factory) section("ground","Ground vehicles & walkers",Kind::Unit);
            if(site==Structure::Shipyard) section("navy","Naval units",Kind::Unit);
            if(site==Structure::Helipad) section("air","Aircraft",Kind::Unit);
            for(int i=0;i<int(Role::Custom);++i) {
                const auto role=Role(i);
                if(producer(role)!=site) continue;
                if(role==Role::Tank) for(char team:owners(role)) unit(role,string(1,team));
                else unit(role,owners(role));
            }
            if(site==Structure::Factory) for(char team:allSides)
                unit(Role::Custom,string(1,team),signature(Doctrine(team-'0')));
        }
        section("sites","Map objectives & crossings",Kind::Site);
        neutralSites([&](const WorldData& terrain,const Frame& frame,string_view name,string_view hp,
                         string_view access,string_view en,string_view ru) {
            start(name,allSides,access,write?capture<352>(terrain,frame,true):string{});
            cell(string(hp));
            finish({en,ru});
        });

        section("wildlife","Wildlife",Kind::Site);
        static constexpr Notes encounters[]={
            {"Bolts when troops approach. Look for antlers in the orchards and forests.", "Убегает при приближении войск. Ищите ветвистые рога среди деревьев."},
            {"Charges human infantry within 27 m. A bite deals 110 damage every second.", "Атакует пехоту в пределах 27 м. Наносит 110 урона укусом раз в секунду."},
            {"Swims away from boats and hovercraft. Watch for its wake and breath above the water.", "Уплывает от кораблей и техники на воздушной подушке. Заметна по кильватерному следу и фонтанчику пара."},
            {"Runs from ground troops in overgrown districts, woods and farmland.", "Убегает от наземных отрядов. Встречается в заросших кварталах, лесах и на полях."},
            {"Sprints away from passing armor in deserts and canyons.", "В пустынях и каньонах спасается бегством при приближении бронетехники."},
            {"Hunts infantry on ice and snow. Has more health than the brown bear and the same bite.", "Охотится на пехоту среди снега и льда. Живучее бурого медведя, кусает с той же силой."},
            {"Retreats into cover when troops approach on tropical maps.", "На тропических картах убегает при приближении войск."}
        };
        static_assert(std::size(encounters)==std::size(wildlifeSpecies));
        for(unsigned i=0;i<std::size(encounters);++i) {
            const auto& animal=wildlifeSpecies[i];
            string portrait;
            if(write) {
                Battle scene;
                scene.arena=Arena::Pier;
                for(auto& drill:scene.relays) drill.pos={4*titan::kLimit,0,0};
                auto& a=scene.wildlife.emplace_back();
                a.kind=AnimalKind(i);
                a.hp=animal.hp;
                a.yaw=.35f;
                Frame frame;
                models.draw(frame,world,scene,Camera{});
                portrait=capture<352>(world,frame,false);
            }
            start(animal.name,allSides,number(animal.speed)+" m/s",portrait);
            stat(animal.hp);
            finish(encounters[i]);
        }
    }

    enum class Slot { Drive, Hull, Arm, Roof, Platform, Payload };

    // The game submits a separate draw for every joint. Changing just one
    // slot lets us isolate the meshes attached to it, at their real pivots.
    string component(Slot slot,Design d,Doctrine team) {
        const auto role=d.harvester?Role::Harvester:d.platform==1?Role::Gunboat:
                        d.platform==2?Role::Helicopter:Role::Custom;
        auto frame=pose(role,spec(d),team);
        const auto& rig=world.mechs[0].parts;
        if(slot==Slot::Arm) {
            std::erase_if(frame.draws,[&](const Draw& draw) {
                const auto key=draw.mesh.firstIndex;
                return key!=rig[mech::PrimaryL].firstIndex && key!=rig[mech::DrumL].firstIndex &&
                       key!=rig[mech::LaserL].firstIndex;
            });
        } else {
            auto alt=d;
            auto compare=role;
            switch(slot) {
            case Slot::Drive: alt.drive=d.drive==2?4:d.drive==1?0:1;break;
            case Slot::Hull:
                if(d.harvester) { alt.harvester=false;compare=Role::Custom; }
                else alt.hull=0;
                break;
            case Slot::Roof: alt.roof=d.roof==2?0:2;break;
            case Slot::Platform:
            case Slot::Payload: alt.left=d.left?0:1;break;
            case Slot::Arm: break;
            }
            const auto other=pose(compare,spec(alt),team);
            std::erase_if(frame.draws,[&](const Draw& draw) {
                const auto key=draw.mesh.firstIndex;
                if(slot==Slot::Hull && !d.harvester &&
                   (key==rig[mech::Chest].firstIndex || key==rig[mech::Head].firstIndex)) return false;
                const bool common=std::any_of(other.draws.begin(),other.draws.end(),
                    [&](const Draw& item){return key==item.mesh.firstIndex;});
                return slot==Slot::Platform?!common:common;
            });
        }
        return capture<352>(world,frame,false);
    }

    void part(Slot slot,Design d,string_view name,Notes text,string_view ru={},string access={}) {
        if(!validDesign(d)) throw std::runtime_error("Invalid Workshop part "+string(name));
        if(access.empty()) access=partFaction(d)<0?string(allSides):std::to_string(partFaction(d));
        const int team=firstSide(access);
        const auto source=d.platform==1?Structure::Shipyard:d.platform==2?Structure::Helipad:Structure::Factory;
        const auto required=tech.list(team,[&](const Battle& b,int t){return b.partIssue(d,t);},source);
        const auto image=write?component(slot,d,Doctrine(team)):string{};
        start(name,access,required,image,ru);
        ++parts;
        const auto bp=spec(d);
        const auto reference=spec(Design{0,0,0,0,0,d.harvester,d.platform});
        const bool base=slot==Slot::Drive || slot==Slot::Platform;
        if(base) {
            cell(std::to_string(bp.cost));
            stat(bp.hp);
            stat(bp.speed);
            cell("—");
        } else {
            const auto cost=bp.cost-reference.cost;
            cell((cost>=0?"+":"")+std::to_string(cost));
            cell(bp.hp==reference.hp?"—":"+"+number(bp.hp-reference.hp));
            cell(bp.speed==reference.speed?"—":"×"+number(bp.speed/reference.speed));
            const bool armed=slot==Slot::Arm || slot==Slot::Payload ||
                             (slot==Slot::Roof && d.roof!=2 && d.roof!=5);
            stat(armed?bp.range:0);
        }
        finish(text);
    }

    void workshop() {
        section("drives","Ground chassis",Kind::Part);
        constexpr Notes movement[]{
            {"The cheapest and fastest shared chassis. Excels on roads but struggles in mud.",
             "Самое дешёвое и быстрое из общих шасси. Хорошо идёт по дорогам, но буксует в грязи."},
            {"High traction on dirt and mud. Wades up to 5 m from natural banks at 45% speed.",
             "Хорошо идут по земле и грязи. Заходят в воду на 5 м от естественного берега со скоростью 45%."},
            {"Climbs steep banks, steps over rubble and wades up to 10 m from natural shores at 78% speed.",
             "Преодолевают крутые склоны и завалы. Заходят в воду на 10 м от естественного берега со скоростью 78%."},
            {"Crosses water without a bridge. Use it for coastal raids or to reach ore on an island.",
             "Пересекает воду без моста. Подходит для налётов на побережье и добычи кристаллов на островах."},
            {"Light climbing legs for slopes and shallows. Sees 184 m and can carry any compatible roof module.",
             "Лёгкие ноги «Пустельги» преодолевают склоны и мелководье. Обзор 184 м. Сверху можно установить любой совместимый модуль."},
            {"Four climbing legs for slopes and shallows. Press R to anchor for 32 m of extra reach and better protection.",
             "Четыре ноги «Редута» для склонов и мелководья. Нажмите R, чтобы закрепиться, увеличить дальность стрельбы на 32 м и усилить защиту."},
            {"The Wayfarer's front wheels and rear tracks handle mud and wade up to 5 m from a natural bank.",
             "Колёса и гусеницы «Странника» проходят по грязи и заходят в воду на 5 м от естественного берега."}
        };
        constexpr const char* drives[]{"Wheels","Tracks","Legs","Hover","Scout legs","Siege legs","Half-tracks"};
        static_assert(std::size(drives)==std::size(movement));
        for(int i=0;i<int(std::size(drives));++i) part(Slot::Drive,{i},drives[i],movement[i]);

        section("hulls","Hulls & harvesting equipment",Kind::Part);
        part(Slot::Hull,{},"Light hull",
             {"Standard combat body. Keeps the base speed and health of the chosen chassis.",
              "Базовый корпус боевой машины. Сохраняет скорость и прочность выбранного шасси."},"Лёгкий корпус");
        part(Slot::Hull,{0,1},"Heavy hull",
             {"Adds armor to a combat chassis. The extra weight reduces travel speed by 22%.",
              "Усиливает броню боевой машины. Из-за дополнительной массы скорость снижается на 22%."},"Тяжёлый корпус");
        part(Slot::Hull,{0,0,0,0,0,true},"Light Harvester hull",
             {"The Harvester starts at 180 credits, 1,400 HP and 12 m/s on wheels. Fits the four shared drives. Carries 220 crystals.",
              "На колёсах сборщик стоит 180 кредитов, имеет 1400 ОЗ и едет со скоростью 12 м/с. Подходят четыре общих шасси. Кузов вмещает 220 кристаллов."},"Лёгкий кузов сборщика");
        part(Slot::Hull,{0,1,0,0,0,true},"Heavy Harvester hull",
             {"Reinforces the Harvester's cargo bed. Carries the same 220 crystals but moves 18% slower than the light model.",
              "Усиленная броня грузового отсека. Вмещает те же 220 кристаллов, но движется на 18% медленнее лёгкой модели."},"Тяжёлый кузов сборщика");

        section("arms","Side weapons",Kind::Part);
        part(Slot::Arm,{},"Rotary gun",
             {"Each gun hits for 6 damage every eight ticks. The standard pair covers the nearest 40 m.",
              "Каждый пулемёт наносит 6 урона каждые восемь тактов. Два штатных пулемёта бьют на 40 м."});
        part(Slot::Arm,{0,0,1},"Laser",
             {"A beam deals 20 damage every 25 ticks. One laser gives both arms 48 m of reach. Two require Radar and reach 69 m.",
              "Луч наносит 20 урона каждые 25 тактов. С одним лазером оба орудия бьют на 48 м. Для двух лазеров нужен радар, дальность вырастает до 69 м."});

        section("roofs","Roof modules",Kind::Part);
        part(Slot::Roof,{},"Rockets",
             {"Four rockets per salvo, 31 damage each. Can hit aircraft. Range follows the side weapons.",
              "Выпускает залп из четырёх ракет по 31 урона. Поражает авиацию. Дальность зависит от бортового вооружения."});
        part(Slot::Roof,{0,0,0,0,1},"Howitzer",
             {"Lobs shells every six seconds for up to 180 damage in an 18 m blast. Side guns keep their own range.",
              "Стреляет навесом каждые шесть секунд. Взрыв наносит до 180 урона в радиусе 18 м. Бортовые орудия сохраняют свою дальность."});
        part(Slot::Roof,{0,0,0,0,2},"Jammer",
             {"Disrupts enemy vision within 94 m. Both side weapons remain available.",
              "Подавляет вражеский обзор в радиусе 94 м. Оба бортовых орудия продолжают стрелять."});
        part(Slot::Roof,{0,0,0,0,3},"Target designator",
             {"Four steady turquoise corners mark the target, including an enemy garrison. The silent marker deals no damage. Allied artillery leads moving targets and deals 15% more shell damage.",
              "Четыре бирюзовых уголка отмечают цель, в том числе дом с вражеским гарнизоном. Метка бесшумна и не наносит урона. Союзная артиллерия берёт упреждение и наносит на 15% больше урона."});
        part(Slot::Roof,{0,0,0,0,4},"Heavy mortar",
             {"Fires every four seconds for up to 324 damage within 18 m. Anchored Siege legs extend its reach to 135 m.",
              "Стреляет каждые четыре секунды. Взрыв наносит до 324 урона в радиусе 18 м. С закреплёнными осадными ногами бьёт на 135 м."});
        part(Slot::Roof,{0,0,0,0,5},"Recovery crane",
             {"Deploy with R to repair stationary allies within 36 m and collect scrap when a ground vehicle is destroyed within 44 m.",
              "Нажмите R для развёртывания. Кран чинит неподвижных союзников в радиусе 36 м и собирает обломки при гибели наземной техники в радиусе 44 м."});

        section("ships","Decks & naval weapons",Kind::Part);
        part(Slot::Platform,{0,0,0,0,0,false,1},"Light deck",
             {"Fast surface hull with a single mount. The base price includes a cannon.",
              "Быстрый корпус с одним местом под вооружение. В базовую цену входит пушка."},"Лёгкая палуба");
        part(Slot::Platform,{1,0,0,0,0,false,1},"Heavy deck",
             {"Side pontoons reinforce the hull. Carries one naval module and requires a Radar.",
              "Бортовые понтоны усиливают корпус. Есть одно место для морского модуля. Требуется радар."},"Тяжёлая палуба");
        part(Slot::Payload,{0,0,0,0,0,false,1},"Cannon",
             {"Standard deck gun. Deals 83 damage to a surface target every 0.75 seconds.",
              "Штатная корабельная пушка. Наносит 83 урона наземным и морским целям каждые 0,75 секунды."});
        part(Slot::Payload,{0,0,1,0,0,false,1},"Missiles",shipMissiles);
        part(Slot::Payload,{0,0,3,0,0,false,1},"Gatling guns",rotaryBattery,"Пулемёты Гатлинга");
        part(Slot::Payload,{0,0,4,0,0,false,1},"Flak gun",navalFlak,"Зенитка");
        part(Slot::Payload,{0,0,2,0,0,false,1},"Jammer",
             {"An unarmed ship that interferes with enemy vision within 94 m. Keep escorts close.",
              "Подавляет обзор противника в радиусе 94 м. На корабле не остаётся оружия, ему нужно прикрытие."});

        section("airframes","Airframes & payloads",Kind::Part);
        for(const auto aircraft:{Role::Helicopter,Role::Rotorcraft}) {
            const bool rotor=aircraft==Role::Rotorcraft;
            const auto sides=owners(aircraft);
            part(Slot::Platform,{0,0,0,0,0,false,2},rotor?"Light helicopter":"Light drone",
                 {"Fast airframe. The base price includes a rotary gun. Swap it for a laser or bombs in the Workshop.",
                  "Скоростная платформа. В стоимость входит пулемёт. В мастерской его можно заменить лазером или бомбами."},
                 rotor?"Лёгкий вертолёт":"Лёгкий дрон",sides);
            part(Slot::Platform,{1,0,0,0,0,false,2},rotor?"Heavy helicopter":"Heavy drone",
                 {"A tougher, slower airframe. The Technology center unlocks the heavy variant with any compatible payload.",
                  "Более прочная, но медленная платформа. Технологический центр открывает тяжёлый вариант со всеми совместимыми видами вооружения."},
                 rotor?"Тяжёлый вертолёт":"Тяжёлый дрон",sides);
        }
        part(Slot::Payload,{0,0,0,0,0,false,2},"Rotary gun",
             {"Attacks air and surface targets. Deals 9 damage every eight ticks.",
              "Атакует воздушные, наземные и морские цели. Наносит 9 урона каждые восемь тактов."});
        part(Slot::Payload,{0,0,1,0,0,false,2},"Laser",
             {"Fires every 0.4 seconds for 32 damage against aircraft and surface targets.",
              "Стреляет каждые 0,4 секунды по воздушным, наземным и морским целям. Урон за выстрел 32."});
        part(Slot::Payload,{0,0,2,0,0,false,2},"Bombs",
             {"Three bombs hit surface targets for up to 245 damage each. Return to the Helipad for a three-second reload.",
              "Три бомбы с уроном до 245 каждая по наземным и морским целям. Возвращается на площадку для перезарядки за три секунды."});
        end();
    }
};
// Strip only the JPEG payloads. Validate all image slots even on a machine
// using a different native encoder. The artwork revision is part of the HTML.
string withoutImages(const string& page,int expected) {
    string stripped;
    size_t cursor=0;
    int count=0;
    for(;;) {
        const auto start=page.find(prefix,cursor);
        if(start==string::npos) break;
        const auto data=start+prefix.size();
        const auto end=page.find('"',data);
        if(end==string::npos || end-data<800 || (end-data)%4 || page.compare(data,4,"/9j/")!=0)
            throw std::runtime_error("Invalid portrait in the field manual");
        stripped.append(page,cursor,data-cursor);
        cursor=end;
        ++count;
    }
    if(count!=expected) throw std::runtime_error("Catalog portrait count changed");
    stripped.append(page,cursor);
    return stripped;
}

void generate(bool write,string_view version,string_view stamp) {
    auto manual=std::make_unique<Manual>(write);
    manual->field();
    manual->workshop();
    auto page=read("tools/catalog.html.in");
    const auto put=[&](string_view key,string_view text) {
        const auto pos=page.find(key);
        if(pos==string::npos) throw std::runtime_error("Missing placeholder "+string(key));
        page.replace(pos,key.size(),text);
    };
    put("@ART@",stamp);
    put("@VERSION@",version);
    put("@ROSTER@",std::to_string(manual->rows-manual->parts));
    put("@PARTS@",std::to_string(manual->parts));
    put("@TABLES@",manual->html.str());
    constexpr const char* path="docs/catalog.html";
    if(write) {
        withoutImages(page,manual->rows);
        const auto tmp=std::filesystem::path(path).concat(".tmp");
        std::ofstream out;
        out.exceptions(std::ios::badbit|std::ios::failbit);
        out.open(tmp,std::ios::binary);
        out<<page;
        out.close();
        std::filesystem::rename(tmp,path);
    } else if(withoutImages(read(path),manual->rows)!=page)
        throw std::runtime_error("The catalog differs from game data, models or template");
    std::cout<<(write?"Generated ":"Verified ")<<path<<" with "<<manual->groups<<" tables, "
             <<manual->rows-manual->parts<<" field entries and "<<manual->parts<<" Workshop parts.\n";
}
} // namespace tc::catalog

int main(int argc,char** argv) try {
    if(argc!=4 || (std::string_view(argv[1])!="--write" && std::string_view(argv[1])!="--check")) throw std::runtime_error("Expected mode, version and artwork revision");
    [[maybe_unused]] tc::catalog::Imaging imaging;
    tc::catalog::generate(std::string_view(argv[1])=="--write",argv[2],argv[3]);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<". Run cmake --build <build-tree> --target update_catalog\n";
    return 1;
}
