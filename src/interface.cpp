#include "layout_ui.hpp"
#include "production_icons.hpp"
#include "convoy.hpp"
#include "arena/district.hpp"
#include <cstdio>

namespace tc {
namespace {
constexpr Ink bg=chrome::panel,shade=rgb(0x0b0e0f,206),line=chrome::border,
    steel=chrome::button(false), faint=rgb(0x333e47), active=chrome::button(true);
constexpr Ink mineral=rgb(0x7dffba), richOre=rgb(0x84ace2);
std::string value(float v) {return std::to_string(int(std::round(v)));}
std::string sizeLabel(Structure type) {
    const auto n=std::to_string(footprint(type));
    return n+"x"+n;
}
constexpr const char* surfaces[]={"Road","Soil","Mud","Water","Sand","Snow","Rubble","Slope","Shallows","Scree","Ice"};
static_assert(std::size(surfaces)==int(Surface::Ice)+1);
constexpr const char* traction[]={"Fast on roads, slow in mud","Traction on soil and mud",
                                    "Climbs slopes and wades","Land and water"};
constexpr const char* factionHints[]={"Marks targets for friendly artillery.", "R to anchor for siege fire.",
                                      "R to repair units and recover scrap."};
Role portraitRole(Role r,Doctrine side) {
    return (r==Role::Helicopter || r==Role::Bomber) && side==Doctrine::Caravan?Role::Rotorcraft:r;
}
bool waitingToLaunch(const Building& b) {
    return b.type==Structure::Shipyard && !b.queue.empty() && b.queue.front().progress>=1.f;
}
template<class T>
std::string title(const Client& c,const T& item) {
    if(!item.planName.empty()) return item.planName;
    if(item.role==Role::Custom) return std::string(c.t(spec(item.design).name));
    if(item.role==Role::Gunboat && item.design.left!=0) return std::string(c.t(spec(item.design).name));
    if(item.role==Role::Helicopter && item.design.left==0 && c.battle.settings.doctrine[0]==Doctrine::Caravan)
        return std::string(c.t("Rotorcraft"));
    if(item.role==Role::Helicopter && item.design.left==2) return std::string(c.t("Bomber"));
    return std::string(c.t(spec(item.role).name));
}
struct HudPaint : LayoutUI {
    Hud& g;
    const Battle& battle;
    bool colorAssist;
    explicit HudPaint(Client& c):LayoutUI(c),g(c.hud),battle(c.battle),colorAssist(c.profile.prefs.colorAssist){}
    Ink team(int player) const {
        if(colorAssist && player>=0 && player<battle.settings.players)
            return player==0?rgb(0x559dff):battle.allied(0,player)?rgb(0x7afaff):rgb(0xffbb39);
        return faction(battle.color(player));
    }
    std::string owner(const Client& c,int player) const {
        if(battle.settings.players==2) return {};
        return "  /  "+std::string(c.t(!player?"You":battle.allied(0,player)?"Ally":"Enemy"))+
            " "+char('A'+battle.settings.alliance[player]);
    }
    void rect(Rect r,Ink color) {g.rect(px(r),color);}
    // Keep an opening onto the scene. The panel and the outer dimmer share
    // the same edges at every interface scale, including fractional widths.
    void surround(Rect r,Rect window,Ink color) {
        const float right=window.x+window.w,bottom=window.y+window.h;
        auto strip=[&](Rect part) {
            if(part.w<=0 || part.h<=0) return;
            if(color==chrome::well) g.enamel(px(part),s);
            rect(part,color==chrome::well?alpha(color,.55f):color);
        };
        strip({r.x,r.y,r.w,window.y-r.y});
        strip({r.x,window.y,window.x-r.x,window.h});
        strip({right,window.y,r.x+r.w-right,window.h});
        strip({r.x,bottom,r.w,r.y+r.h-bottom});
    }
    void boxLine(Rect r,Ink color,float size=1) {g.outline(px(r),color,size*s);}
    void text(float x,float y,float size,std::string_view value,Ink color=white,float align=0,bool bold=true,float space=0) {
        g.text(x*s,y*s,size*s,value,color,align,bold,space*s);
    }
    void fit(Rect r,float size,std::string_view value,Ink color=white,float align=.5f,bool bold=true) {
        float measure=g.measure(size,value,bold);
        if(measure>r.w && r.w>0) size*=r.w/measure;
        text(r.x+r.w*align,r.y+(r.h-size)*.5f,size,value,color,align,bold);
    }
    // Floating text shares the HUD atlas. Stroke the entire line first so a
    // neighboring letter's border never covers the colored face.
    void label(Rect r,float size,std::string_view value,Ink color,float align=.5f,bool bold=true) {
        if(r.x+r.w<0 || r.x>w || r.y+r.h<0 || r.y>h) return;
        const float width=g.measure(size,value,bold);
        if(width>r.w && r.w>0) size*=r.w/width;
        const float x=(r.x+std::max(0.f,r.w-width)*align)*s;
        const float y=(r.y+(r.h-size)*.5f)*s;
        const float radius=std::clamp(size*s*.078f,1.f,2.5f);
        g.outlinedText(x,y,size*s,value,color,bold,radius);
    }
    void stroke(Vec2 a,Vec2 b,float width,Ink color){g.line(a*s,b*s,width*s,color);}
    void bolt(Vec2 p,Ink color) {
        g.tri((p+Vec2{3,-10})*s,(p+Vec2{-8,1})*s,(p+Vec2{3,1})*s,color);
        g.tri((p+Vec2{-2,10})*s,(p+Vec2{9,-3})*s,(p+Vec2{-2,-3})*s,color);
    }
    void diamond(Vec2 p,float r,Ink color) {
        p=p*s;
        Vec2 a{r*s,0},b{0,r*s};
        g.tri(p-a,p-b,p+a,color);
        g.tri(p-a,p+a,p+b,color);
    }
    void panel(Rect r) {g.panel(px(r));}
    void socket(Rect r,Ink fill=chrome::well) {g.recess(px(r),fill);}
    void control(Rect r,Ink fill) {g.control(px(r),fill);}
    Rect tile(Rect r,bool hot,bool locked=false,bool selected=false) {
        control(r,locked?chrome::disabled:hot?active:selected?chrome::selected:steel);
        const float gap=std::min({6.5f,r.w*.12f,r.h*.12f});
        return {r.x+gap,r.y+gap,r.w-2*gap,r.h-2*gap};
    }
    void fastener(Vec2 p,float turn) {
        g.circle(p*s,3.8f*s,rgb(0x090c0c));
        g.circle((p-Vec2{0,.4f})*s,2.95f*s,rgb(0x697071));
        const Vec2 d{2,turn};
        stroke(p-d,p+d,1.3f,rgb(0x1b2022));
    }
    // Segmented bar over a unit or building. The dark cells show the loss.
    void meter(Vec2 top,float width,float value,Ink ink,float height=3.f) {
        const int cells=std::clamp(int(std::lround(width/7.f)),3,14);
        const float step=(width+1)/cells, left=top.x-width/2;
        rect({left-1.5f,top.y-1.5f,width+3,height+3},rgb(0x07090a,224));
        for(int i=0;i<cells;++i) {
            const float x=left+i*step, fill=saturate(value*cells-i);
            if(fill<1) rect({x+(step-1)*fill,top.y,(step-1)*(1-fill),height},rgb(0x3a4043,170));
            if(fill>0) rect({x,top.y,(step-1)*fill,height},ink);
        }
    }
    void accent(Rect r,bool hot) {control(r,chrome::primary(hot));}
    void button(Rect r,bool hot) {control(r,chrome::button(hot));}
    void arrow(Rect r,bool right,Ink ink,bool page=false) {g.arrow(px(r),right,ink,page);}
    void padlock(Vec2 p,Ink ink) {drawPadlock(g,p,ink);}
    void lockedButton(Rect r,std::string_view caption) {
        control(r,chrome::disabled);
        padlock({r.x+16,r.y+r.h*.5f},chrome::muted);
        fit({r.x+28,r.y,r.w-36,r.h},18,caption,chrome::muted);
    }
    void keycap(Rect r,std::string_view label) {
        socket(r);
        fit(r,13,label,dim);
    }
    void relay(const Relay& r,int i,Vec2 p,float size) {
        const bool seen=battle.canSee(0,r.pos);
        auto color=seen?team(r.owner):dim;
        diamond(p,size+2,shade);
        diamond(p,size,color);
        diamond(p,size-2,bg);
        text(p.x,p.y-size*.5f,size, std::string(1,char('A'+i)),color,.5f);
        if(seen && r.progress>0) {
            rect({p.x-size,p.y+size+2,size*2,4},bg);
            rect({p.x-size,p.y+size+2,size*2*r.progress,4},team(r.capturing));
        }
        if(seen && r.contested) text(p.x+size+5,p.y-10,20,"!",red);
    }
};
std::string two(int i) {return (i<10?"0":"")+std::to_string(i);}
// Seven-segment instrument. A fixed pitch keeps the clock from
// shifting as the digits roll over. Long games still show every minute.
void elapsed(HudPaint& ui,float mid,int seconds) {
    const Rect plate{mid-34,24,68,32};
    ui.socket(plate);
    if(seconds>=6000) {
        ui.fit({mid-31,25,62,30},17,two(seconds/60)+":"+two(seconds%60),chrome::hint);
        return;
    }
    constexpr unsigned digits[]{0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    constexpr Rect segment[]={{1,0,8,2},{8,2,2,7},{8,10,2,7},{1,17,8,2},
                              {0,10,2,7},{0,2,2,7},{1,8.5f,8,2}};
    auto digit=[&](float x,int n) {
        for(int i=0;i<7;++i) {
            const auto bar=segment[i];
            ui.rect({mid+x+bar.x,30.5f+bar.y,bar.w,bar.h},digits[n]&(1u<<i)?chrome::hint:rgb(0x28353c));
        }
    };
    digit(-27,seconds/600);
    digit(-14,seconds/60%10);
    digit(4,seconds/10%6);
    digit(17,seconds%10);
    for(float y:{35.f,42.f}) ui.rect({mid-1.25f,y,2.5f,2.5f},chrome::hint);
}

// Use the deployment camera for every card, even when setup was opened
// from a rotated match. Only the terrain is shared between map variants.
void sectorPreview(HudPaint& ui,Rect box,const SectorMap& map,const Skirmish& rules,int humans,int selected=-1,int hovered=-1,const Camera* survey=nullptr) {
    auto& h=ui.g;
    const auto s=ui.s;
    const auto frame=ui.px(box);
    if(!survey) h.rect(frame,chrome::well);
    Camera view;
    view.turn=1;
    view.mapLimit=sectorLimit(map.compact);
    const RadarProjection radar(view,frame);
    h.radarImage(radar,map.arena,true);
    h.terrainMarks(radar.center,radar.east,radar.south,radar.extent,map.terrain);
    if(survey) {
        const auto grid=alpha(ice,.105f);
        for(int i=1;i<12;++i) {
            const float u=box.x+i*box.w/12;
            ui.stroke({u,box.y},{u,box.y+box.h},.8f,grid);
        }
        for(int i=1;i<6;++i) {
            const float v=box.y+i*box.h/6;
            ui.stroke({box.x,v},{box.x+box.w,v},.8f,grid);
        }
        // A 100 m scale along the horizontal screen axis at this projection.
        const float bar=100.f*std::hypot(radar.east.x,radar.south.x)/s;
        const float left=box.x+8, base=box.y+box.h-13;
        for(int i=0;i<4;i++) ui.rect({left+i*bar/4,base,bar/4,5},i%2?chrome::border:white);
        ui.fit({left,base-22,72,20},14,"100 m",white,0);
    }
    const auto& lots=coverFor(map.arena);
    for(int i=0;i<citySiteCount;++i) {
        const auto& lot=lots[i];
        if(!map.visibleLot(i)) continue;
        const Vec2 p=radar.project(lot.center);
        if(lot.kind==CoverKind::NorthApproach) {
            const Vec2 q=radar.project(lots[i+1].center);
            h.line(p,q,2*s,map.altered[i]?mineral:rgb(0x332927));
            continue;
        }
        if(lot.kind==CoverKind::SouthApproach || map.altered[i]) continue;
        const Vec2 a=radar.east*lot.half.x,b=radar.south*lot.half.z;
        const auto kind=map.depot(i);
        const auto ink=kind?serviceInk(kind):lot.kind==CoverKind::Local?rgb(0x253137):rgb(0x202426);
        h.tri(p-a-b,p+a-b,p+a+b,ink);
        h.tri(p-a-b,p+a+b,p-a+b,ink);
    }
    const float k=std::min(1.f,box.h/108.f);
    const int layer=rules.oreLayer();
    for(int i=0;i<map.deposits();++i) {
        const auto p=radar.project(map.ore[layer][i])/s;
        ui.diamond(p,3.8f*k,bg);
        ui.diamond(p,2.7f*k,map.rich[layer][i]?richOre:gold);
    }
    for(auto drill:map.drills) {
        const auto p=radar.project(drill)/s;
        ui.diamond(p,5.f*k,bg);
        ui.diamond(p,4.f*k,mineral);
        ui.diamond(p,2.f*k,bg);
    }
    if(rules.players<2 || rules.players>map.capacity()) return;
    for(const auto& item:map.pieces) for(int j=0;j<rules.players;++j) if(rules.startIndex(j)==item.pad) {
        const auto p=radar.project(item.pos);
        const auto size=(item.unit?2.f:3.f)*s*k;
        h.rect({p.x-size,p.y-size,size*2,size*2},faction(rules.colors[j]));
    }
    if(survey) {
        const auto polygon=radar.footprint(*survey);
        for(size_t i=0;i<polygon.size();++i) {
            const auto a=polygon[i],b=polygon[(i+1)%polygon.size()];
            h.line(a,b,3.f*s,chrome::well);
            h.line(a,b,1.35f*s,white);
        }
    }
    const int markers=box.h>200?map.capacity():rules.players;
    for(int i=0;i<markers;++i) {
        const auto pad=rules.startIndex(i);
        if(pad<0 || pad>=maxPlayers) continue;
        const auto p=radar.project(map.starts[pad]);
        const bool vacant=i>=rules.players;
        const float radius=vacant?10.f:box.h>200?13.5f:humans<0?4.5f:8.f;
        const auto color=humans<0?white:faction(rules.colors[i]);
        h.circle(p,(radius+1.6f)*s,bg);
        if(vacant) {
            h.ring(p,(radius-1.f)*s,1.5f*s,chrome::hint);
            h.line(p-Vec2{4,0}*s,p+Vec2{4,0}*s,s*1.6f,white);
            h.line(p-Vec2{0,4}*s,p+Vec2{0,4}*s,s*1.6f,white);
        } else h.circle(p,radius*s,color);
        if(box.h<200 && humans>0 && (humans&(1<<i)))
            h.ring(p,(radius+1.6f)*s,s*1.2f,white);
        if(i==selected || i==hovered)
            h.ring(p,(radius+4.f)*s,(i==selected?2.8f:1.6f)*s,white);
        const auto q=p/s;
        if(!vacant && humans>=0) ui.fit({q.x-radius,q.y-radius,2*radius,2*radius},1.42f*radius,
                             std::to_string(i+1),rgb(0x080c10));
    }
}

bool bearingVisible(const Battle& battle,const Effect& e) {
    return e.kind==Fx::CounterPing && e.age<e.duration &&
           battle.allied(0,e.team) && !battle.jammed(0,e.from);
}

void minimapContent(Client& c, HudPaint& ui) {
    auto& h=c.hud;
    auto& b=c.battle;
    auto s=ui.s;
    const Rect map=c.minimap();
    const RadarProjection radar(c.camera,map);
    h.rect(map,chrome::well);
    for(float i=1;i<16;++i) {
        const float u=map.x+i*map.w/16.f;
        h.line({u,map.y},{u,map.y+map.h},.55f*s,alpha(ice,.065f));
    }
    for(float i=1;i<10;++i) {
        const float v=map.y+i*map.h/10.f;
        h.line({map.x,v},{map.x+map.w,v},.55f*s,alpha(ice,.065f));
    }
    h.radarImage(radar,b.arena);
    if(b.landform) h.terrainMarks(radar.center,radar.east,radar.south,radar.extent,b.landform->stamps,false);
    const float extent=radar.extent;
    auto corner=radar.project({-extent,0,-extent});
    for(Vec3 p:{Vec3{extent,0,-extent},{extent,0,extent},{-extent,0,extent},{-extent,0,-extent}}) {
        const auto next=radar.project(p);
        h.line(corner,next,1.3f*s,rgb(0x4f555a));
        corner=next;
    }
    for(int i=1;i<6;i++) {
        const float t=extent*(i/3.f-1.f);
        h.line(radar.project({t,0,-extent}),radar.project({t,0,extent}),1,alpha(dim,.13f));
        h.line(radar.project({-extent,0,t}),radar.project({extent,0,t}),1,alpha(dim,.13f));
    }
    const auto& terrain=coverFor(b.ground());
    const auto& original=coverFor(b.arena);
    const auto drawLot=[&](const titan::Cover& cover) {
        const auto p=radar.project(cover.center);
        const auto x=radar.east*cover.half.x,z=radar.south*cover.half.z;
        h.tri(p-x-z,p+x-z,p+x+z,rgb(0x4b5155));
        h.tri(p-x-z,p+x+z,p-x+z,rgb(0x4b5155));
    };
    for(auto& cover:terrain) {
        if(std::abs(cover.center.x)+cover.half.x>extent || std::abs(cover.center.z)+cover.half.z>extent) continue;
        const int lot=int(&cover-terrain.data());
        const auto& base=original[lot];
        if(base.kind!=cover.kind && std::abs(base.center.x)+base.half.x<=extent &&
           std::abs(base.center.z)+base.half.z<=extent) drawLot(base);
        if(b.coverActive(lot,true)) drawLot(cover);
    }
    for(size_t i=0;i<b.fields.size();++i) {
        const auto& f=b.fields[i];
        if(!b.explored(0,f.pos)) continue;
        const int known=b.canSee(0,f.pos)?f.amount:i<b.knownOre.size()?b.knownOre[i]:-1;
        if(known<=0) continue;
        auto p=radar.project(f.pos)/s;
        ui.diamond(p,1.3f,alpha(f.rich?richOre:gold,.84f));
    }
    h.radarFog(radar,b);
    for(int i=0;i<2;++i) {
        const auto& yard=b.works[i];
        if(!yard.active || !b.canSee(0,yard.pos)) continue;
        const auto p=radar.project(yard.pos)/s;
        ui.diamond(p,10,bg);
        ui.label({p.x-6,p.y-7,12,14},11,i?"H":"F",chrome::hint);
    }
    for(int i=0;i<citySiteCount;++i) {
        const auto& site=b.city[i];
        if(!(site.bridge || site.depot || site.owner>=0)) continue;
        if(std::max(std::abs(terrain[i].center.x),std::abs(terrain[i].center.z))>extent) continue;
        const bool seen=b.cityVisible(0,i);
        if(!seen && !b.explored(0,terrain[i].center)) continue;
        const Vec2 p=radar.project(terrain[i].center)/s;
        if(site.depot && b.coverActive(i,true)) {
            const auto ink=seen && site.owner>=0?ui.team(site.owner):white;
            serviceMarker(ui.g,p*s,9*s,site.depot,ink);
        } else if(!site.bridge && site.owner>=0 && seen) {
            ui.diamond(p,5,bg);
            ui.diamond(p,3.8f,ui.team(site.owner));
        } else if(site.bridge && terrain[i].kind==CoverKind::NorthApproach && i+1<citySiteCount) {
            const auto q=radar.project(terrain[i+1].center)/s;
            const auto center=(p+q)*.5f;
            const auto ink=b.coverActive(i,true)?chrome::hint:mineral;
            ui.diamond(center,5,bg);
            ui.stroke(center-Vec2{2,1},center+Vec2{2,1},2,ink);
        }
    }
    const auto polygon=radar.footprint(c.camera);
    for(size_t i=2;i<polygon.size();i++)
        h.tri(polygon.front(),polygon[i-1],polygon[i],alpha(ice,.075f));
    for(auto& obj:b.buildings) {
        if(!b.allied(0,obj.team) && (!b.canSee(0,obj.pos) ||
           (!b.radar[0] && !b.defeated[0] && obj.type!=Structure::HQ))) continue;
        auto p=radar.project(obj.pos)/s;
        const bool hq=obj.type==Structure::HQ;
        const float w=hq?5.8f:2.5f;
        ui.rect({p.x-w,p.y-w*.6f,2*w,1.2f*w},ui.team(obj.team));
        if(hq) {
            ui.rect({p.x-2,p.y-2,4,4},bg);
            if(b.allied(0,obj.team)) ui.boxLine({p.x-w-1,p.y-w*.6f-1,2*w+2,1.2f*w+2},obj.team?mineral:white);
        }
    }
    for(auto& u:b.units) {
        if(!b.allied(0,u.team) && (!b.canSeeUnit(0,u) || (!b.radar[0] && !b.defeated[0]))) continue;
        auto p=radar.project(u.pos);
        if(mobility(u)==Mobility::Water) {
            const auto v=normalize(radar.direction({std::sin(u.baseYaw),0,-std::cos(u.baseYaw)}));
            const Vec2 across{-v.y,v.x};
            const auto clip=[&](Vec2 q) {
                return Vec2{std::clamp(q.x,map.x,map.x+map.w),std::clamp(q.y,map.y,map.y+map.h)};
            };
            const auto vessel=[&](float extent,Ink color) {
                auto tail=p-v*(extent*.7f*s);
                auto edge=across*(extent*.8f*s);
                h.tri(clip(p+v*(extent*1.35f*s)),clip(tail-edge),clip(tail+edge),color);
            };
            vessel(4.2f,bg);
            vessel(3.f,ui.team(u.team));
            continue;
        }
        h.circle(p,2.5f*s,bg);
        h.circle(p,1.8f*s,ui.team(u.team));
    }
    for(int i=0;i<drillCount;i++) if(b.explored(0,b.relays[i].pos))
        ui.relay(b.relays[i],i,radar.project(b.relays[i].pos)/s,10);
    if(c.placing==Structure::Shipyard) for(Vec3 site:c.berths) {
        const auto p=radar.project(site);
        h.circle(p,3.5f*s,bg);
        h.circle(p,2.5f*s,mineral);
    }
    if(!polygon.empty()) {
        auto prev=polygon.back();
        for(auto p:polygon) {
            h.line(prev,p,2.7f*s,alpha(bg,.65f));
            h.line(prev,p,1.25f*s,alpha(white,.86f));
            prev=p;
        }
    }
    if(const auto* site=c.rallyProducer();site && site->rallySet) {
        const auto start=radar.project(site->pos),end=radar.project(site->rally);
        const auto ink=site->rallyBlocked?red:chrome::hint;
        h.line(start,end,2.4f*s,shade);
        h.line(start,end,s,ink);
        ui.diamond(end/s,6,bg);
        ui.diamond(end/s,4.5f,ink);
        ui.diamond(end/s,2,bg);
    }
    // A long-range detector often covers the entire viewport. The minimap
    // keeps its actual reach visible while placing a site or moving a truck.
    const auto footprintRing=[&](Vec3 origin,bool online) {
        auto prev=origin+Vec3{counterRadius,0,0};
        const auto inside=[&](Vec3 p){return std::max(std::abs(p.x),std::abs(p.z))<=extent;};
        for(int i=1;i<=96;i++) {
            const float a=i*(2.f*titan::kPi<float>/96.f);
            const auto next=origin+Vec3{std::cos(a),0,std::sin(a)}*counterRadius;
            if(inside(prev) && inside(next) && (online || (i/2)%2))
                h.line(radar.project(prev),radar.project(next),1.25f*s,online?mineral:dim);
            prev=next;
        }
    };
    if(c.placing==Structure::CounterBattery && c.action(c.cursor)==None)
        footprintRing(c.buildPoint(),!b.lowPower() && !b.canBuild(c.placing,c.buildPoint()));
    else if(const auto* sensor=b.building(c.selectedBuilding);sensor && sensor->type==Structure::CounterBattery)
        footprintRing(sensor->pos,!sensor->disabled && sensor->progress>=1 && !b.lowPower(sensor->team));
    else if(c.selected.size()==1)
        if(const auto* truck=b.find(c.selected.front());truck && counterTruck(truck->role))
            footprintRing(truck->pos,truck->deployment>=1 && truck->deploying);
    for(const auto& e:b.effects) if(bearingVisible(b,e)) {
        const auto p=radar.project(e.from);
        const float radius=(4.f+5.f*std::fmod(e.age,1.f))*s;
        h.ring(p,radius,3.f*s,shade);
        h.ring(p,radius,1.5f*s,red);
        h.circle(p,1.65f*s,white);
    }
    // The map stays unobstructed. Bearing ticks are confined to the rim.
    h.outline(map,rgb(0x465b5c));
    for(float dx:{-1.f,1.f}) for(float dy:{-1.f,1.f}) {
        const Vec2 p{map.x+(dx<0?map.w:0),map.y+(dy<0?map.h:0)};
        h.line(p,p+Vec2{dx*12*s,0},2*s,b.radar[0]?ice:dim);
        h.line(p,p+Vec2{0,dy*12*s},2*s,b.radar[0]?ice:dim);
    }
    for(int j=1;j<24;j++) for(int k:{0,1}) {
        const float u=map.x+map.w*j/24;
        const float v=map.y+map.h*k;
        h.line({u,v},{u,v+(k?-s:s)*(j%6?2.2f:5.f)},s,alpha(dim,.62f));
    }
    for(int j=1;j<14;j++) for(int k:{0,1}) {
        const float u=map.x+map.w*k,v=map.y+map.h*j/14;
        h.line({u,v},{u+(k?-s:s)*(j==7?6.f:2.4f),v},s,alpha(ice,.57f));
    }
}

// Show buildable shore positions and the direction vessels will launch.
void shipyardGuide(Client& c,HudPaint& ui,bool overUI) {
    const auto point=c.buildPoint();
    const auto reason=c.battle.canBuild(Structure::Shipyard,point);
    const bool ready=!overUI && !reason;
    for(Vec3 site:c.berths) {
        if(ready && length(site-point)<12.f) continue;
        const auto p=c.camera.screen(site);
        if(p.x<0 || p.y<0 || p.x>ui.side*ui.s || p.y>ui.h*ui.s) continue;
        const float radius=std::min(18.f*ui.s,5.4f*c.camera.ppm(site));
        ui.g.circle(p,radius,shade);
        ui.g.ring(p,radius,2.f*ui.s,mineral);
        ui.g.buildingIcon(int(Structure::Shipyard),p,radius*1.35f,mineral);
    }
    if(!ready) return;
    const auto from=c.camera.screen(point);
    const auto to=c.camera.screen(c.battle.launchPoint(point));
    const auto v=normalize(to-from);
    const Vec2 n{-v.y,v.x};
    const float r=std::min(14.f*ui.s,.16f*length(to-from));
    const auto neck=to-v*r;
    ui.g.line(lerp(from,to,.52f),neck,r*.62f,bg);
    ui.g.line(lerp(from,to,.52f),neck,r*.32f,mineral);
    ui.g.tri(to+v*(.26f*r),neck-v*(.14f*r)+n*(.96f*r),neck-v*(.14f*r)-n*(.96f*r),bg);
    ui.g.tri(to,neck+n*(.67f*r),neck-n*(.67f*r),mineral);
}

// Draw a shared edge once. The corners use the same terrain heights and
// snapped center as the 3D preview, including on the waterline.
void placement(Client& c,HudPaint& ui,const Unit* crawler=nullptr) {
    const auto point=crawler?snapBuild(deploymentType(crawler->role),crawler->pos):c.buildPoint();
    if(!crawler && wallType(c.placing)) {
        const auto plan=c.battle.wallPlan(c.wallAnchor,point);
        const int existing=c.wallAt(point);
        // Project translucent wall volumes without writing depth. Even the
        // rear edge of an invalid segment is legible through a tall obstacle.
        for(int i=0;i<(existing>=0?1:plan.count);++i) {
            const auto o=existing>=0?point:plan.cells[i];
            const auto color=existing>=0?ice:plan.blocked[i]?red:plan.issue?chrome::hint:mineral;
            Vec2 lo[4],hi[4];
            for(int j=0;j<4;++j) {
                const auto p=onGround(c.battle.ground(),o+Vec3{j==0||j==3?-5.f:5.f,0,j<2?-5.f:5.f});
                lo[j]=c.camera.screen(p);
                hi[j]=c.camera.screen(p+Vec3{0,4.5f,0});
            }
            for(int j=0;j<4;++j) {
                const int k=(j+1)%4;
                ui.g.tri(lo[j],lo[k],hi[j],alpha(color,.16f));
                ui.g.tri(hi[j],lo[k],hi[k],alpha(color,.16f));
                ui.g.line(hi[j],hi[k],1.6f*ui.s,color);
                ui.g.line(lo[j],hi[j],ui.s,color);
            }
            ui.g.tri(hi[0],hi[1],hi[2],alpha(color,.28f));
            ui.g.tri(hi[0],hi[2],hi[3],alpha(color,.28f));
        }
        return;
    }
    const int count=footprint(crawler?deploymentType(crawler->role):c.placing);
    const auto ink=(crawler?c.battle.deployIssue(crawler->id):c.battle.canBuild(c.placing,point))?red:mineral;
    auto corner=[&](int i,int j) {
        return c.camera.screen(onGround(c.battle.ground(),point+
            Vec3{(i-count*.5f)*buildCell,0,(j-count*.5f)*buildCell}));
    };
    auto edge=[&](Vec2 a,Vec2 b,bool outside) {
        ui.g.line(a,b,(outside?4.f:2.f)*ui.s,alpha(bg,.65f));
        ui.g.line(a,b,(outside?2.3f:1.f)*ui.s,alpha(ink,outside?.97f:.74f));
    };
    for(int j=0;j<count;++j) for(int i=0;i<count;++i) {
        const auto a=corner(i,j),b=corner(i+1,j),d=corner(i,j+1),e=corner(i+1,j+1);
        ui.g.tri(a,b,d,alpha(ink,.10f));
        ui.g.tri(d,b,e,alpha(ink,.10f));
        edge(a,b,j==0);edge(a,d,i==0);
        if(i+1==count) edge(b,e,true);
        if(j+1==count) edge(d,e,true);
    }
}

// A pennant marks an occupied roof on both sides of the front. The number
// stays readable against snow, masonry and the dark side of a tower.
void garrisonFlag(HudPaint& ui,Vec2 p,int id) {
    const auto& b=ui.battle;
    const int owner=b.shelterOwner(id);
    const auto ink=owner<0?white:ui.team(owner);
    const int count=b.occupants(id);
    if(count) {
        p.x-=31;
        auto a=p+Vec2{0,6},end=p+Vec2{0,-12};
        ui.stroke(a,end,4,bg);
        ui.stroke(a,end,1.8f,white);
        for(int pass=0;pass<2;++pass) {
            const auto color=pass?ink:bg;
            const float edge=pass?0.f:1.6f;
            Vec2 lo=p+Vec2{1,-11-edge},hi=p+Vec2{1,1+edge};
            const Vec2 tail=lo+Vec2{19+edge,0},tip=hi+Vec2{19+edge,0},mid=p+Vec2{15-edge,-5};
            auto tri=[&](Vec2 x,Vec2 y,Vec2 z){ui.g.tri(x*ui.s,y*ui.s,z*ui.s,color);};
            tri(lo,tail,mid);tri(lo,mid,hi);tri(mid,tip,hi);
        }
        p.x+=44;
    }
    ui.label({p.x-22,p.y-13,44,21},15,std::to_string(count)+"/"+std::to_string(b.seats(id)),ink);
}
void cityOverlay(Client& c,HudPaint& ui,int focus,const auto& marked) {
    for(int i=0;i<2;++i) {
        const auto& yard=c.battle.works[i];
        if(!yard.active || !c.battle.canSee(0,yard.pos)) continue;
        const auto point=yard.pos+Vec3{0,2*spec(worksType(i)).half.y+6.f,0};
        const auto p=c.camera.screen(point)/ui.s;
        if(p.x<12 || p.x>ui.side-12 || p.y<64 || p.y>ui.h-20) continue;
        const auto tint=yard.claimant<0?chrome::hint:ui.team(yard.claimant);
        ui.label({p.x-83,p.y-13,166,24},16,c.t(i?"Neutral airfield":"Neutral factory"),tint);
        if(yard.heldTicks>0)
            ui.meter({p.x,p.y+13},81,float(yard.heldTicks)/claimTicks,tint,3.f);
        else if(length(c.cursor/ui.s-p)<68)
            ui.label({p.x-86,p.y+7,172,18},13,c.t("Hold to capture"),white);
        if(!yard.heldTicks && length(c.cursor/ui.s-p)>68) continue;
        auto at=[&](int n) {
            const float a=n*(2*titan::kPi<float>/48);
            return c.camera.screen(onGround(c.battle.ground(),yard.pos+
                Vec3{std::cos(a)*claimRange,0,std::sin(a)*claimRange}));
        };
        for(int n=0;n<48;n+=2) ui.g.line(at(n),at(n+1),1.5f*ui.s,tint);
    }
    const auto& b=c.battle;
    const auto& lots=coverFor(b.ground());
    const bool engineer=std::any_of(c.selected.begin(),c.selected.end(),[&](int id) {
        const auto* u=b.find(id);
        return u && u->role==Role::Engineer;
    });
    for(int i=0;i<citySiteCount;++i) {
        const auto& site=b.city[i];
        if(!site.bridge && site.hp<=0) continue;
        const int id=cityTargetBase+i;
        const bool hot=i==focus || c.selectedBuilding==id;
        const bool occupied=!site.depot && site.owner>=0;
        if(!hot && !occupied && !site.depot && (site.bridge ? site.open || (site.worker<0 && !engineer) : site.hp==site.maxHp))
            continue;
        const auto& box=lots[i];
        if(!b.cityVisible(0,i)) continue;
        // Both approaches share one operation. Show a single progress label
        // above the hovered side or the one occupied by the Engineer.
        if(site.bridge && !hot) {
            const int paired=i+(box.kind==CoverKind::NorthApproach?1:-1);
            if(focus==paired) continue;
            const auto* worker=b.find(site.worker);
            if(worker && worker->crossing==paired && b.cityVisible(0,paired)) continue;
            if(!worker && paired<i && b.cityVisible(0,paired)) continue;
        }
        const auto ground=onGround(b.ground(),box.center);
        auto at=ground;
        if(!site.open) at.y=std::max(at.y+3.f,2*damagedPlot(b.ground(),box,site.stage(),site.depot).half.y);
        const auto p=c.camera.screen(at+Vec3{0,2,0})/ui.s;
        if(p.x<12 || p.x>ui.side-12 || p.y<64 || p.y>ui.h-20) continue;
        if(site.owner>=0) marked(id,site.owner,ground+Vec3{0,box.half.y,0});
        const auto owner=site.owner>=0?ui.team(site.owner):white;
        if(site.depot) {
            serviceMarker(ui.g,p*ui.s,13*ui.s,site.depot,owner);
            if(site.contested) ui.label({p.x+14,p.y-11,14,20},20,"!",red,0);
        }
        const bool capacity=!site.depot && !site.bridge && (occupied || hot);
        const float bar=p.y-(site.depot?21:8);
        if(capacity) garrisonFlag(ui,{p.x,bar-12},id);
        if((!site.bridge || site.open) && (hot || occupied || site.hp<site.maxHp)) {
            ui.meter({p.x,bar+1.5f},60,saturate(site.hp/site.maxHp),site.depot || occupied?owner:chrome::hint,2.5f);
        }
        if(!site.open && (site.progress>0 || (site.bridge && site.worker>=0))) {
            ui.rect({p.x-37,bar-10,74,8},bg);
            const auto ink=site.contested?red:site.capturing>=0?ui.team(site.capturing):ice;
            ui.rect({p.x-35,bar-8,70*saturate(site.progress),4},ink);
        }
        if(!hot && !(site.bridge && !site.open && (site.worker>=0 || engineer))) continue;
        std::string name(c.t(site.bridge?(site.open?"Crossing open":"Rebuild crossing"):
                             site.depot?serviceName(site.depot):occupied?"Garrison":"Civilian building"));
        if(!site.bridge || site.open) name+="   "+value(site.hp);
        if((site.bridge && site.worker>=0) || site.capturing>=0) name+="   "+value(100*site.progress)+"%";
        if(site.contested) name+="   !";
        const bool friendly=site.depot && b.allied(0,site.owner);
        const float width=std::clamp(ui.g.measure(15,name)+24.f,site.depot?192.f:142.f,245.f);
        const float left=std::clamp(p.x-width/2,4.f,ui.side-4-width);
        const float height=site.depot?(friendly?71.f:92.f):28.f;
        const float top=std::max(68.f,bar-height-(capacity?24.f:13.f));
        ui.label({left+5,top+2,width-10,24},15,name,site.contested?red:site.depot || occupied?owner:ice);
        if(site.depot) {
            const auto group=site.depot==Hospital?"Human infantry":
                             site.depot==DryDock?"Ships and submarines":"Vehicles and bots";
            const float distance=friendly?depotServiceRadius(site.depot):depotRadius(site.depot);
            const auto status=friendly?(site.worker>=0?(site.depot==Hospital?"Healing":"Repairing"):"Right click"):
                              site.capturing>=0?"Capture":"Right-click to capture";
            ui.label({left+5,top+25,width-10,20},14,c.t(group),ice);
            const auto lineText=std::string(c.t(status))+"  "+value(distance)+" "+std::string(c.t("m"));
            ui.label({left+5,top+46,width-10,20},14,lineText,mineral);
            if(!friendly) ui.label({left+5,top+67,width-10,20},14,c.bindingHint("T + click to demolish"),chrome::hint);
        }
    }
}

void orderLeg(Client& c,HudPaint& ui,Vec3 from,Vec3 point,Ink color,bool flag=false) {
    Vec2 a,p;
    if(!c.camera.segment(from,point,a,p)) return;
    const auto s=ui.s;
    const int n=std::max(1,int(length(p-a)/(13*s)));
    // A long route can be thousands of dashes beyond the screen.
    // Emit only its visible interval, preserving dash phase.
    float begin=0.f,end=1.f;
    auto clip=[&](float start,float delta,float upper) {
        if(std::abs(delta)<.001f) {
            if(start<0 || start>upper) end=-1;
            return;
        }
        const float t0=-start/delta,t1=(upper-start)/delta;
        begin=std::max(begin,std::min(t0,t1));
        end=std::min(end,std::max(t0,t1));
    };
    clip(a.x,p.x-a.x,ui.side*s);
    clip(a.y,p.y-a.y,ui.h*s);
    if(begin>=end) return;
    for(int j=int(begin*n);j<int(std::ceil(end*n));++j) {
        if(!flag && !c.battle.explored(0,lerp(from,point,float(j)/n))) continue;
        const Vec2 head=lerp(a,p,float(j)/n), tail=lerp(a,p,(j+.51f)/n);
        if(flag) ui.g.line(head,tail,3.8f*s,shade);
        ui.g.line(head,tail,(flag?1.8f:1.25f)*s,alpha(color,flag?.94f:.6f));
    }
}

void rallyFlag(Client& c,HudPaint& ui,const Building& site) {
    const auto ink=site.rallyBlocked?red:chrome::hint;
    orderLeg(c,ui,site.pos,site.rally,ink,true);
    if(c.camera.clipW(site.rally)<Camera::minW) return;
    const Vec2 p=c.camera.screen(site.rally)/ui.s;
    if(p.x<-30 || p.x>ui.side || p.y<0 || p.y>ui.h+44) return;
    // A notched pennant stays legible above bright snow and in unexplored fog.
    auto point=[&](float x,float y){return (p+Vec2{x,y})*ui.s;};
    ui.diamond(p,9,shade);
    ui.diamond(p,6,ink);
    ui.diamond(p,3,bg);
    ui.stroke(p,p+Vec2{0,-38},4.6f,bg);
    ui.stroke(p,p+Vec2{0,-38},1.9f,white);
    auto cloth=[&](float width,float top,float bottom,Ink color) {
        const auto notch=point(width-6,-27);
        ui.g.tri(point(0,top),point(width,top),notch,color);
        ui.g.tri(point(0,top),notch,point(0,bottom),color);
        ui.g.tri(point(0,bottom),notch,point(width,bottom),color);
    };
    cloth(27,-37,-17,bg);
    cloth(23,-35,-19,ink);
    ui.stroke(p+Vec2{4,-34},p+Vec2{4,-20},2.1f,bg);
}

void selection(Client& c,HudPaint& ui) {
    auto& hud=c.hud;
    const float s=ui.s, mid=ui.mid;
    const int hover=c.action(c.cursor);
    const auto& activeSelection=c.selectionIndex();
    // A hollow pulsing bearing cannot be mistaken for a tracked target.
    for(const auto& e:c.battle.effects) if(bearingVisible(c.battle,e)) {
        if(c.camera.clipW(e.from)<Camera::minW) continue;
        const auto p=c.camera.screen(e.from)/s;
        if(p.x<0 || p.x>ui.side || p.y<0 || p.y>ui.h) continue;
        const float r=13.f+10.f*std::fmod(e.age,1.f);
        const float opacity=saturate(e.duration-e.age);
        hud.ring(p*s,r*s,3.8f*s,alpha(shade,opacity));
        hud.ring(p*s,r*s,1.9f*s,alpha(red,opacity));
        for(float x:{-1.f,1.f}) for(float y:{-1.f,1.f}) {
            const Vec2 arm{x,y};
            ui.stroke(p+arm*4,p+arm*9,3.5f,alpha(shade,opacity));
            ui.stroke(p+arm*4,p+arm*9,1.6f,alpha(white,opacity));
        }
        if(e.age<1.6f) ui.label({p.x-90,p.y-52,180,22},14,c.t("Launch site"),red);
    }
    // Restrict the sight and fire checks to actual designator targets.
    std::vector<int> locks;
    for(const auto& u:c.battle.units) if(u.role==Role::Custom && u.design.roof==3 &&
            u.target>=0 && c.battle.allied(0,u.team)) locks.push_back(u.target);
    std::sort(locks.begin(),locks.end());
    const auto marked=[&](int id,int team,Vec3 center) {
        if(locks.empty() || !std::binary_search(locks.begin(),locks.end(),id) || c.battle.allied(0,team)) return;
        const auto p=c.camera.screen(center)/s;
        if(p.x<0 || p.x>ui.side || p.y<0 || p.y>ui.h || !c.battle.designated(0,id)) return;
        // Steady, open corners leave the target visible between them.
        for(float x:{-1.f,1.f}) for(float y:{-1.f,1.f}) {
            const auto corner=p+Vec2{x,y}*11;
            for(bool outline:{true,false}) {
                const auto ink=outline?shade:rgb(0x64ffdf);
                const float width=outline?4.f:2.f;
                ui.stroke(corner+Vec2{x,0},corner-Vec2{x*6,0},width,ink);
                ui.stroke(corner+Vec2{0,y},corner-Vec2{0,y*6},width,ink);
            }
        }
    };
    for(const auto& e:c.battle.effects) if(e.kind==Fx::Service && e.phase>0 && e.age<.42f &&
            c.battle.allied(0,e.team) && c.battle.canSee(0,e.from)) {
        const auto p=c.camera.screen(e.from)/s;
        ui.label({p.x-42,p.y-48-36*e.age,84,24},18,"+"+value(e.phase),mineral);
    }
    const auto* producer=c.rallyProducer();
    if(producer && producer->rallySet && !c.tool && !c.buildingMode()) rallyFlag(c,ui,*producer);
    for(const auto& mine:c.battle.mines) if(c.battle.allied(0,mine.team)) {
        const auto m=c.camera.screen(mine.pos);
        if(m.x<0 || m.x>ui.side*s || m.y<0 || m.y>ui.h*s) continue;
        const auto ink=mine.armedAt>c.battle.ticks?chrome::hint:ui.team(mine.team);
        hud.ring(m,6*s,1.3f*s,ink);
        hud.circle(m,1.95f*s,ink);
    }
    for(auto& u:c.battle.units) {
        if(!c.battle.allied(0,u.team) && !c.battle.canSeeUnit(0,u)) continue;
        const bool chosen=std::binary_search(activeSelection.begin(),activeSelection.end(),u.id);
        if(chosen && !u.path.empty()) {
            Vec3 previous=u.pos;
            for(auto& point:u.path) {
                orderLeg(c,ui,previous,point,u.attackMove?red:ice);
                previous=point;
            }
            if(c.battle.explored(0,previous)) hud.ring(c.camera.screen(previous),4*s,1.5f*s,ice);
        }
        // Keep the health bar and deployment state above the raised rail or dish.
        const float extension=u.role==Role::AtlasLauncher?10.f:u.role==Role::Surveyor?8.f:u.role==Role::Listener?12.f:0.f;
        auto p=c.camera.screen(centerOfUnit(u)+Vec3{0,(unitSize(u)+u.deployment*extension)*modelScale(u),0})/s;
        if(p.x<-50 || p.x>ui.w+50 || p.y<-50 || p.y>ui.h+50) continue;
        float ratio=saturate(u.hp/u.maxHp);
        // Keep the command target visible through high cover and steep slopes.
        Vec3 chest=centerOfUnit(u);
        const bool obscured=!c.battle.visible(chest,chest+c.camera.towardEye(chest)*46.f);
        if(obscured) {
            auto pos=c.camera.screen(chest);
            hud.circle(pos,15*s,shade);
            hud.ring(pos,15*s,1.3f*s,ui.team(u.team));
            hud.roleIcon(int(u.role),pos,21*s,ui.team(u.team));
        }
        if(chosen || c.hoverId==u.id || u.team || ratio<1 || obscured) {
            float w=std::clamp(4.5f*c.camera.ppm(chest)/s,24.f,55.f);
            ui.meter({p.x,p.y-7},w,ratio,ratio<.25f?red:ui.team(u.team),2.5f);
            if(u.stars) {
                for(int j=0;j<u.stars;++j) {
                    const auto center=(p+Vec2{w*.5f+8.f+j*9.f,-5.f})*s;
                    hud.circle(center,5.25f*s,shade);
                    for(int i=0;i<5;++i) {
                        auto point=[&](float n,float r) {
                            const float a=n*1.256637f;
                            return center+Vec2{std::sin(a),-std::cos(a)}*(s*r);
                        };
                        hud.tri(center,point(float(i),5.f),point(i+.5f,2.35f),gold);
                        hud.tri(center,point(i-.5f,2.35f),point(float(i),5.f),gold);
                    }
                }
            }
            if(chosen) hud.tri((p+Vec2{-4,-15})*s,(p+Vec2{4,-15})*s,(p+Vec2{0,-10})*s,ice);
            if(!u.team && bomber(u))
                for(int slot=0;slot<3;slot++) ui.rect({p.x-10+7.f*slot,p.y,5,3},slot<u.bombs?chrome::hint:faint);
            if(chosen && u.role==Role::Harvester) {
                ui.rect({p.x-w/2-2,p.y-2,w+4,5},shade);
                ui.rect({p.x-w/2,p.y-1,w*u.cargo/cargoCapacity,3},chrome::hint);
                ui.rect({p.x-w/2,p.y-1,w*u.richCargo/cargoCapacity,3},richOre);
            }
        }
        if(c.hoverId==u.id && !hover && !c.dragging && (u.range>0 || u.role==Role::Minelayer)) {
            auto rank=u.stars==3?std::string(c.t("Veteran")):std::string(c.t("Damage dealt"))+" "+
                std::to_string(int(u.damageDealt))+" / "+value(rankThresholds[u.stars]);
            if(u.stars) rank+="   +"+std::to_string(10*u.stars)+"%";
            ui.label({p.x-107,p.y-68,214,23},15,rank,chrome::hint);
        }
        marked(u.id,u.team,chest);
        const bool hot=chosen || c.hoverId==u.id;
        if(!u.team && canEntrench(u) && (hot || u.deployment>0) && !u.onPad) {
            const bool changing=u.deployment>0 && u.deployment<1;
            const auto ink=changing?chrome::hint:ice;
            const char* state=fieldWorkshop(u)?"Field workshop":u.role==Role::Surveyor?"Radar online":
                              u.role==Role::Listener?"Listening":u.role==Role::AtlasLauncher?"Missile ready":"Siege mode";
            std::string mode(c.t(u.deployment==1?state:u.deploying?"Deploy":"Pack up"));
            if(changing) mode+="  "+value(100*(u.deploying?u.deployment:1-u.deployment))+"%";
            else if(u.role==Role::AtlasLauncher && u.rearmTicks>0)
                mode=std::string(c.t("Reloading"))+"  "+std::to_string((u.rearmTicks+tickRate-1)/tickRate);
            else if(u.deployment==0) mode=title(c,u);
            ui.label({p.x-67,p.y-40,134,23},15,mode,ink);
            if(changing)ui.rect({p.x-71,p.y-18,142*(u.deploying?u.deployment:1-u.deployment),2},ink);
        } else if(!u.team && transportCapacity(u.role) && hot) {
            ui.label({p.x-60,p.y-43,120,24},15,std::string(c.t(spec(u.role).name))+"  "+
                std::to_string(passengerCount(u))+"/"+std::to_string(transportCapacity(u.role)),white);
            const int cap=transportCapacity(u.role);
            for(int j=0;j<cap;j++)ui.rect({p.x-61+j*122.f/cap,p.y-19,122.f/cap-2,3},j<passengerCount(u)?ice:line);
        } else if(u.role==Role::Submarine && hot) {
            const bool exposed=u.revealedUntil>c.battle.ticks;
            ui.label({p.x-81,p.y-43,162,25},15,c.t(exposed?"Surfaced":"Submerged"),exposed?chrome::hint:ice);
        } else if(u.repairPad>=0 && !u.team && (hot || u.onPad)) {
            ui.label({p.x-65,p.y-44,130,25},15,c.t(u.onPad?"Repairing":"Repair queue"),u.onPad?mineral:chrome::hint);
        } else if(u.refitPad>=0 && !u.team) {
            ui.label({p.x-63,p.y-48,126,24},15,std::string(c.t("Refit"))+"   "+value(100*u.refitProgress)+"%",chrome::hint);
        } else if(u.servicing) {
            const auto ink=u.capturing?chrome::hint:mineral;
            const auto name=c.t(u.role==Role::Medic?"Healing":u.capturing?"Capture":"Repair");
            ui.label({p.x-63,p.y-48,126,24},15,std::string(name)+"   "+value(100*u.serviceProgress)+"%",ink);
            ui.rect({p.x-68,p.y-24,136*saturate(u.serviceProgress),4},ink);
        } else if(c.hoverId==u.id && !hover && !c.dragging) {
            ui.label({p.x-107,p.y-42,214,23},15,title(c,u)+"   "+value(u.hp)+ui.owner(c,u.team),ui.team(u.team));
        }
    }
    for(int i=0;i<drillCount;++i) {
        auto& r=c.battle.relays[i];
        if(!c.battle.explored(0,r.pos)) continue;
        auto p=c.camera.screen(r.pos+relayLabel)/s;
        auto label=p-Vec2{0,13};
        if(label.x>ui.side-21 || label.y>ui.h-105 || label.y<72) continue;
        ui.relay(r,i,label,18.f);
    }
    const auto buildingHover=hover||c.hoverId>=0?-1:c.hitBuilding(c.cursor,-1);
    const auto cityHover=hover||c.hoverId>=0||buildingHover>=0||c.tool||c.dragging||c.buildingMode()?-1:c.hitCity(c.cursor);
    cityOverlay(c,ui,cityHover,marked);
    for(const auto& a:c.battle.wildlife) {
        if(a.hp<=0 || !c.battle.canSee(0,a.pos)) continue;
        const auto center=c.camera.screen(a.aim());
        const bool hot=!hover && !c.dragging && c.hoverId<0 && buildingHover<0 &&
            length(center-c.cursor)<=std::max(9.f*s,c.camera.ppm()*(a.aquatic()?4.f:2.6f));
        const bool charging=a.predator() && a.threat>=0;
        if(!hot && !charging && a.hp>=a.stats().hp) continue;
        const auto p=center/s-Vec2{0,23};
        if(p.x<0 || p.x>ui.side || p.y<65 || p.y>ui.h-20) continue;
        ui.meter(p,38,a.hp/a.stats().hp,charging?red:chrome::hint,2.f);
        if(hot) ui.label({p.x-70,p.y-22,140,20},14,c.t(a.stats().name),white);
    }
    if(c.attackMode && !hover && c.hoverId<0 && buildingHover<0 && !c.dragging) {
        const auto target=c.aim(c.cursor,false,true);
        if(target.enemy>=streetTargetBase && target.enemy<animalTargetBase) {
            const auto& site=c.battle.street[target.enemy-streetTargetBase];
            const auto p=c.camera.screen(site.prop.pos+Vec3{0,2*site.prop.half.y+1,0})/s;
            ui.meter(p,40,saturate(site.hp/site.prop.durability()),chrome::hint,2.f);
        }
    }
    for(auto& b:c.battle.buildings) {
        if(!c.battle.allied(0,b.team) && !c.battle.canSee(0,b.pos)) continue;
        if(!locks.empty()) marked(b.id,b.team,b.pos+Vec3{0,spec(b.type).half.y,0});
        bool focus=b.id==c.selectedBuilding || b.id==buildingHover;
        bool creating=b.progress<1;
        const auto* missing=creating && !b.team?c.battle.techIssue(b.type):nullptr;
        const bool waiting=!b.team && waitingToLaunch(b);
        const bool status=!b.team && (b.repairing || b.disabled);
        const bool fortified=bunker(b.type) && !creating && (focus || c.battle.occupants(b.id));
        if(!focus && !creating && !waiting && !status && !fortified && b.hp==b.maxHp && b.type!=Structure::HQ) continue;
        auto p=c.camera.screen(b.pos+Vec3{0,2*spec(b.type).half.y+1,0})/s;
        const auto bar=p-Vec2{0,2};
        if(fortified) {
            garrisonFlag(ui,{p.x,p.y-15},b.id);
            p.y-=26;
        }
        Ink col=creating?chrome::hint:ui.team(b.team);
        if(&b==producer && !c.tool && !c.buildingMode() && !c.attackMode) {
            const auto ink=b.rallyBlocked?red:b.rallySet?chrome::hint:ice;
            const auto hint=b.rallyBlocked?"Rally point blocked":b.rallySet?
                "Right-click to move   /   B to clear":"Right-click to set a rally point";
            ui.label({p.x-114,p.y-58,228,24},14,c.bindingHint(hint),ink);
        }
        ui.meter(bar,78,creating?b.progress:saturate(b.hp/b.maxHp),col);
        if(status) {
            std::string state;
            if(b.disabled) state=b.type==Structure::Factory && c.battle.settings.doctrine[b.team]==Doctrine::Union ?
                std::string(c.t("Power"))+" +45" : std::string(c.t("Offline"));
            if(focus && b.type==Structure::Silo) {
                if(!state.empty()) state+="    ";
                state+=value(100*c.battle.siloFill(b))+"%";
            }
            const float width=std::min(154.f,hud.measure(16,state));
            if(b.repairing) {
                const auto head=p+Vec2{(width>0?-width*.5f-3.f:5.f),-25.f};
                hud.wrench(head*s,.77f*s,mineral);
            }
            if(!state.empty()) ui.label({p.x-width*.5f+(b.repairing?15.f:0.f),p.y-33,width,25},
                                        16,state,b.disabled?chrome::hint:mineral);
        } else if(missing) {
            ui.label({p.x-114,p.y-33,228,25},16,c.t(missing),chrome::hint);
        } else if(waiting) {
            ui.label({p.x-104,p.y-33,208,25},16,c.t("Waiting for clear water"),chrome::hint);
        } else if(focus || creating) {
            std::string info=std::string(c.t(spec(b.type).name))+"   "+
                (creating?value(b.progress*100)+"%":value(b.hp))+ui.owner(c,b.team);
            if(focus && !creating && b.type==Structure::Silo)
                info=std::string(c.t("Silo"))+"   "+value(100*c.battle.siloFill(b))+"%"+ui.owner(c,b.team);
            if(focus && !creating && !b.team && b.type==Structure::Repair) {
                info=std::string(c.t("Repair queue"))+"  "+std::to_string(c.battle.repairQueue(b.id));
                ui.label({p.x-112,p.y-59,224,24},15,std::string(c.t("Carrier"))+"   "+std::string(c.t("Ready"))+"  "+
                    std::to_string(c.battle.carrierReady(0))+" / "+std::to_string(c.battle.carrierCount(0)),ice);
            }
            if(focus && !creating && !b.team && spec(b.type).range>0)
                info+="  /  "+std::string(c.t("Range"))+" "+value(c.battle.defenseRange(b.type));
            ui.label({p.x-114,p.y-33,228,25},16,info,col);
        }
    }
    if(!c.tool && !c.buildingMode() && !hover && c.hoverId<0 && buildingHover<0 && cityHover<0 && !c.dragging) {
        if(auto f=c.oreAt(c.camera.pick(c.cursor,c.battle.ground()))) {
            auto p=c.camera.screen(f->pos)/s;
            ui.label({p.x-93,p.y-68,186,26},16,std::string(c.t(f->rich?"Rich minerals":"Minerals"))+
                "   "+value(float(f->amount))+(f->rich?"   x3":""),f->rich?richOre:chrome::hint);
        }
    }
    if(c.buildingMode() && !hover) placement(c,ui);
    else if(!c.buildingMode() && !c.tool && !c.attackMode && (c.selected.size()==1 || hover==DeployHQ))
        if(const auto* crawler=ui.context(c,DeployHQ)) placement(c,ui,crawler);
    if(c.placing==Structure::Shipyard) shipyardGuide(c,ui,hover!=None);
    // Show one representative route to keep large formations readable.
    // Attack markers stay at the last known point until the order starts.
    for(int id:c.selected) {
        const auto* u=c.battle.find(id);
        if(!u || (u->orders.empty() && !u->patrolling)) continue;
        auto previous=u->path.empty()?u->pos:u->path.back();
        auto leg=[&](Vec3 point,Ink color) {
            orderLeg(c,ui,previous,point,color);
            if(c.camera.clipW(point)>=Camera::minW && c.battle.explored(0,point))
                hud.ring(c.camera.screen(point),5*s,2*s,color);
            previous=point;
        };
        if(u->patrolling) leg(u->patrolStart,ice);
        for(const auto& order:u->orders) leg(order.point,order.engage?red:ice);
        break;
    }
    if(c.markerAge<.8f) {
        float f=c.markerAge/.8f;
        auto p=c.camera.screen(c.marker);
        hud.ring(p,(9+36*f)*s,2.8f*s,alpha(ui.team(c.markerTeam),1-f));
        hud.circle(p,3*s,alpha(white,1-f));
    }
    if(c.dragging) {
        Rect r{std::min(c.origin.x,c.cursor.x),std::min(c.origin.y,c.cursor.y),
               std::abs(c.origin.x-c.cursor.x),std::abs(c.origin.y-c.cursor.y)};
        hud.rect(r,alpha(ice,.12f));
        hud.outline(r,ice,1.2f*s);
    }
    if(c.attackMode && !c.targeting) hud.ring(c.cursor,14*s,2*s,chrome::hint);
    if(c.archive.playing || c.archive.recording) {
        const auto& a=c.archive;
        const auto message=a.recording?"Recording replay":a.ended?"Replay ended":a.paused?"Replay paused":"Replay";
        std::string status(c.t(message));
        status+=a.recording?"  F9":"  "+std::to_string(a.speed)+"x  F11";
        ui.label({23,110,310,25},16,status,a.recording?chrome::hint:ice,0.f,false);
    }
    if(c.noticeTime>0) {
        const float width=std::min(620.f,2*mid-46);
        ui.label({mid-width*.5f,c.battle.lowPower()?101.f:84.f,width,34},18,c.t(c.notice),white,.5f,false);
    }
}

constexpr const char* toolNames[]={"Repair","Sell","Power"};
constexpr Ink toolInk[]={mineral,chrome::hint,ice};

void toolIcon(HudPaint& ui,int tool,Vec2 p,Ink ink,Ink fill) {
    auto segment=[&](Vec2 a,Vec2 b,float width=2.3f){ui.stroke(p+a,p+b,width,ink);};
    if(tool==RepairTool) {
        segment({-7,7},{4,-4},4);
        ui.g.circle((p+Vec2{-7,7})*ui.s,3.f*ui.s,ink);
        ui.g.circle((p+Vec2{-7,7})*ui.s,1.1f*ui.s,fill);
        ui.g.circle((p+Vec2{4,-4})*ui.s,5.8f*ui.s,ink);
        ui.stroke(p+Vec2{4,-4},p+Vec2{10,-10},5,fill);
    } else if(tool==SellTool) {
        ui.g.ring(p*ui.s,9.5f*ui.s,1.7f*ui.s,ink);
        ui.fit({p.x-7,p.y-9,14,18},16,"$",ink);
    } else {
        ui.g.ring((p+Vec2{0,1})*ui.s,8.5f*ui.s,2.4f*ui.s,ink);
        ui.rect({p.x-4,p.y-10,8,7},fill);
        segment({0,-10},{0,1},2.8f);
    }
}
// Only live control groups and the composition of the current selection
// occupy battlefield space. Detailed readouts are available on hover.
void selectionStrip(Client& c,HudPaint& ui,int hover) {
    auto number=[&](Rect r,int count) {
        const auto label=std::to_string(count);
        float w=std::min(r.w,9.f*label.size()+9.f);
        Rect badge{r.x+r.w-w,r.y+r.h-17,w,17};
        ui.rect(badge,chrome::well);
        ui.fit({badge.x+2,badge.y,badge.w-4,badge.h},14,label,white);
    };
    for(int key=0;key<10;++key) {
        const auto& group=c.groups[key];
        if(group.empty()) continue;
        const auto* u=c.battle.find(group.front());
        if(!u) continue;
        const auto r=ui.box(Group+key);
        const bool current=c.selected==group;
        const bool hot=hover==Group+key;
        ui.g.portrait(ui.px(ui.tile(r,hot,false,current)),portraitRole(u->role,c.battle.settings.doctrine[u->team]),u->design);
        number(r,int(group.size()));
        Rect badge{r.x,r.y,17,17};
        ui.rect(badge,current?ice:bg);
        ui.fit(badge,15,std::to_string(key),current?bg:ice);
        ui.boxLine(r,current?ice:hot?white:line,current?2.f:1.f);
        if(hot) {
            ui.label({r.x+9,r.y-41,254,32},15,c.t("Select a group or press its number."),white,0);
        }
    }
    const auto entries=c.composition();
    for(int i=0;i<int(entries.size());++i) {
        const auto& entry=entries[i];
        const auto& u=*entry.exemplar;
        const auto r=ui.selectionBox(i,int(entries.size()));
        const bool hot=hover==SelectedType+entry.kind;
        ui.g.portrait(ui.px(ui.tile(r,hot)),portraitRole(u.role,c.battle.settings.doctrine[u.team]),u.design);
        number(r,entry.count);
        ui.boxLine(r,hot?white:line);
        const float fraction=entry.maxHp>0?saturate(entry.hp/entry.maxHp):0;
        if(fraction<1 && r.w>=18) {
            const Vec2 p{r.x+9,r.y+9};
            ui.g.circle(p*ui.s,7*ui.s,bg);
            ui.g.ring(p*ui.s,4.5f*ui.s,2.4f*ui.s,fraction>.35f?ice:red,fraction);
        }
        if(!hot) continue;
        auto name=title(c,u);
        if(entry.count==1 && u.range>0) name+="   /   "+std::string(c.t(Client::stanceName(u.stance)));
        std::string info=std::string(c.t("Health"))+"  "+value(entry.hp)+" / "+value(entry.maxHp);
        if(entry.count==1) {
            if(u.role==Role::Harvester)
                info+="    "+std::string(c.t("Cargo"))+"  "+std::to_string(u.cargo)+"/"+std::to_string(cargoCapacity);
            else if(bomber(u)) info+="    "+std::string(c.t("Bombs"))+"  "+std::to_string(u.bombs)+"/3";
            else if(mobileJammer(u)) info+="    "+std::string(c.t("Range"))+"  "+value(mobileJammerRadius);
            else if(u.range) info+="    "+std::string(c.t("Range"))+"  "+value(c.battle.unitRange(u));
            if(isLand(mobility(u)) || mobility(u)==Mobility::Hover) {
                const auto surface=c.battle.travelSurface(u.pos);
                name+="   /   "+std::string(c.t(surfaces[int(surface)]))+" "+value(100*speedFactor(u,surface))+"%";
            }
        }
        const float x=std::clamp(r.x+r.w/2-140,10.f,ui.side-290);
        ui.label({x+10,r.y-65,260,25},17,name,white,0);
        ui.label({x+10,r.y-40,260,25},15,info,ice,0,false);
    }
}
void controls(Client& c,HudPaint& ui,int hover) {
    auto& b=c.battle;
    selectionStrip(c,ui,hover);
    for(int a:{Disembark,SiegeMode,MineDrop,DeployHQ}) if(const auto* actionUnit=ui.context(c,a)) {
        auto r=ui.box(a);
        const bool loading=a==MineDrop && actionUnit->ready[0]>c.battle.ticks;
        const auto* blocked=a==DeployHQ?c.battle.deployIssue(actionUnit->id):nullptr;
        ui.control(r,loading || blocked?chrome::disabled:chrome::button(hover==a));
        ui.keycap({r.x+6,r.y+6,30,27},c.bindingHint(a==MineDrop?"N":a==DeployHQ?"J":a==Disembark?"U":"R"));
        auto text=std::string(c.t(a==MineDrop?"Lay mine":a==DeployHQ?
                                 (actionUnit->role==Role::BunkerTruck?"Deploy bunker":"Deploy HQ"):a==Disembark?
                                 (c.selected.empty()?"Evacuate":"Unload"):
                                 actionUnit->deploying?"Pack up":fieldWorkshop(*actionUnit)?"Field workshop":
                                 actionUnit->role==Role::Listener?"Deploy antenna":actionUnit->role==Role::Surveyor?"Deploy radar":
                                 actionUnit->role==Role::AtlasLauncher?"Deploy launcher":"Siege mode"));
        if(loading) text+="   "+value(std::ceil((actionUnit->ready[0]-c.battle.ticks)/float(tickRate)));
        ui.fit({r.x+41,r.y,r.w-47,r.h},16,text,loading || blocked?chrome::hint:ice);
        if(hover==a && blocked) {
            ui.label({r.x-219,r.y,210,r.h},15,c.t(blocked),red);
        }
    }
    if(b.defeated[0] || b.autoplay[0]) {
        ui.label({23,115,220,32},16,c.t(b.defeated[0]?"Spectating":"Tab to take command"),ice,0);
    }
    if(b.settings.mission && !c.training() && !c.mainBackground && c.panel==Panel::None) {
        const float mid=ui.mid;
        const int mission=b.settings.mission;
        const auto& m=convoy::missions[mission-1];
        const float y=b.lowPower()?145.f:120.f;
        const int done=m.goal==convoy::Goal::Income?b.missionProgress:b.missionProgress/tickRate;
        const auto progress=m.target?"   "+std::to_string(done)+" / "+std::to_string(m.target):std::string{};
        const auto number=std::to_string(mission)+" / "+std::to_string(campaignCount);
        const auto width=std::min(740.f,mid*2-36);
        ui.label({mid-width*.5f,y,width,28},18,number+"    "+std::string(c.t(m.task))+progress,chrome::hint);
        if(c.staging) {
            ui.panel({mid-307,ui.h-268,614,90});
            ui.fit({mid-298,ui.h-260,596,34},22,c.t(m.title),chrome::hint);
            ui.fit({mid-296,ui.h-222,592,30},16,c.t(m.briefing),white);
            if(ui.showSetup) for(int id:{MissionPrev,MissionNext}) {
                const bool enabled=id==MissionPrev?mission>1:mission<campaignCount;
                auto button=ui.box(id);
                ui.control(button,enabled?chrome::button(hover==id):chrome::disabled);
                ui.arrow(button,id==MissionNext,enabled?white:chrome::muted);
            }
        }
    }
    if(ui.showSetup) {
        auto r=ui.box(SetupGame);
        ui.button(r,hover==SetupGame);
        ui.fit({r.x+9,r.y,r.w-18,r.h},17,std::string(c.t("Skirmish"))+"   [F2]",white);
    }
    if(c.tool) {
        auto r=ui.box(Begin);
        const auto color=toolInk[c.tool-RepairTool];
        ui.panel(r);
        ui.fit({r.x+10,r.y,r.w-20,r.h},17,std::string(c.t(toolNames[c.tool-RepairTool]))+
            "   /   "+std::string(c.t("Right-click to cancel")),color);
        if(!hover) {
            const int id=c.toolTarget();
            const auto* site=b.building(id);
            const char* issue=c.toolIssue(id);
            std::string label;
            if(issue) label=c.t(issue);
            else if(c.tool==SellTool) label=std::string(c.t("Sell"))+"   +"+std::to_string(b.saleValue(id));
            else if(c.tool==PowerTool) {
                const bool generator=site->type==Structure::Factory && b.settings.doctrine[site->team]==Doctrine::Union;
                label=std::string(c.t(site->disabled?"Enable":"Disable"))+"   "+
                      (site->disabled?"-":"+")+value(float(-spec(site->type).power+(generator?45:0)));
            }
            else if(!site) label=c.t("Send for repair");
            else if(site->repairing) label=c.t("Stop repair");
            else label=std::string(c.t("Repair"))+"   -"+value(std::ceil((site->maxHp-site->hp)*.5f));
            const Vec2 p=c.cursor/ui.s;
            const float width=std::min(250.f,ui.g.measure(16,label))+51;
            const float x=p.x+width+18>ui.side?p.x-width-18:p.x+18;
            const float y=std::clamp(p.y+14,6.f,ui.h-42);
            const auto ink=issue?(site?red:dim):color;
            toolIcon(ui,c.tool,{x+18,y+18},ink,bg);
            ui.label({x+36,y,width-45,36},16,label,ink,0);
        }
    } else if(c.staging || c.attackMode || c.buildingMode()) {
        auto r=ui.box(Begin);
        std::string label=c.attackMode?std::string(c.t("Choose a destination")):
            std::string(c.t("Right-click to deploy"))+"    /    "+std::string(c.t("Start"))+"  ["+std::string(c.t("Space"))+"]";
        Ink col=chrome::hint;
        if(c.buildingMode()) {
            auto why=b.canBuild(c.placing,c.buildPoint());
            const char* choose=c.placing==Structure::Shipyard?"Place on the shoreline":"Choose a site";
            label=std::string(c.t(spec(c.placing).name))+"   "+sizeLabel(c.placing)+"    /    "+
                std::string(c.t(hover?choose:why?why:"Left click to place"));
            col=hover?chrome::hint:why?red:mineral;
            if(wallType(c.placing) && !hover) {
                const auto plan=b.wallPlan(c.wallAnchor,c.buildPoint());
                const bool existing=c.wallAt(c.buildPoint())>=0;
                label=existing?std::string(c.t("Extend wall")):
                    std::to_string(plan.count)+" x "+std::string(c.t(spec(c.placing).name))+"   /   "+std::to_string(plan.cost)+
                    "   "+std::string(c.t(plan.issue?plan.issue:"Left click to place"));
                col=existing?ice:plan.issue?red:mineral;
            }
        }
        if(c.staging) ui.button(r,hover==Begin);
        else ui.panel(r);
        ui.fit({r.x+10,r.y,r.w-20,r.h},17,label,col);
    }
}

void productionTabs(const Client& c,HudPaint& ui,int hover) {
    constexpr const char* headings[]={"Base","Defense","Designs","Infantry","Vehicles","Naval","Air"};
    static_assert(std::size(headings)==tabCount);
    // One pass over the queues, including orders for renamed or deleted designs.
    std::array<int,tabCount> totals{};
    for(const auto& site:c.battle.buildings) if(!site.team && !site.queue.empty()) {
        const auto stock=productionTab(site.type);
        for(const auto& job:site.queue) ++totals[int(job.planName.empty()?stock:Tab::Designs)];
    }
    for(int i=0;i<tabCount;++i) {
        const Tab tab=Tab(i);
        const auto r=ui.box(Category+i);
        const bool over=hover==Category+i, selected=c.tab==tab, ready=c.tabAvailable(tab);
        const Ink fill=selected && ready?chrome::selected:ready?chrome::button(over):chrome::disabled;
        ui.control(r,fill);
        const Ink ink=!ready?(selected?dim:chrome::muted):selected || over?white:ice;
        const Vec2 p{r.x+r.w*.5f,r.y+r.h*.5f};
        const int count=totals[i];
        const auto center=(count?p-Vec2{3,4}:p)*ui.s;
        const float size=(count?25.f:29.f)*ui.s;
        productionIcon(ui.g,tab,center,size,ink,fill);
        if(count) {
            const float width=count>=10?20.f:14.f;
            const Rect badge{r.x+r.w-width,r.y+r.h-15,width,15};
            ui.rect(badge,count>=orderLimit?red:chrome::hint);
            ui.fit(badge,13,std::to_string(count),chrome::well);
        }
        if(!over) continue;
        const auto roles=tabRoles(tab,c.battle.settings.doctrine[0]);
        const auto name=c.t(headings[i]);
        std::string source;
        if(!roles.empty()) source=c.t(spec(producer(roles.front())).name);
        if(!roles.empty() || tab==Tab::Designs) {
            if(!source.empty()) source+="   ";
            source+=std::to_string(count)+" / "+std::to_string(orderLimit);
        }
        const float width=std::max(ui.g.measure(18,name),ui.g.measure(16,source))+28;
        const float height=source.empty()?38.f:60.f;
        const float x=ui.side-width-10,y=p.y-height*.5f;
        ui.panel({x,y,width,height});
        ui.fit({x+14,y+7,width-28,24},18,name,white,0);
        if(!source.empty()) ui.fit({x+14,y+31,width-28,21},16,source,count>=orderLimit?red:ready?ice:chrome::hint,0);
    }
}
void powerWarning(Client& c,HudPaint& ui) {
    const auto& b=c.battle;
    const bool guns=std::any_of(b.buildings.begin(),b.buildings.end(),[](const Building& site) {
        return !site.team && site.progress>=1.f && !site.disabled && spec(site.type).range>0;
    });
    const auto deficit=std::string(c.t("Low power"))+"  "+std::to_string(b.power[0]-b.demand[0]);
    const auto offline=c.t("Defenses offline");
    const float warning=std::min(168.f,ui.g.measure(18,deficit));
    const float detail=guns?std::min(172.f,ui.g.measure(17,offline)):0.f;
    const float width=46+warning+(guns?24+detail:0);
    const float x=ui.mid-width*.5f;
    ui.rect({x,64,width,34},rgb(0x402023));
    ui.bolt({x+17,81},red);
    ui.fit({x+39,64,warning,33},18,deficit,white);
    if(guns) {
        ui.rect({x+50+warning,71,1,19},red);
        ui.fit({x+61+warning,64,detail,33},17,offline,white);
    }
}
// Use both lines for long compound names instead of shrinking an entire
// translated caption to fit one line. Only split at ASCII word boundaries.
void unitLabel(HudPaint& ui,Rect r,std::string_view text,Ink color) {
    const float width=r.w-5;
    float widest=ui.g.measure(11,text);
    std::size_t best=text.npos;
    if(widest>width) {
        for(auto i=text.find_first_of(" -");i!=text.npos;i=text.find_first_of(" -",i+1)) {
            const float length=std::max(ui.g.measure(11,text.substr(0,i+int(text[i]=='-'))),
                                        ui.g.measure(11,text.substr(i+1)));
            if(length<widest) { widest=length; best=i; }
        }
    }
    if(best==text.npos) {
        ui.fit({r.x+2.5f,r.y,width,r.h},14,text,color);
        return;
    }
    const float size=std::min(10.f,11.f*width/widest);
    ui.fit({r.x+2.5f,r.y-1,width,10},size,text.substr(0,best+int(text[best]=='-')),color);
    ui.fit({r.x+2.5f,r.y+8,width,10},size,text.substr(best+1),color);
}
void sidebar(Client& c,HudPaint& ui,int hover) {
    auto& b=c.battle;
    auto& g=c.hud;
    const float x=ui.side,h=ui.h,s=ui.s;
    ui.panel({x,0,330,h});
    ui.button(ui.box(Home),hover==Home);
    ui.socket({x+9,45,312,192});
    const auto status=b.radar[0]?mineral:dim;
    ui.socket({x+182,14,132,28});
    ui.fastener({x+13,11},1);
    ui.fastener({x+319,11},-1);
    g.buildingIcon(6,Vec2{x+32,28}*s,25*s,b.radar[0]?ice:dim);
    ui.fit({x+54,10,127,38},20,c.t("Radar"),hover==Home?ice:white,0);
    ui.fit({x+188,10,93,38},14,c.t(b.radar[0]?"Online":"Offline"),status,1);
    for(int i=0;i<4;i++) ui.rect({x+288+i*5.f,31-i*4.f,3,5+i*4.f},b.radar[0]?status:i==0?chrome::hint:line);
    ui.socket({x+9,239,312,58});
    ui.rect({x+164,244,1,47},line);
    minimapContent(c,ui);
    ui.diamond({x+24,254},9,chrome::hint);ui.diamond({x+24,254},4,bg);
    ui.fit({x+42,237,131,32},23,std::to_string(b.credits[0])+" / "+std::to_string(b.capacity[0]),chrome::hint,0);
    const bool low=b.lowPower();
    if(low) ui.rect({x+166,240,154,56},alpha(rgb(0x69232b),.63f+.19f*std::sin(4.f*b.time)));
    const auto color=low?white:ice;
    ui.bolt({x+190,254},color);
    ui.fit({x+204,237,110,32},22,std::to_string(b.demand[0])+" / "+std::to_string(b.power[0]),color,1);
    for(int i=0;i<2;++i) {
        float v=i?saturate(float(b.demand[0])/std::max(1,b.power[0])):saturate(float(b.credits[0])/std::max(1,b.capacity[0]));
        float start=x+15+i*167;
        for(int tick=0;tick<20;tick++) {
            const int quarter=tick/5;
            Rect cell{start+quarter*34.f+(tick%5)*6.2f,269,5,5};
            ui.rect(cell,rgb(0x32373b));
            cell.w*=saturate(20*v-tick);
            ui.rect(cell,i?color:chrome::hint);
        }
        ui.fit({start,275,134,22},i && low?16.f:14.f,c.t(i?(low?"Low power":"Power"):"Credits"),
               i && low?white:i?color:dim,float(i));
    }
    ui.socket({x+9,342,312,50});
    productionTabs(c,ui,hover);
    const auto seconds=[&](float v){return value(v)+" "+std::string(c.t("s"));};
    const auto meters=[&](float v){return value(v)+" "+std::string(c.t("m"));};
    auto tooltip=[&](Rect r,std::string_view name,std::string_view line1,std::string_view line2,Ink color,
                     const char* note=nullptr,bool orders=false,bool bot=false,const char* issue=nullptr,
                     int count=0,float progress=0,int price=0,int power=0) {
        // Keep statistics visible even when the order is locked. Widen long
        // translations before reducing the type size, and fit above the bottom edge.
        const auto detail=note?c.bindingHint(note):std::string{};
        const auto repair=bot?c.t("Engineers, repair trucks or Garages"):std::string_view{};
        const auto cancel=orders?c.t("Right-click to cancel"):std::string_view{};
        const auto batch=orders?c.t("Ctrl + click to add or remove five"):std::string_view{};
        std::string warning=issue?std::string(c.t(issue)):std::string{};
        if(issue && std::string_view(issue)=="Insufficient credits" && price>b.credits[0])
            warning+="   -"+std::to_string(price-b.credits[0]);
        float width=std::max(282.f,g.measure(20,name));
        for(auto row:{line1,line2,std::string_view(detail),repair,cancel,batch,std::string_view(warning)})
            width=std::max(width,g.measure(16,row));
        width=std::min(width,402.f);
        const float height=96.f+24.f*(int(note!=nullptr)+int(bot)+int(issue!=nullptr)+
            int(count>0)+int(power!=0))+(orders?52.f:0.f);
        const float left=x-width-28, y=std::clamp(r.y-12,96.f,h-height-14);
        ui.panel({left-15,y,width+30,height});
        ui.fit({left,y+10,width,25},20,name,white,0);
        ui.fit({left,y+40,width,21},16,line1,dim,0,false);
        ui.fit({left,y+64,width,21},16,line2,color,0,false);
        float row=y+88;
        auto info=[&](std::string_view text,Ink ink) {
            ui.fit({left,row,width,21},16,text,ink,0);
            row+=24;
        };
        if(power) {
            const int balance=b.power[0]-b.demand[0]+power;
            info(std::string(c.t("Power balance"))+"   "+(balance>0?"+":"")+std::to_string(balance),balance<0?red:dim);
        }
        if(note) info(detail,mineral);
        if(bot) info(repair,dim);
        if(count>0) {
            ui.fit({left,row,width-76,21},16,std::string(c.t("Queued"))+"   "+std::to_string(count),white,0);
            if(progress>0) ui.fit({left+width-72,row,72,21},16,value(100*progress)+"%",ice,1);
            row+=24;
        }
        if(issue) info(warning,red);
        if(orders) {
            ui.rect({left,row+3,width,1},line);
            ui.fit({left,row+9,width,20},15,cancel,ice,0);
            ui.fit({left,row+30,width,20},15,batch,ice,0);
        }
    };
    constexpr const char* hints[]={"2 HP per credit","Half the value at current health","Toggle building power"};
    for(int a:{RepairTool,SellTool,PowerTool}) {
        const int i=a-RepairTool;
        const auto r=ui.box(a);
        const Ink ink=c.tool==a?white:ice,fill=c.tool==a?chrome::selected:chrome::button(hover==a);
        ui.control(r,fill);
        toolIcon(ui,a,{r.x+17,r.y+r.h*.5f},ink,fill);
        ui.fit({r.x+33,r.y,r.w-39,r.h},15,c.t(toolNames[i]),white,0);
        if(hover==a) tooltip(r,std::string(c.t(toolNames[i])),
            std::string(c.t(a==RepairTool?"Choose a building or vehicle":"Choose your building")),
            std::string(c.t(hints[i])),ink,a==SellTool?"Orders transfer or get refunded":nullptr);
    }
    // Render the same model portraits for presets and saved blueprints.
    // Price is always visible. The full name and requirements live in the tooltip.
    auto finishTile=[&](Rect r,int price,bool locked,int count,float progress) {
        if(price>0) {
            const float chip=std::min(r.w-11,21.f+8.f*std::to_string(price).size());
            const float y=r.y+r.h-22;
            ui.rect({r.x+5,y,chip,19},rgb(0x080e12,232));
            const auto color=locked?dim:b.credits[0]<price?red:white;
            ui.diamond({r.x+13,y+9.5f},3.6f,color);
            ui.fit({r.x+20,y,chip-17,19},15,std::to_string(price),color,0);
        }
        if(locked) {
            Vec2 p{r.x+r.w-13,r.y+13};
            ui.rect({p.x-10,p.y-10,20,20},shade);
            ui.padlock(p,dim);
        }
        if(count>0) {
            const auto digits=std::to_string(count);
            const float width=std::min(r.w-23,13.f+10.f*digits.size());
            ui.rect({r.x+4,r.y+4,width+2,23},bg);
            ui.rect({r.x+4,r.y+4,width,21},ice);
            ui.fit({r.x+6,r.y+4,width-4,21},17,digits,bg);
        }
        if(count>0 && progress>0 && !locked) {
            const Vec2 center{r.x+r.w-12,r.y+11.5f};
            g.circle(center*s,9*s,chrome::well);
            g.ring(center*s,6*s,2.5f*s,ice,saturate(progress));
        }
    };
    if(c.tab==Tab::Designs) {
        const DesignCards plans(c);
        const int n=plans.size();
        const auto* vehicle=c.refitTarget();
        const auto* selected=c.selected.size()==1?b.find(c.selected.front()):nullptr;
        const bool compatible=selected && isVehicle(selected->role) && selected->role!=Role::Strider;
        const auto refit=ui.box(Refit);
        ui.control(refit,vehicle?chrome::selected:compatible?chrome::button(hover==Refit):chrome::disabled);
        ui.fit({refit.x+4,refit.y,refit.w-8,refit.h},16,c.t(vehicle?"Cancel":"Refit"),compatible?ice:dim);
        if(hover==Refit) tooltip(refit,std::string(c.t("Refit")),
            std::string(c.t(compatible?"Choose a compatible design":"Select a combat vehicle")),
            std::string(c.t("Same drive and hull required")),ice,"Requires repair pad");
        ui.fit({x+58,catalogTop-1,107,36},15,std::string(c.t(vehicle?"Refit":"Designs"))+"  "+std::to_string(plans.page+1)+
            " / "+std::to_string(std::max(1,(n+plansPerPage-1)/plansPerPage)),vehicle?chrome::hint:white);
        for(int a:{PrevPage,NextPage}) {
            ui.button(ui.box(a),hover==a);
            ui.arrow(ui.box(a),a==NextPage,hover==a?white:ice);
        }
        if(!n) {
            g.roleIcon(int(Role::Custom),Vec2{x+165,513}*s,70*s,line);
            ui.fit({x+22,565,286,35},19,c.t("No saved designs"),dim);
            ui.fit({x+22,607,286,35},16,c.t("Design a vehicle"),ice);
        }
        for(int i=0;i<plansPerPage && i+plans.page*plansPerPage<n;i++) {
            const int index=i+plans.page*plansPerPage;
            const auto& p=plans[index];
            const auto bp=spec(p.design);
            const auto r=ui.planBox(i);
            if(index>=int(plans.saved.size())) {
                float progress=0;
                const int count=b.pending(p.role(),p.design,p.name,&progress);
                g.portrait(ui.px(ui.tile(r,false,true)),portraitRole(p.role(),b.settings.doctrine[0]),p.design,true);
                finishTile(r,bp.cost,true,count,progress);
                const auto label=ui.box(Edit+i);
                ui.control(label,chrome::disabled);
                ui.fit({label.x+4,label.y,label.w-8,label.h},15,p.name,dim);
                if(hover==Card+i) tooltip(r,p.name,std::string(c.t("Right-click to cancel")),
                    std::string(c.t("Ctrl + click to add or remove five")),chrome::hint);
                continue;
            }
            const auto issue=vehicle?b.canRefit(vehicle->id,p.design,c.refitPad):b.canProduce(p.role(),0,p.design,p.name);
            const bool locked=vehicle?issue && std::string_view(issue)!="Insufficient credits":
                b.techIssue(p.role(),0,p.design)!=nullptr;
            const int price=vehicle?(issue && std::string_view(issue)=="Same drive and hull required"?
                0:refitCost(*vehicle,p.design)):bp.cost;
            g.portrait(ui.px(ui.tile(r,hover==Card+i,locked || price>b.credits[0])),portraitRole(p.role(),b.settings.doctrine[0]),p.design,locked);
            float progress=0;
            const int count=b.pending(p.role(),p.design,p.name,&progress);
            finishTile(r,price,locked,count,progress);
            const auto edit=ui.box(Edit+i);
            ui.control(edit,c.networked?chrome::disabled:chrome::button(hover==Edit+i));
            ui.fit({edit.x+4,edit.y,edit.w-8,edit.h},15,hover==Edit+i?c.t("Edit"):p.name,ice);
            if(hover==Card+i || hover==Edit+i) {
                const auto* note=p.design.platform==1?"Water route only":
                    p.design.platform==2?(p.design.left==2?"Bombers return to a helipad to reload.":"Helipad"):
                    traction[baseDrive(p.design.drive)];
                tooltip(r,p.name,std::string(c.t("Health"))+"  "+value(bp.hp)+"   /   "+
                    std::string(c.t(p.design.harvester?"Cargo":"Range"))+"  "+
                    (p.design.harvester?value(float(cargoCapacity)):meters(bp.range>0?bp.range+b.sensorBonus(0):0.f)),
                    vehicle?std::string(c.t("Refit"))+"   "+std::to_string(price):
                        std::string(c.t("Build time"))+"  "+seconds(bp.buildTime),
                    ice,note,!vehicle,false,issue,vehicle?0:count,progress,price);
            }
        }
    } else {
        const auto roles=tabRoles(c.tab,b.settings.doctrine[0]);
        const bool unit=!roles.empty();
        const int n=cardCount(c.tab,b.settings.doctrine[0]);
        for(int i=0;i<n;++i) {
            auto r=ui.box(Card+i);
            const Role role=unit?roles[i]:Role::Custom;
            const auto doctrine=b.settings.doctrine[0];
            const auto type=cardStructure(c.tab,i,doctrine);
            const auto design=unit?cardDesign(role,doctrine):Design{};
            const auto bp=unit?orderType(role,design):Blueprint{};
            const int price=unit?bp.cost:spec(type).cost;
            const auto tech=unit?b.techIssue(role,0,design):b.techIssue(type);
            const bool locked=tech!=nullptr;

            const bool chosen=!unit && c.placing==type;
            const bool hot=hover==Card+i;
            const bool blocked=locked || price>b.credits[0];
            auto art=ui.tile(r,hot,blocked,chosen);
            if(unit) {
                r.h-=unitCaption;
                art.h-=unitCaption-3;
                Rect caption{r.x+3,r.y+r.h-2,r.w-6,unitCaption};
                unitLabel(ui,caption,c.t(bp.name),locked?dim:hot?rgb(0xffe6af):white);
            }
            if(unit) g.portrait(ui.px(art),portraitRole(role,doctrine),bp.design,locked);
            else g.portrait(ui.px(art),type,locked);
            float progress=0;
            const int count=unit?b.pending(role,design,{},&progress):0;
            finishTile(r,price,locked,count,progress);
            if(hover==Card+i) {
                const auto msg=unit?b.canProduce(role,0,design):tech?tech:price>b.credits[0]?"Insufficient credits":nullptr;
                const auto name=c.t(unit?bp.name:spec(type).name);
                const float hp=!unit?spec(type).hp:role==Role::Tank?
                    lineTankHealth(doctrine):bp.hp;
                const float secs=unit?bp.buildTime:spec(type).buildTime;
                std::string stats=std::string(c.t("Health"))+" "+value(hp)+"     "+std::string(c.t("Build time"))+" "+seconds(secs);
                const int power=unit?0:spec(type).power;
                std::string more=unit?std::string(c.t(spec(producer(role)).name)):
                    sizeLabel(type)+"     "+std::string(c.t("Power"))+"  "+(power>0?"+":"")+std::to_string(power);
                if(unit && bp.range>0) {
                    const auto bonus=role==Role::Strider && b.surveySupport(0)?Battle::surveyBonus:0.f;
                    more+="     "+std::string(c.t("Range"))+" "+meters(bp.range+b.sensorBonus(0)+bonus);
                }
                if(!unit && factionSite(type)) more+="     /     "+std::string(c.t(spec(signature(doctrine)).name));
                if(unit && transportCapacity(role)) more+="     "+std::string(c.t("Seats"))+" "+std::to_string(transportCapacity(role));
                if(unit && role==Role::Carrier) more+="     "+std::string(c.t("Ready"))+" "+
                    std::to_string(b.carrierReady(0))+"/"+std::to_string(b.carrierCount(0));
                if(!unit && type==Structure::Jammer) more+="     "+std::string(c.t("Range"))+" "+meters(jammerRadius);
                if(unit?counterTruck(role):type==Structure::CounterBattery)
                    more+="     "+std::string(c.t("Range"))+" "+meters(counterRadius);
                if(!unit && spec(type).range>0) more+="     "+std::string(c.t("Range"))+" "+meters(b.defenseRange(type));
                const char* note=unit && role==Role::Custom?factionHints[int(doctrine)]:
                    unit && role==Role::Grenadier?"Throws grenades at surface targets":
                    unit && role==Role::Surveyor?"R  /  Sight, Strider support and launch detection":
                    unit && role==Role::Tempest?"Stuns machines for 2 s":
                    unit && role==Role::Crucible?"Burning ground for 3 s":
                    unit && role==Role::Resonator?"Ultrasonic wave / Up to 3 targets":
                    unit && role==Role::Listener?"R  /  Deploy to mark artillery launches":
                    !unit && type==Structure::CounterBattery?"Marks artillery launch sites for 5 s":
                    unit && role==Role::Strider && doctrine==Doctrine::Caravan?"Deploy a Surveyor to boost the howitzer":
                    unit && role==Role::AtlasLauncher?"R  /  Deploy launcher":
                    (unit?role==Role::GatlingBoat:type==Structure::RotaryBattery)?"Rapid fire against air and surface targets":
                    unit && role==Role::FlakBoat?"Naval flak: 1 shot/s, 70% accuracy":
                    !unit && type==Structure::Flak?"Slow fire with a chance to miss":
                    !unit && type==Structure::Missile?"Guided missiles":
                    !unit && type==Structure::LaserTower?"Laser against air and surface targets":
                    unit && (role==Role::Gunboat || role==Role::Corvette)?"Water route only":
                    unit && role==Role::Minelayer?"N  /  Lay a mine here":
                    unit && role==Role::Crawler?"J  /  Deploy on a clear 3x3 site":
                    unit && role==Role::BunkerTruck?"J  /  Permanent field bunker (5)":
                    !unit && bunker(type)?"Holds 5 infantry":
                    unit && role==Role::Medic?"Heals human infantry":
                    unit && role==Role::GunnerBot?"Machine gun vs. ground targets":
                    unit && role==Role::FlameBot?"Flame cone at close range":
                    unit && role==Role::LaserBot?"Long-range laser":
                    !unit && wallType(type)?"Click again to extend up to 7 cells":
                    unit && role==Role::Bastion?"R to deploy or pack up":
                    unit && role==Role::Submarine?"Sonar detects submarines":
                    unit && role==Role::Carrier?"Automatic recovery at 30% health":
                    unit && transportCapacity(role)?"Board with infantry, U to unload":
                    !unit && type==Structure::Repair?"Includes one Carrier":
                    !unit && type==Structure::Refinery?"Includes one Harvester":
                    unit && role==Role::Bomber?"Bombers return to a helipad to reload.":
                    unit && role==Role::Engineer?"Repair vehicles or enter buildings":
                    unit && role==Role::RepairTruck?"Right-click a damaged vehicle":
                    unit && role==Role::Harvester?"Change drive and hull in Workshop":
                    !unit && type==Structure::Shipyard?"Place on the shoreline":nullptr;
                tooltip(r,name,stats,more,ice,note,unit,robotInfantry(role),msg,count,progress,price,power);
            }
        }
    }

    // During a network match the chat button occupies the Workshop slot.
    if(c.networked) return;
    auto r=ui.box(Workshop);
    ui.button(r,hover==Workshop);
    productionIcon(g,Tab::Designs,Vec2{r.x+25,r.y+r.h*.5f}*s,29*s,white,chrome::button(hover==Workshop));
    ui.fit({r.x+56,r.y,182,r.h},20,c.t("Workshop"),white,0);
    ui.keycap({r.x+249,r.y+11,39,24},"F4");
}

// The report is read-only. Samples use stable colors, rows use the original
// lobby order, and live scores use the local commander's slot numbering.
struct ReportMetric {
    const char* name;
    const char* description;
    int (*value)(const ReportValues&);
};
constexpr ReportMetric reportColumns[]={
    {"Income","Credits from deliveries, drills and salvage.",[](const ReportValues& v){return v.totals.income;}},
    {"Harvested","Credits delivered by harvesters.",[](const ReportValues& v){return v.totals.harvested;}},
    {"Spent","Credits spent after order refunds.",[](const ReportValues& v){return v.totals.spent;}},
    {"Credits","Credits available.",[](const ReportValues& v){return v.credits;}},
    {"Units","Units in service, including passengers and garrisons.",[](const ReportValues& v){return v.units;}},
    {"Built","Buildings completed.",[](const ReportValues& v){return v.totals.built;}},
    {"Kills","Enemy units destroyed.",[](const ReportValues& v){return v.totals.kills;}},
    {"Lost","Own units lost.",[](const ReportValues& v){return v.totals.lost;}}
};
static_assert(std::size(reportColumns)==reportMetrics);

std::string reportTime(int tick) {
    const int seconds=tick/tickRate;
    return two(seconds/60)+":"+two(seconds%60);
}

void battleReport(const Client& c,HudPaint& ui,int hover) {
    const Battle& b=c.battle;
    const auto& view=c.reportView;
    const int players=b.settings.players;
    const auto bar=ui.reportPanel();
    const float x=bar.x,y=bar.y;
    ui.panel(bar);
    ui.fit({x+22,y+12,480,42},27,c.t("Battle report"),white,0);
    ui.fit({x+520,y+14,130,39},21,reportTime(b.ticks),ice,1);
    const auto toggle=ui.box(ReportToggle);
    ui.button(toggle,hover==ReportToggle);
    ui.fit({toggle.x+9,toggle.y,toggle.w-18,toggle.h},17,c.t(view.summary?"Charts":"Summary"),white);
    auto slot=[&](int seat){return seat==0?c.reportSeat:seat==c.reportSeat?0:seat;};
    auto color=[&](int seat){return b.color(slot(seat));};
    auto player=[&](int seat) {
        const int p=slot(seat);
        return two(seat+1)+"  "+char('A'+b.settings.alliance[p]);
    };
    if(view.summary) {
        ui.fit({x+24,y+80,95,36},16,c.t("Player"),dim,0);
        for(int i=0;i<reportMetrics;++i)
            ui.fit({x+122+i*89.f,y+80,83,36},16,c.t(reportColumns[i].name),ice);
        for(int seat=0;seat<players;++seat) {
            const float top=y+122+seat*48.f;
            const int p=slot(seat);
            const ReportValues values{b.stats[p],b.credits[p],b.count(p)};
            ui.rect({x+20,top,814,44},p?chrome::well:active);
            ui.rect({x+20,top,5,44},faction(color(seat)));
            ui.fit({x+36,top,78,44},18,player(seat),faction(color(seat)),0);
            for(int i=0;i<reportMetrics;++i)
                ui.fit({x+122+i*89.f,top,83,44},17,std::to_string(reportColumns[i].value(values)),white);
        }
        return;
    }
    for(int i=0;i<reportMetrics;++i) {
        const auto button=ui.box(ReportTab+i);
        const bool selected=i==view.metric;
        ui.control(button,selected?chrome::selected:chrome::button(hover==ReportTab+i));
        ui.fit({button.x+6,button.y,button.w-12,button.h},16,c.t(reportColumns[i].name),selected?white:ice);
        if(selected) ui.rect({button.x+7,button.y+button.h-4,button.w-14,2},gold);
    }
    const auto& metric=reportColumns[view.metric];
    const Rect plot=ui.reportPlot();
    const auto& samples=b.history;
    const auto mouse=c.cursor/ui.s;
    const int first=samples.empty()?b.ticks:samples.front().tick;
    const int duration=std::max(1,b.ticks-first);
    const int focus=hover>=ReportRow && hover<ReportRow+players?hover-ReportRow:-1;
    auto visible=[&](int seat){return !(view.hidden&(1u<<seat));};
    auto amount=[&](const ReportSample& point,int seat){return metric.value(point.byColor[color(seat)]);};
    int peak=1;
    for(const auto& point:samples)
        for(int seat=0;seat<players;++seat) if(visible(seat)) peak=std::max(peak,amount(point,seat));
    // Four intervals, with whole-number labels even for very small armies.
    double step=1;
    while(step*20<peak) step*=10;
    if(step*4<peak) step*=step*8>=peak?2:5;
    auto timeX=[&](int tick){return plot.x+plot.w*(float(tick-first)/duration);};
    auto valueY=[&](int v){return plot.y+plot.h*(1.f-float(v/(step*4)));};
    const bool reading=plot.contains(mouse) && !samples.empty();
    const ReportSample* selected=samples.empty()?nullptr:&samples.back();
    if(reading) {
        for(const auto& point:samples)
            if(std::abs(timeX(point.tick)-mouse.x)<std::abs(timeX(selected->tick)-mouse.x)) selected=&point;
    }
    ui.fit({x+22,y+116,611,31},16,c.t(metric.description),chrome::hint,0);
    ui.fit({x+665,y+116,85,31},15,c.t("Player"),dim,0);
    ui.fit({x+750,y+116,78,31},16,reportTime(selected?selected->tick:b.ticks),reading?gold:ice,1);
    ui.rect({x+20,y+151,628,322},chrome::well);
    for(int i=0;i<=4;++i) {
        const float h=plot.y+plot.h*(1.f-.25f*i);
        ui.stroke({plot.x,h},{plot.x+plot.w,h},1,i?line:dim);
        ui.fit({x+23,h-11,46,22},14,std::to_string(static_cast<long long>(i*step)),dim,1);
    }
    const int divisions=std::clamp(duration/tickRate,1,5);
    for(int i=0;i<=divisions;++i) {
        const float v=plot.x+plot.w*i/divisions;
        ui.stroke({v,plot.y},{v,plot.y+plot.h},1,line);
        ui.fit({v-(i==0?0.f:i==divisions?68.f:34.f),plot.y+plot.h+6,68,24},14,
               reportTime(first+int(std::int64_t(duration)*i/divisions)),dim,i==0?0.f:i==divisions?1.f:.5f);
    }
    if(reading) {
        const float v=timeX(selected->tick);
        ui.stroke({v,plot.y},{v,plot.y+plot.h},1.6f,gold);
    }
    for(int seat=0;seat<players;++seat) {
        const auto row=ui.box(ReportRow+seat);
        const bool shown=visible(seat);
        const auto ink=shown?faction(color(seat)):chrome::muted;
        ui.control(row,focus==seat?active:shown?steel:chrome::disabled);
        ui.rect({row.x+8,row.y+8,4,21},ink);
        ui.fit({row.x+20,row.y,58,row.h},16,player(seat),ink,0);
        if(!slot(seat)) ui.diamond({row.x+82,row.y+18},4,white);
        const auto value=selected?amount(*selected,seat):metric.value({b.stats[slot(seat)],b.credits[slot(seat)],b.count(slot(seat))});
        ui.fit({row.x+90,row.y,75,row.h},17,std::to_string(value),shown?white:dim,1);
    }
    // Draw the inspected commander last so even identical curves can be read.
    const int top=focus>=0 && visible(focus)?focus:c.reportSeat;
    for(int pass=0;pass<=players;++pass) {
        if(pass==top) continue;
        const int seat=pass==players?top:pass;
        if(!visible(seat) || !selected) continue;
        const bool hot=seat==focus;
        auto ink=faction(color(seat));
        if(focus>=0 && visible(focus) && !hot) ink=alpha(ink,.3f);
        auto position=[&](const ReportSample& point) {
            return Vec2{timeX(point.tick),valueY(amount(point,seat))};
        };
        Vec2 prev=position(samples.front());
        for(std::size_t i=1;i<samples.size();++i) {
            const auto next=position(samples[i]);
            ui.stroke(prev,next,hot?3.8f:seat==c.reportSeat?2.8f:2.f,ink);
            prev=next;
        }
        const auto marker=position(*selected);
        ui.diamond(marker,6,chrome::well);
        ui.diamond(marker,4.4f,ink);
    }
    ui.diamond({x+31,y+502},4,white);
    ui.fit({x+44,y+484,118,36},16,c.t("You"),ice,0);
    ui.fit({x+149,y+484,684,36},15,c.t("Hover over the chart for values. Click a player to hide or show their line."),dim,1);
}
} // namespace

void Client::drawChat() {
    HudPaint ui(*this);
    const auto r=ui.box(OpenChat);
    const auto accent=chatting?chrome::hint:ice;
    ui.button(r,ui.px(r).contains(cursor));
    ui.boxLine({r.x+13,r.y+13,23,16},accent,2);
    ui.stroke({r.x+19,r.y+29},{r.x+19,r.y+35},2,accent);
    ui.stroke({r.x+19,r.y+35},{r.x+26,r.y+29},2,accent);
    for(int i=0;i<3;++i) ui.rect({r.x+18+5.f*i,r.y+20,3,3},accent);
    ui.fit({r.x+47,r.y,r.w-137,r.h},18,t(chatting?"Send to all":"Chat"),white,0);
    ui.keycap({r.x+r.w-81,r.y+10,70,26},t("Enter"));

    // Keep chat to the left of the pause dialog, even at minimum resolution.
    const bool expanded=chatting || panel==Panel::Pause;
    const float width=std::min(530.f,ui.w/2-292.f);
    float bottom=panel==Panel::Pause?r.y-10:ui.h-169;
    constexpr float size=17, row=22;
    // Wrap at a space when possible, and only between complete UTF-8 glyphs
    // for a long word. The sender and the text retain separate columns.
    auto wrap=[&](std::string_view text) {
        std::vector<std::string_view> rows;
        while(!text.empty()) {
            float used=0;
            size_t end=0,space=0;
            while(end<text.size()) {
                auto next=end+1;
                while(next<text.size() && (text[next]&0xc0)==0x80) ++next;
                used+=hud.measure(size,text.substr(end,next-end),false);
                if(used>width-68 && end) {
                    if(space) end=space;
                    break;
                }
                if(text[end]==' ') space=next;
                end=next;
            }
            rows.push_back(text.substr(0,end));
            text.remove_prefix(end);
        }
        return rows;
    };
    if(chatting) {
        const auto input=chatDraft+(std::fmod(clock,1.f)<.55f?"|":" ");
        const auto rows=wrap(input);
        const float h=39+row*float(rows.size()),top=bottom-h;
        ui.panel({16,top,width,h});
        ui.fit({29,top+4,width-102,23},14,t(chatError?"Message not sent":"Send to all"),chatError?red:ice,0);
        ui.fit({16+width-85,top+4,72,23},13,std::to_string(chatDraft.size())+"/"+std::to_string(Duel::chatLimit),
               chatDraft.size()+3>Duel::chatLimit?red:dim,1);
        ui.rect({28,top+28,width-24,1},line);
        float y=top+32;
        for(auto text:rows) {ui.text(29,y,size,text,white,0,false);y+=row;}
        bottom=top-7;
    }
    const auto now=std::chrono::steady_clock::now();
    const auto& history=duel->chat();
    int remaining=expanded?12:5;
    for(auto it=history.rbegin();it!=history.rend() && remaining>0;++it) {
        if(!expanded && now-it->time>std::chrono::seconds(12)) break;
        const auto rows=wrap(it->text);
        const float h=10+row*float(rows.size()),top=bottom-h;
        if(top<115) break;
        const auto ink=faction(duel->roster().colors[it->seat]);
        ui.rect({16,top,width,h},shade);
        hud.circle(Vec2{26,top+4+row*.5f}*ui.s,4*ui.s,ink);
        ui.fit({31,top+4,30,row},16,two(it->seat+1),white);
        float y=top+5;
        for(auto text:rows) {ui.text(67,y,size,text,white,0,false);y+=row;}
        bottom=top-3;
        remaining-=int(rows.size());
    }
}

void Client::drawHud() {
    HudPaint ui(*this);
    const float s=ui.s,mid=ui.mid;
    int hover=panel==Panel::None?action(cursor):Block;
    selection(*this,ui);
    const auto location=ui.box(ChooseMap);
    ui.button(location,hover==ChooseMap);
    hud.masthead(Vec2{26,29}*s,.28f*s,ice);
    ui.fit({94,16,132,48},21,mapTitle(),white,0);
    ui.fit({232,16,31,48},15,"F2",white);
    ui.panel({mid-203,16,406,48});
    ui.fit({mid-194,17,76,45},16,t("Drills"),dim);
    ui.rect({mid-96,39,192,2},line);
    for(float a:{-118.f,118.f}) ui.rect({mid+a,27,1,26},line);
    for(int i=0;i<drillCount;i++) {
        const auto r=ui.box(DrillGo+i);
        ui.button(r,hover==DrillGo+i);
        ui.relay(battle.relays[i],i,{r.x+r.w/2,r.y+r.h/2},hover==DrillGo+i?20.f:16.f);
    }
    elapsed(ui,mid+156,int(battle.time));
    if(battle.lowPower()) powerWarning(*this,ui);
    for(int a:{Languages,Help,Pause}) ui.button(ui.box(a),hover==a);
    ui.fit(ui.box(Languages),17,localeCodes[int(profile.language)],ice);
    ui.fit(ui.box(Help),18,"F1");
    if(ui.showSpeed) {
        const auto r=ui.box(FastForward);
        const auto ink=gameSpeed>1?chrome::hint:ice;
        ui.control(r,gameSpeed>1?chrome::selected:chrome::button(hover==FastForward));
        for(float offset:{10.f,20.f}) {
            const float xx=r.x+offset;
            hud.tri(Vec2{xx,30}*s,Vec2{xx+9,38}*s,Vec2{xx,46}*s,ink);
        }
        ui.fit({r.x+31,r.y,31,r.h},18,std::to_string(gameSpeed)+"x",ink);
        if(hover==FastForward) ui.label({r.x-42,66,150,22},15,t("Game speed"),white);
    }
    ui.rect({ui.side-45,30,4,16},white);ui.rect({ui.side-37,30,4,16},white);
    if((software || reportFPS) && renderer && fps>0) {
        const float width=battle.lowPower()?std::min(449.f,mid-237.f):449.f;
        ui.label({26,79,width,29},16,renderer->gpuName()+"    "+std::to_string(int(fps))+" FPS",white,0);
    }
    controls(*this,ui,hover);
    sidebar(*this,ui,hover);
    if(training() && panel==Panel::None && !staging && !archive.playing) drawTraining();
    if(profile.prefs.subtitles && panel==Panel::None && !staging && !chatting && !mainBackground) {
        const auto sub=audio.subtitle();
        if(!sub.empty() && (noticeTime<=0 || sub!=notice)) {
            const float width=std::min(550.f,ui.side-414.f);
            ui.label({mid-width*.5f,ui.h-164,width,27},19,t(sub),white);
        }
    }
    if(!attackMode && !targeting && canCommand()) {
        const auto pick=aim(cursor,hover==Mini);
        const auto task=support(pick);
        if(const int truck=bunkerTarget(cursor);truck>=0) {
            bunkering=true;
            const auto* reason=battle.deployIssue(truck);
            const auto ink=reason?red:mineral;
            const float k=std::clamp(s,.96f,2.4f);
            // A low roof and two unfolding supports frame the click point.
            for(int pass=0;pass<2;++pass) {
                const auto tint=pass?ink:bg;
                const float w=(pass?2.5f:5.f)*k;
                hud.line(cursor+Vec2{-10,-10}*k,cursor+Vec2{10,-10}*k,w,tint);
                for(float side:{-1.f,1.f}) {
                    auto at=[&](float x,float y){return cursor+Vec2{side*x,y}*k;};
                    hud.line(at(9,-10),at(14,-4),w,tint);
                    hud.line(at(7,3),at(15,11),w,tint);
                    hud.line(at(15,4),at(15,12),w,tint);
                    hud.line(at(16,11),at(8,11),w,tint);
                }
            }
            const float x=cursor.x/s+232>ui.side?cursor.x/s-232:cursor.x/s+22;
            const auto y=std::clamp(cursor.y/s+15.f,4.f,ui.h-32.f);
            ui.label({x,y,210,23},15,t(reason?reason:"Deploy bunker"),ink,0);
        } else if(int id=entryTarget(pick);hover!=Mini && id>=0) {
            const bool full=battle.occupants(id)>=battle.seats(id);
            const auto ink=full?red:mineral;
            const auto hint=t(full?"Garrison full":"Right-click to garrison");
            const auto x=std::clamp(cursor.x/s+18.f,4.f,ui.side-218.f);
            const auto y=std::clamp(cursor.y/s+15.f,4.f,ui.h-32.f);
            ui.label({x,y,210,23},15,hint,ink,0);
        } else if(task!=Support::None) {
            const bool capture=task==Support::Capture;
            const auto ink=capture?chrome::hint:mineral;
            const auto hint=t(capture?"Capture - uses engineer":
                              task==Support::RepairBuilding?"Repair - uses engineer":"Repair");
            const float width=std::min(235.f,hud.measure(16,hint))+46.f;
            const float x=cursor.x/s,y=cursor.y/s;
            const float left=x+width+18>ui.w?x-width-18:x+18;
            const float top=std::clamp(y+14,4.f,ui.h-38);
            if(capture) {
                ui.stroke({left+13,top+8},{left+13,top+26},2,ink);
                hud.tri(Vec2{left+14,top+8}*s,Vec2{left+28,top+13}*s,Vec2{left+14,top+18}*s,ink);
            } else {
                ui.rect({left+17,top+9,5,16},ink);
                ui.rect({left+12,top+14.5f,15,5},ink);
            }
            ui.label({left+35,top,width-45,34},16,hint,ink,0);
        } else if(const auto* field=harvestTarget(pick)) {
            harvesting=true;
            const auto ink=field->rich?richOre:gold;
            const float k=std::clamp(s,.96f,2.4f)*(hover==Mini?.67f:1.f);
            // Collector jaws bracket the crystal, leaving the hot spot at its center.
            for(float side:{-1.f,1.f}) {
                auto at=[&](float x,float y){return cursor+Vec2{side*x,y}*k;};
                for(int pass=0;pass<2;++pass) {
                    const auto tint=pass?ink:bg;
                    const float w=(pass?3.f:6.f)*k;
                    hud.line(at(9,-10),at(16,-4),w,tint);
                    hud.line(at(15,-5),at(15,6),w,tint);
                    hud.line(at(16,5),at(5,14),w,tint);
                }
            }
            ui.diamond(cursor/s,10*k/s,bg);
            ui.diamond(cursor/s,7.5f*k/s,ink);
            hud.tri(cursor-Vec2{0,7.5f*k},cursor-Vec2{7.5f*k,0},cursor,white);
        }
    }
    if(targeting) {
        // Frame the native crosshair without covering the target.
        const float k=std::max(.8f,s)*(hover==Mini?.67f:1.f);
        hud.ring(cursor,15*k,5.6f*k,bg);
        hud.ring(cursor,15*k,2.1f*k,red);
        for(Vec2 d:{Vec2{1,0},{-1,0},{0,1},{0,-1}}) {
            const Vec2 tangent{-d.y,d.x};
            const auto back=cursor+d*(23*k);
            hud.tri(back-tangent*(6*k),back+tangent*(6*k),cursor+d*(7*k),bg);
            hud.tri(back-tangent*(4*k),back+tangent*(4*k),cursor+d*(11*k),red);
            hud.line(back-tangent*(3.6f*k),back+tangent*(3.6f*k),1.8f*k,white);
        }
    }
}

void Client::drawWorkshop() {
    HudPaint ui(*this);
    int hover=action(cursor);
    const float x=ui.ws,h=ui.h,s=ui.s,mid=x*.5f;
    const auto& d=draft.design;
    auto stats=spec(d);
    const Rect backButton=ui.box(Back);
    ui.button(backButton,hover==Back);
    ui.arrow({backButton.x+10,backButton.y,30,backButton.h},false,white);
    ui.fit({backButton.x+46,backButton.y,backButton.w-58,backButton.h},17,
           t(mainBackground?"Main menu":"Back to battle"),white,0);
    // Keep the antenna and the rotors clear of the blueprint name.
    const float labelWidth=std::min(345.f,mid-96.f);
    ui.fit({29,100,labelWidth,23},17,t("Workshop"),ice,0);
    ui.fit({28,127,labelWidth,44},35,draft.name,white,0);
    const int presetCount=workshopPresetCount(*this);
    if(presetCount) ui.fit({29,170,labelWidth,22},15,t("Drag to rotate"),dim,0);
    else ui.label({mid-164,h-163,328,30},17,t("Drag to rotate"),dim);
    const char* presetHint=nullptr;
    if(presetCount) {
        constexpr const char* names[]={"Standard","Union","Caravan"};
        for(int i=0;i<presetCount;++i) {
            const auto faction=mainBackground?Doctrine(i):battle.settings.doctrine[0];
            const auto presetRole=workshopPresetRole(d.platform,faction);
            const auto kit=workshopPresetDesign(d.platform,faction);
            const auto r=ui.box(WorkshopPreset+i);
            const bool hot=hover==WorkshopPreset+i;
            const bool current=workshopDoctrine==faction && d==kit;
            const auto issue=mainBackground?nullptr:battle.partIssue(kit);
            ui.control(r,issue?chrome::disabled:current?chrome::selected:chrome::button(hot));
            hud.portrait(ui.px({r.x+3,r.y+3,48,48}),presetRole,kit,issue!=nullptr);
            ui.fit({r.x+61,r.y+5,r.w-74,18},14,t(names[int(faction)]),current?ice:dim,0);
            ui.fit({r.x+61,r.y+23,r.w-74,25},19,t(orderType(presetRole,kit).name),white,0);
            if(issue) ui.padlock({r.x+r.w-16,r.y+14},dim);
            if(!mainBackground)
                ui.label({r.x+r.w+16,r.y+8,466,r.h},17,t(factionHints[int(faction)]),white,0);
            if(hot && !d.platform) presetHint=factionHints[int(faction)];
        }
    }
    if(noticeTime>0) ui.fit({29,193,labelWidth,34},17,t(notice),red,0);
    ui.panel({mid-365,h-115,730,89});
    const char* names[]={"Cost","Health","Speed",d.harvester?"Cargo":"Range","Build time"};
    const float values[]={float(stats.cost),stats.hp,stats.speed,d.harvester?float(cargoCapacity):stats.range,stats.buildTime};
    for(int i=0;i<5;++i) {
        float col=mid-365+146.f*i;
        if(i) ui.rect({col,h-96,1,52},alpha(white,.23f));
        ui.fit({col+6,h-101,134,25},16,t(names[i]),white);
        std::string number=value(values[i]);
        if(i==2) {
            char v[32];std::snprintf(v,sizeof(v),"%.1f",double(values[i]));number=v;
        }
        ui.fit({col+6,h-72,134,31},28,number,i==0?ice:white);
    }
    ui.panel({x,0,493,h});
    for(float y:{15.f,h-15}) {
        ui.fastener({x+16,y},1);
        ui.fastener({x+477,y},-1);
    }
    hud.masthead(Vec2{x+32,35}*s,.32f*s,chrome::hint);
    ui.fit({x+115,24,278,46},29,t(editing<0?"New blueprint":"Edit"),white,0);
    ui.fit({x+32,84,420,26},17,t("Name"),dim,0);
    auto name=ui.box(Name);
    ui.socket(name,typing?active:chrome::well);
    if(typing || hover==Name) ui.boxLine(name,ice);
    ui.fit({name.x+14,name.y,393,name.h},22,draft.name+(typing && std::fmod(clock,1.f)<.5f?"|":""),white,0);
    constexpr const char* tabs[]={"Combat","Harvester","Naval","Air"};
    const int activePlan=d.platform?HarvesterPlan+d.platform:d.harvester?HarvesterPlan:CombatPlan;
    for(int a:{CombatPlan,HarvesterPlan,ShipPlan,AirPlan}) {
        const auto r=ui.box(a);
        const bool current=a==activePlan;
        ui.control(r,current?chrome::selected:chrome::button(hover==a));
        ui.fit({r.x+4,r.y,r.w-8,r.h},17,t(tabs[a-CombatPlan]),current?white:dim);
    }
    const auto selectedKit=signature(workshopDoctrine);
    const int drive=hover==Part+13?selectedKit.drive:
        hover>=Part && hover<Part+(d.platform?2:4)?hover-Part:d.drive;
    constexpr const char* factionDrives[]={"Scout legs","Siege legs","Half-tracks"};
    constexpr const char* factionRoofs[]={"Target designator","Heavy mortar","Recovery crane"};
    const char* landParts[]={"Wheels","Tracks","Legs","Hover","Light","Heavy","Rotary gun",
        "Laser","Rotary gun","Laser","Rockets","Howitzer","Jammer",
        factionDrives[int(workshopDoctrine)],factionRoofs[int(workshopDoctrine)]};
    const char* weapon=workshopDoctrine==Doctrine::Union?"Gatling guns":workshopDoctrine==Doctrine::Caravan?"Flak gun":"Missiles";
    const char* shipParts[]={"Light","Heavy","Cannon",weapon,"Jammer"};
    const char* airParts[]={"Light","Heavy","Rotary gun","Laser","Bombs"};
    const auto* labels=d.platform==1?shipParts:d.platform==2?airParts:landParts;
    for(int i=0;i<(d.platform || d.harvester?2:5);i++) {
        const float y=driveY+i*partPitch;
        const auto partLabel=d.platform?(i?"Weapon":d.platform==1?"Deck":"Airframe"):parts[i];
        ui.fit({x+32,y-29,i?420.f:185.f,24},17,t(partLabel),dim,0);
        if(i==0 && !d.platform)
            ui.fit({x+218,y-29,240,24},16,t(drive==3?"Land and water":baseDrive(drive)?"Shallows":"Land route only"),
                drive==3?mineral:dim,1);
    }
    // A blueprint can be drawn up before its prerequisites exist. Keep the
    // locked parts visible for planning and enforce access at production.
    const char* hoveredIssue=nullptr;
    for(int i=0;i<partsAvailable(d);++i) {
        const auto r=ui.box(Part+i);
        const bool chosen=changePart(d,i,workshopDoctrine)==d;
        Design single{};
        single.harvester=d.harvester;
        single.platform=d.platform;
        if(!d.platform && (i==6 || i==7)) single.right=d.right;
        if(!d.platform && (i==8 || i==9)) single.left=d.left;
        const auto issue=mainBackground?nullptr:battle.partIssue(changePart(single,i,workshopDoctrine));
        const bool hot=hover==Part+i;
        if(hot) hoveredIssue=issue;
        const auto color=chosen || hot?white:issue?chrome::muted:dim;
        ui.control(r,issue?chrome::disabled:chosen?chrome::selected:chrome::button(hot));
        if(issue) ui.padlock({r.x+14,r.y+r.h*.5f},color);
        ui.fit({r.x+(issue?23.f:6.f),r.y,r.w-(issue?29.f:12.f),r.h},17,t(labels[i]),color);
    }
    if(d.harvester || d.platform) {
        const auto site=producer(draft.role());
        ui.rect({x+32,416,427,1},faint);
        hud.portrait(ui.px({x+32,433,70,70}),site);
        ui.fit({x+119,436,336,24},16,t("Production"),dim,0);
        ui.fit({x+119,463,336,29},21,t(spec(site).name),white,0);
        if(d.harvester) {
            ui.fit({x+32,520,427,30},17,t("Right-click a mineral field to harvest."),ice,0);
            ui.fit({x+32,556,427,30},17,t("Unload automatically at the refinery."),dim,0);
        } else if(d.platform==1) {
            ui.fit({x+32,520,427,30},17,t("Water route only"),ice,0);
            ui.fit({x+32,556,427,30},17,t("Place on the shoreline"),dim,0);
        } else if(d.left==2) {
            ui.fit({x+32,520,427,30},17,t("Bombers return to a helipad to reload."),ice,0);
        }
    }
    const auto productionIssue=mainBackground?nullptr:battle.techIssue(draft.role(),0,d);
    const auto requirement=hoveredIssue?hoveredIssue:productionIssue;
    if(presetHint) ui.fit({x+32,624,427,30},17,t(presetHint),ice,0);
    else if(requirement) ui.fit({x+32,624,427,30},17,t(requirement),chrome::hint,0);
    else if(ui.combat && (hover==Part+14 || hover==Part+13))
        ui.fit({x+32,624,427,30},17,t(spec(factionBuilding(workshopDoctrine)).name),ice,0);
    else if(!d.platform) ui.fit({x+32,624,427,30},17,t(traction[baseDrive(drive)]),ice,0);
    auto save=ui.box(Save);
    ui.accent(save,hover==Save);
    ui.fit({save.x+9,save.y,save.w-18,save.h},20,t(editing>=0?"Save changes":"Save blueprint"),bg);
    if(editing>=0) {
        auto dup=ui.box(CopyPlan);
        ui.button(dup,hover==CopyPlan);
        ui.fit({dup.x+6,dup.y,dup.w-12,dup.h},17,t("Save as new"));
        auto del=ui.box(DeletePlan);
        ui.button(del,hover==DeletePlan);
        ui.fit(del,17,t(confirmDelete?"Are you sure?":"Remove design"),red);
    }
    if(!mainBackground && training() && battle.missionProgress==4) {
        hud.outline(ui.px(save),white,2*ui.s);
        ui.fit({30,90,ui.ws-60,28},18,t("Choose legs and a weapon, then save the blueprint."),ice,0);
    }
    hud.portrait(ui.px({x+405,20,54,54}),portraitRole(draft.role(),workshopDoctrine),d,productionIssue!=nullptr);
}
void Client::drawLobby() {
    HudPaint ui(*this);
    const float x=ui.w*.5f,y=ui.h*.5f;
    const int hover=action(cursor);
    ui.rect({0,0,ui.w,ui.h},rgb(0x07080a,181));
    ui.panel({x-570,y-350,1140,700});
    const auto& hub=internetLobby;
    ui.fit({x-541,y-329,432,48},30,t("Network game"),white,0);
    auto button=[&](int id,std::string_view caption,bool enabled=true,bool primary=false) {
        const auto r=ui.box(id);
        if(!enabled) ui.control(r,chrome::disabled);
        else if(primary) ui.accent(r,hover==id);
        else ui.button(r,hover==id);
        if(id==LanPrev || id==LanNext) ui.arrow(r,id==LanNext,enabled?white:chrome::muted);
        else ui.fit({r.x+7,r.y,r.w-14,r.h},18,caption,!enabled?dim:primary?bg:white);
    };
    button(LocalTab,"LAN   /   IP",true,!hub.enabled);
    button(InternetTab,t("Internet"),true,hub.enabled);
    button(LobbyBack,std::string(t("Back"))+"   ["+std::string(t("Esc"))+"]");
    ui.rect({x-541,y-268,1069,1},line);
    ui.rect({x-104,y-253,1,527},line);
    const bool stock=charts.chosenFile.empty();
    const auto roster=networkRoster();
    const auto& rules=roster.rules;
    const bool valid=roster.valid() && (stock || hub.enabled);
    const int count=std::popcount(unsigned(roster.humans));
    const int index=int(arenaChoice);
    ui.fit({x-541,y-250,168,49},22,t("Host game"),white,0);
    ui.fit({x-367,y-250,240,49},16,std::string(t(setup.night?"Night":"Daylight"))+"   /   "+
            std::string(t(weatherNames[int(setup.weatherMode)])),chrome::hint,1);
    sectorPreview(ui,{x-541,y-181,222,108},charts.choice,rules,roster.humans);
    ui.rect({x-319,y-181,192,108},bg);
    const char* keys[]={"Starting positions","Drills","Minerals","Rich minerals"};
    const Ink pens[]={white,mineral,gold,richOre};
    for(int i=0;i<4;++i) {
        const Vec2 p{x-300,y-164+i*25.f};
        if(!i) hud.ring(p*ui.s,5*ui.s,1.4f*ui.s,white);
        else {
            ui.diamond(p,5,pens[i]);
            if(i==1) ui.diamond(p,2.6f,bg);
        }
        ui.fit({p.x+14,p.y-12,149,24},15,t(keys[i]),white,0);
    }
    ui.boxLine({x-541,y-181,414,108},line);
    ui.fit({x-541,y-69,207,33},21,stock?(charts.choice.compact?t(charts.choice.name):t(maps[index])):std::string_view(charts.choice.name),white,0);
    const auto totals=std::string(t("Players"))+"  "+std::to_string(count)+"    /    "+
                      std::string(t("AI"))+"  "+std::to_string(rules.players-count);
    ui.fit({x-330,y-69,203,33},17,totals,ice,1);
    ui.fit({x-541,y-37,414,26},15,t("Click a slot to change it."),dim,0);
    const int capacity=charts.choice.capacity();
    for(int i=0;i<maxPlayers;++i) {
        const auto r=ui.box(SeatPick+i);
        if(i>=capacity) {
            ui.control(r,chrome::disabled);
            ui.fit(r,16,"—",chrome::muted);
            continue;
        }
        const auto kind=networkSlots[i];
        const bool closed=kind==SeatKind::Closed;
        const auto color=closed?line:faction(setup.colors[i]);
        ui.control(r,hover==SeatPick+i?active:closed?rgb(0x181c1e):steel);
        ui.fit({r.x+8,r.y+4,35,22},14,two(i+1),closed?dim:white,0);
        if(!closed) hud.circle(Vec2{r.x+r.w*.5f,r.y+15}*ui.s,5*ui.s,color);
        if(!closed) ui.fit({r.x+47,r.y+4,44,22},15,std::string(1,char('A'+setup.alliance[i])),white,1);
        ui.fit({r.x+5,r.y+23,r.w-10,26},16,t(!i?"Host":closed?"Closed":
              kind==SeatKind::Human?"Human":"AI"),closed?dim:kind==SeatKind::Human?white:chrome::hint);
    }
    button(EightHumans,t(capacity==2?"2 humans":capacity==4?"4 humans":"8 humans"),count<capacity);
    button(FillClosed,t("Fill empty slots with AI"),rules.players<capacity);
    button(HostLan,t(hub.enabled?"Host public":"Host on LAN"),valid && !hub.busy());
    button(HostDirect,t(hub.enabled?"Host private":"Host by IP"),valid && !hub.busy());
    ui.fit({x-541,y+241,414,27},15,t(!stock && !hub.enabled?"Select a stock map to host.":count<2?
           "Reserve a seat for another player.":!valid?"Choose at least two teams.":
           "Set teams and colors on the previous screen."),valid?dim:red,0);
    if(hub.enabled) {
        const auto* rooms=hub.service?&hub.service->rooms():nullptr;
        const int size=rooms?int(rooms->size()):0;
        ui.fit({x-78,y-250,257,49},22,t("Open rooms"),white,0);
        button(BrowseLan,t("Refresh"),!hub.busy());
        if(size>lanRows) {
            button(LanPrev,{},lanPage>0);
            button(LanNext,{},(lanPage+1)*lanRows<size);
            ui.fit({x+231,y-244,32,38},17,std::to_string(lanPage+1),white);
        }
        if(!size) {
            ui.socket({x-78,y-181,606,305});
            ui.fit({x-63,y-66,576,38},20,t(hub.busy()?"Connecting":rooms?"No open rooms":"Refresh to find public games."),white);
            ui.fit({x-63,y-22,576,31},16,t("Or enter a private room code below."),dim);
        }
        for(int i=0;i<lanRows && lanPage*lanRows+i<size;++i) {
            const auto& entry=(*rooms)[lanPage*lanRows+i];
            const auto r=ui.box(LanRow+i);
            ui.control(r,hub.code==entry.code?chrome::selected:chrome::button(hover==LanRow+i));
            const auto title=entry.map==customMapCode?t("Custom map"):entry.map==6?t("Knife Pass"):entry.map==7?
                             t("Fern Basin"):t(maps[entry.map-(entry.map>=8?2:0)]);
            ui.fit({r.x+16,r.y+6,296,29},19,title,white,0);
            ui.fit({r.x+16,r.y+35,296,24},16,entry.code,dim,0);
            const auto info=std::string(t("Players"))+"  "+std::to_string(entry.joined)+"/"+
                std::to_string(entry.humans)+"    /    "+std::string(t("AI"))+"  "+std::to_string(entry.players-entry.humans);
            ui.fit({r.x+315,r.y+6,275,58},17,info,ice,1);
        }
        const auto r=ui.box(LobbyAddress);
        ui.fit({r.x,r.y-32,r.w,28},15,t("Room code"),dim,0);
        ui.socket(r);
        if(addressFocused || hover==LobbyAddress) ui.boxLine(r,ice);
        ui.fit({r.x+12,r.y,r.w-24,r.h},19,hub.code+(addressFocused?"_":""),addressFocused?white:ice,0);
        button(ConnectDirect,t("Join game"),!hub.busy(),RoomRelay::validCode(hub.code));
        ui.rect({x-541,y+281,1069,1},line);
        if(noticeTime>0) ui.fit({x-541,y+292,1069,38},17,t(notice),red,0);
        else ui.fit({x-541,y+292,1069,38},17,std::string(t(hub.url.starts_with("ws://")?
                    "Local relay":"Server"))+"    /    "+hub.url,chrome::hint,0);
        return;
    }
    const auto& games=lan.games();
    ui.fit({x-78,y-250,257,49},22,t("LAN games"),white,0);
    button(BrowseLan,t(lan.active()?"Stop search":"Find LAN games"));
    if(games.size()>lanRows) {
        button(LanPrev,{},lanPage>0);
        button(LanNext,{},(lanPage+1)*lanRows<int(games.size()));
        ui.fit({x+231,y-244,32,38},17,std::to_string(lanPage+1),white);
    }
    if(games.empty()) {
        ui.socket({x-78,y-181,606,305});
        const Vec2 center{x+225,y-52};
        for(int i=1;i<=3;++i) hud.ring(center*ui.s,15.f*i*ui.s,1.3f*ui.s,line);
        ui.stroke(center-Vec2{51,0},center+Vec2{51,0},1,line);
        ui.stroke(center-Vec2{0,51},center+Vec2{0,51},1,line);
        const float a=lan.active()?clock*2.35f:-.75f;
        ui.stroke(center,center+Vec2{std::cos(a),std::sin(a)}*45.f,2,ice);
        hud.circle(center*ui.s,3.f*ui.s,ice);
        ui.fit({x-66,y+14,582,34},19,t(lan.active()?"Searching for hosts...":"Find a match on your local network."),white);
        ui.fit({x-66,y+53,582,27},16,t("Or enter the host address below."),dim);
    }
    for(int i=0;i<lanRows && lanPage*lanRows+i<int(games.size());++i) {
        const auto& g=games[lanPage*lanRows+i];
        const auto r=ui.box(LanRow+i);
        const bool picked=duelAddress==g.address && networkPort==std::to_string(g.port);
        ui.control(r,picked?chrome::selected:chrome::button(hover==LanRow+i));
        const auto layout=stockMap(g.arena,g.compact);
        auto ruleset=preset(g.players);
        ruleset.compact=g.compact;
        ruleset.positions=g.positions;
        sectorPreview(ui,{r.x+6,r.y+6,115,58},layout,ruleset,-1);
        ui.fit({r.x+135,r.y+7,215,27},18,g.compact?t(layout.name):t(maps[int(g.arena)]),white,0);
        ui.fit({r.x+135,r.y+36,215,25},15,g.address+"   /   "+std::to_string(g.port),picked?ice:dim,0);
        const auto occupancy=std::to_string(g.latencyMs)+" ms   /   "+std::string(t("Players"))+"  "+std::to_string(g.joined)+"/"+
               std::to_string(g.humans)+"    /    "+std::string(t("AI"))+"  "+std::to_string(g.players-g.humans);
        ui.fit({r.x+351,r.y+5,240,23},17,occupancy,ice,1);
        const auto description=std::string(t(g.allied?"Co-op":"Versus"))+"   /   "+
                               std::string(t(g.night?"Night":"Daylight"))+"   /   "+std::string(t(weatherNames[int(g.weatherMode)]));
        ui.fit({r.x+351,r.y+27,240,19},15,description,g.allied?mineral:chrome::hint,1);
        ui.fit({r.x+351,r.y+46,240,19},14,t(g.victory==VictoryRule::Headquarters?"Headquarters only":"All buildings"),dim,1);
    }
    auto field=[&](int id,std::string_view name,const std::string& data,bool editing) {
        const auto r=ui.box(id);
        ui.fit({r.x,r.y-32,r.w,28},15,name,dim,0);
        ui.socket(r);
        if(editing || hover==id) ui.boxLine(r,ice);
        if(id==LobbyPort && replacePort) ui.rect({r.x+7,r.y+7,r.w-14,r.h-14},active);
        ui.fit({r.x+12,r.y,r.w-24,r.h},19,data+(editing && !(id==LobbyPort && replacePort)?"_":""),editing?white:ice,0);
    };
    const auto decoded=readInvite(duelAddress);
    field(LobbyAddress,t("Host IPv4 or invite code"),duelAddress,addressFocused);
    field(LobbyPort,"TCP",networkPort,portFocused);
    button(ConnectDirect,t("Join game"),true,!duelAddress.empty());
    ui.rect({x-541,y+281,1069,1},line);
    if(decoded.port && noticeTime<=0)
        ui.fit({x-541,y+292,752,38},17,std::string(t("Invite code"))+"   /   "+decoded.address+
               "   /   TCP "+std::to_string(decoded.port),ice,0);
    else ui.fit({x-541,y+292,752,38},17,t(noticeTime>0?notice:"Use a trusted LAN or private VPN."),noticeTime>0?red:chrome::hint,0);
    ui.fit({x+236,y+292,292,38},15,"TCP   "+networkPort+"      /      UDP   "+
           std::to_string(LanDiscovery::defaultPort),dim,1);
}

void Client::drawPanel() {
    if(panel==Panel::Archive) {tc::archive::draw(*this);return;}
    if(panel==Panel::Network) {drawLobby();return;}
    if(panel==Panel::Editor) {drawEditor();return;}
    HudPaint ui(*this);
    float x=ui.w*.5f,y=ui.h*.5f;
    int hover=action(cursor);
    const bool allBases=(panel==Panel::Maps?setup:battle.settings).victory==VictoryRule::AllBases;
    const auto objective=allBases?"Destroy all enemy buildings.":"Destroy all enemy headquarters.";
    constexpr auto objectiveHint="Defenses and captured buildings count.";
    if(panel!=Panel::Maps) ui.rect({0,0,ui.w,ui.h},rgb(0x07080a,182));
    if(panel==Panel::Connection) {
        const bool retry=duel->recovering();
        const int partner=duel->guest?duel->coordinator():
            std::countr_zero(unsigned(duel->humans&~(1<<duel->seat)));
        const int remote=partner?partner:duel->seat;
        const bool allied=remote<maxPlayers && battle.allied(0,remote);
        const bool multiple=duel->humanCount()>2;
        const bool opening=networked && !retry;
        const auto color=opening?ice:chrome::hint;
        const auto* invitation=opening?duel->invite():nullptr;
        const bool relay=duel->internet();
        const float extension=invitation || (opening && relay)?76.f:0.f;
        ui.panel({x-286,y-137-extension,572,274+extension});
        if(opening && relay) {
            ui.fit({x-208,y-201,416,24},15,t("Room code"),dim);
            ui.fit({x-208,y-178,416,38},25,duel->roomCode(),white);
            ui.rect({x-260,y-131,520,1},line);
        } else if(invitation) {
            if(duel->multipleInvites()) for(int id:{InvitePrev,InviteNext}) {
                const auto r=ui.box(id);
                ui.button(r,hover==id);
                ui.arrow(r,id==InviteNext,hover==id?white:ice);
            }
            ui.fit({x-208,y-201,416,24},15,std::string(t("Invite code"))+"   /   "+invitation->address,dim);
            ui.fit({x-208,y-178,416,38},25,invitation->code,white);
            ui.rect({x-260,y-131,520,1},line);
        }
        ui.fit({x-260,y-121,257,31},16,t(relay?"Internet":lan.active()?"LAN game":"Network game"),ice,0);
        ui.fit({x+8,y-121,252,31},16,duel->migrating()?
            std::string(t("Host"))+"   /   "+two(duel->successor()+1):relay?std::string(t("Server")):"TCP   /   "+std::to_string(duel->port()),dim,1);
        ui.rect({x-260,y-84,520,1},line);
        const bool connecting=opening && duel->guest && !duel->seat;
        const char* heading=opening?(connecting?"Connecting":"Waiting for players"):
                            duel->migrating()?"Choosing a new host":retry?"Reconnecting":duel->peerLeft?(multiple?"Host left":
                            allied?"Ally left":"Opponent left"):"Connection lost";
        ui.fit({x-260,y-72,520,44},30,t(heading),white,0);
        if(opening) {
            if(connecting) ui.fit({x-260,y-24,520,28},17,t("Joining the host"),color,0);
            else {
                const auto detail=std::string(!duel->customTitle().empty()?duel->customTitle():t(duel->compact()==2?"Knife Pass":duel->compact()==4?"Fern Basin":maps[int(duel->map())]))+"   /   "+
                    std::string(t("Players"))+"  "+std::to_string(duel->joinedCount())+"/"+
                    std::to_string(duel->humanCount())+"   /   "+std::string(t("AI"))+"  "+
                    std::to_string(duel->roster().players-duel->humanCount());
                ui.fit({x-260,y-24,520,28},17,detail,color,0);
            }
            const int latency=duel->lobbyLatency();
            if(latency>=0) ui.fit({x+72,y+6,188,28},16,
                std::string(t(relay?"Server":duel->guest?"Latency":"Peak latency"))+"   "+std::to_string(latency)+" ms",ice,1);
            ui.fit({x-260,y+6,latency<0?520.f:320.f,28},16,relay?
               (connecting?std::string(t("Connecting")):std::string(t("You"))+"   "+two(duel->seat+1)):
               duel->guest?(connecting?duel->address():
               std::string(t("You"))+"   "+two(duel->seat+1)+"    /    "+duel->address()):
               std::string(t(lan.active()?"Visible in LAN games":"Use a trusted LAN or private VPN.")),dim,0);
            if(duel->canFill()) {
                const auto r=ui.box(StartWithAI);
                ui.button(r,hover==StartWithAI);
                ui.fit({r.x+6,r.y,r.w-12,r.h},17,t("Fill with AI"),white);
                const auto now=ui.box(StartNow);
                if(duel->canStartNow()) ui.button(now,hover==StartNow);
                else ui.control(now,chrome::disabled);
                ui.fit({now.x+5,now.y,now.w-10,now.h},17,t("Start now"),duel->canStartNow()?white:dim);
            } else for(int j=0;j<12;++j) ui.rect({x-260+24.f*j,y+77,16,6},j<=int(clock*5)%12?ice:steel);
        } else {
            const auto detail=std::string(t("Battle paused"))+(retry?"    /    "+std::to_string(duel->secondsLeft())+" s":"");
            ui.fit({x-260,y-24,520,28},17,detail,color,0);
            ui.fit({x-260,y+6,520,28},16,t("Your army and base are preserved."),dim,0);
            const auto r=ui.box(FinishOffline);
            ui.accent(r,hover==FinishOffline);
            ui.fit({r.x+9,r.y,r.w-18,r.h},18,t(multiple?(duel->canReplaceMissing()?"Replace with AI":"Continue offline"):
                allied?"Continue with AI":"Continue against AI"),bg);
        }
        const auto leave=ui.box(LeaveLink);
        ui.button(leave,hover==LeaveLink);
        ui.fit({leave.x+8,leave.y,leave.w-16,leave.h},17,std::string(t(opening?"Cancel":"Leave match"))+"   ["+std::string(t("Esc"))+"]",white);
        return;
    }
    if(panel==Panel::Maps) {
        const Rect landscape=ui.landscapeBox();
        ui.surround({0,0,ui.w,ui.h},landscape,rgb(0x07080a,200));
        ui.panel({x-7,y-352,654,604});
        ui.surround({x-647,y-352,640,604},landscape,chrome::well);
        const auto ink=white,secondary=dim;
        const bool custom=!charts.chosenFile.empty();
        ui.fit({x-562,y-326,210,22},14,std::string(t("Skirmish"))+"   /   "+
            std::string(t(custom?"Custom maps":"Select map")),secondary,0);
        ui.fit({x-351,y-326,93,22},14,two(charts.current+1)+" / "+two(int(charts.library.size())),secondary,1);
        ui.fit({x-562,y-305,304,37},27,custom?std::string_view(charts.choice.name):
            charts.choice.compact?t(charts.choice.name):t(maps[int(arenaChoice)]),ink,0);
        for(int id:{MapLeft,MapRight,EditorOpen,PageBack,PageForward}) {
            if((id==PageBack || id==PageForward) && charts.library.size()<=Cartography::pageSize) continue;
            const auto r=ui.box(id);
            if(editionLocked(id)) {ui.lockedButton(r,t("Map editor"));continue;}
            ui.button(r,hover==id);
            const auto ink=hover==id?white:ice;
            if(id==EditorOpen) ui.fit({r.x+4,r.y,r.w-8,r.h},18,t("Map editor"),ink);
            else ui.arrow(r,id==MapRight || id==PageForward,ink,id==PageBack || id==PageForward);
        }
        const int first=charts.firstCard();
        const auto chart=ui.sectorBox();
        sectorPreview(ui,chart,charts.choice,setup,1,charts.swapPlayer,hover-SwapStart,&charts.survey);
        const auto span=value(2*sectorLimit(setup.compact));
        ui.fit({chart.x+8,chart.y+7,138,24},15,span+" x "+span+" m",ink,0);
        ui.fit({chart.x+chart.w-158,chart.y+chart.h-30,150,24},14,t("Click terrain to inspect"),ice,1);
        if(renderer && charts.landscape && !worldReady(charts.landscape->ground())) {
            ui.rect(landscape,chrome::panel);
            ui.fit(landscape,16,t("Loading terrain..."),dim);
        } else if(charts.inspection && landscape.contains(cursor/ui.s)) {
            const Rect label{landscape.x,landscape.y+landscape.h-27,landscape.w,27};
            ui.rect(label,shade);
            ui.fit(label,15,t("Reset view"),white);
        }
        ui.fit({chart.x+54,chart.y+chart.h+2,chart.w-108,34},16,
               t(charts.swapPlayer<0?"Click two circles to move or swap players.":"Choose a second start or click again to cancel."),
               charts.swapPlayer<0?secondary:ice);
        for(int i=0;i<Cartography::pageSize && first+i<int(charts.library.size());++i) {
            const Rect r=ui.box(Change+i);
            const auto& entry=charts.library[first+i];
            const bool chosen=charts.current==first+i;
            const auto& m=entry.data;
            ui.control(r,chosen?chrome::selected:chrome::button(hover==Change+i));
            // These are keyboard shortcuts for this page, not map numbers.
            ui.fit({r.x+4,r.y,20,r.h},14,std::to_string(i+1),chosen?white:secondary);
            const auto name=entry.path.empty()?(m.compact?t(m.name):t(maps[int(m.arena)])):std::string_view(m.name);
            ui.fit({r.x+30,r.y,184,r.h},16,name,chosen?white:ink,0);
            ui.fit({r.x+217,r.y,46,r.h},14,m.compact==2?"1v1":m.compact==4?"2v2":"2 - 8",chosen?white:secondary,1);
        }
        const auto sky=ui.box(WeatherChoice);
        ui.button(sky,hover==WeatherChoice);
        ui.fit({sky.x+6,sky.y,sky.w-12,sky.h},17,t(weatherNames[int(setup.weatherMode)]),ice);
        const auto lighting=ui.box(NightMode);
        ui.button(lighting,hover==NightMode);
        ui.fit(lighting,17,t(setup.night?"Night":"Daylight"),setup.night?ice:chrome::hint);
        ui.fit({x+348,y-325,105,41},17,t("Players"),dim,1);
        for(int a:{Fewer,More}) {
            const bool available=a==More?setup.players<charts.choice.capacity():setup.players>2;
            auto r=ui.box(a);
            ui.control(r,available?chrome::button(hover==a):chrome::disabled);
            ui.fit(r,26,a==Fewer?"-":"+",available?ice:line);
        }
        ui.fit({x+515,y-325,58,41},25,value(float(setup.players)));
        for(int i=0;i<formationCount;i++) {
            const auto match=formation(i);
            const bool chosen=setup.players==match.players && std::equal(setup.alliance.begin(),
                setup.alliance.begin()+setup.players,match.alliance.begin());
            auto r=ui.box(Preset+i);
            const bool enabled=match.players<=charts.choice.capacity();
            ui.control(r,!enabled?chrome::disabled:chosen?chrome::selected:chrome::button(hover==Preset+i));
            const auto mode=i==3?"4  /  "+std::string(t(formations[i])):std::string(formations[i]);
            ui.fit({r.x+7,r.y,r.w-14,r.h},18,mode,!enabled?chrome::muted:chosen?white:ice);
        }
        ui.fit({x+15,y-198,86,32},16,t("Faction"),dim,0);
        ui.fit({x+108,y-198,84,32},16,t("Team"),dim);
        ui.fit({x+198,y-198,98,32},16,t("Difficulty"),dim);
        ui.fit({x+302,y-198,113,32},16,t("Tactics"),dim);
        ui.fit({x+425,y-198,183,32},16,t("Color"),dim,0);
        for(int i=0;i<maxPlayers;++i) {
            const int a=TeamChoice+2*i;
            const auto left=ui.box(a);
            const auto top=left.y;
            if(i>=2 && directSetup()) break;
            const bool enabled=i<setup.players;
            const bool ally=setup.alliance[0]==setup.alliance[i];
            if(!enabled) continue;
            const int paletteStart=Swatch+maxPlayers*i;
            const bool picking=hover>=paletteStart && hover<paletteStart+maxPlayers;
            const bool pointed=hover==SwapStart+i || hover==DoctrineChoice+i || charts.swapPlayer==i;
            ui.socket({x+5,top-4,612,46},pointed?steel:chrome::well);
            const auto card=ui.box(DoctrineChoice+i);
            ui.button(card,pointed);
            ui.fit({x+14,top,24,18},14,two(i+1),white);
            ui.fit({x+39,top,62,18},13,t(i?(ally?"Ally":"Enemy"):"You"),ally?mineral:white);
            ui.fit({x+12,top+17,88,20},14,t(setup.doctrine[i]==Doctrine::Union?"Union":
                   setup.doctrine[i]==Doctrine::Caravan?"Caravan":"Standard"),ice);
            if(i) {
                for(int id:{SkillChoice+i,StyleChoice+i}) {
                    auto r=ui.box(id);
                    ui.button(r,hover==id);
                    auto name=id==SkillChoice+i?difficulties[int(setup.difficulty[i])]:tactics[int(setup.tactic[i])];
                    const auto caption=t(name);
                    const auto split=caption.find(' ');
                    if(split!=std::string_view::npos && hud.measure(14,caption,true)>r.w-22) {
                        ui.fit({r.x+5,r.y+2,r.w-22,16},14,caption.substr(0,split),white);
                        ui.fit({r.x+5,r.y+19,r.w-22,16},14,caption.substr(split+1),white);
                    } else ui.fit({r.x+5,r.y,r.w-22,r.h},16,caption,white);
                    ui.arrow({r.x+r.w-18,r.y,16,r.h},true,ice);
                }
            } else ui.fit({x+198,top,217,38},16,"—",dim);
            for(int j=0;j<2;++j) {
                auto r=ui.box(a+j);
                ui.button(r,hover==a+j);
                ui.arrow(r,j!=0,hover==a+j?white:ice);
            }
            ui.fit({left.x+25,top,34,38},19,std::string(1,char('A'+setup.alliance[i])));
            for(int j=0;j<maxPlayers;++j) {
                const int swatch=paletteStart+j;
                const auto chip=ui.box(swatch);
                Vec2 center{chip.x+chip.w*.5f,chip.y+chip.h*.5f};
                const bool chosen=setup.colors[i]==j;
                if(chosen || picking || pointed) {
                    ui.control(chip,hover==swatch?active:chosen?chrome::selected:steel);
                    if(chosen) hud.ring(center*ui.s,8.f*ui.s,1.5f*ui.s,white);
                }
                const bool open=chosen || picking || pointed;
                hud.circle(center*ui.s,(open?6.7f:4.f)*ui.s,open?faction(j):alpha(faction(j),.55f));
                if(chosen) {
                    ui.stroke(center+Vec2{-4,0},center+Vec2{-1,3},1.7f,bg);
                    ui.stroke(center+Vec2{-1,3},center+Vec2{4,-4},1.7f,bg);
                }
            }
        }
        const bool valid=setup.valid();
        if(directSetup()) {
            ui.socket({x+5,y-21,612,191});
            ui.fit({x+21,y-8,342,32},20,t("Direct duel"),demoEdition?chrome::muted:white,0);
            const auto input=ui.box(PeerAddress);
            if constexpr(demoEdition) {
                ui.fit({x+21,y+25,580,26},15,t("Available in the full game."),dim,0);
                ui.lockedButton(ui.box(HostGame),t("Host game"));
                ui.lockedButton(ui.box(JoinGame),t("Join game"));
                ui.control(input,chrome::disabled);
                ui.fit({input.x+10,input.y,input.w-20,input.h},17,t("Host IPv4 or invite code"),chrome::muted);
            } else {
                ui.fit({x+398,y-8,203,32},16,"TCP  /  "+std::to_string(Duel::defaultPort),ice,1);
                ui.fit({x+21,y+25,580,26},15,t("The host selects the map, factions and colors."),dim,0);
                ui.socket(input);
                if(addressFocused || hover==PeerAddress) ui.boxLine(input,ice);
                const auto address=duelAddress.empty() && !addressFocused ? std::string(t("Host IPv4 or invite code")) :
                                   duelAddress+(addressFocused?"_":"");
                ui.fit({input.x+10,input.y,input.w-20,input.h},17,address,addressFocused?white:ice);
                for(int a:{HostGame,JoinGame}) {
                    const auto r=ui.box(a);
                    ui.button(r,hover==a);
                    ui.fit({r.x+6,r.y,r.w-12,r.h},18,t(a==HostGame?"Host game":"Join game"),a==HostGame && !valid?dim:white);
                }
                ui.fit({x+21,y+124,580,32},15,t(noticeTime>0?notice:"Use a trusted LAN or private VPN."),noticeTime>0?red:chrome::hint,0);
            }
        }
        ui.panel({x-647,y+252,1294,100});
        ui.fit({x-617,y+265,683,39},20,t(objective),white,0);
        const bool teams=hover>=TeamChoice && hover<TeamChoice+2*setup.players;
        const auto hint=hover>=DoctrineChoice && hover<DoctrineChoice+setup.players?
            (setup.doctrine[hover-DoctrineChoice]==Doctrine::Union?"Switch off a Factory for 45 extra power.":
             setup.doctrine[hover-DoctrineChoice]==Doctrine::Caravan?"Refit near a stationary Repair truck.":"Click to change faction."):
            !valid?"Choose at least two teams.":teams?"Use the same letter for allies.":
            allBases?objectiveHint:objective;
        ui.fit({x-617,y+308,683,28},16,t(hint),valid?dim:red,0);
        auto back=ui.box(CancelMatch),start=ui.box(StartMatch);
        const auto online=ui.box(NetworkSetup);
        if(editionLocked(NetworkSetup)) ui.lockedButton(online,t("Network"));
        else {
            ui.button(online,hover==NetworkSetup);
            ui.fit({online.x+7,online.y,online.w-14,online.h},18,std::string(t("Network"))+"   [N]",ice);
        }
        ui.button(back,hover==CancelMatch);
        ui.fit({back.x+10,back.y,back.w-20,back.h},18,std::string(t("Cancel"))+"   ["+std::string(t("Esc"))+"]");
        if(valid) ui.accent(start,hover==StartMatch);
        else ui.control(start,chrome::disabled);
        ui.fit({start.x+10,start.y,start.w-20,start.h},19,std::string(t("Deploy"))+"   ["+std::string(t("Enter"))+"]",valid?bg:dim);
    } else if(panel==Panel::Languages) {
        ui.panel({x-199,y-256,398,536});
        ui.fit({x-170,y-230,340,43},28,t("Language"));
        for(int i=0;i<int(Language::Count);++i) {
            auto r=ui.box(LanguageChoice+i);
            bool activeLanguage=int(profile.language)==i;
            ui.control(r,activeLanguage?chrome::selected:chrome::button(hover==LanguageChoice+i));
            ui.fit(r,20,languageName(Language(i)));
        }
        ui.fit({x-165,y+222,330,31},15,std::string(t("Esc"))+"    "+std::string(t("Back")),dim);
    } else if(panel==Panel::Help) {
        ui.panel({x-479,y-346,958,692});
        ui.text(x-439,y-310,16,"TITAN COMMAND     /     "+std::string(t("Controls")),ice);
        ui.fit({x-439,y-281,878,40},31,t(objective),white,0);
        if(allBases) ui.fit({x-439,y-240,878,22},17,t(objectiveHint),dim,0);
        const char* tips[]={"Mine minerals and capture drills for extra income.",
            "Build near your base or a held drill",
            "Right-click damaged vehicles with a repair truck or an engineer.",
            "Right-click a building to repair or capture it. This consumes the engineer.",
            "Select a design to produce it. Open the workshop to change parts.",
            "Build shipyards on the coast. Green markers show available sites.",
            "Gunboats stay on water. Hovercraft can cross the shoreline."};
        for(int i=0;i<int(std::size(tips));i++)
            ui.fit({x-439,y-217+i*21.f,880,21},18,t(tips[i]),white,0,false);
        ui.rect({x-439,y-65,878,1},line);
        const char* entries[][2]={{"Left click / drag","Select units"},{"Shift + LMB","Add or remove a unit"},
            {"Right click","Move, mine, repair or attack"},{"Shift + RMB","Queue attack-move"},{"B","Stop"},
            {"Ctrl + 0 - 9","Save a group"},{"0 - 9","Recall a group"},{"G","Select all"},
            {"H","Go to headquarters"},{"WASD","Pan the camera"},{"Q / E","Rotate camera"},
            {"F12","Save screenshot"},{networked?"Enter":"F4",networked?"Chat":"Open workshop"},
            {"F6","Language"},{"Tab","Autopilot"},{"Space","Pause"},{"F2","New battle"},{"M","Mute"},
            {"Double-click","Select visible units of this type"},{"F","Center"},
            {"Production","Right-click to cancel"},{"Production","Ctrl + click to add or remove five"},
            {"Repair pad","Repair queue"},{"Ctrl + RMB","Refit"},{"Engineer","Rebuild crossing"},
            {"Transport","Right-click to board"},{"U","Unload"},{"R","Siege mode"},{"N","Lay mine"},{"J","Deploy HQ"},
            {"J","Deploy bunker"},{"Garrison","Right-click to garrison"},{"U","Evacuate"},
            {"Service sites","Right-click to capture"},{"Service sites","T + click to demolish"},
            {"Production","Right-click to set a rally point"},{"B","Clear rally point"},
            {"T + LMB","Attack-move"},{"Ctrl+Shift+RMB","Queue move"},{"P","Patrol to cursor"},
            {"K","Cycle stance"},{"L","Cycle formation"}};
        constexpr int rows=(int(std::size(entries))+1)/2;
        for(int i=0;i<int(std::size(entries));i++) {
            float xx=x-439+(i/rows)*453.f,yy=y-56+(i%rows)*(310.f/rows);
            ui.fit({xx,yy,135,20},15,bindingHint(entries[i][0]),ice,0);
            ui.fit({xx+148,yy,277,20},15,bindingHint(entries[i][1]),white,0,false);
        }
        if(networked) ui.fit({x-415,y+261,830,39},17,t(duel->pauseOwner()>=0?"Battle paused":"The battle continues while this menu is open"),chrome::hint);
        else {
            ui.fit({x-439,y+261,321,39},16,"F7 / F8    "+std::string(t("Save / load battle")),ice,0);
            ui.fit({x-115,y+261,230,39},17,t("Click to return"),chrome::hint);
            ui.fit({x+118,y+261,321,39},16,"F9 / F11    "+std::string(t("Record / watch replay")),ice,1);
        }
    } else {
        bool end=panel==Panel::Result;
        if(end) {
            battleReport(*this,ui,hover);
            x+=435;
            ui.panel({x-201,y-270,402,540});
            ui.fit({x-181,y-228,362,34},21,mapTitle(),ice);
            ui.fit({x-181,y-167,362,65},46,t(battle.allied(0,battle.winner)?"Victory":"Defeat"),ui.team(battle.winner));
            ui.fit({x-181,y-77,362,36},18,std::string(t("Victory condition"))+"  /  "+
                   std::string(t(allBases?"All buildings":"Headquarters only")),white);
        } else {
            ui.panel({x-255,y-210,510,484});
            ui.fit({x-216,y-173,432,26},18,mapTitle(),ice);
            ui.fit({x-228,y-128,456,58},46,t("Paused"),white);
            ui.fit({x-215,y-(allBases?56:44),430,33},20,t(objective),white);
            if(allBases) ui.fit({x-225,y-23,450,24},15,t(objectiveHint),dim);
        }
        if(networked) {
            const int owner=duel->pauseOwner();
            const auto by=owner<0?std::string(t("Pause requested")):
                std::string(t("Paused by player"))+" "+two(owner+1);
            ui.fit({x-216,y+8,432,31},18,by,chrome::hint);
            if(owner>=0) ui.fit({x-216,y+39,432,26},15,
                t(owner==duel->seat?"Only you can resume":"Only that player can resume"),dim);
        }
        else {
            const auto r=ui.box(FrontArchive);
            if(editorTest) ui.fit(r,18,std::string(t("Test map"))+"  /  "+std::string(mapTitle()),ice);
            else {
                ui.button(r,hover==FrontArchive);
                ui.fit({r.x+7,r.y,r.w-14,r.h},18,t("Saves & replays"),white);
            }
        }
        for(int a:{OpenSettings,ReturnHome}) {
            auto r=ui.box(a);
            ui.button(r,hover==a);
            ui.fit({r.x+7,r.y,r.w-14,r.h},18,t(a==OpenSettings?"Settings":editorTest?"Back to editor":networked?"Leave match":"Main menu"),white);
        }
        for(int a:{Resume,Restart,Exit,Auto}) {
            auto r=ui.box(a);
            const bool enabled=pauseEnabled(*this,a);
            if(!enabled) {
                ui.control(r,chrome::disabled);
                ui.padlock({r.x+17,r.y+r.h*.5f},chrome::muted);
            } else if(a==Resume) ui.accent(r,hover==a);
            else ui.button(r,hover==a);
            const float inset=enabled?7.f:29.f;
            ui.fit({r.x+inset,r.y,r.w-2*inset,r.h},18,t(a==Resume?(end?(battle.settings.mission && battle.winner==0?
                   (battle.settings.mission>=campaignCount?"Main menu":"Next mission"):editorTest?"Back to editor":"Skirmish"):"Resume"):a==Restart?"Restart":a==Exit?"Quit game":"Watch demo"),!enabled?chrome::muted:a==Resume?bg:white);
        }
    }
}
} // namespace tc
