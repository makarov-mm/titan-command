#include "battle.hpp"
#include "client.hpp"
#include "hud.hpp"
#include "i18n.hpp"
#include "water.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace {
using namespace tc;

void check(bool pass, std::string_view reason, std::string_view key = {}) {
    if (pass) return;
    std::cerr << reason << "  " << key << '\n';
    std::exit(1);
}

void checkDictionary() {
    check(!translationKeys().empty(), "Empty dictionary");
    check(tr("Esc",Language::French)=="Échap" && tr("Ctrl + Z",Language::German)=="Strg + Z" &&
          tr("Ctrl + Y",Language::German)=="Strg + Y", "Localized keyboard hints");
    for (auto key : translationKeys()) {
        check(hasTranslation(key) && tr(key, Language::English) == key, "Invalid English key", key);
        for (int i = 0; i < int(Language::Count); ++i) {
            const auto text = tr(key, Language(i));
            check(text.find_first_not_of(" \t\r\n") != text.npos, "Empty translation", key);
            check(Hud::supports(text), "Unsupported character", text);
            check(text.find_first_of("\t\r\n")==text.npos && text.front()!=' ' && text.back()!=' ',
                  "Unexpected whitespace", key);
            // Gameplay quantities and key numbers must survive translation.
            constexpr std::string_view digits="0123456789";
            for(auto at=key.find_first_of(digits);at!=key.npos;) {
                const auto end=key.find_first_not_of(digits,at);
                const auto number=key.substr(at,end-at);
                bool present=false;
                for(auto start=text.find_first_of(digits);start!=text.npos;) {
                    const auto stop=text.find_first_not_of(digits,start);
                    if(text.substr(start,stop-start)==number) { present=true; break; }
                    start=text.find_first_of(digits,stop);
                }
                check(present, "Quantity or key number changed in translation", text);
                at=key.find_first_of(digits,end);
            }
        }
    }
    for (int i = 0; i < int(Language::Count); ++i) {
        const std::string_view name = languageName(Language(i));
        check(!name.empty() && Hud::supports(name), "Unsupported language name", name);
    }
    check(tr("Language", Language::Ukrainian) == "Мова", "Ukrainian lookup");
    check(tr("Language", Language::Russian) == "Язык", "Russian lookup");
    check(tr("Language", Language::Count) == "Language", "Invalid language fallback");
    check(!hasTranslation("Unknown key") && tr("Unknown key", Language::French) == "Unknown key",
          "Unknown key fallback");
    const auto requireKey = [](std::string_view key) { check(hasTranslation(key), "Key missing", key); };
    for (int i = 0; i < int(Structure::Count); ++i) requireKey(spec(Structure(i)).name);
    for (int i = 0; i <= int(Role::Custom); ++i) requireKey(spec(Role(i)).name);
    requireKey(spec(Design{}).name);
    for(const auto& species:wildlifeSpecies) requireKey(species.name);
    for(const auto* key:{"Field editor","Overview","Buildings","Units","Erase","Owner",
            "Select a starting pad","Place on the battlefield","Click to remove an object",
            "Map object limit reached","WASD to pan","Objects","Redo","Invalid position","Garage","Hospital","Dry Dock","Service sites",
            "Garage captured","Garage lost","Hospital captured","Hospital lost","Dry Dock captured","Dry Dock lost",
            "Ships and submarines","Vehicles and bots","Human infantry",
            "T + LMB","Ctrl+Shift+RMB","Queued","Power balance","s","m"}) requireKey(key);
    for(int i=1;i<int(Language::Count);++i) {
        const auto lang=Language(i);
        check(tr("T + LMB",lang).find("LMB")==std::string_view::npos &&
              tr("Ctrl+Shift+RMB",lang).find("RMB")==std::string_view::npos,
              "Help uses untranslated mouse buttons",languageName(lang));
        check(tr("Repair pad",lang)!=tr("Garage",lang),
              "Repair buildings must have distinct names",languageName(lang));
    }
    for(const auto* key:{"Internet","Host public","Host private","Open rooms","Refresh","Room code",
            "Local relay","Server","Room is full.","Room unavailable.","No open rooms","Custom map",
            "Refresh to find public games.","Or enter a private room code below.","Check the relay address.",
            "Relay unavailable","Terrain","Raise land","Lower land","Water","Road","Rock","House",
            "Erase terrain","Terrain limit reached","Markers"}) requireKey(key);
    for(const auto* key:{"Network","Network game","LAN games","Find LAN games","Host on LAN",
            "Host by IP","Ally connected","Ally left","Continue with AI","Leave match",
            "Industrial Wasteland","Autumn Frontier","Flooded District","Concrete Jungle","Breadbasket",
            "Archipelago","Blossom Pass","Giza Plateau","Timberland","Icebreaker","Pripyat",
            "Dynamic weather","Clear skies","Rain","Snow",
            "Knife Pass","Fern Basin","2 humans","4 humans","Click two circles to move or swap players.",
            "Click terrain to inspect","Reset view","Loading terrain...",
            "Choose a second start or click again to cancel.","Game speed","Chat","Send to all","Message not sent","Pause requested","Paused by player",
            "Only you can resume","Only that player can resume",
            "Host","Human","AI","Closed","8 humans","Fill with AI","Start now","Players connected",
            "Choosing a new host","You are the host. AI took over the former host's army.",
            "Host changed. AI took over the former host's army.",
            "Co-op","Versus","Visible in LAN games","LAN search unavailable","Use a port from 1 to 65535."})
        requireKey(key);
    for (auto key : {"MSAA", "Adaptive", "Balanced", "Balanced tactics", "Rotate camera", "Cannot save screenshot", "Save screenshot", "Screenshot saved",
                     "Match format", "Player", "Players", "Team", "Color", "You", "Free for all", "Spectating",
                     "Victory condition", "All buildings", "Headquarters only", "Destroy all enemy buildings.",
                     "Destroy all enemy headquarters.", "Defenses and captured buildings count.",
                     "Difficulty", "Easy", "Normal", "Hard", "Very Hard", "Unit voices (DE)",
                     "Deploy bunker", "Evacuate", "Garrison", "Civilian building", "Garrison full",
                     "Right-click to garrison", "Holds 5 infantry", "Unload first", "Build near your base",
                     "J  /  Permanent field bunker (5)",
                     "Choose at least two teams.", "Use the same letter for allies.", "Choose your building",
                     "Sell", "Toggle building power", "Orders transfer or get refunded", "Half the value at current health",
                     "Ctrl + click to add or remove five", "Right-click to cancel", "Order limit reached",
                     "Disable", "Enable", "Repairing", "Stop repair", "2 HP per credit", "Keep one headquarters",
                     "Base", "Defense", "Designs", "Infantry", "Vehicles", "Naval", "Air",
                     "Heals human infantry", "Machine gun vs. ground targets", "Flame cone at close range",
                     "Long-range laser", "Engineers, repair trucks or Garages",
                     "Under construction", "Full health", "No power demand",
                     "Game over", "Invalid order", "Insufficient credits", "Outside map", "Site blocked",
                     "Build near your base or a held drill", "Mineral field", "Drill site", "Requires barracks",
                     "Requires factory", "Requires shipyard", "Requires helipad", "Requires headquarters",
                     "Build on land", "Place on the shoreline", "Keep the launch channel clear",
                     "Waiting for clear water", "Water route only", "Land route only", "No route",
                     "Land and water", "Build shipyards on the coast. Green markers show available sites.",
                     "Gunboats stay on water. Hovercraft can cross the shoreline.",
                     "Combat", "Harvester", "Building captured", "Repair - uses engineer",
                     "Capture - uses engineer", "Road", "Soil", "Mud", "Water",
                     "Fast on roads, slow in mud", "Traction on soil and mud", "Climbs slopes and wades",
                     "Sand", "Snow", "Ice", "Rubble", "Slope", "Shallows", "Scree",
                     "Change drive and hull in Workshop", "Repair vehicles or enter buildings",
                     "Right-click a damaged vehicle", "Right-click a mineral field to harvest.",
                     "Unload automatically at the refinery.",
                     "Right-click damaged vehicles with a repair truck or an engineer.",
                     "Right-click a building to repair or capture it. This consumes the engineer."})
        requireKey(key);
}

