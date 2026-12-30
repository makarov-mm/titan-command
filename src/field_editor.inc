// The editor renders an isolated, unstepped deployment with full sight.
// Every pixel coordinate here uses the same fixed camera as a live battle.
namespace {
constexpr Structure fieldSites[]{
    Structure::HQ,Structure::Power,Structure::Refinery,Structure::Barracks,Structure::Factory,Structure::Silo,
    Structure::Radar,Structure::Repair,Structure::Helipad,Structure::Tech,Structure::Reactor,Structure::Jammer,
    Structure::Turret,Structure::Cannon,Structure::Missile,Structure::FlameTurret,Structure::Bunker,Structure::Wall
};
constexpr Role fieldUnits[]{
    Role::Rifleman,Role::Rocketeer,Role::Engineer,Role::Medic,Role::LaserBot,
    Role::Tank,Role::Brawler,Role::Flanker,Role::Marksman,Role::Artillery,Role::Strider,Role::FlameTank,
    Role::Bastion,Role::Minelayer,Role::APC,Role::Harvester,Role::RepairTruck,Role::Crawler,Role::BunkerTruck,
    Role::Gunboat,Role::Corvette,Role::LandingCraft,Role::Submarine,Role::Helicopter,Role::Bomber,Role::Dropship
};
constexpr Rect fieldMap{14,54,332,184},fieldUndo{14,714,162,39},fieldRedo{184,714,162,39};
constexpr Rect fieldBack{14,762,162,44},fieldSave{184,762,162,44};
Rect padButton(int i) {return {14+i*42.f,270,38,33};}
Rect category(int i) {return {14+i*84.f,313,80,38};}
Rect landscapeTool(int i) {return {14,363+i*48.f,332,42};}
Rect slotBox(int i) {return {14+i%6*56.f,363+i/6*56.f,52,52};}
int paletteCount(int mode) {return mode==0?int(std::size(fieldSites)):mode==1?int(std::size(fieldUnits)):0;}
MapPiece brushPiece(const Client::Cartography& e,Vec2 cursor) {
    const bool aircraft=e.paletteMode==1 && producer(fieldUnits[e.brush])==Structure::Helipad;
    Vec3 p=aircraft?e.view.atHeight(cursor,24):e.view.pick(cursor,e.draft.arena);
    const bool unit=e.paletteMode==1;
    const auto type=unit?Structure::Silo:fieldSites[e.brush];
    p=snapBuild(type,p);
    p.y=0;
    return {e.field->settings.startIndex(e.owner),unit,unit?int(fieldUnits[e.brush]):int(type),p};
}
Vec2 fieldOrigin(const Client& c) {
    return {c.camera.width/c.scale()-360,(c.camera.height/c.scale()-820)*.5f};
}
Doctrine padDoctrine(const Skirmish& rules,int pad) {
    for(int i=0;i<rules.players;++i)
        if(rules.startIndex(i)==pad) return rules.doctrine[i];
    return Doctrine::Standard;
}
int underBrush(const Client::Cartography& e,Vec2 cursor) {
    int index=-1;
    float best=1.f;
    for(int i=0;i<int(e.draft.pieces.size());++i) {
        const auto& item=e.draft.pieces[i];
        auto pos=onGround(e.draft.arena,item.pos);
        if(item.unit && producer(Role(item.kind))==Structure::Helipad) pos.y=24;
        const float h=item.unit?6.f:footprint(Structure(item.kind))*5.f;
        const auto point=e.view.atHeight(cursor,pos.y);
        float d=std::max(std::abs(point.x-pos.x),std::abs(point.z-pos.z))/h;
        if(!item.unit) {
            const auto type=mapBuilding(padDoctrine(e.field->settings,item.pad),Structure(item.kind));
            const auto upper=e.view.atHeight(cursor,pos.y+spec(type).half.y);
            d=std::min(d,std::max(std::abs(upper.x-pos.x),std::abs(upper.z-pos.z))/h);
        }
        if(d<=best) {best=d;index=i;}
    }
    return index;
}
}

