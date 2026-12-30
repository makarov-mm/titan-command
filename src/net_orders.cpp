#include "net_orders.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <type_traits>
#include <utility>

namespace tc {
namespace {
using Byte=std::uint8_t;
using Bytes=std::vector<Byte>;
using View=std::span<const Byte>;
using Ids=std::vector<int>;

// One byte tag and a little-endian uint32 payload size. Keep tag numbers
// stable, and send fields individually rather than compiler-specific structs.
enum class Op : Byte {
    Move=1, Attack=2, Stop=3, SetStance=4, Harvest=5, Repair=6, Enter=7, Evacuate=8,
    Embark=9, Unload=10, QueueRepair=11, SendToRepair=12, Refit=13, ToggleSiege=14,
    DeployVehicle=15, LayMines=16, CityOrder=17, ApproachDepot=18, Produce=19,
    CancelOrder=20, Build=21, ExtendWall=22, Sell=23, TogglePower=24, ToggleRepair=25,
    SetRally=26, ClearRally=27, WallLine=28
};

constexpr std::size_t maxSelection=NetOrders::tickBudget/sizeof(std::uint32_t);
constexpr std::size_t maxName=96; // Blueprint profile limit, measured in UTF-8 bytes.
} // namespace

bool network_detail::validText(std::string_view text,bool chat) {
    bool visible=false;
    for(std::size_t i=0;i<text.size();) {
        const auto lead=Byte(text[i++]);
        if(lead<0x80) {
            if(lead<0x20 || lead==0x7f) return false;
            if(lead!=' ') visible=true;
            continue;
        }
        if(lead<0xc2 || lead>0xf4) return false;
        const int trailing=lead<0xe0?1:lead<0xf0?2:3;
        unsigned cp=lead&(0x3fu>>trailing);
        for(int j=0;j<trailing;++j) {
            if(i==text.size()) return false;
            const auto part=Byte(text[i++]);
            if((part&0xc0)!=0x80) return false;
            cp=(cp<<6)|(part&0x3f);
        }
        if(cp<0xa0 || (trailing==2 && cp<0x800) || (trailing==3 && cp<0x10000) ||
           (cp>=0xd800 && cp<=0xdfff) || cp>0x10ffff) return false;
        if(chat && ((cp>=0x2028 && cp<=0x202e) || (cp>=0x2066 && cp<=0x2069))) return false;
        if(cp!=0xa0 && cp!=0x1680 && (cp<0x2000 || cp>0x200f) && cp!=0x202f &&
           cp!=0x205f && cp!=0x2060 && cp!=0x3000 && cp!=0xfeff) visible=true;
    }
    return !chat || visible;
}

namespace {
// A local foundation may have a different ID after an earlier seat builds.
// Only speculative sites use a locator. Existing sites retain their exact ID.
struct SiteRef {
    int id;
    const Building* predicted;
    operator int() const { return id; }
};
SiteRef reference(const Battle& b,const Battle* base,int id) {
    const auto* site=b.building(id);
    return {id,site && !site->team && base && !base->building(id)?site:nullptr};
}

struct Writer {
    Bytes& bytes;
    bool ok=true;
    void put(bool value) { bytes.push_back(Byte(value)); }
    template<class T> requires std::is_enum_v<T> void put(T value) {
        if(int(value)<0 || int(value)>255) ok=false;
        bytes.push_back(Byte(value));
    }
    void word(std::uint32_t value) {
        for(int i=0;i<32;i+=8) bytes.push_back(Byte(value>>i));
    }
    void put(int value) { word(std::uint32_t(value)); }
    void put(Vec3 p) {
        for(float c:{p.x,p.y,p.z}) word(std::bit_cast<std::uint32_t>(c));
    }
    void put(SiteRef ref) {
        if(!ref.predicted) return put(ref.id);
        put(-2);
        put(ref.predicted->type);
        put(ref.predicted->pos);
        put(ref.predicted->deployedFrom);
    }
    void put(Design d) {
        if(!validDesign(d)) ok=false;
        for(int c:{d.drive,d.hull,d.left,d.right,d.roof,int(d.harvester),d.platform})
            bytes.push_back(Byte(c));
    }
    void put(std::string_view name) {
        if(name.size()>maxName) {ok=false; return;}
        bytes.push_back(Byte(name.size()));
        for(char c:name) bytes.push_back(Byte(c));
    }
    void put(const Ids& ids) {
        if(ids.size()>maxSelection) {ok=false; return;}
        word(std::uint32_t(ids.size()));
        for(int id:ids) put(id);
    }
};

struct Reader {
    View bytes;
    bool ok=true;
    Byte byte() {
        if(bytes.empty()) {ok=false; return 0;}
        auto result=bytes.front();
        bytes=bytes.subspan(1);
        return result;
    }
    std::uint32_t word() {
        std::uint32_t result=0;
        for(int i=0;i<32;i+=8) result|=std::uint32_t(byte())<<i;
        return result;
    }
    int number() { return std::bit_cast<std::int32_t>(word()); }
    bool flag() {
        const int value=byte();
        if(value>1) ok=false;
        return value!=0;
    }
    template<class T> T choice(T last) {
        const auto value=byte();
        if(value>int(last)) ok=false;
        return T(value);
    }
    Vec3 point() {
        Vec3 p;
        for(int i=0;i<3;++i) {
            p[i]=std::bit_cast<float>(word());
            if(!std::isfinite(p[i]) || std::abs(p[i])>(i==1?512.f:4096.f)) ok=false;
        }
        return p;
    }
    Design design() {
        const Design d{byte(),byte(),byte(),byte(),byte(),flag(),byte()};
        if(!validDesign(d)) ok=false;
        return d;
    }
    std::string name() {
        const auto size=byte();
        if(size>maxName || size>bytes.size()) {ok=false; return {};}
        std::string value(bytes.begin(),bytes.begin()+size);
        bytes=bytes.subspan(size);
        if(!network_detail::validText(value)) ok=false;
        return value;
    }
};

enum class Phase { Local, Validate, Execute };
struct Command : Reader {
    Battle& b;
    Phase phase;
    bool actionable=true;

