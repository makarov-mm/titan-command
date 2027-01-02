// The editor renders an isolated, unstepped deployment with full sight.
// Every pixel coordinate here uses the same fixed camera as a live battle.
namespace {
constexpr Structure fieldSites[]{
    Structure::HQ,Structure::Power,Structure::Refinery,Structure::Barracks,Structure::Factory,Structure::Silo,
    Structure::Radar,Structure::Repair,Structure::Helipad,Structure::Tech,Structure::Reactor,Structure::Jammer,
    Structure::Turret,Structure::Cannon,Structure::Missile,Structure::FlameTurret,Structure::Bunker,Structure::Wall,
    Structure::CounterBattery
};
constexpr Role fieldUnits[]{
    Role::Rifleman,Role::Rocketeer,Role::Engineer,Role::Medic,Role::LaserBot,
    Role::Tank,Role::Brawler,Role::Flanker,Role::Marksman,Role::Artillery,Role::Strider,Role::FlameTank,
    Role::Bastion,Role::Minelayer,Role::APC,Role::Harvester,Role::RepairTruck,Role::Crawler,Role::BunkerTruck,
    Role::Gunboat,Role::Corvette,Role::LandingCraft,Role::Submarine,Role::Helicopter,Role::Bomber,Role::Dropship,Role::Listener,Role::Resonator
};
constexpr Rect fieldMap{14,54,332,184},fieldUndo{14,714,162,39},fieldRedo{184,714,162,39};
constexpr Rect fieldBack{14,762,162,44},fieldSave{184,762,162,44};
constexpr Rect fieldTools[]={{16,16,168,38},{192,16,180,38},{380,16,176,38},{564,16,144,38}};
int fieldTool(Vec2 p) {
    for(int i=0;i<int(std::size(fieldTools));++i) if(fieldTools[i].contains(p)) return i;
    return -1;
}
Rect padButton(int i) {return {14+i*42.f,270,38,33};}
constexpr int terrainMode=4;
constexpr Rect categories[]={{14,313,77,38},{95,313,52,38},{151,313,57,38},{281,313,65,38},{212,313,65,38}};
constexpr const char* terrainNames[]={"Raise land","Lower land","Water","Road","Rock","House","Erase terrain"};
static_assert(std::size(terrainNames)==int(TerrainTool::Erase)+1);
Rect terrainButton(int i) {return {14+i%2*168.f,363+i/2*54.f,i==int(TerrainTool::Erase)?332.f:164.f,48};}
Rect landscapeTool(int i) {return {14,363+i*48.f,332,42};}
Rect slotBox(int i) {return {14+i%6*56.f,363+i/6*56.f,52,52};}
int paletteCount(int mode) {return mode==0?int(std::size(fieldSites)):mode==1?int(std::size(fieldUnits)):0;}
MapPiece brushPiece(const Client::Cartography& e,Vec2 cursor) {
    const bool aircraft=e.paletteMode==1 && producer(fieldUnits[e.brush])==Structure::Helipad;
    Vec3 p=aircraft?e.view.atHeight(cursor,24):e.view.pick(cursor,e.field->ground());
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
    for(int i=0;i<(rules.compact?rules.compact:maxPlayers);++i)
        if(rules.startIndex(i)==pad) return rules.doctrine[i];
    return Doctrine::Standard;
}
int underBrush(const Client::Cartography& e,Vec2 cursor) {
    int index=-1;
    float best=1.f;
    for(int i=0;i<int(e.draft.pieces.size());++i) {
        const auto& item=e.draft.pieces[i];
        auto pos=onGround(e.field->ground(),item.pos);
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
    e.owner=std::clamp(e.owner,0,e.draft.capacity()-1);
    // Name editing is independent of placement.
    auto preview=e.draft;
    preview.name="Preview";
    auto& b=*e.field;
    b.reset(preview.arena,rules,&preview);
    loadWorld(b.ground());
    b.autoplay.fill(false);
    b.sight.clear();
    b.knownOre.clear();
    for(auto& u:b.units) if(u.role==Role::Submarine) u.revealedUntil=1;
}
void Client::openField(bool terrainPalette) {
    auto& e=charts;
    if(demoEdition || inField() || panel!=Panel::Editor) return;
    if(terrainPalette) {e.paletteMode=terrainMode;e.brush=0;}
    e.field=std::make_unique<Battle>();
    e.selected=-1;
    e.discard=typing=replaceName=false;
    e.message=nullptr;
    rebuildField();
    e.view=camera;
    e.view.turn=1;
    e.view.sidebar=360*scale();
    e.view.mapLimit=sectorLimit(e.draft.compact);
    e.view.center(onGround(e.field->ground(),e.draft.starts[e.field->settings.startIndex(e.owner)]));
}
void Client::closeField() {
    auto& e=charts;
    if(!e.field) return;
    cancelDrag();
    loadWorld(mainBackground?titan::Ground{battle.arena}:battle.ground());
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
    if(right && dragging) {cancelDrag();return;}
    if(const int action=fieldTool(p);action>=0) {
        if(dragging || right) return;
        if(action<2) previewEditor(action==0);
        else editorSky(action==3);
        return;
    }
    if(local.x>=0) {
        if(dragging) return;
        if(right) return;
        const RadarProjection radar(e.view,fieldMap);
        if(radar.contains(local)) {
            e.view.center(onGround(e.field->ground(),radar.unproject(local)));
            return;
        }
        for(int i=0;i<e.draft.capacity();++i) if(padButton(i).contains(local)) {
            e.owner=i;
            e.view.center(onGround(e.field->ground(),e.draft.starts[rules.startIndex(i)]));
            return;
        }
        for(int i=0;i<int(std::size(categories));++i) if(categories[i].contains(local)) {
            e.paletteMode=i;e.brush=0;e.selected=-1;
            return;
        }
        if(e.paletteMode==terrainMode) for(int i=0;i<int(std::size(terrainNames));++i)
            if(terrainButton(i).contains(local)) {e.brush=i;return;}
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
    if(e.paletteMode==terrainMode) {
        // Keep picking against the original surface throughout the stroke.
        // Changes are visible as projected footprints until the button comes up.
        const auto terrainBrush=right?TerrainTool::Erase:TerrainTool(e.brush);
        const auto end=snapTerrain(e.view.pick(p*scale(),e.field->ground()));
        const auto start=dragging?e.terrainLast:end;
        const auto delta=end-start;
        if(dragging && delta.x==0 && delta.z==0) return;
        const int steps=std::clamp(int(std::max(std::abs(delta.x),std::abs(delta.z))/buildCell),1,256);
        auto stamp=[&](Vec3 pos) {
            if(e.terrainStroke.empty()) {
                if(!e.draft.canPaint(terrainBrush,pos)) return;
                e.remember();
                audio.play(Cue::Select);
            }
            if(e.draft.paint(terrainBrush,pos)) e.terrainStroke.push_back(pos);
        };
        auto prev=start;
        for(int i=1;i<=steps;++i) {
            const auto next=snapTerrain(start+delta*(float(i)/steps));
            // Diagonal roads need a connecting tile between the two corners.
            if(terrainBrush==TerrainTool::Road && next.x!=prev.x && next.z!=prev.z) stamp({next.x,0,prev.z});
            stamp(next);
            prev=next;
        }
        if(!dragging && e.terrainStroke.empty()) {
            e.message=terrainBrush!=TerrainTool::Erase && e.draft.terrain.size()>=maxTerrainStamps?
                "Terrain limit reached":"Invalid position";
            audio.play(Cue::Invalid);
        }
        e.terrainLast=end;
        if(right) cancelDrag();
        else dragging=true;
        return;
    }
    if(e.paletteMode==3) {
        if(right) {e.selected=-1;return;}
        const bool ok=e.edit(e.view.pick(p*scale(),e.field->ground()));
        if(!ok) e.message="Invalid position";
        else if(e.selected<0) rebuildField();
        audio.play(ok?Cue::Select:Cue::Invalid);
        return;
    }
    // Bridge gaps between mouse samples. One drag makes one history entry
    // and rebuilds the preview at most once per input event.
    const auto at=p*scale();
    const auto start=dragging?e.stroke:at;
    const auto distance=length(e.view.atHeight(at,0)-e.view.atHeight(start,0));
    const auto steps=std::clamp(int(std::ceil(distance/(buildCell*.4f))),1,256);
    bool changed=false;
    for(int i=1;i<=steps;++i) {
        const auto sample=start+(at-start)*(float(i)/steps);
        if(right || e.paletteMode==2) {
            const int hit=underBrush(e,sample);
            if(hit<0) continue;
            if(!dragging) e.remember();
            e.draft.pieces.erase(e.draft.pieces.begin()+hit);
        } else {
            const auto v=brushPiece(e,sample);
            if(!e.draft.accepts(v)) {
                if(dragging) continue;
                e.message=e.draft.pieces.size()>=maxMapPieces?"Map object limit reached":"Invalid position";
                audio.play(Cue::Invalid);
                return;
            }
            if(!dragging) e.remember();
            e.draft.pieces.push_back(v);
        }
        changed=true;
    }
    e.stroke=at;
    if(!changed) return;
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
        hud.control(px(r),disabled?chrome::disabled:active?chrome::primary(r.contains(mouse)):chrome::button(r.contains(mouse)));
        label(r,text,disabled?chrome::muted:active?chrome::well:white);
    };
    const auto ownerColor=faction(rules.colors[e.owner]);
    const bool erase=e.paletteMode==2;
    const bool landscape=e.paletteMode==3;
    const bool painting=e.paletteMode==terrainMode;
    const bool over=fieldTool(cursor/s)<0 && mouse.x<0 && cursor.x>=0 && cursor.y>=0 && cursor.y<cam.height;
    int hover=-1;
    bool valid=true;
    // Trace the playable edge across the underlying landscape, including slopes.
    if(e.draft.compact) {
        const float edge=cam.mapLimit;
        for(float side:{-edge,edge}) for(float along=-edge;along<edge;along+=buildCell) {
            const auto segment=[&](Vec3 start,Vec3 finish) {
                const auto a=cam.screen(onGround(b.ground(),start)),z=cam.screen(onGround(b.ground(),finish));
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
    std::array<int,maxPlayers> vacant{};
    for(int i=rules.players;i<e.draft.capacity();++i) vacant[rules.startIndex(i)]=i+1;
    for(const auto& item:e.draft.pieces) if(vacant[item.pad]) {
        auto p=onGround(b.ground(),item.pos);
        if(item.unit && producer(Role(item.kind))==Structure::Helipad) p.y=24;
        const auto center=cam.screen(p);
        hud.circle(center,11*s,chrome::well);
        hud.ring(center,11*s,1.5f*s,dim);
        hud.text(center.x,center.y-7*s,14*s,std::to_string(vacant[item.pad]),
                 faction(rules.colors[vacant[item.pad]-1]),.5f);
    }
    if(landscape) {
        if(e.mode==Lots) {
            for(int i=0;i<citySiteCount;++i) if(e.draft.editableLot(i) || e.draft.depot(i)) {
                const auto& lot=coverFor(b.ground())[i];
                const auto p=cam.screen(onGround(b.ground(),lot.center));
                if(lot.kind==CoverKind::NorthApproach) {
                    const auto middle=titan::crossing::center(lot);
                    const Vec3 arm{0,0,titan::crossing::halfSpan};
                    const auto a=cam.screen(middle-arm),d=cam.screen(middle+arm);
                    const bool open=e.draft.altered[i];
                    hud.line(a,d,s*5,chrome::well);
                    if(open) hud.line(a,d,s*2,ice);
                    for(auto end:{a,d}) hud.ring(end,s*5,s*2,open?ice:red);
                } else if(const auto service=e.draft.depot(i)) {
                    serviceMarker(hud,p,13*s,service,serviceInk(service));
                } else {
                    hud.circle(p,s*9,chrome::well);
                    hud.text(p.x,p.y-7*s,14*s,e.draft.altered[i]?"x":"o",white,.5f);
                }
            }
        } else {
            const auto sites=markers(e);
            for(int i=0;i<int(sites.size());++i) {
                if(e.mode==Starts && !e.draft.hasPad(i)) continue;
                const auto p=cam.screen(onGround(b.ground(),sites[i]));
                const auto ink=e.mode==Grade && e.draft.rich[e.layer][i]?rgb(0xd19cfa):white;
                hud.circle(p,14*s,chrome::well);
                hud.ring(p,14*s,2*s,i==e.selected?ownerColor:ink);
                auto text=e.mode==Drills?std::string(1,char('A'+i)):std::to_string(i+1);
                if(e.mode==Starts) {
                    text="-";
                    for(int j=0;j<e.draft.capacity();++j) if(rules.startIndex(j)==i) text=std::to_string(j+1);
                }
                hud.text(p.x,p.y-8*s,16*s,text,ink,.5f);
            }
            if(e.selected>=0 && over) {
                const auto p=snapBuild(Structure::Silo,cam.pick(cursor,b.ground()));
                auto preview=e.draft;preview.name="draft";
                moveMarker(preview,e,{p.x,0,p.z});
                valid=preview.valid();
                hud.ring(cam.screen(onGround(b.ground(),p)),14*s,2*s,valid?white:red);
            }
        }
    } else if(painting) {
        const auto terrainBrush=TerrainTool(e.brush);
        const auto footprintAt=[&](Vec3 pos,Ink color,bool preview) {
            const auto center=cam.screen(onGround(b.ground(),pos));
            const float r=terrainRadius(terrainBrush);
            const float margin=r*cam.ppm()*2;
            if(center.x+margin<0 || center.x-margin>cam.width-cam.sidebar ||
               center.y+margin<0 || center.y-margin>cam.height) return;
            const bool circular=terrainBrush==TerrainTool::Raise || terrainBrush==TerrainTool::Lower || terrainBrush==TerrainTool::Water;
            const int edges=circular?20:4;
            const auto point=[&](int i) {
                const float a=2*titan::kPi<float>*i/edges;
                const float x=circular?std::cos(a):i==0 || i==3?-1.f:1.f;
                const float z=circular?std::sin(a):i<2?-1.f:1.f;
                return cam.screen(onGround(b.ground(),pos+Vec3{x*r,0,z*r}));
            };
            auto lastVertex=point(0);
            for(int i=1;i<=edges;++i) {
                const auto next=point(i%edges);
                hud.tri(center,lastVertex,next,alpha(color,preview?.20f:.11f));
                hud.line(lastVertex,next,(preview?2.f:1.f)*s,preview?color:alpha(color,.65f));
                lastVertex=next;
            }
        };
        // Stamp origins remain visible in eraser mode, including on flat land.
        if(terrainBrush==TerrainTool::Erase) for(const auto& stamp:e.draft.terrain) {
            const auto at=cam.screen(onGround(b.ground(),stamp.pos()));
            hud.circle(at,4*s,chrome::well);
            hud.circle(at,2.5f*s,ice);
        }
        for(const auto pos:e.terrainStroke) footprintAt(pos,terrainBrush==TerrainTool::Erase?red:ice,false);
        if(over) {
            const auto pos=snapTerrain(cam.pick(cursor,b.ground()));
            valid=(!e.terrainStroke.empty() && length(e.terrainStroke.back()-pos)<1) || e.draft.canPaint(terrainBrush,pos);
            footprintAt(pos,valid?white:red,true);
        }
    } else if(over) {
        if(erase) {
            hover=underBrush(e,cursor);
            if(hover>=0) {
                const auto& item=e.draft.pieces[hover];
                auto at=onGround(b.ground(),item.pos);
                if(item.unit && producer(Role(item.kind))==Structure::Helipad) at.y=24;
                hud.ring(cam.screen(at),cam.ppm()*(item.unit?7.f:7.f*footprint(Structure(item.kind))),2*s,red);
            }
        } else {
            const auto v=brushPiece(e,cursor);
            valid=e.draft.accepts(v);
            const auto at=onGround(b.ground(),v.pos);
            const auto color=valid?ownerColor:red;
            const float yaw=e.draft.starts[v.pad].z<0?titan::kPi<float>:0.f;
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
    hud.panel({corner.x*s,0,360*s,camera.height});
    label({14,4,236,48},t("Field editor"),white,23,0);
    label({250,4,96,48},std::to_string(painting?e.draft.terrain.size():e.draft.pieces.size())+" / "+
          std::to_string(painting?maxTerrainStamps:maxMapPieces),ice,16,1);
    hud.recess(px(fieldMap));
    const RadarProjection radar(cam,px(fieldMap));
    hud.radarImage(radar,b.arena,true);
    if(b.landform) hud.terrainMarks(radar.center,radar.east,radar.south,radar.extent,b.landform->stamps);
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
    for(int i=0;i<e.draft.capacity();++i) {
        const auto r=padButton(i);
        hud.control(px(r),i==e.owner?chrome::selected:chrome::button(r.contains(mouse)));
        if(i==e.owner) hud.rect(px({r.x+4,r.y+4,r.w-8,r.h-9}),faction(rules.colors[i]));
        if(e.isolated.value_or(0)&(1u<<i)) hud.outline(px(r),red,2*s);
        label(r,std::to_string(i+1),i==e.owner?chrome::well:faction(rules.colors[i]));
    }
    button(categories[0],t("Buildings"),e.paletteMode==0);
    button(categories[1],t("Units"),e.paletteMode==1);
    button(categories[2],t("Erase"),erase);
    button(categories[3],t("Markers"),landscape);
    button(categories[terrainMode],t("Terrain"),painting);
    if(painting) for(int i=0;i<int(std::size(terrainNames));++i) {
        auto r=terrainButton(i);
        const bool active=e.brush==i;
        const auto ink=active?chrome::well:white;
        hud.control(px(r),active?chrome::primary(r.contains(mouse)):chrome::button(r.contains(mouse)));
        const auto at=(corner+Vec2{r.x+21,r.y+24})*s;
        auto stroke=[&](float x,float y,float a,float z) {
            hud.line(at+Vec2{x,y}*s,at+Vec2{a,z}*s,2*s,ink);
        };
        switch(TerrainTool(i)) {
        case TerrainTool::Raise:case TerrainTool::Lower: {
            const float sign=i==int(TerrainTool::Raise)?1.f:-1.f;
            stroke(-11,6*sign,0,-6*sign);stroke(0,-6*sign,11,6*sign);
            stroke(-11,10*sign,11,10*sign);
            break;
        }
        case TerrainTool::Water:
            for(float y:{-6.f,1.f,8.f}) for(int j=0;j<4;++j)
                stroke(-12+j*6.f,y-j%2*4.f,-6+j*6.f,y-(1-j%2)*4.f);
            break;
        case TerrainTool::Road:
            stroke(-10,10,-6,-10);stroke(10,10,6,-10);stroke(0,-10,0,-3);stroke(0,3,0,10);
            break;
        case TerrainTool::Rock:
            stroke(-11,8,-8,-4);stroke(-8,-4,1,-9);stroke(1,-9,8,-5);
            stroke(8,-5,11,8);stroke(11,8,-11,8);stroke(1,-9,4,8);
            break;
        case TerrainTool::House:
            stroke(-11,-1,0,-10);stroke(0,-10,11,-1);stroke(-9,-2,-9,9);
            stroke(-9,9,9,9);stroke(9,9,9,-2);stroke(0,2,0,9);
            break;
        case TerrainTool::Erase:
            stroke(-8,8,8,-8);stroke(8,8,-8,-8);
            break;
        }
        r.x+=39;r.w-=42;
        label(r,t(terrainNames[i]),ink,17,0);
    }
    if(landscape) for(int i=0;i<5;++i) button(landscapeTool(i),t(labels[i]),e.mode==i);
    int shown=e.brush;
    for(int i=0;i<paletteCount(e.paletteMode);++i) {
        const auto r=slotBox(i);
        if(r.contains(mouse)) shown=i;
        hud.control(px(r),i==e.brush?chrome::selected:chrome::button(r.contains(mouse)));
        const auto inset=px({r.x+4,r.y+4,r.w-8,r.h-9});
        if(e.paletteMode==1) {
            const auto role=mapUnit(side,fieldUnits[i]);
            hud.portrait(inset,role==Role::Bomber?aircraftFor(side):role,spec(role).design);
        } else hud.portrait(inset,mapBuilding(side,fieldSites[i]));
        if(r.contains(mouse) || i==e.brush) hud.outline(px(r),i==e.brush?ownerColor:white,2*s);
    }
    if(landscape) {
        label({14,612,332,50},t("Right-click to cancel"),dim);
    } else if(painting) {
        label({14,589,332,32},t("Click or drag to paint"),white);
        label({14,621,332,32},t("Right-click to erase"),dim);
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
    const char* hint=e.message?e.message:!valid?"Invalid position":erase || painting?"WASD to pan":
        !landscape?"Place on the battlefield":e.mode==Lots?"Toggle a house or a crossing":
        e.mode==Grade?"Click a deposit to change its grade":e.selected<0?"Select a marker on the map":"Click a new position";
    if(valid && !e.message && e.selected<0 && e.isolated)
        label({14,674,332,32},routeReport(),*e.isolated?red:ice,16);
    else label({14,674,332,32},t(hint),e.message || !valid?red:chrome::hint,16);
    button(fieldUndo,t("Undo"),false,e.history.empty());
    button(fieldRedo,t("Redo"),false,e.redo.empty());
    button(fieldBack,t("Overview"));
    button(fieldSave,t(e.writable()?"Save changes":"Save as new"),true);
    const std::string actions[]={std::string(t("Test map"))+"  F5",std::string(t("Check routes"))+"  F8",
                                 std::string(t(weatherNames[int(setup.weatherMode)])),
                                 std::string(t(setup.night?"Night":"Daylight"))};
    for(int i=0;i<int(std::size(fieldTools));++i) {
        auto r=fieldTools[i];
        r.x-=corner.x;
        r.y-=corner.y;
        button(r,actions[i]);
    }
    const auto tip=std::string(t("WASD to pan"))+"     Q / E     Tab";
    const float tipWidth=std::max(320*s,hud.measure(16*s,tip)+32*s);
    hud.panel({16*s,58*s,tipWidth,32*s});
    hud.text(16*s+tipWidth*.5f,66*s,16*s,tip,chrome::hint,.5f);
}