void checkRadar(const Atlas& atlas) {
    for (int i=0;i<arenaCount;++i) {
        const auto uv=Hud::radarUV(Arena(i));
        const auto chart=Hud::terrainUV(Arena(i));
        check(chart.x>0 && chart.y>0 && chart.x+chart.w<Atlas::width && chart.y+chart.h<Atlas::height,
              "Out-of-bounds terrain preview");
        check(uv.x>=0 && uv.x+uv.w<Atlas::width && uv.y>=0 && uv.y+uv.h<Atlas::height,
              "Out-of-bounds radar texture");
        int wet=0,dry=0;
        // A regular grid lands exactly on texel centers in both axes.
        for(int z=0;z<=40;++z) for(int x=0;x<=40;++x) {
            const int u=int(uv.x+x*uv.w/40.f),v=int(uv.y+z*uv.h/40.f);
            const auto ink=atlas.pixels[v*Atlas::width+u];
            const Vec3 point{kLimit*(2.f*x/40.f-1.f),0,kLimit*(2.f*z/40.f-1.f)};
            const float depth=titan::waterDepth(Arena(i),point);
            check((ink>>24)==255,"Blank radar texel");
            const int cx=int(chart.x+x*chart.w/40.f),cy=int(chart.y+z*chart.h/40.f);
            const auto paper=atlas.pixels[cy*Atlas::width+cx];
            check((paper>>24)==255,"Blank terrain preview texel");
            if(depth>2.f) check(paper==ink,"Preview coast does not match radar",arenaCodes[i]);
            if(std::abs(depth)<2.f) continue;
            auto ridge=[](Ink c) {return c==rgb(0x9b9a91) || c==rgb(0x1b2022) || c==rgb(0x494544);};
            const auto& lots=titan::coverFor(Arena(i));
            const bool channel=std::any_of(lots.begin(),lots.end(),[&](const auto& c) {
                if(c.kind!=titan::CoverKind::NorthApproach) return false;
                const auto cut=titan::crossing::reserve(c);
                return std::abs(point.x-cut.center.x)<=cut.half.x && std::abs(point.z-cut.center.z)<=cut.half.z;
            });
            const bool cliff=titan::touchesCliff(Arena(i),point);
            const bool blocked=cliff || channel;
            check(ridge(ink)==blocked && ridge(paper)==blocked,"Radar ridge or channel footprint",arenaCodes[i]);
            if(blocked) {
                // Roads deliberately cross repairable channels, never solid cliffs.
                check(!cliff || (depth<0 && surfaceAt(Arena(i),point)!=Surface::Road),
                      "Ridge on road or water",arenaCodes[i]);
                ++dry;
                continue;
            }
            const bool water=ink!=rgb(0x172b33) && ink!=rgb(0x334651) && ink!=rgb(0x3b342d);
            check(water==(depth>0),"Radar and shore disagree",arenaCodes[i]);
            if(!water) {
                const auto surface=surfaceAt(Arena(i),point);
                check((ink==rgb(0x334651))==(surface==Surface::Road),"Missing radar road",arenaCodes[i]);
                if(surface==Surface::Road) check(paper==rgb(0x384448),"Missing preview road",arenaCodes[i]);
                check((ink==rgb(0x3b342d))==(surface==Surface::Mud),"Missing radar mud",arenaCodes[i]);
            }
            if(water) ++wet;
            else ++dry;
        }
        check(wet && dry,"Missing coast",arenaCodes[i]);
    }
}