    // A site may change hands after a command is sent. Never issue that
    // command under the new owner or disconnect an otherwise valid peer.
    int siteId() {
        const int id=number();
        if(id!=-2) return id;
        const auto type=choice(Structure::CounterBattery);
        const auto pos=point();
        const int truck=number();
        if(truck!=-1 && (truck<=0 || truck>=cityTargetBase || type!=Structure::FieldBunker)) ok=false;
        for(const auto& site:b.buildings) {
            if(site.team || site.type!=type || site.hp<=0) continue;
            if(truck>=0 ? site.deployedFrom==truck : (site.pos.x==pos.x && site.pos.z==pos.z))
                return site.id;
        }
        // The build may have failed. Consume the command without redirecting it.
        actionable=false;
        return 1;
    }
    int actor(bool allowPadDefault=false,bool siteReference=false) {
        const int id=siteReference?siteId():number();
        if(allowPadDefault && id==-1) return id;
        if(id<=0 || id>=cityTargetBase) ok=false;
        else if(const auto* u=b.find(id)) {if(u->team!=0) actionable=false;}
        else if(const auto* site=b.building(id);site && site->team!=0) actionable=false;
        return id;
    }
    Ids group() {
        const auto count=word();
        if(count>maxSelection || count>bytes.size()/4) {ok=false; return {};}
        Ids ids;
        ids.reserve(count);
        for(unsigned i=0;i<count;++i) ids.push_back(actor());
        if(ids.size()>1) {
            auto sorted=ids;
            std::sort(sorted.begin(),sorted.end());
            if(std::adjacent_find(sorted.begin(),sorted.end())!=sorted.end()) ok=false;
        }
        return ids;
    }
    int shelter() {
        const auto id=siteId();
        if(id<=0 || id>=streetTargetBase) ok=false;
        else if(b.shelterOwner(id)>0) actionable=false;
        else if(const auto* site=b.building(id);site && site->team!=0) actionable=false;
        return id;
    }
    int cityIndex() {
        const auto index=number();
        if(index<0 || index>=citySiteCount) ok=false;
        return index;
    }
    int team() {
        if(number()!=0) ok=false;
        return 0;
    }
    template<class Method,class... Args> bool call(Method method,Args&&... args) {
        if(!ok || !bytes.empty()) return false;
        if(!actionable) return phase!=Phase::Local;
        if(phase==Phase::Execute) (b.*method)(std::forward<Args>(args)...);
        return true;
    }

