#include "battle.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>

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

bool SectorMap::valid() const {
    if(unsigned(arena)>=titan::arenaCount || !goodName(name)) return false;
    if(compact && ((compact!=2 && compact!=4) || compactArena(compact)!=arena)) return false;
    const auto base=stockMap(arena,compact);
    const auto limit=sectorLimit(compact);
    const auto& lots=titan::coverFor(arena);
    auto clear=[&](Vec3 p,float half) {
        if(std::max(std::abs(p.x),std::abs(p.z))>limit-half-8 || titan::touchesCliff(arena,p,{half,0,half}) ||
           waterDepth(arena,p)>-1.42f*half-4) return false;
        for(const auto& box:lots)
            if(std::abs(p.x-box.center.x)<box.half.x+half &&
               std::abs(p.z-box.center.z)<box.half.z+half) return false;
        return true;
    };
    for(int i=0;i<maxPlayers;++i) {
        const auto p=starts[i];
        if(!hasPad(i)) { if(p!=Vec3{}) return false; continue; }
        if(!inside(p) || !same(p,snapBuild(Structure::HQ,p))) return false;
        if(!same(p,base.starts[i]) && !clear(p,39)) return false;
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
        if(!clear(p,8)) return false;
        for(int j=0;j<deposits();++j) if(i!=j && length(p-ore[l][j])<40) return false;
        for(int j=0;j<maxPlayers;++j) if(hasPad(j) && length(starts[j]-p)<36) return false;
    }
    for(size_t i=0;i<lots.size();++i) if(altered[i]) {
        if(lots[i].kind==titan::CoverKind::Tenement) continue;
        if(lots[i].kind!=titan::CoverKind::WestApproach || i+1==lots.size() ||
           lots[i+1].kind!=titan::CoverKind::EastApproach) return false;
    }
    return true;
}

bool SectorMap::save(const fs::path& path) const {
    if(!valid()) return false;
    std::ofstream out(path,std::ios::binary);
    out.imbue(std::locale::classic());
    out<<std::setprecision(9)<<(compact?"TCMAP 2 ":"TCMAP 1 ")<<titan::arenaCodes[int(arena)]<<"\nname "<<name<<"\n";
    if(compact) out<<"capacity "<<compact<<"\n";
    for(int i=0;i<capacity();++i) {
        const auto p=starts[compact?compactPads[i]:i];
        out<<"start "<<p.x<<" "<<p.z<<"\n";
    }
    for(auto p:drills) out<<"drill "<<p.x<<" "<<p.z<<"\n";
    for(int l=0;l<(compact?1:2);++l) for(int i=0;i<deposits();i++)
        out<<(compact?"ore ":l?"squad ":"duel ")<<ore[l][i].x<<" "<<ore[l][i].z<<" "<<rich[l][i]<<"\n";
    for(size_t i=0;i<altered.size();++i) if(altered[i]) out<<"alter "<<i<<"\n";
    out<<"end\n";
    out.close();
    return bool(out);
}

std::optional<SectorMap> SectorMap::read(const fs::path& path) {
    std::error_code ec;
    if(!fs::is_regular_file(path,ec) || fs::file_size(path,ec)>16384 || ec) return {};
    std::ifstream file(path,std::ios::binary);
    char bytes[16385];
    file.read(bytes,sizeof(bytes));
    if(!file.eof() || file.bad() || file.gcount()>16384) return {};
    std::istringstream in(std::string(bytes,size_t(file.gcount())));
    in.imbue(std::locale::classic());
    SectorMap result;
    std::string kind,sector;
    int version;
    if(!(in>>kind>>version>>sector) || kind!="TCMAP" || (version!=1 && version!=2)) return {};
    const auto& codes=titan::arenaCodes;
    const auto it=std::find(codes.begin(),codes.end(),sector);
    if(it==codes.end()) return {};
    result.arena=Arena(it-codes.begin());
    if(!(in>>kind) || kind!="name" || in.get()!=' ' || !std::getline(in,result.name)) return {};
    if(!result.name.empty() && result.name.back()=='\r') result.name.pop_back();
    auto point=[&](Vec3& p,const char* key) {return (in>>kind>>p.x>>p.z) && kind==key && inside(p);};
    if(version==2 && (!(in>>kind>>result.compact) || kind!="capacity" ||
                      (result.compact!=2 && result.compact!=4))) return {};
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
        unsigned id{};
        if(kind!="alter" || !(in>>id) || id>=result.altered.size() || result.altered[id]) return {};
        result.altered.set(id);
    }
    return {};
}
} // namespace tc
