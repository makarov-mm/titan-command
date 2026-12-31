#include "map_roster.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <span>

namespace tc {
namespace fs=std::filesystem;
namespace {
bool inside(titan::Vec3 p) {
    return std::abs(p.x)<=titan::kLimit && std::abs(p.z)<=titan::kLimit && p.y==0;
}
bool same(titan::Vec3 a,titan::Vec3 b) { return a.x==b.x && a.z==b.z; }
bool goodName(std::string_view s) {
    if(s.size()>88 || s.find_first_not_of(' ')==s.npos) return false;
    return std::none_of(s.begin(),s.end(),[](unsigned char c){ return c<32 || c==127; });
}
}

bool SectorMap::visibleLot(int index) const {
    const auto& lots=titan::coverFor(arena);
    const auto limit=sectorLimit(compact);
    const auto insideLot=[&](int i) {
        if(i<0 || i>=int(lots.size())) return false;
        const auto& b=lots[i];
        return std::abs(b.center.x)+b.half.x<=limit && std::abs(b.center.z)+b.half.z<=limit;
    };
    if(!insideLot(index)) return false;
    if(titan::crossing::approach(lots[index].kind) &&
       std::abs(lots[index].center.x)+titan::crossing::reach>limit) return false;
    using enum titan::CoverKind;
    if(lots[index].kind==NorthApproach) return insideLot(index+1) && lots[index+1].kind==SouthApproach;
    if(lots[index].kind==SouthApproach) return insideLot(index-1) && lots[index-1].kind==NorthApproach;
    return true;
}
bool SectorMap::editableLot(int index) const {
    if(!visibleLot(index) || depot(index)) return false;
    const auto kind=titan::coverFor(arena)[index].kind;
    return kind==titan::CoverKind::Tenement || kind==titan::CoverKind::NorthApproach;
}

namespace {
float paintedDepth(const SectorMap&,Vec3);
bool stampBlocks(const SectorMap&,Vec3,float);
std::shared_ptr<const titan::TerrainLayer> buildLayer(const SectorMap&,bool fullShore);
float halfSize(const MapPiece& v) {
    if(!v.unit) return .5f*buildCell*footprint(Structure(v.kind));
    return producer(Role(v.kind))==Structure::Shipyard?5.8f:unitRadius;
}
bool acceptsPiece(const SectorMap& m,const MapPiece& v,std::span<const MapPiece> earlier,titan::Ground ground) {
    if(v.pad<0 || v.pad>=maxPlayers || !m.hasPad(v.pad) || !inside(v.pos) || v.kind<0) return false;
    if(v.unit) {
        if(v.kind>=int(Role::Custom) || v.kind==int(Role::Carrier)) return false;
    } else if((v.kind>=int(Structure::FieldBunker) && v.kind!=int(Structure::CounterBattery)) ||
              v.kind==int(Structure::Shipyard)) return false;
    const auto p=v.pos;
    const float h=halfSize(v);
    if(!same(p,snapBuild(v.unit?Structure::Silo:Structure(v.kind),p)) ||
       std::max(std::abs(p.x),std::abs(p.z))+h>sectorLimit(m.compact)) return false;
    const bool air=v.unit && producer(Role(v.kind))==Structure::Helipad;
    const bool ship=v.unit && producer(Role(v.kind))==Structure::Shipyard;
    const auto overlaps=[&](Vec3 q,float x,float z) {
        return std::abs(p.x-q.x)<x+h && std::abs(p.z-q.z)<z+h;
    };
    for(const auto& item:earlier) {
        const bool otherAir=item.unit && producer(Role(item.kind))==Structure::Helipad;
        if(air!=otherAir) continue;
        const auto w=halfSize(item);
        if(overlaps(item.pos,w,w)) return false;
        if(!item.unit && item.kind==int(Structure::Refinery) &&
           overlaps(item.pos+Vec3{0,0,13},unitRadius,unitRadius)) return false;
        if(!v.unit && v.kind==int(Structure::Refinery) &&
           std::abs(p.x-item.pos.x)<w+unitRadius && std::abs(p.z+13-item.pos.z)<w+unitRadius) return false;
    }
    for(int i=0;i<maxPlayers;++i) if(m.hasPad(i)) {
        const auto home=m.starts[i];
        if(overlaps(home,15,15) || overlaps(home+Vec3{0,0,home.z<0?30.f:-30.f},17,13)) return false;
    }
    if(air) return true;
    const auto& lots=titan::coverFor(ground);
    if(stampBlocks(m,p,h) || titan::crossing::overlaps(lots,p,{h,0,h})) return false;
    const auto depth=paintedDepth(m,p);
    if(ship?depth<h:depth>-(v.unit?h:1.42f*h)) return false;
    if(titan::touchesCliff(ground,p,{h,0,h})) return false;
    if(!v.unit) {
        const float y=titan::groundHeight(ground,p);
        for(float dx:{-h,h}) for(float dz:{-h,h})
            if(std::abs(titan::groundHeight(ground,p+Vec3{dx,0,dz})-y)>3.f) return false;
        if(v.kind==int(Structure::Refinery)) {
            const auto dock=p+Vec3{0,0,13};
            if(dock.z+unitRadius>sectorLimit(m.compact) || paintedDepth(m,dock)>-unitRadius ||
               stampBlocks(m,dock,unitRadius) ||
               titan::crossing::overlaps(lots,dock,{unitRadius,0,unitRadius}) ||
               titan::touchesCliff(ground,dock,{unitRadius,0,unitRadius})) return false;
            const auto blocked=[&](Vec3 center,float half) {
                return std::abs(dock.x-center.x)<half+unitRadius && std::abs(dock.z-center.z)<half+unitRadius;
            };
            for(int i=0;i<maxPlayers;++i)
                if(m.hasPad(i) && blocked(m.starts[i],.5f*buildCell*footprint(Structure::HQ))) return false;
            for(const auto drill:m.drills) if(blocked(drill,6)) return false;
            for(const auto& b:lots)
                if(std::abs(b.center.x-dock.x)<b.half.x+unitRadius &&
                   std::abs(b.center.z-dock.z)<b.half.z+unitRadius) return false;
        }
    }
    for(const auto& b:lots) if(overlaps(b.center,b.half.x,b.half.z)) return false;
    for(const auto drill:m.drills) if(overlaps(drill,6,6)) return false;
    if(!v.unit) for(int layer=0;layer<(m.compact?1:2);++layer)
        for(int i=0;i<m.deposits();++i) if(overlaps(m.ore[layer][i],5,5)) return false;
    return true;
}
}
#include "landform.inc"

bool SectorMap::accepts(const MapPiece& piece) const {
    if(pieces.size()>=maxMapPieces) return false;
    const auto layer=buildLayer(*this,false);
    return acceptsPiece(*this,piece,pieces,{arena,layer.get()});
}

bool SectorMap::valid() const {
    if(unsigned(arena)>=titan::arenaCount || !goodName(name)) return false;
    if(compact && ((compact!=2 && compact!=4) || compactArena(compact)!=arena)) return false;
    const auto base=stockMap(arena,compact);
    const auto limit=sectorLimit(compact);
    const auto& lots=titan::coverFor(arena);
    auto clear=[&](Vec3 p,float half) {
        if(std::max(std::abs(p.x),std::abs(p.z))>limit-half-8 || titan::touchesCliff(arena,p,{half,0,half}) ||
           waterDepth(arena,p)>-1.42f*half-4) return false;
        if(titan::crossing::overlaps(lots,p,{half,0,half})) return false;
        for(const auto& box:lots)
            if(std::abs(p.x-box.center.x)<box.half.x+half &&
               std::abs(p.z-box.center.z)<box.half.z+half) return false;
        return true;
    };
    for(int i=0;i<maxPlayers;++i) {
        const auto p=starts[i];
        if(!hasPad(i)) { if(p!=Vec3{}) return false; continue; }
        if(!inside(p) || !same(p,snapBuild(Structure::HQ,p))) return false;
        // Before protocol 18 the northwest Fern Basin yard was pad 4.
        // Keep its authored clearing valid in saved editor maps.
        const bool oldYard=compact==4 && i==4 && same(p,base.starts[5]);
        if(!oldYard && !same(p,base.starts[i]) && !clear(p,39)) return false;
        for(int j=0;j<i;++j) if(hasPad(j) && length(p-starts[j])<120) return false;
        for(auto d:drills) if(length(p-d)<52) return false;
    }
    for(int i=0;i<drillCount;++i) {
        const auto d=drills[i];
        if(!inside(d) || (!same(d,base.drills[i]) && !clear(d,10))) return false;
        for(int j=0;j<i;++j) if(length(d-drills[j])<60) return false;
    }
    for(int l:{0,1}) for(int i=0;i<24;i++) {
        const auto p=ore[l][i];
        if(compact && (l || i>=deposits())) {
            if(p!=Vec3{} || rich[l][i]) return false;
            continue;
        }
        if(!inside(p) || !same(p,snapBuild(Structure::Silo,p))) return false;
        if(same(p,base.ore[l][i])) continue; // Authored stock patches can straddle the shore.
        if(compact==4 && i==1 && same(p,base.ore[0][3])) continue; // Old northwest seam.
        if(!clear(p,8)) return false;
        for(int j=0;j<deposits();++j) if(i!=j && length(p-ore[l][j])<40) return false;
        for(int j=0;j<maxPlayers;++j) if(hasPad(j) && length(starts[j]-p)<36) return false;
    }
    for(int i=0;i<int(lots.size());++i) if(altered[i] && !editableLot(i)) return false;
    if(terrain.size()>maxTerrainStamps) return false;
    for(size_t i=0;i<terrain.size();++i)
        if(!brushClear(*this,terrain[i],std::span{terrain}.first(i))) return false;
    if(pieces.size()>maxMapPieces) return false;
    if(pieces.empty()) return true;
    const auto layer=buildLayer(*this,false);
    for(size_t i=0;i<pieces.size();++i)
        if(!acceptsPiece(*this,pieces[i],std::span{pieces}.first(i),{arena,layer.get()})) return false;
    return true;
}

bool SectorMap::save(const fs::path& path) const {
    const auto text=encode();
    if(text.empty()) return false;
    std::ofstream out(path,std::ios::binary);
    out.write(text.data(),std::streamsize(text.size()));
    out.close();
    return bool(out);
}

std::string SectorMap::encode() const {
    if(!valid()) return {};
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<std::setprecision(9)<<"TCMAP "<<formatVersion()<<" "<<titan::arenaCodes[int(arena)]<<"\nname "<<name<<"\n";
    if(formatVersion()>=2) out<<"capacity "<<compact<<"\n";
    for(int i=0;i<capacity();++i) {
        const auto p=starts[compact?compactPads[i]:i];
        out<<"start "<<p.x<<" "<<p.z<<"\n";
    }
    for(auto p:drills) out<<"drill "<<p.x<<" "<<p.z<<"\n";
    for(int l=0;l<(compact?1:2);++l) for(int i=0;i<deposits();i++)
        out<<(compact?"ore ":l?"squad ":"duel ")<<ore[l][i].x<<" "<<ore[l][i].z<<" "<<rich[l][i]<<"\n";
    for(size_t i=0;i<altered.size();++i) if(altered[i]) out<<"alter "<<i<<"\n";
    for(const auto& v:pieces)
        out<<(v.unit?"unit ":"building ")<<v.pad+1<<' '<<v.kind<<' '<<v.pos.x<<' '<<v.pos.z<<"\n";
    for(const auto& s:terrain)
        out<<"ground "<<int(s.tool)<<' '<<s.x<<' '<<s.z<<'\n';
    out<<"end\n";
    auto text=out.str();
    return out && text.size()<=16384?text:std::string{};
}

std::optional<SectorMap> SectorMap::read(const fs::path& path) {
    std::error_code ec;
    if(!fs::is_regular_file(path,ec) || fs::file_size(path,ec)>16384 || ec) return {};
    std::ifstream file(path,std::ios::binary);
    char bytes[16385];
    file.read(bytes,sizeof(bytes));
    if(!file.eof() || file.bad() || file.gcount()>16384) return {};
    return decode({bytes,size_t(file.gcount())});
}

std::optional<SectorMap> SectorMap::decode(std::string_view text) {
    if(text.empty() || text.size()>16384 || text.find('\0')!=std::string_view::npos) return {};
    std::istringstream in{std::string(text)};
    in.imbue(std::locale::classic());
    SectorMap result;
    std::string kind,sector;
    int version;
    if(!(in>>kind>>version>>sector) || kind!="TCMAP" || (version<1 || version>4)) return {};
    const auto& codes=titan::arenaCodes;
    const auto it=std::find(codes.begin(),codes.end(),sector);
    if(it==codes.end()) return {};
    result.arena=Arena(it-codes.begin());
    if(!(in>>kind) || kind!="name" || in.get()!=' ' || !std::getline(in,result.name)) return {};
    if(!result.name.empty() && result.name.back()=='\r') result.name.pop_back();
    auto point=[&](Vec3& p,const char* key) {return (in>>kind>>p.x>>p.z) && kind==key && inside(p);};
    if(version>=2 && (!(in>>kind>>result.compact) || kind!="capacity" ||
                      (result.compact!=2 && result.compact!=4 && !(version>=3 && result.compact==0)))) return {};
    for(int i=0;i<result.capacity();++i)
        if(!point(result.starts[result.compact?compactPads[i]:i],"start")) return {};
    for(auto& p:result.drills) if(!point(p,"drill")) return {};
    for(int l=0;l<(result.compact?1:2);++l) for(int i=0;i<result.deposits();i++) {
        if(!point(result.ore[l][i],result.compact?"ore":l?"squad":"duel") || !(in>>result.rich[l][i])) return {};
    }
    while(in>>kind) {
        if(kind=="end") {
            if(in>>kind || !result.valid()) return {};
            return result;
        }
        if(version==4 && kind=="ground") {
            Stamp s;
            int tool;
            if(result.terrain.size()>=maxTerrainStamps || !(in>>tool>>s.x>>s.z) ||
               unsigned(tool)>=unsigned(TerrainTool::Erase)) return {};
            s.tool=TerrainTool(tool);
            result.terrain.push_back(s);
            continue;
        }
        if(version>=3 && (kind=="building" || kind=="unit")) {
            MapPiece v;
            v.unit=kind=="unit";
            if(result.pieces.size()>=maxMapPieces || !(in>>v.pad>>v.kind>>v.pos.x>>v.pos.z) ||
               v.pad<1 || v.pad>maxPlayers) return {};
            --v.pad;
            upgradeBunker(v);
            result.pieces.push_back(v);
            continue;
        }
        unsigned id{};
        if(kind!="alter" || !(in>>id) || id>=result.altered.size() || result.altered[id]) return {};
        result.altered.set(id);
    }
    return {};
}
} // namespace tc
