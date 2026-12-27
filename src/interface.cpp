#include "layout_ui.hpp"
#include <cstdio>

namespace tc {
namespace {
constexpr Ink bg=rgb(0x0b161f,243),shade=rgb(0x061017,206),line=rgb(0x3e555f),
    steel=rgb(0x1b2c37), faint=rgb(0x263e48), active=rgb(0x185265);
constexpr Ink mineral=rgb(0x7dffba);
std::string value(float v) {return std::to_string(int(std::round(v)));}
bool waitingToLaunch(const Building& b) {
    return b.type==Structure::Shipyard && !b.queue.empty() && b.queue.front().progress>=1.f;
}
template<class T>
std::string title(const Client& c,const T& item) {
    if(item.role==Role::Custom) return item.planName.empty()?std::string(c.t("Custom")):item.planName;
    return std::string(c.t(spec(item.role).name));
}
struct Paint : LayoutUI {
    Hud& g;
    explicit Paint(Client& c):LayoutUI(c),g(c.hud){}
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
    void stroke(Vec2 a,Vec2 b,float width,Ink color){g.line(a*s,b*s,width*s,color);}
    void diamond(Vec2 p,float r,Ink color) {
        p=p*s;
        Vec2 a{r*s,0},b{0,r*s};
        g.tri(p-a,p-b,p+a,color);
        g.tri(p-a,p+a,p+b,color);
    }
    void panel(Rect r,Ink fill=bg) {
        rect({r.x+2,r.y+4,r.w,r.h},rgb(0x030a0d,70));
        rect(r,fill);
        boxLine(r,line);
    }
    void relay(const Relay& r,int i,Vec2 p,float size) {
        auto color=faction(r.owner);
        diamond(p,size+2,shade);
        diamond(p,size,color);
        diamond(p,size-2,bg);
        text(p.x,p.y-size*.5f,size, std::string(1,char('A'+i)),color,.5f);
        if(r.progress>0) {
            rect({p.x-size,p.y+size+2,size*2,4},bg);
            rect({p.x-size,p.y+size+2,size*2*r.progress,4},faction(r.capturing));
        }
        if(r.contested) text(p.x+size+5,p.y-10,20,"!",red);
    }
};
std::string two(int i) {return (i<10?"0":"")+std::to_string(i);}
void minimapContent(Client& c, Paint& ui) {
    auto& h=c.hud;
    auto& b=c.battle;
    auto s=ui.s;
    Rect map=c.minimap();

    h.image(map,Hud::radarUV(b.arena),rgb(0xffffff));
    for(int i=1;i<6;i++) {
        float t=float(i)/6;
        h.rect({map.x+map.w*t,map.y,1,map.h},alpha(dim,.13f));
        h.rect({map.x,map.y+map.h*t,map.w,1},alpha(dim,.13f));
    }
    for(auto& cover:coverFor(b.arena)) {
        auto p=c.mini(cover.center-cover.half),q=c.mini(cover.center+cover.half);
        h.rect({p.x,p.y,q.x-p.x,q.y-p.y},rgb(0x44606a));
    }
    // Clip the camera footprint against the finite radar square.
    std::vector<Vec2> polygon;
    const auto& cam=c.camera;
    for(Vec2 pos:{Vec2{0,0},{cam.width-cam.sidebar,0},{cam.width-cam.sidebar,cam.height},{0,cam.height}})
        polygon.push_back(c.mini(cam.atHeight(pos,0)));
    for(int edge=0;edge<4 && !polygon.empty();edge++) {
        auto dist=[&](Vec2 p){return edge==0?p.x-map.x:edge==1?map.x+map.w-p.x:
            edge==2?p.y-map.y:map.y+map.h-p.y;};
        auto prev=polygon.back();
        std::vector<Vec2> out;
        for(auto p:polygon) {
            float a=dist(prev),b0=dist(p);
            if((a<0)!=(b0<0)) out.push_back(lerp(prev,p,a/(a-b0)));
            if(b0>=0) out.push_back(p);
            prev=p;
        }
        polygon=std::move(out);
    }
    if(!polygon.empty()) {
        auto prev=polygon.back();
        for(size_t i=0;i<polygon.size();i++) {
            if(i>=2) h.tri(polygon[0],prev,polygon[i],alpha(ice,.075f));
            h.line(prev,polygon[i],1.3f*s,alpha(white,.65f));
            prev=polygon[i];
        }
    }
    for(auto& f:b.fields) if(f.amount>0) {
        auto p=c.mini(f.pos)/s;
        ui.diamond(p,5,gold);
        ui.diamond(p+Vec2{4,-2},2,gold);
    }
    for(auto& obj:b.buildings) {
        if(obj.team && !b.radar[0] && obj.type!=Structure::HQ) continue;
        auto p=c.mini(obj.pos)/s;
        const bool hq=obj.type==Structure::HQ;
        float w=hq?8.f:4.f;
        ui.rect({p.x-w,p.y-w*.6f,2*w,1.2f*w},faction(obj.team));
        if(hq) ui.rect({p.x-3,p.y-3,6,6},bg);
    }
    for(auto& u:b.units) {
        if(u.team && !b.radar[0]) continue;
        auto p=c.mini(u.pos);
        if(u.role==Role::Gunboat) {
            const auto v=normalize(Vec2{std::sin(u.baseYaw)*map.w,-std::cos(u.baseYaw)*map.h});
            const Vec2 across{-v.y,v.x};
            const auto clip=[&](Vec2 q) {
                return Vec2{std::clamp(q.x,map.x,map.x+map.w),std::clamp(q.y,map.y,map.y+map.h)};
            };
            const auto vessel=[&](float extent,Ink color) {
                auto tail=p-v*(extent*.7f*s);
                auto edge=across*(extent*.8f*s);
                h.tri(clip(p+v*(extent*1.35f*s)),clip(tail-edge),clip(tail+edge),color);
            };
            vessel(6.5f,bg);
            vessel(4.7f,faction(u.team));
            continue;
        }
        h.circle(p,3.8f*s,bg);
        h.circle(p,2.7f*s,faction(u.team));
    }
    for(int i=0;i<3;i++) ui.relay(b.relays[i],i,c.mini(b.relays[i].pos)/s,12);
    if(c.placing==Structure::Shipyard) for(Vec3 site:c.berths) {
        const auto p=c.mini(site);
        h.circle(p,6.5f*s,bg);
        h.ring(p,5.f*s,1.8f*s,mineral);
        h.circle(p,1.8f*s,mineral);
    }
    h.outline(map,line);
}

// Show buildable shore positions and the direction vessels will launch.
void shipyardGuide(Client& c,Paint& ui,bool overUI) {
    const auto point=c.buildPoint();
    const auto reason=c.battle.canBuild(Structure::Shipyard,point);
    const bool ready=!overUI && !reason;
    for(Vec3 site:c.berths) {
        if(ready && length(site-point)<12.f) continue;
        const auto p=c.camera.screen(site);
        if(p.x<0 || p.y<0 || p.x>ui.side*ui.s || p.y>ui.h*ui.s) continue;
        const float radius=std::min(18.f*ui.s,5.4f*c.camera.ppm());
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

void selection(Client& c,Paint& ui) {
    auto& hud=c.hud;
    const float s=ui.s, mid=ui.mid;
    const int hover=c.action(c.cursor);
    for(auto& u:c.battle.units) {
        bool chosen=std::find(c.selected.begin(),c.selected.end(),u.id)!=c.selected.end();
        if(chosen && !u.path.empty()) {
            auto a=c.camera.screen(u.pos);
            for(auto& point:u.path) {
                auto p=c.camera.screen(point);
                int n=std::max(1,int(length(p-a)/(13*s)));
                Ink col=u.attackMove?gold:ice;
                for(int j=0;j<n;++j)
                    hud.line(lerp(a,p,float(j)/n),lerp(a,p,(j+.51f)/n),1.25f*s,alpha(col,.6f));
                a=p;
            }
            hud.ring(a,4*s,1.5f*s,ice);
        }
        auto p=c.camera.screen(centerOfUnit(u)+Vec3{0,unitSize(u),0})/s;
        if(p.x<-50 || p.x>ui.w+50 || p.y<-50 || p.y>ui.h+50) continue;
        float ratio=saturate(u.hp/u.maxHp);
        // Keep the command target visible through high cover and steep slopes.
        Vec3 chest=centerOfUnit(u);
        const bool obscured=!c.battle.visible(chest,chest+c.camera.eyeDir()*46.f);
        if(obscured) {
            auto pos=c.camera.screen(chest);
            hud.circle(pos,15*s,shade);
            hud.ring(pos,15*s,1.3f*s,faction(u.team));
            hud.roleIcon(int(u.role),pos,21*s,faction(u.team));
        }
        if(chosen || c.hoverId==u.id || u.team || ratio<1 || obscured) {
            float w=std::clamp(4.5f*c.camera.ppm()/s,24.f,55.f);
            ui.rect({p.x-w/2-2,p.y-9,w+4,7},shade);
            ui.rect({p.x-w/2,p.y-7,w*ratio,3},ratio<.25f?gold:faction(u.team));
            if(chosen) hud.tri((p+Vec2{-4,-15})*s,(p+Vec2{4,-15})*s,(p+Vec2{0,-10})*s,ice);
        }
        if(c.hoverId==u.id && !hover && !c.dragging) {
            ui.rect({p.x-78,p.y-42,156,23},bg);
            ui.fit({p.x-71,p.y-42,142,23},15,title(c,u)+"   "+value(u.hp),faction(u.team));
        }
    }
    for(int i=0;i<3;++i) {
        auto& r=c.battle.relays[i];
        auto p=c.camera.screen(r.pos+Vec3{0,11,0})/s;
        auto label=p-Vec2{0,13};
        if(label.x>ui.side-21 || label.y>ui.h-105 || label.y<72) continue;
        ui.relay(r,i,label,18);
    }
    const auto buildingHover=hover||c.hoverId>=0?-1:c.hitBuilding(c.cursor,-1);
    for(auto& b:c.battle.buildings) {
        bool focus=b.id==c.selectedBuilding || b.id==buildingHover;
        bool creating=b.progress<1;
        const bool waiting=!b.team && waitingToLaunch(b);
        if(!focus && !creating && !waiting && b.hp==b.maxHp && b.type!=Structure::HQ) continue;
        auto p=c.camera.screen(b.pos+Vec3{0,2*spec(b.type).half.y+1,0})/s;
        Ink col=creating?gold:faction(b.team);
        ui.rect({p.x-41,p.y-4,82,8},shade);
        ui.rect({p.x-39,p.y-2,78*(creating?b.progress:saturate(b.hp/b.maxHp)),4},col);
        if(waiting) {
            ui.rect({p.x-111,p.y-33,222,25},bg);
            ui.fit({p.x-104,p.y-33,208,25},16,c.t("Waiting for clear water"),gold);
        } else if(focus || creating) {
            ui.rect({p.x-96,p.y-33,192,25},bg);
            ui.fit({p.x-90,p.y-33,180,25},16,std::string(c.t(spec(b.type).name))+"   "+
                (creating?value(b.progress*100)+"%":value(b.hp)),col);
        }
    }
    if(!c.buildingMode() && !hover) for(auto& f:c.battle.fields) {
        if(f.amount<=0 || length(c.camera.screen(f.pos)-c.cursor)>c.camera.ppm()*9) continue;
        auto p=c.camera.screen(f.pos)/s;
        ui.rect({p.x-98,p.y-68,196,26},bg);
        ui.fit({p.x-93,p.y-68,186,26},16,std::string(c.t("Mineral field"))+"   "+value(float(f.amount)),mineral);
    }
    if(c.placing==Structure::Shipyard) shipyardGuide(c,ui,hover!=None);
    if(c.markerAge<.8f) {
        float f=c.markerAge/.8f;
        auto p=c.camera.screen(c.marker);
        hud.ring(p,(9+36*f)*s,2.8f*s,alpha(faction(c.markerTeam),1-f));
        hud.circle(p,3*s,alpha(white,1-f));
    }
    if(c.dragging) {
        Rect r{std::min(c.origin.x,c.cursor.x),std::min(c.origin.y,c.cursor.y),
               std::abs(c.origin.x-c.cursor.x),std::abs(c.origin.y-c.cursor.y)};
        hud.rect(r,alpha(ice,.12f));
        hud.outline(r,ice,1.2f*s);
    }
    if(c.attackMode) hud.ring(c.cursor,14*s,2*s,gold);
    if(c.noticeTime>0) {
        ui.rect({mid-160,84,320,34},shade);
        ui.fit({mid-152,84,304,34},18,c.t(c.notice),white,.5f,false);
    }
}

void controls(Client& c,Paint& ui,int hover) {
    auto& b=c.battle;
    const auto mid=ui.mid,h=ui.h;
    const bool demo=b.autoplay[0];
    const auto* building=b.building(c.selectedBuilding);
    ui.panel({mid-402,h-97,804,82});
    ui.rect({mid-402,h-97,72,3},ice);
    std::string first,second;
    if(building) {
        first=c.t(spec(building->type).name);
        second=value(building->hp)+" / "+value(building->maxHp);
    } else if(c.selected.size()==1 && b.find(c.selected[0])) {
        auto& u=*b.find(c.selected[0]);
        first=title(c,u);
        second=std::string(c.t("Health"))+"  "+value(u.hp);
        if(u.role==Role::Harvester) second+="    "+std::string(c.t("Cargo"))+"  "+std::to_string(u.cargo);
        else if(u.range) second+="     "+std::string(c.t("Range"))+"  "+value(u.range);
    } else if(!c.selected.empty()) {
        first=std::string(c.t("Selected"))+"   "+std::to_string(c.selected.size());
        float hp=0,hpMax=0;
        for(int id:c.selected) if(auto u=b.find(id)) {hp+=u->hp;hpMax+=u->maxHp;}
        second=std::string(c.t("Health"))+"   "+value(hp)+"  /  "+value(hpMax);
    } else {
        first=c.t(demo?"Autopilot":"Command");
        second=c.t(demo?"Tab to take command":"Select units");
    }
    ui.fit({mid-383,h-85,254,30},23,first,white,0);
    ui.fit({mid-383,h-54,254,24},16,second,ice,0,false);
    const char* commands[]={"Attack-move","Stop","Select all","Center"};
    for(int i=0;i<4;i++) {
        auto r=ui.box(AttackMove+i);
        bool hot=hover==AttackMove+i || (c.attackMode && i==0);
        ui.rect(r,hot?active:steel);
        ui.text(r.x+r.w/2,r.y+6,15,std::string(1,"TBGF"[i]),ice,.5f);
        ui.fit({r.x+6,r.y+24,r.w-12,23},16,c.t(commands[i]),white);
    }
    if(c.staging || c.attackMode || c.buildingMode()) {
        auto r=ui.box(Begin);
        std::string label=c.attackMode?std::string(c.t("Choose a destination")):
            std::string(c.t("Right-click to deploy"))+"    /    "+std::string(c.t("Start"))+"  ["+std::string(c.t("Space"))+"]";
        Ink col=gold;
        if(c.buildingMode()) {
            auto why=b.canBuild(c.placing,c.buildPoint());
            const char* choose=c.placing==Structure::Shipyard?"Place on the shoreline":"Choose a site";
            label=std::string(c.t(spec(c.placing).name))+"     /     "+
                std::string(c.t(hover?choose:why?why:"Left click to place"));
            col=hover?gold:why?red:mineral;
        }
        ui.panel(r,c.staging && hover==Begin?active:bg);
        ui.rect({r.x,r.y,3,r.h},col);
        ui.fit({r.x+10,r.y,r.w-20,r.h},17,label,col);
    }
}

void sidebar(Client& c,Paint& ui,int hover) {
    auto& b=c.battle;
    auto& g=c.hud;
    const float x=ui.side,h=ui.h,s=ui.s;
    ui.rect({x-6,0,6,h},rgb(0x040a10,95));
    ui.rect({x,0,330,h},rgb(0x0b161f));
    ui.rect({x,0,1.3f,h},line);
    g.buildingIcon(6,Vec2{x+30,28}*s,27*s,b.radar[0]?ice:dim);
    ui.fit({x+51,10,140,38},19,c.t("Radar"),hover==Home?ice:white,0);
    ui.fit({x+180,10,134,38},15,c.t(b.radar[0]?"Online":"Offline"),b.radar[0]?mineral:dim,1);
    minimapContent(c,ui);
    ui.diamond({x+24,254},9,gold);ui.diamond({x+24,254},4,bg);
    ui.fit({x+42,237,131,32},23,std::to_string(b.credits[0])+" / "+std::to_string(b.capacity[0]),gold,0);
    const bool low=b.demand[0]>b.power[0];
    auto color=low?red:ice;
    g.tri(Vec2{x+193,244}*s,Vec2{x+182,255}*s,Vec2{x+193,255}*s,color);
    g.tri(Vec2{x+188,264}*s,Vec2{x+199,251}*s,Vec2{x+188,251}*s,color);
    ui.fit({x+204,237,110,32},22,std::to_string(b.demand[0])+" / "+std::to_string(b.power[0]),color,1);
    for(int i=0;i<2;++i) {
        float v=i?saturate(float(b.demand[0])/std::max(1,b.power[0])):saturate(float(b.credits[0])/std::max(1,b.capacity[0]));
        float start=x+15+i*167;
        ui.rect({start,270,134,3},faint);
        ui.rect({start,270,134*v,3},i?color:gold);
        ui.fit({start,275,134,22},14,c.t(i?(low?"Low power":"Power"):"Credits"),i?color:dim,float(i));
    }
    constexpr const char* headings[]={"Base","Defense","Units","Designs"};
    for(int i=0;i<4;i++) {
        auto r=ui.box(Category+i);
        bool focus=int(c.tab)==i;
        ui.rect(r,focus?active:hover==Category+i?faint:steel);
        ui.fit({r.x+4,r.y,r.w-8,r.h},16,c.t(headings[i]),focus?white:dim);
        if(focus) ui.rect({r.x,r.y+r.h-2,r.w,2},ice);
    }
    auto tooltip=[&](Rect r,std::string name,std::string line1,std::string line2,Ink color,const char* note=nullptr) {
        float y=std::clamp(r.y-12,120.f,h-215);
        const float height=note?120.f:96.f;
        ui.panel({x-319,y,306,height},rgb(0x09161e,251));
        ui.rect({x-319,y,3,height},color);
        ui.fit({x-303,y+10,277,25},20,name,white,0);
        ui.fit({x-303,y+41,277,20},16,line1,dim,0,false);
        ui.fit({x-303,y+65,277,20},16,line2,color,0,false);
        if(note) ui.fit({x-303,y+89,277,20},16,c.t(note),mineral,0);
    };
    if(c.tab==Tab::Designs) {
        const int n=int(c.profile.plans.size());
        ui.fit({x+55,353,220,36},16,std::string(c.t("Saved designs"))+"   "+std::to_string(c.page+1)+
            " / "+std::to_string(std::max(1,(n+plansPerPage-1)/plansPerPage)));
        for(int a:{PrevPage,NextPage}) {
            ui.rect(ui.box(a),hover==a?active:steel);ui.fit(ui.box(a),20,a==PrevPage?"<":">",ice);
        }
        if(!n) {
            g.roleIcon(10,Vec2{x+165,483}*s,70*s,line);
            ui.fit({x+22,535,286,35},19,c.t("No saved designs"),dim);
            ui.fit({x+22,577,286,35},16,c.t("Design a vehicle"),ice);
        }
        for(int i=0;i<plansPerPage && i+c.page*plansPerPage<n;i++) {
            auto& p=c.profile.plans[i+c.page*plansPerPage];
            auto bp=spec(p.design);
            auto r=ui.planBox(i);
            ui.rect(r,hover==Card+i?active:steel);
            g.roleIcon(10,Vec2{r.x+22,r.y+r.h/2}*s,33*s,ice);
            ui.fit({r.x+46,r.y+3,175,r.h*.5f},17,p.name,white,0);
            ui.fit({r.x+46,r.y+r.h*.5f,175,r.h*.5f-3},15,std::to_string(bp.cost)+"    /    "+std::string(c.t(drives[p.design.drive])),gold,0);
            ui.rect(ui.box(Edit+i),hover==Edit+i?active:steel);
            auto e=ui.box(Edit+i);
            ui.fit({e.x+4,e.y,e.w-8,e.h},15,c.t("Edit"),ice);
            if(hover==Card+i) {
                auto msg=b.canProduce(Role::Custom,0,p.design);
                tooltip(r,p.name,std::string(c.t("Health"))+"  "+value(bp.hp)+"   /   "+std::string(c.t("Range"))+"  "+value(bp.range),
                    msg?std::string(c.t(msg)):std::string(c.t("Build time"))+"  "+value(bp.buildTime),msg?red:ice,
                    p.design.drive==3?"Land and water":"Land route only");
            }
        }
    } else {
        const bool unit=c.tab==Tab::Units;
        const int n=c.tab==Tab::Defense?3:10;
        for(int i=0;i<n;++i) {
            auto r=ui.box(Card+i);
            auto type=Structure(i+(c.tab==Tab::Defense?10:0));
            int price=unit?spec(Role(i)).cost:spec(type).cost;
            auto msg=unit?b.canProduce(Role(i)):price>b.credits[0]?"Insufficient credits":nullptr;
            bool hot=hover==Card+i || (!unit && c.placing==type);
            ui.rect(r,hot?active:steel);
            if(hot) ui.boxLine(r,ice);
            Ink icon=msg?rgb(0x7d919e):unit?ice:c.tab==Tab::Defense?gold:white;
            Vec2 point{r.x+23,r.y+r.h/2};
            if(unit) g.roleIcon(i,point*s,34*s,icon);
            else g.buildingIcon(int(type),point*s,35*s,icon);
            auto name=c.t(unit?spec(Role(i)).name:spec(type).name);
            auto cardTitle=shortName(unit?spec(Role(i)).name:spec(type).name,c.profile.language);
            ui.fit({r.x+46,r.y+r.h*.5f-20,97,21},16,cardTitle,msg?dim:white,0);
            ui.diamond({r.x+51,r.y+r.h*.5f+11},4,msg?dim:gold);
            ui.fit({r.x+61,r.y+r.h*.5f+1,74,21},16,std::to_string(price),msg?dim:gold,0);
            if(hover==Card+i) {
                float hp=unit?spec(Role(i)).hp:spec(type).hp;
                float secs=unit?spec(Role(i)).buildTime:spec(type).buildTime;
                std::string stats=std::string(c.t("Health"))+" "+value(hp)+"     "+std::string(c.t("Build time"))+" "+value(secs);
                int power=unit?0:spec(type).power;
                std::string more=unit?std::string(c.t(spec(producer(Role(i))).name))+"     "+std::string(c.t("Range"))+" "+value(spec(Role(i)).range):
                    std::string(c.t("Power"))+"  "+(power>0?"+":"")+std::to_string(power);
                if(!unit && spec(type).range>0) more+="     "+std::string(c.t("Range"))+" "+value(spec(type).range);
                const char* note=unit && Role(i)==Role::Gunboat?"Water route only":
                    !unit && type==Structure::Shipyard?"Place on the shoreline":nullptr;
                tooltip(r,std::string(name),stats,msg?std::string(c.t(msg)):more,msg?red:ice,note);
            }
        }
        if(c.tab==Tab::Defense) {
            ui.rect({x+18,506,294,1},faint);
            ui.fit({x+20,530,290,28},18,c.t("Build near your base"),white);
            ui.fit({x+20,565,290,23},16,std::string(c.t("Build radius"))+"   "+value(buildRadius),dim);
            ui.fit({x+20,596,290,23},16,c.t("Right-click to cancel"),dim);
        }
    }
    auto q=ui.box(Queue);
    ui.rect(q,hover==Queue?steel:rgb(0x101f2a));
    if(auto plant=c.busyBuilding()) {
        auto& job=plant->queue.front();
        ui.fit({q.x+11,q.y+4,205,23},16,title(c,job),white,0);
        ui.fit({q.x+207,q.y+4,84,23},16,std::to_string(b.queue[0].size())+" / "+value(100*job.progress)+"%",gold,1);
        bool blocked=waitingToLaunch(*plant);
        const char* status=blocked?"Waiting for clear water":spec(plant->type).name;
        ui.fit({q.x+11,q.y+24,279,22},14,c.t(hover==Queue?"Right-click to cancel":status),blocked?gold:dim,0);
        ui.rect({q.x,q.y+q.h-4,q.w*job.progress,4},gold);
    } else {
        ui.fit({q.x+12,q.y,134,q.h},16,c.t("Production"),dim,0);
        ui.fit({q.x+151,q.y,139,q.h},16,c.t("Idle"),dim,1);
    }
    auto r=ui.box(Workshop);
    ui.rect(r,hover==Workshop?rgb(0x256375):active);
    ui.boxLine(r,alpha(ice,.57f));
    g.roleIcon(10,Vec2{r.x+28,r.y+25}*s,30*s,ice);
    ui.fit({r.x+56,r.y,182,r.h},20,c.t("Workshop"),white,0);
    ui.fit({r.x+237,r.y,48,r.h},16,"F4",ice,1);
}
} // namespace

void Client::drawHud() {
    Paint ui(*this);
    const float s=ui.s,mid=ui.mid;
    int hover=panel==Panel::None?action(cursor):Block;
    selection(*this,ui);
    ui.panel(ui.box(ChooseMap),hover==ChooseMap?active:bg);
    ui.rect({16,16,3,58},ice);
    for(float side:{-1.f,1.f}) for(int j=0;j<2;j++) {
        Vec2 p{51.f,36.f+j*10};
        hud.tri((p+Vec2{side*2,5})*s,(p+Vec2{side*19,-6})*s,(p+Vec2{side*15,4})*s,ice);
        hud.tri((p+Vec2{side*2,5})*s,(p+Vec2{side*15,4})*s,(p+Vec2{side*2,14})*s,ice);
    }
    ui.text(84,23,13,"TITAN COMMAND",ice,0,true,2.1f);
    ui.fit({83,38,161,29},23,t(maps[int(battle.arena)]),white,0);
    ui.text(269,36,16,"F2",dim,1);
    ui.panel({mid-166,16,332,48});
    ui.fit({mid-155,17,76,45},16,t("Drills"),dim);
    for(int i=0;i<3;i++) ui.relay(battle.relays[i],i,{mid-53+i*53.f,40},hover==DrillGo+i?21.f:17.f);
    ui.fit({mid+81,17,76,45},19,two(int(battle.time)/60)+":"+two(int(battle.time)%60),white);
    for(int a:{Languages,Help,Pause}) ui.panel(ui.box(a),hover==a?active:bg);
    ui.fit(ui.box(Languages),17,localeCodes[int(profile.language)],ice);
    ui.fit(ui.box(Help),18,"F1");
    ui.rect({ui.side-45,30,4,16},white);ui.rect({ui.side-37,30,4,16},white);
    if(reportFPS) {
        ui.rect({16,79,357,29},shade);
        ui.fit({26,79,337,29},16,renderer->gpuName()+"    "+std::to_string(int(fps))+" FPS",white,0);
    }
    controls(*this,ui,hover);
    sidebar(*this,ui,hover);
}

void Client::drawWorkshop() {
    Paint ui(*this);
    int hover=action(cursor);
    const float x=ui.ws,h=ui.h,s=ui.s,mid=x*.5f;
    const auto& d=draft.design;
    auto stats=spec(d);
    ui.panel(ui.box(Back),hover==Back?active:bg);
    ui.fit({39,24,202,48},17,"<   "+std::string(t("Back to battle")),white,0);
    ui.fit({mid-185,28,370,23},14,"TITAN COMMAND    /    "+std::string(t("Workshop")),ice);
    ui.fit({mid-238,55,476,44},37,draft.name,white);
    ui.fit({mid-164,h-163,328,30},17,t("Drag to rotate"),dim);
    if(noticeTime>0) ui.fit({mid-190,110,380,34},18,t(notice),red);
    ui.panel({mid-365,h-115,730,89});
    const char* names[]={"Cost","Health","Speed","Range","Build time"};
    const float values[]={float(stats.cost),stats.hp,stats.speed,stats.range,stats.buildTime};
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
    ui.rect({x,0,493,h},rgb(0x0b161f));
    ui.rect({x,0,1.3f,h},line);
    ui.fit({x+32,27,426,43},32,t(editing<0?"New blueprint":"Edit"),white,0);
    ui.fit({x+32,84,420,26},17,t("Name"),dim,0);
    auto name=ui.box(Name);
    ui.rect(name,typing?active:steel);
    if(typing || hover==Name) ui.boxLine(name,ice);
    ui.fit({name.x+14,name.y,393,name.h},22,draft.name+(typing && std::fmod(clock,1.f)<.5f?"|":""),white,0);
    for(int i=0;i<5;i++) {
        float y=206+i*87.f;
        ui.fit({x+32,y-29,i?420.f:185.f,24},17,t(parts[i]),dim,0);
        if(i==0) {
            const int drive=hover>=Part && hover<Part+4 ? hover-Part : d.drive;
            const bool amphibious=drive==3;
            ui.fit({x+218,y-29,240,24},16,t(amphibious?"Land and water":"Land route only"),
                amphibious?mineral:dim,1);
        }
        const int chosen[]={d.drive,d.hull,d.left,d.right,d.roof};
        for(int j=0;j<(i?2:4);++j) {
            const int a=Part+(i==0?0:2+2*i)+j;
            auto r=ui.box(a);
            auto text=i==0?drives[j]:variants[i==4?3:i==1?1:2][j];
            bool hot=chosen[i]==j;
            ui.rect(r,hot?active:hover==a?faint:steel);
            if(hot) {ui.boxLine(r,ice);ui.rect({r.x,r.y+r.h-3,r.w,3},ice);}
            ui.fit({r.x+7,r.y,r.w-14,r.h},17,t(text),hot?white:dim);
        }
    }
    auto save=ui.box(Save);
    ui.rect(save,hover==Save?white:ice);
    ui.fit({save.x+9,save.y,save.w-18,save.h},20,t(editing>=0?"Save changes":"Save blueprint"),bg);
    if(editing>=0) {
        auto dup=ui.box(CopyPlan);
        ui.rect(dup,hover==CopyPlan?active:steel);
        ui.fit({dup.x+6,dup.y,dup.w-12,dup.h},17,t("Save as new"));
        auto del=ui.box(DeletePlan);
        ui.rect(del,hover==DeletePlan?steel:bg);
        ui.fit(del,17,t(confirmDelete?"Are you sure?":"Remove design"),red);
    } else {
        ui.fit(ui.box(CopyPlan),17,"[ "+std::string(t("Enter"))+" ]",dim);
    }
    hud.roleIcon(10,Vec2{x+436,50}*s,45*s,ice);
}
void Client::drawPanel() {
    Paint ui(*this);
    float x=ui.w*.5f,y=ui.h*.5f;
    int hover=action(cursor);
    ui.rect({0,0,ui.w,ui.h},rgb(0x030a0f,182));
    if(panel==Panel::Maps) {
        ui.panel({x-528,y-280,1056,560});
        ui.text(x-500,y-254,16,"TITAN COMMAND",ice,0,true,2);
        ui.fit({x-500,y-228,455,35},30,t("Select a battlefield"),white,0);
        ui.fit({x-35,y-224,535,32},17,t("Choosing a map starts a new battle"),dim,1,false);
        for(int i=0;i<6;++i) {
            Rect r=ui.box(Change+i);
            auto ink=hover==Change+i?ice:int(battle.arena)==i?gold:line;
            ui.rect(r,steel);
            hud.image(ui.px({r.x+1,r.y+1,r.w-2,146}),{(i%3)*416.f+1,609+(i/3)*208.f,414,206},white);
            Rect coast{r.x+r.w-73,r.y+75,64,64};
            hud.image(ui.px(coast),Hud::radarUV(Arena(i)),rgb(0xffffff));
            ui.boxLine(coast,line,1.5f);
            ui.boxLine(r,ink,2);
            ui.text(r.x+15,r.y+158,19,two(i+1),ice);
            ui.fit({r.x+56,r.y+151,255,34},19,t(maps[i]),white,0);
        }
        ui.text(x,y+236,16,"1 - 6           /           "+std::string(t("Esc"))+"    "+std::string(t("Back")),dim,.5f,false);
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
        ui.fit({x-439,y-278,878,40},31,t("Destroy all enemy headquarters."),white,0);
        const char* tips[]={"Mine minerals and capture drills for extra income.",
            "Select a building, then click a valid site.",
            "Right-click a field with a harvester or a damaged building with an engineer.",
            "Select a design to produce it. Open the workshop to change parts.",
            "Build shipyards on the coast. Green markers show available sites.",
            "Gunboats stay on water. Hovercraft can cross the shoreline."};
        for(int i=0;i<int(std::size(tips));i++)
            ui.fit({x-439,y-228+i*25.f,880,25},18,t(tips[i]),white,0,false);
        ui.rect({x-439,y-65,878,1},line);
        const char* entries[][2]={{"Left click / drag","Select units"},{"Shift + LMB","Add or remove a unit"},
            {"Right click","Move, mine, repair or attack"},{"Shift + RMB","Attack-move"},{"B","Stop"},
            {"Ctrl + 0 - 9","Save a group"},{"0 - 9","Recall a group"},{"G","Select all"},
            {"WASD","Pan the camera"},{"Wheel / Q / E","Zoom / rotate"},{"F4","Open workshop"},
            {"F6","Language"},{"Tab","Autopilot"},{"Space","Pause"},{"F2","New battle"},{"M","Mute"}};
        for(int i=0;i<16;i++) {
            float xx=x-439+(i/8)*453.f,yy=y-50+(i%8)*37.f;
            ui.fit({xx,yy,135,31},16,t(entries[i][0]),ice,0);
            ui.fit({xx+148,yy,277,31},17,t(entries[i][1]),white,0,false);
        }
        ui.fit({x-329,y+261,658,39},18,t("Click to return"),gold);
    } else {
        bool end=panel==Panel::Result;
        ui.panel({x-255,y-210,510,436});
        ui.fit({x-216,y-173,432,26},18,t(maps[int(battle.arena)]),ice);
        ui.fit({x-228,y-128,456,58},46,t(end?(battle.winner?"Defeat":"Victory"):"Paused"),end?faction(battle.winner):white);
        ui.fit({x-215,y-44,430,33},20,t(end?"Base destroyed":"Destroy the enemy headquarters"),white);
        ui.fit({x-216,y+8,432,31},17,"F1   "+std::string(t("Controls"))+"      /      F2   "+std::string(t("New battle")),dim);
        for(int a:{Resume,Restart,Exit,Auto}) {
            auto r=ui.box(a);
            ui.rect(r,hover==a?active:steel);
            ui.fit({r.x+7,r.y,r.w-14,r.h},18,t(a==Resume?(end?"Select map":"Resume"):a==Restart?"Restart":a==Exit?"Quit game":"Watch demo"),a==Resume?ice:white);
        }
    }
}
} // namespace tc