void checkRadarProjection() {
    Hud hud;
    std::vector<OverlayVertex> vertices;
    hud.vertices=&vertices;
    for(float scale:{.66f,1.f,1.32f}) for(int turn=0;turn<4;++turn) {
        Camera camera;
        camera.turn=turn;
        camera.width=1600*scale;
        camera.height=900*scale;
        camera.sidebar=330*scale;
        const Rect panel{camera.width-316*scale,52*scale,302*scale,179*scale};
        const RadarProjection radar(camera,panel);
        check(!radar.contains({panel.x+1,panel.y+1}),"Empty radar corner accepts clicks");
        check(radar.contains(radar.center),"Radar center rejects clicks");
        // A ground-plane displacement must point in the same direction in
        // the fixed camera and on the radar, including after a turn.
        for(int x=-4;x<=4;++x) for(int z=-4;z<=4;++z) {
            const Vec3 point{kLimit*x/4.f,0,kLimit*z/4.f};
            const auto mapped=radar.project(point);
            check(radar.contains(mapped) && panel.contains(mapped),"Map point outside radar");
            check(length(radar.unproject(mapped)-point)<.01f,"Radar click round trip");
            if(x || z) {
                const auto expected=normalize(camera.screen(point)-camera.screen({}));
                check(length(normalize(mapped-radar.center)-expected)<.0001f,"Radar orientation");
            }
        }
        for(int i=0;i<arenaCount;++i) {
            vertices.clear();
            hud.radarImage(radar,Arena(i));
            const auto uv=Hud::radarUV(Arena(i));
            check(vertices.size()==6,"Expected one radar texture quad");
            for(auto& vertex:vertices) {
                const float x=(vertex.uv.x*Atlas::width-uv.x)/uv.w;
                const float z=(vertex.uv.y*Atlas::height-uv.y)/uv.h;
                const Vec3 point{(2*x-1)*kLimit,0,(2*z-1)*kLimit};
                check(length(radar.unproject(vertex.position)-point)<.01f,"Coast and markers misaligned");
            }
        }
        const auto footprint=radar.footprint(camera);
        check(footprint.size()==4,"Incomplete tactical camera outline");
        for(auto point:footprint) {
            const auto pixel=camera.screen(radar.unproject(point));
            const float dx=std::min(std::abs(pixel.x),std::abs(pixel.x-camera.width+camera.sidebar));
            const float dy=std::min(std::abs(pixel.y),std::abs(pixel.y-camera.height));
            check(dx<.03f && dy<.03f,"Perspective camera corner mismatch");
        }
        camera.center({kLimit-8,0,kLimit-5});
        const auto clipped=radar.footprint(camera);
        check(clipped.size()>=3,"Missing edge camera view");
        for(auto p:clipped) check(radar.contains(p),"Camera outline outside radar");
    }
}

