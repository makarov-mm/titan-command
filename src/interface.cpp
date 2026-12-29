#include "layout_ui.hpp"
#include "arena/district.hpp"
#include <cstdio>

namespace tc {
namespace {
constexpr Ink bg=rgb(0x111416,243),shade=rgb(0x0b0e0f,206),line=rgb(0x44494c),
    steel=rgb(0x222629), faint=rgb(0x2e3337), active=rgb(0x303b43);
constexpr Ink mineral=rgb(0x7dffba), richOre=rgb(0x84ace2);
std::string value(float v) {return std::to_string(int(std::round(v)));}
std::string sizeLabel(Structure type) {
    const auto n=std::to_string(footprint(type));
    return n+"x"+n;
}
constexpr const char* surfaces[]={"Road","Soil","Mud","Water"};
constexpr const char* traction[]={"Fast on roads, slow in mud","Traction on soil and mud",
                                    "Steady on all land surfaces","Land and water"};
bool waitingToLaunch(const Building& b) {
    return b.type==Structure::Shipyard && !b.queue.empty() && b.queue.front().progress>=1.f;
}
template<class T>
std::string title(const Client& c,const T& item) {
    if(!item.planName.empty()) return item.planName;
    if(item.role==Role::Gunboat && item.design.left==1) return std::string(c.t("Corvette"));
    if(item.role==Role::Helicopter && item.design.left==2) return std::string(c.t("Bomber"));
    return std::string(c.t(spec(item.role).name));
}
struct HudPaint : LayoutUI {
    Hud& g;
    const Battle& battle;
    explicit HudPaint(Client& c):LayoutUI(c),g(c.hud),battle(c.battle){}
    Ink team(int player) const {return faction(battle.color(player));}
    std::string owner(const Client& c,int player) const {
        if(battle.settings.players==2) return {};
        return "  /  "+std::string(c.t(!player?"You":battle.allied(0,player)?"Ally":"Enemy"))+
            " "+char('A'+battle.settings.alliance[player]);
    }
    void rect(Rect r,Ink color) {g.rect(px(r),color);}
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
        constexpr float d=.707107f;
        constexpr Vec2 offsets[]={{1,0},{d,d},{0,1},{-d,d},{-1,0},{-d,-d},{0,-1},{d,-d}};
        for(auto delta:offsets)
            g.text(x+delta.x*radius,y+delta.y*radius,size*s,value,rgb(0x000000),0,bold);
        g.text(x,y,size*s,value,color,0,bold);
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
    void face(Rect r,Ink top,Ink bottom,float cut=7.f) {g.plate(px(r),top,bottom,.5f*cut*s);}
    void panel(Rect r,Ink fill=bg) {
        const float bevel=std::min(8.f,r.h*.18f);
        face({r.x+1,r.y+3,r.w,r.h},rgb(0x040506,90),rgb(0x040506,40),bevel);
        face(r,rgb(0x434a4f),rgb(0x2a3034),bevel);
        face({r.x+1,r.y+1,r.w-2,r.h-2},fill,fill,bevel-1);
    }
    // Recesses and slotted screws on the cast instrument housing.
    void socket(Rect r,Ink top,Ink bottom) {
        face(r,rgb(0x040608),rgb(0x596062),2);
        face({r.x+1,r.y+1,r.w-2,r.h-2},top,bottom,2);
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
    // Every dialog has one accented button for what it is about.
    void accent(Rect r,bool hot) {face(r,hot?white:rgb(0xecb051),hot?rgb(0xf4d79a):rgb(0xe79b23));}
    void button(Rect r,bool hot) {face(r,hot?rgb(0x465056):rgb(0x2b3135),hot?rgb(0x333c42):rgb(0x1f2427));}
    void keycap(Rect r,std::string_view label) {
        face(r,rgb(0x0d1012),rgb(0x1c2024),4.f);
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
// Amber seven-segment instrument. A fixed pitch keeps the clock from
// shifting as the digits roll over. Long games still show every minute.
void elapsed(HudPaint& ui,float mid,int seconds) {
    const Rect plate{mid-34,24,68,32};
    ui.socket(plate,rgb(0x110e09),rgb(0x231e14));
    if(seconds>=6000) {
        ui.fit({mid-31,25,62,30},17,two(seconds/60)+":"+two(seconds%60),gold);
        return;
    }
    constexpr unsigned digits[]{0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    constexpr Rect segment[]={{1,0,8,2},{8,2,2,7},{8,10,2,7},{1,17,8,2},
                              {0,10,2,7},{0,2,2,7},{1,8.5f,8,2}};
    auto digit=[&](float x,int n) {
        for(int i=0;i<7;++i) {
            const auto bar=segment[i];
            ui.rect({mid+x+bar.x,30.5f+bar.y,bar.w,bar.h},digits[n]&(1u<<i)?gold:rgb(0x3c2c14));
        }
    };
    digit(-27,seconds/600);
    digit(-14,seconds/60%10);
    digit(4,seconds/10%6);
    digit(17,seconds%10);
    for(float y:{35.f,42.f}) ui.rect({mid-1.25f,y,2.5f,2.5f},gold);
}

void minimapContent(Client& c, HudPaint& ui) {
    auto& h=c.hud;
    auto& b=c.battle;
    auto s=ui.s;
    const Rect map=c.minimap();
    const RadarProjection radar(c.camera,map);
    h.gradient(map,rgb(0x0d191b),rgb(0x080e10));
    for(float i=1;i<16;++i) {
        const float u=map.x+i*map.w/16.f;
        h.line({u,map.y},{u,map.y+map.h},.55f*s,alpha(ice,.065f));
    }
    for(float i=1;i<10;++i) {
        const float v=map.y+i*map.h/10.f;
        h.line({map.x,v},{map.x+map.w,v},.55f*s,alpha(ice,.065f));
    }
    h.radarImage(radar,b.arena);
    auto corner=radar.project({-kLimit,0,-kLimit});
    for(Vec3 p:{Vec3{kLimit,0,-kLimit},{kLimit,0,kLimit},{-kLimit,0,kLimit},{-kLimit,0,-kLimit}}) {
        const auto next=radar.project(p);
        h.line(corner,next,1.3f*s,rgb(0x4f555a));
        corner=next;
    }
    for(int i=1;i<6;i++) {
        const float t=kLimit*(i/3.f-1.f);
        h.line(radar.project({t,0,-kLimit}),radar.project({t,0,kLimit}),1,alpha(dim,.13f));
        h.line(radar.project({-kLimit,0,t}),radar.project({kLimit,0,t}),1,alpha(dim,.13f));
    }
    const auto& terrain=coverFor(b.arena);
    for(auto& cover:terrain) {
        if(!b.coverActive(int(&cover-terrain.data()),true)) continue;
        const auto p=radar.project(cover.center);
        const auto x=radar.east*cover.half.x,z=radar.south*cover.half.z;
        h.tri(p-x-z,p+x-z,p+x+z,rgb(0x4b5155));
        h.tri(p-x-z,p+x+z,p-x+z,rgb(0x4b5155));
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
    for(int i=0;i<citySiteCount;++i) {
        const auto& site=b.city[i];
        if(!(site.bridge || site.depot || site.owner>=0)) continue;
        const bool seen=b.cityVisible(0,i);
        if(!seen && !b.explored(0,terrain[i].center)) continue;
        const Vec2 p=radar.project(terrain[i].center)/s;
        if(site.depot && b.coverActive(i,true)) {
            const auto ink=seen && site.owner>=0?ui.team(site.owner):white;
            ui.diamond(p,9,bg);
            ui.rect({p.x-1.6f,p.y-5,3.2f,10},ink);
            ui.rect({p.x-5,p.y-1.6f,10,3.2f},ink);
        } else if(!site.bridge && site.owner>=0 && seen) {
            ui.diamond(p,5,bg);
            ui.diamond(p,3.8f,ui.team(site.owner));
        } else if(site.bridge && terrain[i].kind==CoverKind::WestApproach && i+1<citySiteCount) {
            const auto q=radar.project(terrain[i+1].center)/s;
            const auto center=(p+q)*.5f;
            const auto ink=b.coverActive(i,true)?gold:mineral;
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
        const auto ink=site->rallyBlocked?red:gold;
        h.line(start,end,2.4f*s,shade);
        h.line(start,end,s,ink);
        ui.diamond(end/s,6,bg);
        ui.diamond(end/s,4.5f,ink);
        ui.diamond(end/s,2,bg);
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
    if(!crawler && c.placing==Structure::Wall) {
        const auto plan=c.battle.wallPlan(c.wallAnchor,point);
        const int existing=c.wallAt(point);
        // Project translucent wall volumes without writing depth. Even the
        // rear edge of an invalid segment is legible through a tall obstacle.
        for(int i=0;i<(existing>=0?1:plan.count);++i) {
            const auto o=existing>=0?point:plan.cells[i];
            const auto color=existing>=0?ice:plan.blocked[i]?red:plan.issue?gold:mineral;
            Vec2 lo[4],hi[4];
            for(int j=0;j<4;++j) {
                const auto p=onGround(c.battle.arena,o+Vec3{j==0||j==3?-5.f:5.f,0,j<2?-5.f:5.f});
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
        return c.camera.screen(onGround(c.battle.arena,point+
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
void cityOverlay(Client& c,HudPaint& ui,int focus) {
    const auto& b=c.battle;
    const auto& lots=coverFor(b.arena);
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
            const int paired=i+(box.kind==CoverKind::WestApproach?1:-1);
            if(focus==paired) continue;
            const auto* worker=b.find(site.worker);
            if(worker && worker->crossing==paired && b.cityVisible(0,paired)) continue;
            if(!worker && paired<i && b.cityVisible(0,paired)) continue;
        }
        auto at=onGround(b.arena,box.center);
        if(!site.open) at.y=std::max(at.y+3.f,2*damagedPlot(b.arena,box,site.stage(),site.depot).half.y);
        const auto p=c.camera.screen(at+Vec3{0,2,0})/ui.s;
        if(p.x<12 || p.x>ui.side-12 || p.y<64 || p.y>ui.h-20) continue;
        const auto owner=site.owner>=0?ui.team(site.owner):white;
        if(site.depot) {
            ui.diamond(p,13,bg);
            ui.rect({p.x-2,p.y-7,4,14},owner);
            ui.rect({p.x-7,p.y-2,14,4},owner);
            if(site.contested) ui.label({p.x+14,p.y-11,14,20},20,"!",red,0);
        }
        const bool capacity=!site.depot && !site.bridge && (occupied || hot);
        const float bar=p.y-(site.depot?21:8);
        if(capacity) garrisonFlag(ui,{p.x,bar-12},id);
        if(!site.bridge && (hot || occupied || site.hp<site.maxHp)) {
            ui.meter({p.x,bar+1.5f},60,saturate(site.hp/site.maxHp),site.depot || occupied?owner:gold,2.5f);
        }
        if(!site.open && (site.progress>0 || (site.bridge && site.worker>=0))) {
            ui.rect({p.x-37,bar-10,74,8},bg);
            const auto ink=site.contested?red:site.capturing>=0?ui.team(site.capturing):ice;
            ui.rect({p.x-35,bar-8,70*saturate(site.progress),4},ink);
        }
        if(!hot && !(site.bridge && !site.open && (site.worker>=0 || engineer))) continue;
        std::string name(c.t(site.bridge?(site.open?"Crossing open":"Rebuild crossing"):
                             site.depot?"Repair depot":occupied?"Garrison":"Civilian building"));
        if(!site.bridge) name+="   "+value(site.hp);
        if((site.bridge && site.worker>=0) || site.capturing>=0) name+="   "+value(100*site.progress)+"%";
        if(site.contested) name+="   !";
        const bool friendly=site.depot && b.allied(0,site.owner);
        const float width=std::clamp(ui.g.measure(15,name)+24.f,142.f,245.f);
        const float left=std::clamp(p.x-width/2,4.f,ui.side-4-width);
        const float height=site.depot?(friendly?49.f:71.f):28.f;
        const float top=std::max(68.f,bar-height-(capacity?24.f:13.f));
        ui.label({left+5,top+2,width-10,24},15,name,site.contested?red:site.depot || occupied?owner:ice);
        if(site.depot) {
            const char* status=friendly?(site.worker>=0?"Repairing":"Send for repair"):
                site.capturing>=0?"Capture":"Right-click to capture";
            ui.label({left+5,top+25,width-10,20},14,c.t(status),mineral);
            if(!friendly) ui.label({left+5,top+46,width-10,20},14,c.t("T + click to demolish"),gold);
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
    const auto ink=site.rallyBlocked?red:gold;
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
    const auto* producer=c.rallyProducer();
    if(producer && producer->rallySet && !c.tool && !c.buildingMode()) rallyFlag(c,ui,*producer);
    for(const auto& mine:c.battle.mines) if(c.battle.allied(0,mine.team)) {
        const auto m=c.camera.screen(mine.pos);
        if(m.x<0 || m.x>ui.side*s || m.y<0 || m.y>ui.h*s) continue;
        const auto ink=mine.armedAt>c.battle.ticks?gold:ui.team(mine.team);
        hud.ring(m,6*s,1.3f*s,ink);
        hud.circle(m,1.95f*s,ink);
    }
    for(auto& u:c.battle.units) {
        if(!c.battle.allied(0,u.team) && !c.battle.canSeeUnit(0,u)) continue;
        bool chosen=std::find(c.selected.begin(),c.selected.end(),u.id)!=c.selected.end();
        if(chosen && !u.path.empty()) {
            Vec3 previous=u.pos;
            for(auto& point:u.path) {
                orderLeg(c,ui,previous,point,u.attackMove?gold:ice);
                previous=point;
            }
            if(c.battle.explored(0,previous)) hud.ring(c.camera.screen(previous),4*s,1.5f*s,ice);
        }
        auto p=c.camera.screen(centerOfUnit(u)+Vec3{0,unitSize(u),0})/s;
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
            ui.meter({p.x,p.y-7},w,ratio,ratio<.25f?gold:ui.team(u.team),2.5f);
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
                for(int slot=0;slot<3;slot++) ui.rect({p.x-10+7.f*slot,p.y,5,3},slot<u.bombs?gold:faint);
            if(chosen && u.role==Role::Harvester) {
                ui.rect({p.x-w/2-2,p.y-2,w+4,5},shade);
                ui.rect({p.x-w/2,p.y-1,w*u.cargo/cargoCapacity,3},gold);
                ui.rect({p.x-w/2,p.y-1,w*u.richCargo/cargoCapacity,3},richOre);
            }
        }
        if(c.hoverId==u.id && !hover && !c.dragging && (u.range>0 || u.role==Role::Minelayer)) {
            auto rank=u.stars==3?std::string(c.t("Veteran")):std::string(c.t("Damage dealt"))+" "+
                std::to_string(int(u.damageDealt))+" / "+value(rankThresholds[u.stars]);
            if(u.stars) rank+="   +"+std::to_string(10*u.stars)+"%";
            ui.label({p.x-107,p.y-68,214,23},15,rank,gold);
        }
        const bool hot=chosen || c.hoverId==u.id;
        if(!u.team && u.role==Role::Bastion && (hot || u.deployment>0) && !u.onPad) {
            const bool changing=u.deployment>0 && u.deployment<1;
            const auto ink=changing?gold:ice;
            std::string mode(c.t(u.deployment==1?"Siege mode":u.deploying?"Deploy":"Pack up"));
            if(changing) mode+="  "+value(100*(u.deploying?u.deployment:1-u.deployment))+"%";
            else if(u.deployment==0) mode=c.t("Bastion");
            ui.label({p.x-67,p.y-40,134,23},15,mode,ink);
            if(changing)ui.rect({p.x-71,p.y-18,142*(u.deploying?u.deployment:1-u.deployment),2},ink);
        } else if(!u.team && transportCapacity(u.role) && hot) {
            ui.label({p.x-60,p.y-43,120,24},15,std::string(c.t(spec(u.role).name))+"  "+
                std::to_string(passengerCount(u))+"/"+std::to_string(transportCapacity(u.role)),white);
            const int cap=transportCapacity(u.role);
            for(int j=0;j<cap;j++)ui.rect({p.x-61+j*122.f/cap,p.y-19,122.f/cap-2,3},j<passengerCount(u)?ice:line);
        } else if(u.role==Role::Submarine && hot) {
            const bool exposed=u.revealedUntil>c.battle.ticks;
            ui.label({p.x-81,p.y-43,162,25},15,c.t(exposed?"Surfaced":"Submerged"),exposed?gold:ice);
        } else if(u.repairPad>=0 && !u.team && (hot || u.onPad)) {
            ui.label({p.x-65,p.y-44,130,25},15,c.t(u.onPad?"Repairing":"Repair queue"),u.onPad?mineral:gold);
        } else if(u.refitPad>=0 && !u.team) {
            ui.label({p.x-63,p.y-48,126,24},15,std::string(c.t("Refit"))+"   "+value(100*u.refitProgress)+"%",gold);
        } else if(u.servicing) {
            const auto ink=u.capturing?gold:mineral;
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
    cityOverlay(c,ui,cityHover);
    for(auto& b:c.battle.buildings) {
        if(!c.battle.allied(0,b.team) && !c.battle.canSee(0,b.pos)) continue;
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
        Ink col=creating?gold:ui.team(b.team);
        if(&b==producer && !c.tool && !c.buildingMode() && !c.attackMode) {
            const auto ink=b.rallyBlocked?red:b.rallySet?gold:ice;
            const auto hint=b.rallyBlocked?"Rally point blocked":b.rallySet?
                "Right-click to move   /   B to clear":"Right-click to set a rally point";
            ui.label({p.x-114,p.y-58,228,24},14,c.t(hint),ink);
        }
        ui.meter(bar,78,creating?b.progress:saturate(b.hp/b.maxHp),col);
        if(status) {
            std::string state;
            if(b.disabled) state=c.t("Offline");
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
                                        16,state,b.disabled?gold:mineral);
        } else if(missing) {
            ui.label({p.x-114,p.y-33,228,25},16,c.t(missing),gold);
        } else if(waiting) {
            ui.label({p.x-104,p.y-33,208,25},16,c.t("Waiting for clear water"),gold);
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
        if(auto f=c.oreAt(c.camera.pick(c.cursor,c.battle.arena))) {
            auto p=c.camera.screen(f->pos)/s;
            ui.label({p.x-93,p.y-68,186,26},16,std::string(c.t(f->rich?"Rich minerals":"Minerals"))+
                "   "+value(float(f->amount))+(f->rich?"   x3":""),f->rich?richOre:gold);
        }
    }
    if(c.buildingMode() && !hover) placement(c,ui);
    else if(!c.buildingMode() && !c.tool && !c.attackMode && (c.selected.size()==1 || hover==DeployHQ))
        if(const auto* crawler=ui.context(c,DeployHQ)) placement(c,ui,crawler);
    if(c.placing==Structure::Shipyard) shipyardGuide(c,ui,hover!=None);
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
    if(c.attackMode && !c.targeting) hud.ring(c.cursor,14*s,2*s,gold);
    if(c.noticeTime>0) {
        ui.label({mid-152,c.battle.lowPower()?101.f:84.f,304,34},18,c.t(c.notice),white,.5f,false);
    }
}

constexpr const char* toolNames[]={"Repair","Sell","Power"};
constexpr Ink toolInk[]={mineral,gold,ice};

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
        ui.face(badge,rgb(0x1a1e22),rgb(0x0c0e10),4);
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
        ui.g.portrait(ui.px(r),u->role,u->design);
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
        ui.g.portrait(ui.px(r),u.role,u.design);
        number(r,entry.count);
        ui.boxLine(r,hot?white:line);
        const float fraction=entry.maxHp>0?saturate(entry.hp/entry.maxHp):0;
        ui.rect({r.x,r.y+r.h-2,r.w*fraction,2},fraction>.35f?ice:gold);
        if(!hot) continue;
        auto name=title(c,u);
        std::string info=std::string(c.t("Health"))+"  "+value(entry.hp)+" / "+value(entry.maxHp);
        if(entry.count==1) {
            if(u.role==Role::Harvester)
                info+="    "+std::string(c.t("Cargo"))+"  "+std::to_string(u.cargo)+"/"+std::to_string(cargoCapacity);
            else if(bomber(u)) info+="    "+std::string(c.t("Bombs"))+"  "+std::to_string(u.bombs)+"/3";
            else if(mobileJammer(u)) info+="    "+std::string(c.t("Range"))+"  "+value(mobileJammerRadius);
            else if(u.range) info+="    "+std::string(c.t("Range"))+"  "+value(c.battle.unitRange(u));
            if(mobility(u)==Mobility::Land || mobility(u)==Mobility::Hover) {
                const auto surface=c.battle.currentSurface(u.pos);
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
        ui.face(r,hover==a?active:steel,bg,7);
        ui.keycap({r.x+6,r.y+6,30,27},a==MineDrop?"N":a==DeployHQ?"J":a==Disembark?"U":"R");
        const bool loading=a==MineDrop && actionUnit->ready[0]>c.battle.ticks;
        auto text=std::string(c.t(a==MineDrop?"Lay mine":a==DeployHQ?
                                 (actionUnit->role==Role::BunkerTruck?"Deploy bunker":"Deploy HQ"):a==Disembark?
                                 (c.selected.empty()?"Evacuate":"Unload"):
                                 actionUnit->deploying?"Pack up":"Siege mode"));
        if(loading) text+="   "+value(std::ceil((actionUnit->ready[0]-c.battle.ticks)/float(tickRate)));
        const auto* blocked=a==DeployHQ?c.battle.deployIssue(actionUnit->id):nullptr;
        ui.fit({r.x+41,r.y,r.w-47,r.h},16,text,loading || blocked?gold:ice);
        if(hover==a && blocked) {
            ui.label({r.x-219,r.y,210,r.h},15,c.t(blocked),red);
        }
    }
    if(b.defeated[0] || b.autoplay[0]) {
        ui.label({23,115,220,32},16,c.t(b.defeated[0]?"Spectating":"Tab to take command"),ice,0);
    }
    if(ui.showSetup) {
        auto r=ui.box(SetupGame);
        ui.panel(r,hover==SetupGame?faint:active);
        ui.boxLine(r,ice);
        ui.fit({r.x+9,r.y,r.w-18,r.h},17,std::string(c.t("Skirmish"))+"   [F2]",white);
    }
    if(c.tool) {
        auto r=ui.box(Begin);
        const auto color=toolInk[c.tool-RepairTool];
        ui.panel(r);
        ui.rect({r.x,r.y,3,r.h},color);
        ui.fit({r.x+10,r.y,r.w-20,r.h},17,std::string(c.t(toolNames[c.tool-RepairTool]))+
            "   /   "+std::string(c.t("Right-click to cancel")),color);
        if(!hover) {
            const int id=c.toolTarget();
            const auto* site=b.building(id);
            const char* issue=c.toolIssue(id);
            std::string label;
            if(issue) label=c.t(issue);
            else if(c.tool==SellTool) label=std::string(c.t("Sell"))+"   +"+std::to_string(b.saleValue(id));
            else if(c.tool==PowerTool) label=std::string(c.t(site->disabled?"Enable":"Disable"))+"   "+
                (site->disabled?"+":"-")+value(float(-spec(site->type).power));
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
        Ink col=gold;
        if(c.buildingMode()) {
            auto why=b.canBuild(c.placing,c.buildPoint());
            const char* choose=c.placing==Structure::Shipyard?"Place on the shoreline":"Choose a site";
            label=std::string(c.t(spec(c.placing).name))+"   "+sizeLabel(c.placing)+"    /    "+
                std::string(c.t(hover?choose:why?why:"Left click to place"));
            col=hover?gold:why?red:mineral;
            if(c.placing==Structure::Wall && !hover) {
                const auto plan=b.wallPlan(c.wallAnchor,c.buildPoint());
                const bool existing=c.wallAt(c.buildPoint())>=0;
                label=existing?std::string(c.t("Extend wall")):
                    std::to_string(plan.count)+" x "+std::string(c.t("Wall"))+"   /   "+std::to_string(plan.cost)+
                    "   "+std::string(c.t(plan.issue?plan.issue:"Left click to place"));
                col=existing?ice:plan.issue?red:mineral;
            }
        }
        ui.panel(r,c.staging && hover==Begin?active:bg);
        ui.rect({r.x,r.y,3,r.h},col);
        ui.fit({r.x+10,r.y,r.w-20,r.h},17,label,col);
    }
}

void productionTabs(const Client& c,HudPaint& ui,int hover) {
    constexpr const char* headings[]={"Base","Defense","Designs","Infantry","Vehicles","Naval","Air"};
    static_assert(std::size(headings)==tabCount);
    for(int i=0;i<tabCount;++i) {
        const Tab tab=Tab(i);
        const auto r=ui.box(Category+i);
        const bool over=hover==Category+i, selected=c.tab==tab, ready=c.tabAvailable(tab);
        // The seven keys share one recessed switch bank. Each has a
        // shallow lip, with an amber index under the current position.
        if(selected && ready) ui.face(r,rgb(0xd59336),rgb(0xf4bc63),1);
        else if(ready || over) ui.face(r,over?rgb(0x485256):rgb(0x343b3e),rgb(0x1c2224),1);
        else ui.face(r,rgb(0x1d2124),rgb(0x121517),1);
        ui.rect({r.x+1,r.y,r.w-2,1},selected?rgb(0x67451a):alpha(white,ready?.18f:.055f));
        if(selected) ui.rect({r.x+6,r.y+r.h+1,r.w-12,2},gold);

        const Ink ink=!ready?rgb(0x687379):selected?bg:over?white:ice;
        const Vec2 p{r.x+r.w*.5f,r.y+r.h*.5f};
        const auto center=p*ui.s;
        const float size=29*ui.s;
        switch(tab) {
            case Tab::Base: ui.g.buildingIcon(int(Structure::HQ),center,size,ink); break;
            case Tab::Defense:
                // A split shield keeps the defense silhouette distinct from the tank.
                for(float side:{-1.f,1.f}) {
                    auto point=[&](float x,float y){return (p+Vec2{x*side,y})*ui.s;};
                    const auto a=point(1,-13),b=point(12,-9),d=point(10,4),e=point(1,13);
                    ui.g.tri(a,b,d,ink);
                    ui.g.tri(a,d,e,ink);
                }
                break;
            case Tab::Designs: ui.g.roleIcon(int(Role::Custom),center,size,ink); break;
            case Tab::Infantry: ui.g.roleIcon(int(Role::Rifleman),center,size,ink); break;
            case Tab::Vehicles: ui.g.roleIcon(int(Role::Tank),center,size,ink); break;
            case Tab::Naval: ui.g.roleIcon(int(Role::Gunboat),center,size,ink); break;
            case Tab::Air: ui.g.roleIcon(int(Role::Helicopter),center,size,ink); break;
            case Tab::Count: break;
        }
        if(!over) continue;
        const auto roles=tabRoles(tab);
        const auto name=c.t(headings[i]);
        std::string source;
        if(!roles.empty()) source=c.t(spec(producer(roles.front())).name);
        if(!roles.empty() || tab==Tab::Designs) {
            const int count=tab==Tab::Designs?c.battle.orderCount(Role::Custom,0,true):
                                              c.battle.orderCount(roles.front());
            if(!source.empty()) source+="   ";
            source+=std::to_string(count)+" / "+std::to_string(orderLimit);
        }
        const float width=std::max(ui.g.measure(18,name),ui.g.measure(16,source))+28;
        const float height=source.empty()?38.f:60.f;
        const float x=ui.side-width-10,y=p.y-height*.5f;
        ui.panel({x,y,width,height});
        ui.fit({x+14,y+7,width-28,24},18,name,white,0);
        if(!source.empty()) ui.fit({x+14,y+31,width-28,21},16,source,ready?ice:gold,0);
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
    ui.face({x,64,width,34},rgb(0x482017),rgb(0x200f0c),5);
    ui.rect({x+1,64,33,33},gold);
    ui.bolt({x+17,81},bg);
    ui.fit({x+39,64,warning,33},18,deficit,gold);
    if(guns) {
        ui.rect({x+50+warning,71,1,19},red);
        ui.fit({x+61+warning,64,detail,33},17,offline,white);
    }
    ui.rect({x+2,96,width-4,2},red);
}
void sidebar(Client& c,HudPaint& ui,int hover) {
    auto& b=c.battle;
    auto& g=c.hud;
    const float x=ui.side,h=ui.h,s=ui.s;
    g.gradient(ui.px({x-13,0,13,h}),rgb(0x050607,0),rgb(0x050607,158),true);
    g.enamel(ui.px({x,0,330,h}),s);
    g.gradient(ui.px({x,0,330,h}),rgb(0x576367,53),rgb(0x080b0c,112));
    ui.rect({x,0,2,h},rgb(0x72787a));
    ui.rect({x+2,0,2,h},rgb(0x0d0f12));
    ui.rect({x+6,0,1,h},alpha(white,.13f));
    ui.socket({x+9,45,312,192},rgb(0x070b0c),rgb(0x121719));
    const auto status=b.radar[0]?mineral:dim;
    ui.socket({x+182,14,132,28},rgb(0x090f10),rgb(0x151f20));
    ui.fastener({x+13,11},1);
    ui.fastener({x+319,11},-1);
    g.buildingIcon(6,Vec2{x+32,28}*s,25*s,b.radar[0]?ice:dim);
    ui.fit({x+54,10,127,38},20,c.t("Radar"),hover==Home?ice:white,0);
    ui.fit({x+188,10,93,38},14,c.t(b.radar[0]?"Online":"Offline"),status,1);
    for(int i=0;i<4;i++) ui.rect({x+288+i*5.f,31-i*4.f,3,5+i*4.f},b.radar[0]?status:i==0?gold:line);
    ui.socket({x+9,239,312,58},rgb(0x080d0e),rgb(0x171d1e));
    ui.rect({x+164,244,1,47},line);
    minimapContent(c,ui);
    ui.diamond({x+24,254},9,gold);ui.diamond({x+24,254},4,bg);
    ui.fit({x+42,237,131,32},23,std::to_string(b.credits[0])+" / "+std::to_string(b.capacity[0]),gold,0);
    const bool low=b.lowPower();
    if(low) {
        ui.face({x+166,240,154,56},rgb(0x57251c),rgb(0x2a100b),2);
        ui.rect({x+167,241,4,54},alpha(red,.75f+.23f*std::sin(4.f*b.time)));
    }
    const auto color=low?gold:ice;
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
            ui.rect(cell,i?color:gold);
        }
        ui.fit({start,275,134,22},i && low?16.f:14.f,c.t(i?(low?"Low power":"Power"):"Credits"),
               i && low?white:i?color:dim,float(i));
    }
    ui.socket({x+9,342,312,50},rgb(0x090c0d),rgb(0x121516));
    productionTabs(c,ui,hover);
    auto tooltip=[&](Rect r,std::string name,std::string line1,std::string line2,Ink color,
                     const char* note=nullptr,bool orders=false,bool bot=false) {
        float y=std::clamp(r.y-12,120.f,h-215);
        const float height=(note?120.f:96.f)+(orders?52.f:0.f)+(bot?24.f:0.f);
        ui.panel({x-319,y,306,height},rgb(0x0f1215,251));
        ui.rect({x-319,y,3,height},color);
        ui.fit({x-303,y+10,277,25},20,name,white,0);
        ui.fit({x-303,y+41,277,20},16,line1,dim,0,false);
        ui.fit({x-303,y+65,277,20},16,line2,color,0,false);
        if(note) ui.fit({x-303,y+89,277,20},16,c.t(note),mineral,0);
        if(bot) ui.fit({x-303,y+113,277,20},15,c.t("Repaired by Engineers and repair trucks"),dim,0);
        if(orders) {
            ui.rect({x-303,y+height-56,277,1},line);
            ui.fit({x-303,y+height-50,277,20},15,c.t("Right-click to cancel"),ice,0);
            ui.fit({x-303,y+height-29,277,20},15,c.t("Ctrl + click to add or remove five"),ice,0);
        }
    };
    constexpr const char* hints[]={"2 HP per credit","Half the value at current health","Toggle building power"};
    for(int a:{RepairTool,SellTool,PowerTool}) {
        const int i=a-RepairTool;
        const auto r=ui.box(a);
        const Ink ink=toolInk[i],fill=c.tool==a?active:hover==a?faint:steel;
        ui.face(r,rgb(0x677073),rgb(0x07090b),3);
        ui.face({r.x+1,r.y+1,r.w-2,r.h-3},c.tool==a?bg:rgb(0x3c4345),fill,2);
        ui.rect({r.x+6,r.y+r.h-4,r.w-12,2},c.tool==a || hover==a?ink:alpha(ink,.16f));
        toolIcon(ui,a,{r.x+17,r.y+r.h*.5f},ink,fill);
        ui.fit({r.x+33,r.y,r.w-39,r.h},15,c.t(toolNames[i]),white,0);
        if(hover==a) tooltip(r,std::string(c.t(toolNames[i])),
            std::string(c.t(a==RepairTool?"Choose a building or vehicle":"Choose your building")),
            std::string(c.t(hints[i])),ink,a==SellTool?"Orders transfer or get refunded":nullptr);
    }
    // Render the same model portraits for presets and saved blueprints.
    // Price is always visible. The full name and requirements live in the tooltip.
    auto finishTile=[&](Rect r,int price,bool hot,bool locked,int count,float progress) {
        if(price>0) {
            const float chip=std::min(r.w,21.f+8.f*std::to_string(price).size());
            const float y=r.y+r.h-19;
            g.gradient(ui.px({r.x,y-5,r.w,24}),rgb(0x0a0d10,0),rgb(0x060809,187));
            ui.face({r.x,y,chip,19},rgb(0x0c0e10,216),rgb(0x060809,245),5);
            const auto color=locked?dim:b.credits[0]<price?red:gold;
            ui.diamond({r.x+8,y+9.5f},3.6f,color);
            ui.fit({r.x+15,y,chip-17,19},15,std::to_string(price),color,0);
        }
        if(locked) {
            Vec2 p{r.x+r.w-10,r.y+10};
            ui.rect({p.x-10,p.y-10,20,20},shade);
            g.ring((p+Vec2{0,-2})*s,3.8f*s,1.8f*s,dim);
            ui.rect({p.x-5.5f,p.y-1,11,7},dim);
            ui.rect({p.x-1,p.y,2,4},bg);
        }
        if(count>0) {
            const auto digits=std::to_string(count);
            const float width=std::min(r.w-23,13.f+10.f*digits.size());
            ui.rect({r.x+1,r.y+1,width+2,23},bg);
            ui.rect({r.x+1,r.y+1,width,21},ice);
            ui.fit({r.x+3,r.y+1,width-4,21},17,digits,bg);
        }
        // Recessed portrait windows. Keep the heavy rim for the one
        // unit under the pointer and mark queued cards with a lit edge.
        ui.rect({r.x,r.y+r.h,r.w,1},alpha(white,locked?.07f:.17f));
        if(hot) ui.boxLine(r,ice,2.f);
        else if(count>0) ui.boxLine(r,alpha(ice,.68f));
        else ui.rect({r.x,r.y,r.w,1},rgb(0x080909));
        if(count>0 && progress>0)
            ui.rect({r.x+1,r.y+r.h-3,(r.w-2)*saturate(progress),2},ice);
    };
    if(c.tab==Tab::Designs) {
        const DesignCards plans(c);
        const int n=plans.size();
        const auto* vehicle=c.refitTarget();
        const auto* selected=c.selected.size()==1?b.find(c.selected.front()):nullptr;
        const bool compatible=selected && isVehicle(selected->role) && selected->role!=Role::Strider;
        const auto refit=ui.box(Refit);
        ui.rect(refit,vehicle?active:hover==Refit?faint:steel);
        ui.fit({refit.x+4,refit.y,refit.w-8,refit.h},16,c.t(vehicle?"Cancel":"Refit"),compatible?ice:dim);
        if(vehicle || hover==Refit) ui.boxLine(refit,vehicle?gold:ice);
        if(hover==Refit) tooltip(refit,std::string(c.t("Refit")),
            std::string(c.t(compatible?"Choose a compatible design":"Select a combat vehicle")),
            std::string(c.t("Same drive and hull required")),ice,"Requires repair pad");
        ui.fit({x+58,catalogTop-1,107,36},15,std::string(c.t(vehicle?"Refit":"Designs"))+"  "+std::to_string(plans.page+1)+
            " / "+std::to_string(std::max(1,(n+plansPerPage-1)/plansPerPage)),vehicle?gold:white);
        for(int a:{PrevPage,NextPage}) {
            ui.rect(ui.box(a),hover==a?active:steel);ui.fit(ui.box(a),20,a==PrevPage?"<":">",ice);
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
                g.portrait(ui.px(r),p.role(),p.design,true);
                finishTile(r,bp.cost,hover==Card+i,true,count,progress);
                const auto label=ui.box(Edit+i);
                ui.rect(label,steel);
                ui.fit({label.x+4,label.y,label.w-8,label.h},15,p.name,dim);
                if(hover==Card+i) tooltip(r,p.name,std::string(c.t("Right-click to cancel")),
                    std::string(c.t("Ctrl + click to add or remove five")),gold);
                continue;
            }
            const auto issue=vehicle?b.canRefit(vehicle->id,p.design,c.refitPad):b.canProduce(p.role(),0,p.design,p.name);
            const bool locked=vehicle?issue && std::string_view(issue)!="Insufficient credits":
                b.techIssue(p.role(),0,p.design)!=nullptr;
            const int price=vehicle?(issue && std::string_view(issue)=="Same drive and hull required"?
                0:refitCost(*vehicle,p.design)):bp.cost;
            g.portrait(ui.px(r),p.role(),p.design,locked);
            float progress=0;
            const int count=b.pending(p.role(),p.design,p.name,&progress);
            finishTile(r,price,hover==Card+i,locked,count,progress);
            const auto edit=ui.box(Edit+i);
            ui.rect(edit,hover==Edit+i?active:steel);
            ui.fit({edit.x+4,edit.y,edit.w-8,edit.h},15,hover==Edit+i?c.t("Edit"):p.name,ice);
            if(hover==Card+i || hover==Edit+i) {
                const auto* note=p.design.platform==1?"Water route only":
                    p.design.platform==2?(p.design.left==2?"Bombers return to a helipad to reload.":"Helipad"):
                    traction[p.design.drive];
                tooltip(r,p.name,std::string(c.t("Health"))+"  "+value(bp.hp)+"   /   "+
                    std::string(c.t(p.design.harvester?"Cargo":"Range"))+"  "+
                    value(p.design.harvester?float(cargoCapacity):bp.range>0?bp.range+b.sensorBonus(0):0.f),
                    issue?std::string(c.t(issue)):vehicle?std::string(c.t("Refit"))+"   "+std::to_string(price):
                        std::string(c.t("Build time"))+"  "+value(bp.buildTime),
                    issue?red:ice,note,!vehicle);
            }
        }
    } else {
        const auto roles=tabRoles(c.tab);
        const bool unit=!roles.empty();
        const int n=cardCount(c.tab);
        for(int i=0;i<n;++i) {
            auto r=ui.box(Card+i);
            const Role role=unit?roles[i]:Role::Custom;
            const auto type=Structure(i+(c.tab==Tab::Defense?baseCards:0));
            const int price=unit?spec(role).cost:spec(type).cost;
            const auto tech=unit?b.techIssue(role):b.techIssue(type);
            const bool locked=tech!=nullptr;

            const bool hot=hover==Card+i || (!unit && c.placing==type);
            if(unit) {
                r.h-=unitCaption;
                Rect caption{r.x,r.y+r.h,r.w,unitCaption};
                ui.rect(caption,hot?active:steel);
                ui.fit({caption.x+3,caption.y,caption.w-6,caption.h},14,c.t(spec(role).name),locked?dim:hot?ice:white);
            }
            if(unit) g.portrait(ui.px(r),role,spec(role).design,locked);
            else g.portrait(ui.px(r),type,locked);
            float progress=0;
            const int count=unit?b.pending(role,{}, {},&progress):0;
            finishTile(r,price,hot,locked,count,progress);
            if(hover==Card+i) {
                const auto msg=unit?b.canProduce(role):tech?tech:price>b.credits[0]?"Insufficient credits":nullptr;
                const auto name=c.t(unit?spec(role).name:spec(type).name);
                const float hp=unit?spec(role).hp:spec(type).hp;
                const float secs=unit?spec(role).buildTime:spec(type).buildTime;
                std::string stats=std::string(c.t("Health"))+" "+value(hp)+"     "+std::string(c.t("Build time"))+" "+value(secs);
                const int power=unit?0:spec(type).power;
                std::string more=unit?std::string(c.t(spec(producer(role)).name)):
                    sizeLabel(type)+"     "+std::string(c.t("Power"))+"  "+(power>0?"+":"")+std::to_string(power);
                if(unit && spec(role).range>0) more+="     "+std::string(c.t("Range"))+" "+value(spec(role).range+b.sensorBonus(0));
                if(unit && transportCapacity(role)) more+="     "+std::string(c.t("Seats"))+" "+std::to_string(transportCapacity(role));
                if(unit && role==Role::Carrier) more+="     "+std::string(c.t("Ready"))+" "+
                    std::to_string(b.carrierReady(0))+"/"+std::to_string(b.carrierCount(0));
                if(!unit && type==Structure::Jammer) more+="     "+std::string(c.t("Range"))+" "+value(jammerRadius);
                if(!unit && spec(type).range>0) more+="     "+std::string(c.t("Range"))+" "+value(b.defenseRange(type));
                const char* note=unit && (role==Role::Gunboat || role==Role::Corvette)?"Water route only":
                    unit && role==Role::Minelayer?"N  /  Lay a mine here":
                    unit && role==Role::Crawler?"J  /  Deploy on a clear 3x3 site":
                    unit && role==Role::BunkerTruck?"J  /  Permanent field bunker (6)":
                    !unit && type==Structure::Bunker?"Holds 10 infantry":
                    unit && role==Role::Medic?"Heals human infantry":
                    unit && role==Role::GunnerBot?"Machine gun vs. ground targets":
                    unit && role==Role::FlameBot?"Flame cone at close range":
                    unit && role==Role::LaserBot?"Long-range laser":
                    !unit && type==Structure::Wall?"Click again to extend up to 7 cells":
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
                tooltip(r,std::string(name),stats,msg?std::string(c.t(msg)):more,msg?red:ice,note,unit,robotInfantry(role));
            }
        }
    }

    auto r=ui.box(Workshop);
    ui.face(r,hover==Workshop?white:rgb(0x797d79),rgb(0x0e1113),3);
    ui.face({r.x+1,r.y+1,r.w-2,r.h-3},hover==Workshop?rgb(0x4f5d68):rgb(0x3e4646),rgb(0x1c2227),2);
    ui.rect({r.x+1,r.y+1,46,r.h-4},gold);
    for(int i=0;i<3;i++) ui.stroke({r.x+5+i*8.f,r.y+39},{r.x+8+i*8.f,r.y+34},3,bg);
    ui.rect({r.x+48,r.y+9,1,26},alpha(ice,.29f));
    g.roleIcon(int(Role::Custom),Vec2{r.x+24,r.y+18}*s,27*s,bg);
    ui.fit({r.x+56,r.y,182,r.h},20,c.t("Workshop"),white,0);
    ui.keycap({r.x+249,r.y+11,39,24},"F4");
}
} // namespace

void Client::drawHud() {
    HudPaint ui(*this);
    const float s=ui.s,mid=ui.mid;
    int hover=panel==Panel::None?action(cursor):Block;
    selection(*this,ui);
    ui.panel(ui.box(ChooseMap),hover==ChooseMap?active:bg);
    const auto team=ui.team(0);
    ui.socket({23,23,47,44},rgb(0x0b1214),rgb(0x293034));
    ui.fit({23,22,47,41},26,two(int(battle.arena)+1),white);
    for(int j=0;j<5;j++) ui.stroke({30+j*7.f,65},{33+j*7.f,60},3,team);
    ui.text(81,23,12,"TITAN COMMAND",ice,0,true,2.2f);
    ui.fit({80,37,153,29},23,mapTitle(),white,0);
    ui.keycap({239,32,34,25},"F2");
    ui.panel({mid-203,16,406,48});
    ui.fit({mid-194,17,76,45},16,t("Drills"),dim);
    ui.rect({mid-96,39,192,2},line);
    for(float a:{-118.f,118.f}) ui.rect({mid+a,27,1,26},line);
    for(int i=0;i<drillCount;i++) {
        const auto r=ui.box(DrillGo+i);
        ui.relay(battle.relays[i],i,{r.x+r.w/2,r.y+r.h/2},hover==DrillGo+i?20.f:16.f);
    }
    elapsed(ui,mid+156,int(battle.time));
    if(battle.lowPower()) powerWarning(*this,ui);
    for(int a:{Languages,Help,Pause}) ui.panel(ui.box(a),hover==a?active:bg);
    ui.fit(ui.box(Languages),17,localeCodes[int(profile.language)],ice);
    ui.fit(ui.box(Help),18,"F1");
    ui.rect({ui.side-45,30,4,16},white);ui.rect({ui.side-37,30,4,16},white);
    if((software || reportFPS) && renderer && fps>0) {
        const float width=battle.lowPower()?std::min(449.f,mid-237.f):449.f;
        ui.label({26,79,width,29},16,renderer->gpuName()+"    "+std::to_string(int(fps))+" FPS",white,0);
    }
    controls(*this,ui,hover);
    sidebar(*this,ui,hover);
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
            const auto ink=capture?gold:mineral;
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
    ui.panel(ui.box(Back),hover==Back?active:bg);
    ui.fit({39,24,202,48},17,"<   "+std::string(t(mainBackground?"Main menu":"Back to battle")),white,0);
    // Keep the antenna and the rotors clear of the blueprint name.
    const float labelWidth=std::min(345.f,mid-96.f);
    ui.fit({29,100,labelWidth,23},14,"TITAN COMMAND    /    "+std::string(t("Workshop")),ice,0);
    ui.fit({28,127,labelWidth,44},35,draft.name,white,0);
    ui.rect({29,181,54,2},ice);
    ui.rect({83,181,labelWidth-54,2},line);
    ui.label({mid-164,h-163,328,30},17,t("Drag to rotate"),dim);
    if(noticeTime>0) ui.fit({29,193,labelWidth,34},17,t(notice),red,0);
    ui.panel({mid-365,h-115,730,89});
    const char* names[]={"Cost","Health","Speed",d.harvester?"Cargo":"Range","Build time"};
    const float values[]={float(stats.cost),stats.hp,stats.speed,d.harvester?float(cargoCapacity):stats.range,stats.buildTime};
    for(int i=0;i<5;++i) {
        float col=mid-365+146.f*i;
        if(i) ui.rect({col,h-96,1,52},line);
        ui.fit({col+6,h-101,134,25},16,t(names[i]),dim);
        std::string number=value(values[i]);
        if(i==2) {
            char v[32];std::snprintf(v,sizeof(v),"%.1f",double(values[i]));number=v;
        }
        ui.fit({col+6,h-72,134,31},28,number,i==0?gold:white);
    }
    hud.enamel(ui.px({x,0,493,h}),s);
    hud.gradient(ui.px({x,0,493,h}),rgb(0x161b1f,65),rgb(0x05080a,174));
    ui.rect({x,0,2,h},rgb(0x72787a));
    ui.rect({x+3,0,2,h},rgb(0x0d0f12));
    for(float y:{15.f,h-15}) {
        ui.fastener({x+16,y},1);
        ui.fastener({x+477,y},-1);
    }
    for(int j=0;j<5;j++) ui.stroke({x+34+7.f*j,18},{x+38+7.f*j,11},4,gold);
    ui.rect({x+32,76,427,1},line);
    ui.fit({x+32,27,365,43},32,t(editing<0?"New blueprint":"Edit"),white,0);
    ui.fit({x+32,84,420,26},17,t("Name"),dim,0);
    auto name=ui.box(Name);
    ui.socket(name,typing?active:rgb(0x0b1114),rgb(0x151d20));
    if(typing || hover==Name) ui.boxLine(name,ice);
    ui.fit({name.x+14,name.y,393,name.h},22,draft.name+(typing && std::fmod(clock,1.f)<.5f?"|":""),white,0);
    constexpr const char* tabs[]={"Combat","Harvester","Naval","Air"};
    const int activePlan=d.platform?HarvesterPlan+d.platform:d.harvester?HarvesterPlan:CombatPlan;
    for(int a:{CombatPlan,HarvesterPlan,ShipPlan,AirPlan}) {
        const auto r=ui.box(a);
        const bool current=a==activePlan;
        ui.face(r,current?rgb(0xd59336):hover==a?active:rgb(0x3c4345),current?rgb(0xf4bc63):steel,1);
        ui.fit({r.x+4,r.y,r.w-8,r.h},17,t(tabs[a-CombatPlan]),current?bg:dim);
    }
    const int drive=hover>=Part && hover<Part+(d.platform?2:4)?hover-Part:d.drive;
    const char* landParts[]={"Wheels","Tracks","Legs","Hover","Light","Heavy","Rotary gun",
        "Laser","Rotary gun","Laser","Rockets","Howitzer","Jammer"};
    const char* shipParts[]={"Light","Heavy","Cannon","Missiles","Jammer"};
    const char* airParts[]={"Light","Heavy","Rotary gun","Laser","Bombs"};
    const auto* labels=d.platform==1?shipParts:d.platform==2?airParts:landParts;
    for(int i=0;i<(d.platform || d.harvester?2:5);i++) {
        const float y=driveY+i*partPitch;
        const auto partLabel=d.platform?(i?"Weapon":d.platform==1?"Deck":"Airframe"):parts[i];
        ui.fit({x+32,y-29,i?420.f:185.f,24},17,t(partLabel),dim,0);
        if(i==0 && !d.platform)
            ui.fit({x+218,y-29,240,24},16,t(drive==3?"Land and water":"Land route only"),
                drive==3?mineral:dim,1);
    }
    // A blueprint can be drawn up before its prerequisites exist. Keep the
    // locked parts visible for planning and enforce access at production.
    const char* hoveredIssue=nullptr;
    for(int i=0;i<partsAvailable(d);++i) {
        const auto r=ui.box(Part+i);
        const bool chosen=changePart(d,i)==d;
        Design single{};
        single.harvester=d.harvester;
        single.platform=d.platform;
        if(!d.platform && (i==6 || i==7)) single.right=d.right;
        if(!d.platform && (i==8 || i==9)) single.left=d.left;
        const auto issue=mainBackground?nullptr:battle.partIssue(changePart(single,i));
        const bool hot=hover==Part+i;
        if(hot) hoveredIssue=issue;
        const auto color=issue?rgb(0x818588):chosen?white:dim;
        ui.face(r,issue?faint:chosen?bg:hot?ice:rgb(0x606667),chosen?line:bg,2);
        ui.face({r.x+1,r.y+1,r.w-2,r.h-3},issue?rgb(0x1c1f21):chosen?rgb(0x10191d):hot?active:rgb(0x373d40),
                chosen?active:rgb(0x171b1e),2);
        if(chosen) ui.rect({r.x+6,r.y+r.h-5,r.w-12,3},issue?dim:ice);
        if(issue) {
            const Vec2 p{r.x+14,r.y+r.h*.5f};
            hud.ring((p+Vec2{0,-2})*s,4.f*s,1.8f*s,color);
            ui.rect({p.x-5,p.y-1,10,7},color);
        }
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
    if(requirement) ui.fit({x+32,624,427,30},17,t(requirement),gold,0);
    else if(!d.platform) ui.fit({x+32,624,427,30},17,t(traction[drive]),ice,0);
    auto save=ui.box(Save);
    ui.accent(save,hover==Save);
    ui.fit({save.x+9,save.y,save.w-18,save.h},20,t(editing>=0?"Save changes":"Save blueprint"),bg);
    if(editing>=0) {
        auto dup=ui.box(CopyPlan);
        ui.button(dup,hover==CopyPlan);
        ui.fit({dup.x+6,dup.y,dup.w-12,dup.h},17,t("Save as new"));
        auto del=ui.box(DeletePlan);
        ui.rect(del,hover==DeletePlan?steel:bg);
        ui.fit(del,17,t(confirmDelete?"Are you sure?":"Remove design"),red);
    } else {
        ui.fit(ui.box(CopyPlan),17,"[ "+std::string(t("Enter"))+" ]",dim);
    }
    hud.portrait(ui.px({x+405,20,54,54}),draft.role(),d,productionIssue!=nullptr);
}
void Client::drawPanel() {
    if(panel==Panel::Editor) {drawEditor();return;}
    HudPaint ui(*this);
    float x=ui.w*.5f,y=ui.h*.5f;
    int hover=action(cursor);
    const bool allBases=(panel==Panel::Maps?setup:battle.settings).victory==VictoryRule::AllBases;
    const auto objective=allBases?"Destroy all enemy bases.":"Destroy all enemy headquarters.";
    constexpr auto exclusions="Defenses and captured buildings do not count.";
    ui.rect({0,0,ui.w,ui.h},rgb(0x07080a,182));
    if(panel==Panel::Maps) {
        ui.panel({x-647,y-352,1294,704},rgb(0x111416,251));
        ui.rect({x-647,y-352,154,4},ice);
        const bool custom=!charts.chosenFile.empty();
        ui.fit({x-562,y-326,304,22},14,std::string(t("Skirmish"))+"   /   "+
            std::string(t(custom?"Custom maps":"Select map"))+(charts.library.empty()?std::string{}:
            "  +"+std::to_string(charts.library.size())),dim,0);
        ui.fit({x-562,y-304,304,34},22,custom?std::string_view(charts.choice.name):
            t(maps[int(arenaChoice)]),custom?gold:white,0);
        for(int id:{MapLeft,MapRight,EditorOpen}) {
            const auto r=ui.box(id);
            ui.button(r,hover==id);
            ui.fit({r.x+4,r.y,r.w-8,r.h},id==EditorOpen?18.f:24.f,
                id==EditorOpen?t("Map editor"):id==MapLeft?"<":">",ice);
        }
        for(int i=0;i<arenaCount;++i) {
            const Rect r=ui.box(Change+i);
            const bool chosen=int(arenaChoice)==i;
            ui.rect(r,chosen?active:steel);
            hud.image(ui.px({r.x+1,r.y+1,r.w-2,117}),{(i%3)*416.f+1,609+(i/3)*208.f,414,206},white);
            Rect coast{r.x+r.w-102,r.y+54,94,56};
            ui.rect(coast,bg);
            const RadarProjection chart(camera,ui.px(coast));
            hud.radarImage(chart,Arena(i));
            for(int j=0;j<setup.players;++j) {
                const auto p=chart.project(chosen?charts.choice.starts[deploymentSeat(setup.players,j)]:startPoint(Arena(i),setup.players,j));
                hud.circle(p,4.2f*ui.s,bg);
                hud.circle(p,3.f*ui.s,faction(setup.colors[j]));
                if(!j) hud.ring(p,4.4f*ui.s,ui.s,white);
            }
            ui.boxLine(coast,line);
            ui.boxLine(r,chosen?ice:hover==Change+i?white:line,chosen?2.f:1.f);
            ui.text(r.x+13,r.y+128,17,two(i+1),chosen?ice:dim);
            ui.fit({r.x+51,r.y+119,227,37},18,t(maps[i]),chosen && custom?gold:white,0);
        }
        ui.fit({x+5,y-325,251,41},22,t("Match format"),white,0);
        ui.fit({x+267,y-325,186,41},17,t("Players"),dim,1);
        for(int a:{Fewer,More}) {
            const bool available=a==More?setup.players<maxPlayers:setup.players>2;
            auto r=ui.box(a);
            ui.rect(r,available && hover==a?active:steel);
            ui.fit(r,26,a==Fewer?"-":"+",available?ice:line);
        }
        ui.fit({x+515,y-325,58,41},25,value(float(setup.players)));
        for(int i=0;i<formationCount;i++) {
            const auto match=formation(i);
            const bool chosen=setup.players==match.players && std::equal(setup.alliance.begin(),
                setup.alliance.begin()+setup.players,match.alliance.begin());
            auto r=ui.box(Preset+i);
            ui.rect(r,chosen?active:hover==Preset+i?faint:steel);
            if(chosen) ui.rect({r.x,r.y+r.h-3,r.w,3},ice);
            const auto mode=i==3?"4  /  "+std::string(t(formations[i])):std::string(formations[i]);
            ui.fit({r.x+7,r.y,r.w-14,r.h},18,mode,chosen?white:dim);
        }
        ui.fit({x+15,y-198,86,32},16,t("Player"),dim,0);
        ui.fit({x+108,y-198,84,32},16,t("Team"),dim);
        ui.fit({x+198,y-198,98,32},16,t("Difficulty"),dim);
        ui.fit({x+302,y-198,113,32},16,t("Tactics"),dim);
        ui.fit({x+425,y-198,183,32},16,t("Color"),dim,0);
        for(int i=0;i<maxPlayers;++i) {
            const int a=TeamChoice+2*i;
            const auto left=ui.box(a);
            const auto top=left.y;
            const bool enabled=i<setup.players;
            const bool ally=setup.alliance[0]==setup.alliance[i];
            const Ink ink=enabled?faction(setup.colors[i]):line;
            ui.rect({x+5,top-3,612,44},enabled?rgb(0x1c2023):rgb(0x161a1c));
            ui.rect({x+5,top-3,4,44},ink);
            ui.fit({x+16,top,26,38},16,two(i+1),ink);
            if(!enabled) {
                ui.rect({x+55,top+19,548,1},faint);
                continue;
            }
            ui.fit({x+48,top,56,38},16,t(i?(ally?"Ally":"Enemy"):"You"),ally?mineral:white,0);
            if(i) {
                for(int id:{SkillChoice+i,StyleChoice+i}) {
                    auto r=ui.box(id);
                    ui.rect(r,hover==id?active:faint);
                    auto name=id==SkillChoice+i?difficulties[int(setup.difficulty[i])]:tactics[int(setup.tactic[i])];
                    const auto caption=t(name);
                    const auto split=caption.find(' ');
                    if(split!=std::string_view::npos && hud.measure(14,caption,true)>r.w-22) {
                        ui.fit({r.x+5,r.y+2,r.w-22,16},14,caption.substr(0,split),white);
                        ui.fit({r.x+5,r.y+19,r.w-22,16},14,caption.substr(split+1),white);
                    } else ui.fit({r.x+5,r.y,r.w-22,r.h},16,caption,white);
                    ui.fit({r.x+r.w-17,r.y,14,r.h},14,">",ice);
                }
            } else ui.fit({x+198,top,217,38},16,"—",dim);
            for(int j=0;j<2;++j) {
                auto r=ui.box(a+j);
                ui.rect(r,hover==a+j?active:faint);
                ui.fit({r.x+(j?17:1),top,24,38},17,j?">":"<",ice);
            }
            ui.fit({left.x+25,top,34,38},19,std::string(1,char('A'+setup.alliance[i])));
            for(int j=0;j<maxPlayers;++j) {
                const int swatch=Swatch+maxPlayers*i+j;
                const auto chip=ui.box(swatch);
                Vec2 center{chip.x+chip.w*.5f,chip.y+chip.h*.5f};
                const bool chosen=setup.colors[i]==j;
                if(chosen || hover==swatch) hud.ring(center*ui.s,10.5f*ui.s,1.45f*ui.s,chosen?white:dim);
                hud.circle(center*ui.s,8.f*ui.s,faction(j));
                if(chosen) {
                    ui.stroke(center+Vec2{-4,0},center+Vec2{-1,3},1.7f,bg);
                    ui.stroke(center+Vec2{-1,3},center+Vec2{4,-4},1.7f,bg);
                }
            }
        }
        const bool valid=setup.valid();
        ui.rect({x-617,y+252,1234,1},line);
        ui.fit({x-617,y+265,195,39},18,t("Victory condition"),white,0);
        for(int a:{VictoryBases,VictoryHQ}) {
            const auto r=ui.box(a);
            const bool chosen=allBases==(a==VictoryBases);
            ui.rect(r,chosen?active:hover==a?faint:steel);
            if(chosen) ui.rect({r.x,r.y+r.h-3,r.w,3},ice);
            ui.fit({r.x+8,r.y,r.w-16,r.h},17,t(a==VictoryBases?"All bases":"Headquarters only"),chosen?white:dim);
        }
        const bool teams=hover>=TeamChoice && hover<TeamChoice+2*setup.players;
        const auto hint=!valid?"Choose at least two teams.":teams?"Use the same letter for allies.":
            allBases?exclusions:objective;
        ui.fit({x-617,y+308,683,28},16,t(hint),valid?dim:red,0);
        auto back=ui.box(CancelMatch),start=ui.box(StartMatch);
        ui.button(back,hover==CancelMatch);
        ui.fit({back.x+10,back.y,back.w-20,back.h},18,std::string(t("Cancel"))+"   ["+std::string(t("Esc"))+"]");
        if(valid) ui.accent(start,hover==StartMatch);
        else ui.rect(start,faint);
        ui.fit({start.x+10,start.y,start.w-20,start.h},19,std::string(t("Deploy"))+"   ["+std::string(t("Enter"))+"]",valid?bg:dim);
    } else if(panel==Panel::Languages) {
        ui.panel({x-199,y-256,398,536});
        ui.fit({x-170,y-230,340,43},28,t("Language"));
        for(int i=0;i<int(Language::Count);++i) {
            auto r=ui.box(LanguageChoice+i);
            bool activeLanguage=int(profile.language)==i;
            ui.rect(r,hover==LanguageChoice+i||activeLanguage?active:steel);
            if(activeLanguage) ui.rect({r.x,r.y,4,r.h},ice);
            ui.fit(r,20,languageName(Language(i)));
        }
        ui.fit({x-165,y+222,330,31},15,std::string(t("Esc"))+"    "+std::string(t("Back")),dim);
    } else if(panel==Panel::Help) {
        ui.panel({x-479,y-346,958,692});
        ui.text(x-439,y-310,16,"TITAN COMMAND     /     "+std::string(t("Controls")),ice);
        ui.fit({x-439,y-281,878,40},31,t(objective),white,0);
        if(allBases) ui.fit({x-439,y-240,878,22},17,t(exclusions),dim,0);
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
            {"Right click","Move, mine, repair or attack"},{"Shift + RMB","Attack-move"},{"B","Stop"},
            {"Ctrl + 0 - 9","Save a group"},{"0 - 9","Recall a group"},{"G","Select all"},
            {"H","Go to headquarters"},{"WASD","Pan the camera"},{"Q / E","Rotate camera"},
            {"F12","Save screenshot"},{"F4","Open workshop"},
            {"F6","Language"},{"Tab","Autopilot"},{"Space","Pause"},{"F2","New battle"},{"M","Mute"},
            {"Double-click","Select visible units of this type"},{"F","Center"},
            {"Production","Right-click to cancel"},{"Production","Ctrl + click to add or remove five"},
            {"Repair pad","Repair queue"},{"Ctrl + RMB","Refit"},{"Engineer","Rebuild crossing"},
            {"Transport","Right-click to board"},{"U","Unload"},{"R","Siege mode"},{"N","Lay mine"},{"J","Deploy HQ"},
            {"J","Deploy bunker"},{"Garrison","Right-click to garrison"},{"U","Evacuate"},
            {"Repair depot","Right-click to capture"},{"Repair depot","T + click to demolish"},
            {"Production","Right-click to set a rally point"},{"B","Clear rally point"}};
        constexpr int rows=(int(std::size(entries))+1)/2;
        for(int i=0;i<int(std::size(entries));i++) {
            float xx=x-439+(i/rows)*453.f,yy=y-56+(i%rows)*(310.f/rows);
            ui.fit({xx,yy,135,24},16,t(entries[i][0]),ice,0);
            ui.fit({xx+148,yy,277,24},17,t(entries[i][1]),white,0,false);
        }
        ui.fit({x-329,y+261,658,39},18,t("Click to return"),gold);
    } else {
        bool end=panel==Panel::Result;
        ui.panel({x-255,y-210,510,484});
        ui.fit({x-216,y-173,432,26},18,mapTitle(),ice);
        ui.fit({x-228,y-128,456,58},46,t(end?(battle.allied(0,battle.winner)?"Victory":"Defeat"):"Paused"),end?ui.team(battle.winner):white);
        if(end) {
            ui.fit({x-215,y-44,430,33},19,std::string(t("Victory condition"))+"  /  "+
                   std::string(t(allBases?"All bases":"Headquarters only")),white);
        } else {
            ui.fit({x-215,y-(allBases?56:44),430,33},20,t(objective),white);
            if(allBases) ui.fit({x-225,y-23,450,24},15,t(exclusions),dim);
        }
        ui.fit({x-216,y+8,432,31},17,"F1   "+std::string(t("Controls"))+"      /      F2   "+std::string(t("New battle")),dim);
        for(int a:{OpenSettings,ReturnHome}) {
            auto r=ui.box(a);
            ui.button(r,hover==a);
            ui.fit({r.x+7,r.y,r.w-14,r.h},18,t(a==OpenSettings?"Settings":"Main menu"),white);
        }
        for(int a:{Resume,Restart,Exit,Auto}) {
            auto r=ui.box(a);
            if(a==Resume) ui.accent(r,hover==a);
            else ui.button(r,hover==a);
            ui.fit({r.x+7,r.y,r.w-14,r.h},18,t(a==Resume?(end?"Skirmish":"Resume"):a==Restart?"Restart":a==Exit?"Quit game":"Watch demo"),a==Resume?bg:white);
        }
    }
}
} // namespace tc
