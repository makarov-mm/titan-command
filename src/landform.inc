// Included from map.cpp inside tc. File and editor brushes share these
// checks. The expanded mesh and the one-metre shore field are never saved.
namespace {
using Stamp=titan::TerrainStamp;
using enum TerrainTool;

float paintedDepth(const SectorMap& map,Vec3 p) {
    float depth=waterDepth(map.arena,p);
    for(const auto& s:map.terrain) if(s.tool==Water)
        depth=std::max(depth,terrainRadius(Water)-std::hypot(p.x-s.x,p.z-s.z));
    return depth;
}
bool brushClear(const SectorMap& map,Stamp s,std::span<const Stamp> earlier) {
    if(unsigned(s.tool)>=unsigned(Erase) || s.x%10 || s.z%10) return false;
    const auto p=s.pos();
    const float r=terrainRadius(s.tool);
    const auto edge=std::max(std::abs(p.x),std::abs(p.z));
    if(edge+(s.tool==Water?0:r)>sectorLimit(map.compact)) return false;
    const bool water=s.tool==Water,hill=s.tool==Raise || s.tool==Lower;
    const auto overlaps=[&](Vec3 q,float x,float z) {
        return std::abs(p.x-q.x)<x+r && std::abs(p.z-q.z)<z+r;
    };
    if(!water && waterDepth(map.arena,p)>-(hill?6.f:1.415f*r)) return false;
    if(titan::touchesCliff(map.arena,p,{r,0,r})) return false;
    if((s.tool==Rock || s.tool==House) && titan::touchesRoad(map.arena,p,{r,0,r})) return false;
    for(int i=0;i<maxPlayers;++i) if(map.hasPad(i)) {
        const auto start=map.starts[i];
        if(overlaps(start,19,19) || overlaps(start+Vec3{0,0,start.z<0?30.f:-30.f},21,17)) return false;
    }
    for(const auto q:map.drills) if(overlaps(q,8,8)) return false;
    for(int l=0;l<(map.compact?1:2);++l)
        for(int i=0;i<map.deposits();++i) if(overlaps(map.ore[l][i],6,6)) return false;
    const auto& lots=coverFor(map.arena);
    if(titan::crossing::overlaps(lots,p,{r+2,0,r+2})) return false;
    for(const auto& lot:lots) if(overlaps(lot.center,lot.half.x+2,lot.half.z+2)) return false;
    int houses=0;
    for(const auto& t:earlier) {
        houses+=t.tool==House;
        if(t.x==s.x && t.z==s.z) return false;
        if(water && t.tool==Water) continue;
        if(hill && (t.tool==Raise || t.tool==Lower)) continue;
        if(s.tool==Rock && t.tool==Rock) continue;
        const float h=terrainRadius(t.tool);
        if(overlaps(t.pos(),h,h)) return false;
    }
    if(s.tool==House && houses>=std::count_if(lots.begin(),lots.end(),
        [](const auto& c){return c.kind==titan::CoverKind::Local;})) return false;
    return true;
}

bool stampBlocks(const SectorMap& map,Vec3 p,float h) {
    for(const auto& s:map.terrain) {
        if(s.tool!=House && s.tool!=Rock) continue;
        const float r=h+terrainRadius(s.tool);
        if(std::abs(p.x-s.x)<r && std::abs(p.z-s.z)<r) return true;
    }
    return false;
}

bool tryBrush(SectorMap& map,TerrainTool tool,Vec3 point) {
    const auto p=snapTerrain(point);
    if(!inside(p) || unsigned(tool)>unsigned(Erase)) return false;
    auto& stamps=map.terrain;
    if(tool==Erase) {
        auto best=stamps.end();
        float distance=std::numeric_limits<float>::max();
        for(auto it=stamps.begin();it!=stamps.end();++it) {
            const float d=length(it->pos()-p);
            if(d<=terrainRadius(it->tool) && d<=distance) {distance=d;best=it;}
        }
        if(best==stamps.end()) return false;
        stamps.erase(best);
    } else {
        const Stamp s{tool,int(p.x),int(p.z)};
        if(stamps.size()>=maxTerrainStamps || !brushClear(map,s,stamps)) return false;
        stamps.push_back(s);
    }
    // Erasing a stamp may strand a ship or expose a slope under a building.
    if(map.pieces.empty()) return true;
    const auto layer=buildLayer(map,false);
    for(const auto& v:map.pieces) if(!acceptsPiece(map,v,{},{map.arena,layer.get()})) return false;
    return true;
}
}

bool SectorMap::canPaint(TerrainTool tool,Vec3 p) const {
    auto copy=*this;
    return tryBrush(copy,tool,p);
}
bool SectorMap::paint(TerrainTool tool,Vec3 p) {
    auto copy=*this;
    if(!tryBrush(copy,tool,p)) return false;
    terrain.swap(copy.terrain);
    return true;
}

std::shared_ptr<const titan::TerrainLayer> SectorMap::landform() const {
    return buildLayer(*this,true);
}