void checkConstructionLabel(const Hud& hud) {
    auto c=std::make_unique<Client>();
    c->audio.mute(true);
    c->reset(Arena::Pier);
    c->hud=hud;
    c->hud.vertices=&c->frame.overlay;
    c->staging=false;
    c->selected.clear();
    auto& site=c->battle.buildings.front();
    site.progress=.5f;
    const auto anchor=site.pos+Vec3{0,2*spec(site.type).half.y+1,0};
    c->camera.center(anchor);
    for(Vec2 size:{Vec2{960,540},Vec2{3440,1440}}) {
        c->camera.resize(size.x,size.y);
        c->camera.sidebar=330*c->scale();
        const auto p=c->camera.screen(anchor);
        for(int language=0;language<int(Language::Count);++language) {
            c->profile.language=Language(language);
            auto& vertices=c->frame.overlay;
            vertices.clear();
            c->drawHud();
            bool outline=false,fill=false;
            for(size_t i=0;i<vertices.size();i+=3) {
                const auto& a=vertices[i];
                const auto& b=vertices[i+1];
                const auto& d=vertices[i+2];
                const auto center=((a.position+b.position+d.position)/3.f-p)/c->scale();
                if(std::abs(center.x)>119 || center.y< -33 || center.y> -8) continue;
                check(length(a.uv-b.uv)+length(a.uv-d.uv)>0,"Solid background behind construction label");
                if(a.color==rgb(0x000000)) outline=true;
                if(a.color==chrome::hint) fill=true;
            }
            check(outline && fill,"Missing construction text or outline");
        }
    }
}