void Client::rebuildField() {
    auto& e=charts;
    auto rules=e.rules(setup);
    e.owner=std::clamp(e.owner,0,rules.players-1);
    // Name editing is independent of placement.
    auto preview=e.draft;
    preview.name="Preview";
    auto& b=*e.field;
    b.reset(preview.arena,rules,&preview);
    b.autoplay.fill(false);
    b.sight.clear();
    b.knownOre.clear();
    for(auto& u:b.units) if(u.role==Role::Submarine) u.revealedUntil=1;
}
void Client::openField() {
    auto& e=charts;
    if(inField() || panel!=Panel::Editor) return;
    if(e.draft.arena!=battle.arena) loadWorld(e.draft.arena);
    e.field=std::make_unique<Battle>();
    e.selected=-1;
    e.discard=typing=replaceName=false;
    e.message=nullptr;
    rebuildField();
    e.view=camera;
    e.view.turn=1;
    e.view.sidebar=360*scale();
    e.view.mapLimit=sectorLimit(e.draft.compact);
    e.view.center(e.field->bases[e.owner]);
}
void Client::closeField() {
    auto& e=charts;
    if(!e.field) return;
    cancelDrag();
    if(e.draft.arena!=battle.arena) loadWorld(battle.arena);
    e.field.reset();
    e.selected=-1;
    e.message=nullptr;
}
void Client::fieldClick(Vec2 p,bool right) {
    auto& e=charts;
    const auto corner=fieldOrigin(*this);
    const auto local=p-corner;
    const auto& rules=e.field->settings;
    e.message=nullptr;
    if(local.x>=0) {
        if(dragging) return;
        if(right) return;
        const RadarProjection radar(e.view,fieldMap);
        if(radar.contains(local)) {
            e.view.center(onGround(e.draft.arena,radar.unproject(local)));
            return;
        }
        for(int i=0;i<rules.players;++i) if(padButton(i).contains(local)) {
            e.owner=i;
            e.view.center(e.field->bases[i]);
            return;
        }
        for(int i=0;i<4;++i) if(category(i).contains(local)) {
            e.paletteMode=i;e.brush=0;e.selected=-1;
            return;
        }
        if(e.paletteMode==3) for(int i=0;i<5;++i) if(landscapeTool(i).contains(local)) {
            e.mode=i;e.selected=-1;
            return;
        }
        for(int i=0;i<paletteCount(e.paletteMode);++i)
            if(slotBox(i).contains(local)) {e.brush=i;return;}
        if(fieldUndo.contains(local) || fieldRedo.contains(local)) {
            e.restore(fieldRedo.contains(local));rebuildField();
        } else if(fieldBack.contains(local)) closeField();
        else if(fieldSave.contains(local)) editorKey('S',true);
        return;
    }
    if(e.paletteMode==3) {
        if(right) {e.selected=-1;return;}
        const bool ok=e.edit(e.view.pick(p*scale(),e.draft.arena));
        if(!ok) e.message="Invalid position";
        else if(e.selected<0) rebuildField();
        audio.play(ok?Cue::Select:Cue::Invalid);
        return;
    }
    if(right || e.paletteMode==2) {
        const int hit=underBrush(e,p*scale());
        if(hit<0) return;
        if(!dragging) e.remember();
        e.draft.pieces.erase(e.draft.pieces.begin()+hit);
    } else {
        const auto v=brushPiece(e,p*scale());
        if(!e.draft.accepts(v)) {
            if(dragging) return;
            e.message=e.draft.pieces.size()>=maxMapPieces?"Map object limit reached":"Invalid position";
            audio.play(Cue::Invalid);
            return;
        }
        if(!dragging) e.remember();
        e.draft.pieces.push_back(v);
    }
    rebuildField();
    if(!dragging) audio.play(Cue::Select);
    dragging=!right;
}