namespace {
std::shared_ptr<const titan::TerrainLayer> buildLayer(const SectorMap& map,bool fullShore) {
    const auto arena=map.arena;
    const auto& terrain=map.terrain;
    if(terrain.empty()) return {};
    auto layer=std::make_shared<titan::TerrainLayer>(arena);
    layer->stamps=terrain;
    auto& mesh=layer->mesh;
    using Grid=titan::Terrain;
    using Shore=titan::detail::ShoreField;
    constexpr int L=int(titan::kLimit);
    constexpr int side=titan::TerrainLayer::side;
    std::unique_ptr<Shore> water;
    std::vector<float> vertexDepth;
    auto nodes=[&](Stamp s,float extent,auto change) {
        const auto lo=[&](float v){return std::max(0,int((v+L-extent)/Grid::step));};
        const auto hi=[&](float v){return std::min(Grid::cells,int((v+L+extent)/Grid::step));};
        for(int j=lo(float(s.z));j<=hi(float(s.z));++j)
            for(int i=lo(float(s.x));i<=hi(float(s.x));++i) {
                const float x=i*Grid::step-L,z=j*Grid::step-L;
                change(i,j,x,z);
            }
    };
    for(const auto& s:terrain) {
        const float r=terrainRadius(s.tool);
        if(s.tool==Road && fullShore) {
            layer->roads[(s.z/10+side/2)*side+s.x/10+side/2]=true;
        } else if(s.tool==Water) {
            // Editor previews need only the depths at mesh vertices within
            // the 22 m grading band. Avoid the full one-metre navigation field.
            if(!fullShore) {
                constexpr int n=Grid::cells+1;
                if(vertexDepth.empty()) vertexDepth.assign(n*n,-22.f);
                nodes(s,r+22,[&](int i,int j,float x,float z) {
                    auto& d=vertexDepth[j*n+i];
                    d=std::max(d,r-std::sqrt(titan::sq(x-s.x)+titan::sq(z-s.z)));
                });
                continue;
            }
            // Truncating only the dry tail bounds the work per stamp. The
            // field stays continuous, so long ground rays cannot skip a cut.
            constexpr int tail=120;
            if(!water) {
                water=std::make_unique<Shore>(titan::arenaData<titan::detail::makeShore>(arena));
                for(auto& d:water->values) d=std::max(d,-float(tail));
            }
            const int extent=tail+int(r);
            for(int z=std::max(-L,s.z-extent);z<=std::min(L,s.z+extent);++z)
                for(int x=std::max(-L,s.x-extent);x<=std::min(L,s.x+extent);++x) {
                    auto& d=water->values[(z+L)*Shore::n+x+L];
                    d=std::max(d,r-std::sqrt(float((z-s.z)*(z-s.z)+(x-s.x)*(x-s.x))));
                }
        } else if(s.tool==Raise || s.tool==Lower) {
            nodes(s,r,[&](int i,int j,float x,float z) {
                auto& y=mesh.grid[j][i];
                const float dist=std::sqrt(titan::sq(x-s.x)+titan::sq(z-s.z));
                const float w=1-titan::smoothstep(3.f,r,dist);
                const float limit=std::min(19.f,.38f*(L-std::max(std::abs(x),std::abs(z))));
                const float shore=titan::smoothstep(6.f,24.f,-waterDepth(arena,{x,0,z}));
                if(s.tool==Lower) y*=1-w;
                else y=std::max(y,std::min(limit,titan::groundHeight(arena,{x,0,z})+8*w*shore));
            });
        }
    }
    if(water || !vertexDepth.empty()) {
        for(int j=0;j<=Grid::cells;++j) for(int i=0;i<=Grid::cells;++i) {
            Vec3 p{i*Grid::step-L,0,j*Grid::step-L};
            const float d=water?water->sample(p):vertexDepth[j*(Grid::cells+1)+i];
            if(d>-22.f && d>waterDepth(arena,p)) mesh.grid[j][i]*=titan::smoothstep(6.f,22.f,-d);
        }
        layer->water=std::move(water);
    }
    for(const auto& s:terrain) {
        const float floor=mesh.height(s.pos());
        if(s.tool==Rock) {
            layer->cliffs.push_back(titan::block(float(s.x),float(s.z),6,6,floor+9));
        } else if(s.tool==House) {
            // Lot IDs are part of saved city and garrison orders. Reuse an
            // ordinary scenery slot, never a bridge, depot or existing home.
            auto slot=std::find_if(mesh.cover.rbegin(),mesh.cover.rend(),
                [](const auto& c){return c.kind==titan::CoverKind::Local;});
            if(slot==mesh.cover.rend()) continue;
            // The original prop remains where it was. It has no mutable
            // city state, so move its collision box to the static list.
            layer->cliffs.push_back(*slot);
            const float roof=floor+16;
            *slot={{float(s.x),roof*.5f,float(s.z)},{10,roof*.5f,8},titan::CoverKind::Tenement};
            nodes(s,18,[&](int i,int j,float x,float z) {
                auto& y=mesh.grid[j][i];
                const float verge=std::max(std::abs(x-s.x)-10,std::abs(z-s.z)-8);
                y=titan::lerp(floor,y,titan::smoothstep(3.f,8.f,verge));
            });
        }
    }
    mesh.peak=0;
    for(const auto& row:mesh.grid) mesh.peak=std::max(mesh.peak,*std::max_element(row.begin(),row.end()));
    return layer;
}
}