    bool dispatch(Op op) {
        switch(op) {
        case Op::Move: {
            auto ids=group();
            auto p=point();
            auto aggressive=flag();
            auto shape=choice(Formation::Wedge);
            return call(&Battle::move,ids,p,aggressive,shape,choice(March::Patrol));
        }
        case Op::Attack: {
            auto ids=group();
            const auto target=number();
            if(target<=0 || (target>=streetTargetBase && !b.animal(target) &&
                            std::size_t(target-streetTargetBase)>=b.street.size())) return false;
            return call(&Battle::attack,ids,target,flag());
        }
        case Op::SetStance: {auto ids=group(); return call(&Battle::setStance,ids,choice(Stance::Hold));}
        case Op::Stop: return call(&Battle::stop,group());
        case Op::Harvest: {auto ids=group(); return call(&Battle::harvest,ids,point());}
        case Op::Repair: {
            auto ids=group();
            const auto id=siteId();
            if(id<=0 || id>=cityTargetBase) return false;
            // Engineers can take a visible hostile structure.
            if(const auto* site=b.building(id);site && site->team &&
               (b.allied(0,site->team) || !b.canSee(0,site->pos))) actionable=false;
            if(const auto* u=b.find(id);u && u->team) actionable=false;
            return call(&Battle::repair,ids,id);
        }
        case Op::Enter: {
            auto ids=group();
            const auto id=shelter();
            return call(&Battle::enter,ids,id,team());
        }
        case Op::Evacuate: return call(&Battle::evacuate,shelter());
        case Op::Embark: {auto ids=group(); return call(&Battle::embark,ids,actor());}
        case Op::Unload: return call(&Battle::unload,group());
        case Op::QueueRepair: {auto ids=group(); return call(&Battle::queueRepair,ids,actor(false,true));}
        case Op::SendToRepair: return call(&Battle::sendToRepair,actor());
        case Op::Refit: {
            const auto id=actor();
            const auto d=design();
            if(d.harvester || d.platform) return false;
            auto label=name();
            return call(&Battle::refit,id,d,std::move(label),actor(true,true));
        }
        case Op::ToggleSiege: return call(&Battle::toggleSiege,group());
        case Op::DeployVehicle: return call(&Battle::deployVehicle,actor());
        case Op::LayMines: return call(&Battle::layMines,group());
        case Op::CityOrder: {auto ids=group(); return call(&Battle::cityOrder,ids,cityIndex());}
        case Op::ApproachDepot: {auto ids=group(); return call(&Battle::approachDepot,ids,cityIndex());}
        case Op::Produce:
        case Op::CancelOrder: {
            const auto role=choice(Role::Custom);
            if(op==Op::Produce) team();
            const auto d=design();
            auto label=name();
            if(!label.empty()) {
                const auto kind=d.platform==1?Role::Gunboat:d.platform==2?Role::Helicopter:
                                d.harvester?Role::Harvester:Role::Custom;
                if(kind!=role) return false;
            } else if(role==Role::Custom ? !factionPreset(d) : d!=Design{}) return false;
            if(op==Op::Produce) return call(&Battle::produce,role,0,d,std::move(label));
            return call(&Battle::cancelOrder,role,d,label);
        }
        case Op::Build: {
            const auto type=choice(Structure::CounterBattery);
            if(type==Structure::FieldBunker) return false;
            auto p=point();
            return call(&Battle::build,type,p,team());
        }
        case Op::ExtendWall: {
            if(number()!=-1) return false; // Initial cell only.
            return call(&Battle::extendWall,-1,point());
        }
        case Op::WallLine: {auto from=point(); return call(&Battle::extendWallFrom,from,point());}
        case Op::Sell: return call(&Battle::sell,actor(false,true));
        case Op::TogglePower: return call(&Battle::togglePower,actor(false,true));
        case Op::ToggleRepair: return call(&Battle::toggleRepair,actor(false,true));
        case Op::SetRally: {auto id=actor(false,true); return call(&Battle::setRally,id,point());}
        case Op::ClearRally: return call(&Battle::clearRally,actor(false,true));
        }
        return false;
    }
};

bool readTick(Battle& b,View bytes,Phase phase) {
    Reader in{bytes};
    while(!in.bytes.empty()) {
        const auto op=Op(in.byte());
        const auto length=in.word();
        if(!in.ok || length>in.bytes.size()) return false;
        Command command{{in.bytes.first(length)},b,phase};
        if(!command.dispatch(op)) return false;
        in.bytes=in.bytes.subspan(length);
    }
    return true;
}

// Only wrap the outermost player action. Calls between Battle methods stay
// local to simulation, including intermediate steps of compound orders.
template<class Method,class... Args>
auto issue(Battle& b,Bytes* output,Op op,Method method,const Args&... args) {
    if(output) {
        const auto start=output->size();
        Writer out{*output};
        out.put(op);
        out.word(0);
        (out.put(args),...);
        const auto length=output->size()-start-5;
        for(int i=0;i<4;++i) (*output)[start+1+i]=Byte(length>>(8*i));
        if(!out.ok || output->size()>NetOrders::tickBudget || !readTick(b,View(*output).subspan(start),Phase::Local)) {
            output->resize(start);
            using Result=decltype((b.*method)(args...));
            if constexpr(std::is_same_v<Result,const char*>) return static_cast<const char*>("Invalid order");
            else if constexpr(std::is_same_v<Result,int>) return -1;
            else if constexpr(std::is_same_v<Result,bool>) return false;
            else return;
        }
        // Keep only locally accepted commands. A rejected action could become
        // valid before the authoritative turn (income, reload, boarding).
        using Result=decltype((b.*method)(args...));
        if constexpr(!std::is_void_v<Result>) {
            const auto result=(b.*method)(args...);
            if constexpr(std::is_same_v<Result,int>) {
                if(result<0) output->resize(start);
            } else if constexpr(std::is_same_v<Result,bool>) {
                if(!result) output->resize(start);
            } else {
                static_assert(std::is_same_v<Result,const char*>);
                if(result) output->resize(start);
            }
            return result;
        }
    }
    return (b.*method)(args...);
}
} // namespace

bool NetOrders::apply(Battle& b,View bytes) {
    // Preflight the complete tick before mutating anything. A valid prefix
    // followed by a truncated group or bad tag cannot make partial progress.
    return bytes.size()<=tickBudget && readTick(b,bytes,Phase::Validate) && readTick(b,bytes,Phase::Execute);
}

bool NetOrders::cancelOrder(Role role,Design d,std::string_view name) {
    return issue(battle,output,Op::CancelOrder,&Battle::cancelOrder,role,d,name);
}
bool NetOrders::produce(Role role,int team,Design design,std::string planName) {
    return issue(battle,output,Op::Produce,&Battle::produce,role,team,design,planName);
}
const char* NetOrders::refit(int unitId,Design d,std::string name,int pad) {
    return issue(battle,output,Op::Refit,&Battle::refit,unitId,d,name,reference(battle,committed,pad));
}
const char* NetOrders::deployVehicle(int id) {
    return issue(battle,output,Op::DeployVehicle,&Battle::deployVehicle,id);
}
const char* NetOrders::layMines(const std::vector<int>& ids) {
    return issue(battle,output,Op::LayMines,&Battle::layMines,ids);
}
bool NetOrders::toggleSiege(const std::vector<int>& ids) {
    return issue(battle,output,Op::ToggleSiege,&Battle::toggleSiege,ids);
}
bool NetOrders::unload(const std::vector<int>& ids) {
    return issue(battle,output,Op::Unload,&Battle::unload,ids);
}
bool NetOrders::clearRally(int id) {
    return issue(battle,output,Op::ClearRally,&Battle::clearRally,reference(battle,committed,id));
}
void NetOrders::stop(const std::vector<int>& ids) {
    return issue(battle,output,Op::Stop,&Battle::stop,ids);
}
bool NetOrders::evacuate(int id) {
    return issue(battle,output,Op::Evacuate,&Battle::evacuate,reference(battle,committed,id));
}
const char* NetOrders::setRally(int buildingId,Vec3 point) {
    return issue(battle,output,Op::SetRally,&Battle::setRally,reference(battle,committed,buildingId),point);
}
const char* NetOrders::move(const std::vector<int>& ids,Vec3 dest,bool attackMove, Formation shape,March command) {
    return issue(battle,output,Op::Move,&Battle::move,ids,dest,attackMove,shape,command);
}
bool NetOrders::enter(const std::vector<int>& ids,int id,int team) {
    return issue(battle,output,Op::Enter,&Battle::enter,ids,reference(battle,committed,id),team);
}
bool NetOrders::embark(const std::vector<int>& ids,int transportId) {
    return issue(battle,output,Op::Embark,&Battle::embark,ids,transportId);
}
const char* NetOrders::queueRepair(const std::vector<int>& ids,int padId) {
    return issue(battle,output,Op::QueueRepair,&Battle::queueRepair,ids,reference(battle,committed,padId));
}
const char* NetOrders::approachDepot(const std::vector<int>& ids,int index) {
    return issue(battle,output,Op::ApproachDepot,&Battle::approachDepot,ids,index);
}
bool NetOrders::attack(const std::vector<int>& ids,int target,bool append) {
    return issue(battle,output,Op::Attack,&Battle::attack,ids,target,append);
}
bool NetOrders::cityOrder(const std::vector<int>& ids,int index) {
    return issue(battle,output,Op::CityOrder,&Battle::cityOrder,ids,index);
}
bool NetOrders::repair(const std::vector<int>& ids,int buildingId) {
    return issue(battle,output,Op::Repair,&Battle::repair,ids,reference(battle,committed,buildingId));
}
bool NetOrders::harvest(const std::vector<int>& ids,Vec3 fieldPos) {
    return issue(battle,output,Op::Harvest,&Battle::harvest,ids,fieldPos);
}
const char* NetOrders::sendToRepair(int unitId) {
    return issue(battle,output,Op::SendToRepair,&Battle::sendToRepair,unitId);
}
bool NetOrders::toggleRepair(int id) {
    return issue(battle,output,Op::ToggleRepair,&Battle::toggleRepair,reference(battle,committed,id));
}
bool NetOrders::sell(int id) {
    return issue(battle,output,Op::Sell,&Battle::sell,reference(battle,committed,id));
}
bool NetOrders::togglePower(int id) {
    return issue(battle,output,Op::TogglePower,&Battle::togglePower,reference(battle,committed,id));
}
int NetOrders::extendWall(int anchor,Vec3 until) {
    if(output && anchor!=-1) {
        const auto* site=battle.building(anchor);
        if(!site || site->team || !wallType(site->type) || site->hp<=0) return -1;
        const Vec3 from=site->pos;
        return issue(battle,output,Op::WallLine,&Battle::extendWallFrom,from,until);
    }
    return issue(battle,output,Op::ExtendWall,&Battle::extendWall,anchor,until);
}
bool NetOrders::build(Structure type,Vec3 pos,int team) {
    return issue(battle,output,Op::Build,&Battle::build,type,pos,team);
}
bool NetOrders::setStance(const std::vector<int>& ids,Stance value) {
    return issue(battle,output,Op::SetStance,&Battle::setStance,ids,value);
}

} // namespace tc