void Client::drawField() {
    auto& e=charts;
    const auto& cam=e.view;
    const auto& b=*e.field;
    const auto& rules=b.settings;
    const auto corner=fieldOrigin(*this);
    const float s=scale();
    const auto mouse=cursor/s-corner;
    auto px=[&](Rect r){return Rect{(corner.x+r.x)*s,(corner.y+r.y)*s,r.w*s,r.h*s};};
    auto label=[&](Rect r,std::string_view text,Ink color,float size=17.f,float align=.5f) {
        const auto width=hud.measure(size,text,true);
        if(width>r.w-8) size*=(r.w-8)/width;
        hud.text((corner.x+r.x+4+(r.w-8)*align)*s,(corner.y+r.y+(r.h-size)*.5f)*s,
                 size*s,text,color,align);
    };
    auto button=[&](Rect r,std::string_view text,bool active=false,bool disabled=false) {
        hud.rect(px(r),disabled?chrome::disabled:active?chrome::primary(r.contains(mouse)):chrome::button(r.contains(mouse)));
        label(r,text,disabled?chrome::muted:active?chrome::well:white);
    };
    const auto ownerColor=faction(rules.colors[e.owner]);
    const bool erase=e.paletteMode==2;
    const bool landscape=e.paletteMode==3;
    const bool over=mouse.x<0 && cursor.x>=0 && cursor.y>=0 && cursor.y<cam.height;
    int hover=-1;
    bool valid=true;
    // Trace the playable edge across the underlying landscape, including slopes.
    if(e.draft.compact) {
        const float edge=cam.mapLimit;
        for(float side:{-edge,edge}) for(float along=-edge;along<edge;along+=buildCell) {
            const auto segment=[&](Vec3 start,Vec3 finish) {
                const auto a=cam.screen(onGround(b.arena,start)),z=cam.screen(onGround(b.arena,finish));
                if(std::max(a.x,z.x)<0 || std::min(a.x,z.x)>cam.width-cam.sidebar ||
                   std::max(a.y,z.y)<0 || std::min(a.y,z.y)>cam.height) return;
                hud.line(a,z,4*s,chrome::well);
                hud.line(a,z,2*s,ice);
            };
            segment({side,0,along},{side,0,along+buildCell});
            segment({along,0,side},{along+buildCell,0,side});
        }
    }
    const auto side=rules.doctrine[e.owner];
    // A vacant starting pad still owns its authored objects. Mark them
    // explicitly so switching ore layers never creates invisible obstacles.
    std::array<bool,maxPlayers> occupied{};
    for(int i=0;i<rules.players;++i) occupied[rules.startIndex(i)]=true;
    for(const auto& item:e.draft.pieces) if(!occupied[item.pad]) {
        auto p=onGround(b.arena,item.pos);
        if(item.unit && producer(Role(item.kind))==Structure::Helipad) p.y=24;
        const auto center=cam.screen(p);
        hud.circle(center,11*s,chrome::well);
        hud.ring(center,11*s,1.5f*s,dim);
        hud.text(center.x,center.y-7*s,14*s,"-",dim,.5f);
    }
    if(landscape) {
        if(e.mode==Lots) {
            for(int i=0;i<citySiteCount;++i) if(e.draft.editableLot(i) || e.draft.depot(i)) {
                const auto& lot=coverFor(b.arena)[i];
                const auto p=cam.screen(onGround(b.arena,lot.center));
                hud.circle(p,s*9,chrome::well);
                hud.text(p.x,p.y-7*s,14*s,e.draft.depot(i)?"+":e.draft.altered[i]?"x":"o",
                         e.draft.depot(i)?rgb(0x65d4a0):white,.5f);
            }
        } else {
            const auto sites=markers(e);
            for(int i=0;i<int(sites.size());++i) {
                if(e.mode==Starts && !e.draft.hasPad(i)) continue;
                const auto p=cam.screen(onGround(b.arena,sites[i]));
                const auto ink=e.mode==Grade && e.draft.rich[e.layer][i]?rgb(0xd19cfa):white;
                hud.circle(p,14*s,chrome::well);
                hud.ring(p,14*s,2*s,i==e.selected?ownerColor:ink);
                auto text=e.mode==Drills?std::string(1,char('A'+i)):std::to_string(i+1);
                if(e.mode==Starts) {
                    text="-";
                    for(int j=0;j<rules.players;++j) if(rules.startIndex(j)==i) text=std::to_string(j+1);
                }
                hud.text(p.x,p.y-8*s,16*s,text,ink,.5f);
            }
            if(e.selected>=0 && over) {
                const auto p=snapBuild(Structure::Silo,cam.pick(cursor,b.arena));
                auto preview=e.draft;preview.name="draft";
                moveMarker(preview,e,{p.x,0,p.z});
                valid=preview.valid();
                hud.ring(cam.screen(onGround(b.arena,p)),14*s,2*s,valid?white:red);
            }
        }
    } else if(over) {
        if(erase) {
            hover=underBrush(e,cursor);
            if(hover>=0) {
                const auto& item=e.draft.pieces[hover];
                auto at=onGround(b.arena,item.pos);
                if(item.unit && producer(Role(item.kind))==Structure::Helipad) at.y=24;
                hud.ring(cam.screen(at),cam.ppm()*(item.unit?7.f:7.f*footprint(Structure(item.kind))),2*s,red);
            }
        } else {
            const auto v=brushPiece(e,cursor);
            valid=e.draft.accepts(v);
            const auto at=onGround(b.arena,v.pos);
            const auto color=valid?ownerColor:red;
            const float yaw=b.bases[e.owner].z<0?titan::kPi<float>:0.f;
            if(v.unit) {
                Unit ghost;
                ghost.yaw=ghost.baseYaw=yaw;
                ghost.role=mapUnit(side,Role(v.kind));ghost.team=e.owner;
                const auto& bp=spec(ghost.role);
                ghost.kit=bp.kit;ghost.design=bp.design;
                if(bomber(ghost)) ghost.bombs=3;
                ghost.hp=ghost.maxHp=bp.hp;
                ghost.pos=at;
                if(producer(ghost.role)==Structure::Helipad) ghost.pos.y=24;
                if(valid && renderer) models.drawUnit(frame,world,ghost,b.arena,0,true,side);
                hud.ring(cam.screen(ghost.pos),cam.ppm()*6,2*s,color);
            } else if(renderer) models.preview(frame,mapBuilding(side,Structure(v.kind)),at,valid,yaw);
        }
    }
    hud.rect({corner.x*s,0,360*s,camera.height},chrome::panel);
    label({14,4,236,48},t("Field editor"),white,23,0);
    label({250,4,96,48},std::to_string(e.draft.pieces.size())+" / "+std::to_string(maxMapPieces),ice,16,1);
    hud.rect(px(fieldMap),chrome::well);
    const RadarProjection radar(cam,px(fieldMap));
    hud.radarImage(radar,b.arena,true);
    for(const auto& site:b.buildings) {
        const auto at=radar.project(site.pos);
        const float w=s*(site.type==Structure::HQ?4.f:2.f);
        hud.rect({at.x-w,at.y-w,2*w,2*w},faction(rules.colors[site.team]));
    }
    for(const auto& u:b.units) hud.circle(radar.project(u.pos),1.6f*s,faction(rules.colors[u.team]));
    const auto view=radar.footprint(cam);
    for(size_t i=0;i<view.size();++i) hud.line(view[i],view[(i+1)%view.size()],1.3f*s,white);
    label({14,238,165,32},t("Owner"),chrome::hint,16,0);
    label({179,238,167,32},t("Select a starting pad"),dim,15,1);
    for(int i=0;i<rules.players;++i) {
        const auto r=padButton(i);
        hud.rect(px(r),i==e.owner?faction(rules.colors[i]):chrome::button(r.contains(mouse)));
        label(r,std::to_string(i+1),i==e.owner?chrome::well:faction(rules.colors[i]));
    }
    button(category(0),t("Buildings"),e.paletteMode==0);
    button(category(1),t("Units"),e.paletteMode==1);
    button(category(2),t("Erase"),erase);
    button(category(3),t("Map editor"),landscape);
    if(landscape) for(int i=0;i<5;++i) button(landscapeTool(i),t(labels[i]),e.mode==i);
    int shown=e.brush;
    for(int i=0;i<paletteCount(e.paletteMode);++i) {
        const auto r=slotBox(i);
        if(r.contains(mouse)) shown=i;
        hud.rect(px(r),chrome::well);
        if(e.paletteMode==1) {
            const auto role=mapUnit(side,fieldUnits[i]);
            hud.portrait(px(r),role==Role::Bomber?aircraftFor(side):role,spec(role).design);
        } else hud.portrait(px(r),mapBuilding(side,fieldSites[i]));
        if(r.contains(mouse) || i==e.brush) hud.outline(px(r),i==e.brush?ownerColor:white,2*s);
    }
    if(landscape) {
        label({14,612,332,50},t("Right-click to cancel"),dim);
    } else if(!erase) {
        const auto name=e.paletteMode==1?spec(mapUnit(side,fieldUnits[shown])).name:
                                         spec(mapBuilding(side,fieldSites[shown])).name;
        label({14,643,332,30},t(name),white,20);
    } else {
        label({14,413,332,42},t("Click to remove an object"),chrome::hint,19);
        if(hover>=0) {
            const auto& item=e.draft.pieces[hover];
            const auto owner=padDoctrine(rules,item.pad);
            const auto name=item.unit?spec(mapUnit(owner,Role(item.kind))).name:
                                      spec(mapBuilding(owner,Structure(item.kind))).name;
            label({14,460,332,34},t(name),white);
        }
    }
    const char* hint=e.message?e.message:!valid?"Invalid position":erase?"WASD to pan":
        !landscape?"Place on the battlefield":e.mode==Lots?"Toggle a house or a crossing":
        e.mode==Grade?"Click a deposit to change its grade":e.selected<0?"Select a marker on the map":"Click a new position";
    label({14,674,332,32},t(hint),e.message || !valid?red:chrome::hint,16);
    button(fieldUndo,t("Undo"),false,e.history.empty());
    button(fieldRedo,t("Redo"),false,e.redo.empty());
    button(fieldBack,t("Overview"));
    button(fieldSave,t(e.writable()?"Save changes":"Save as new"),true);
    const auto tip=std::string(t("WASD to pan"))+"     Q / E     Tab";
    const float tipWidth=std::max(320*s,hud.measure(16*s,tip)+32*s);
    hud.rect({16*s,16*s,tipWidth,36*s},chrome::panel);
    hud.text(16*s+tipWidth*.5f,25*s,16*s,tip,chrome::hint,.5f);
}