void checkText() {
    constexpr std::string_view letters =
        "АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯабвгдеёжзийклмнопрстуфхцчшщъыьэюя"
        "ҐЄІЇґєії’ʼÄÖÜäöüßÀÂÆÇÉÈÊËÎÏÔŒÙÛÜŸàâæçéèêëîïôœùûüÿÑñÁÍÓÚáíóú¿¡ÌÒìò«»–—…";
    check(Hud::supports(letters), "Missing alphabet characters");
    for (auto invalid : {"\x80", "\xc0\xaf", "\xc2", "\xd0!", "\xe0\x80\x80", "\xe2\x82",
                         "\xed\xa0\x80", "\xf0\x80\x80\x80", "\xf4\x90\x80\x80", "\xff"})
        check(!Hud::supports(invalid), "Malformed UTF-8 accepted");

    // Test the generated atlas in memory without a window or Vulkan device.
    Hud hud;
    const auto atlas = hud.makeAtlas();
    checkRadar(atlas);
    checkConstructionLabel(hud);
    check(atlas.pixels.front() == 0xffffffffu, "Solid texel");
    std::vector<OverlayVertex> vertices;
    hud.vertices = &vertices;
    hud.text(10,20,18,"Штаб · Étage",white);
    const auto face=vertices;
    vertices.clear();
    hud.outlinedText(10,20,18,"Штаб · Étage",white,true,2.f);
    check(!face.empty() && vertices.size()==9*face.size(),"Outlined text layers");
    for(size_t i=0;i<face.size();++i) {
        const auto& v=vertices[8*face.size()+i];
        check(v.position==face[i].position && v.uv==face[i].uv && v.color==white &&
              vertices[i].color==rgb(0),"Outlined label face changed");
    }
    vertices.clear();
    const auto checkIcon = [&](std::string_view key) {
        for (int i = 0; i < int(Language::Count); ++i) {
            const auto card = tr(key,Language(i));
            check(!card.empty() && Hud::supports(card), "Invalid card label", key);
            check(hud.measure(14.f,card,true) <= 277.f, "Name cannot fit the purchase tooltip", card);
        }
        check(!vertices.empty() && vertices.size()%3 == 0, "Missing icon geometry", key);
        for (auto v : vertices)
            check(v.position.x >= 0 && v.position.y >= 0 && v.position.x <= 42 && v.position.y <= 42,
                  "Icon extends beyond its tile", key);
        vertices.clear();
    };
    for (int i = 0; i < int(Structure::Count); ++i) {
        hud.buildingIcon(i, {21,21}, 42, white);
        checkIcon(spec(Structure(i)).name);
    }
    for (int i = 0; i <= int(Role::Custom); ++i) {
        hud.roleIcon(i, {21,21}, 42, white);
        checkIcon(spec(Role(i)).name);
    }
    std::vector<int> tiles;
    const auto checkPortrait=[&]() {
        check(vertices.size()==6, "Expected portrait quad");
        const auto a=vertices.front(), b=vertices[2];
        check(a.position.x==0 && a.position.y==0 && b.position.x==72 && b.position.y==72,
              "Portrait does not fill the purchase tile");
        const int x=int(a.uv.x*Atlas::width), y=int(a.uv.y*Atlas::height);
        constexpr int edge=Atlas::portraitTile-2;
        check(x>=0 && y>=Atlas::portraitsY && x+edge<=Atlas::width && y+edge<=Atlas::height &&
              std::abs((b.uv.x-a.uv.x)*Atlas::width-edge)<.01f &&
              std::abs((b.uv.y-a.uv.y)*Atlas::height-edge)<.01f,
              "Purchase portrait outside atlas");
        const int tile=y*Atlas::width+x;
        check(std::find(tiles.begin(),tiles.end(),tile)==tiles.end(), "Duplicate purchase tile");
        tiles.push_back(tile);
        check((atlas.pixels[tile+edge/2*Atlas::width+edge/2]>>24)==255, "Missing portrait");
        vertices.clear();
    };
    for(int i=0;i<int(Structure::Count);++i) {
        hud.portrait({0,0,72,72},Structure(i));
        checkPortrait();
    }
    for(int i=0;i<int(Role::Custom);++i) {
        hud.portrait({0,0,72,72},Role(i),spec(Role(i)).design);
        checkPortrait();
    }
    for (bool bold : {false,true}) {
        for (float size : {10.f,12.f,40.f}) {
            vertices.clear();
            hud.text(0,0,size,letters,white,0,bold);
            const auto count = std::count_if(letters.begin(), letters.end(),
                [](unsigned char c) { return (c & 0xc0) != 0x80; });
            check(hud.measure(size,letters,bold) > 0 && vertices.size() == std::size_t(count)*6,
                  "Expected one textured quad per Unicode scalar");
            for (std::size_t i = 0; i < vertices.size(); i += 6) {
                const Vec2 a = vertices[i].uv, b = vertices[i+2].uv;
                check(a.x >= 0 && a.y >= 0 && b.x <= 1 && b.y <= 1, "Invalid glyph bounds");
                bool visible = false;
                for (int y = int(a.y*Atlas::height); !visible && y < int(b.y*Atlas::height); ++y)
                    for (int x = int(a.x*Atlas::width); x < int(b.x*Atlas::width); ++x)
                        if (atlas.pixels[y*Atlas::width+x] >> 24) { visible = true; break; }
                check(visible, "Empty glyph in generated atlas");
            }
        }
    }
}
} // namespace

int main() {
    checkDictionary();
    checkRadarProjection();
    checkText();
    std::cout << tc::translationKeys().size() << " keys checked across "
              << int(tc::Language::Count) << " languages. UTF-8 and font atlas passed.\n";
}
