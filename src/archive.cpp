#include "archive.hpp"
#include "client.hpp"
#include "edition.hpp"
#include "keys.hpp"
#include "map_roster.hpp"
#include "layout_ui.hpp"
#include <ctime>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <unordered_set>

namespace tc {
namespace {
using archive::Bytes;
using View=std::span<const std::uint8_t>;
namespace fs=std::filesystem;
constexpr std::size_t maxFilm=256u*1024*1024;
constexpr std::uint32_t snapshotTag=0x31534354; // TCS1
constexpr std::uint32_t reportTag=0x41534354; // TCSA, battle reports
constexpr std::uint32_t specialistTag=0x39534354; // TCS9, thermal fields and electric lockout
constexpr std::uint32_t sonicTag=0x38534354; // TCS8, pressure front contacts
constexpr std::uint32_t paymentTag=0x37534354; // TCS7, purchase price for each queued order
constexpr std::uint32_t wildlifeTag=0x36534354; // TCS6, neutral wildlife and match seed
constexpr std::uint32_t terrainTag=0x35534354; // TCS5, authored terrain
constexpr std::uint32_t objectsTag=0x34534354; // TCS4, authored units and structures
constexpr std::uint32_t weatherTag=0x33534354; // TCS3, explicit weather plus sector and pads
constexpr std::uint32_t placementTag=0x32534354; // TCS2, compact sector or explicit pad order
constexpr std::uint32_t filmTag=0x31524354; // TCR1, followed by snapshot records
constexpr std::uint32_t checkpointTag=0x31474354; // TCG1

void require(bool ok) {
    if(!ok) throw std::runtime_error("Invalid battle archive");
}
std::uint32_t checksum(View bytes) {
    std::uint32_t result=2166136261u;
    for(auto byte:bytes) result=(result^byte)*16777619u;
    return result;
}

// All values have explicit wire widths. Never store C++ object bytes, handles or pointers.
template<bool read>
struct Codec {
    static constexpr bool reading=read;
    Bytes data;
    View input;
    std::size_t allocation=0;
    explicit Codec(View bytes={}) : input(bytes) {}
    void raw(void* p,std::size_t n) {
        if constexpr(read) {
            require(input.size()>=n);
            if(n) std::memcpy(p,input.data(),n);
            input=input.subspan(n);
        } else {
            require(n<=archive::maxBytes && data.size()<=archive::maxBytes-n);
            const auto* at=static_cast<const std::uint8_t*>(p);
            if(n) data.insert(data.end(),at,at+n);
        }
    }
    template<class T> void field(T& v) {
        using U=std::remove_cv_t<T>;
        if constexpr(std::is_same_v<U,Vec3>) {
            (*this)(v.x,v.y,v.z);
        } else if constexpr(std::is_same_v<U,Design>) {
            (*this)(v.drive,v.hull,v.left,v.right,v.roof,v.harvester,v.platform);
            require(validDesign(v));
        } else if constexpr(std::is_same_v<U,std::string>) {
            const unsigned n=count(v.size(),256);
            if constexpr(read) v.resize(n);
            raw(const_cast<char*>(v.data()),n);
            require(v.find('\0')==std::string::npos);
        } else if constexpr(std::is_same_v<U,bool> || std::is_enum_v<U> || std::is_same_v<U,unsigned char>) {
            auto byte=std::uint8_t(v);
            // TCS saves already use 29 for Workshop and 35 for Grenadier.
            if constexpr(!read && std::is_same_v<U,Role>) {
                if(v==Role::Custom) byte=29;
                else if(v==Role::Grenadier) byte=35;
                else if(v==Role::Listener) byte=36;
                else if(v==Role::Resonator) byte=37;
                else if(v==Role::Crucible) byte=38;
                else if(v==Role::Tempest) byte=39;
            }
            raw(&byte,1);
            if constexpr(read && std::is_same_v<U,Role>) {
                if(byte==29) byte=std::uint8_t(Role::Custom);
                else if(byte==35) byte=std::uint8_t(Role::Grenadier);
                else if(byte==36) byte=std::uint8_t(Role::Listener);
                else if(byte==37) byte=std::uint8_t(Role::Resonator);
                else if(byte==38) byte=std::uint8_t(Role::Crucible);
                else if(byte==39) byte=std::uint8_t(Role::Tempest);
            }
            if constexpr(std::is_same_v<U,bool>) require(byte<=1);
            if constexpr(read) v=static_cast<U>(byte);
        } else if constexpr(std::is_arithmetic_v<U>) {
            static_assert(sizeof(U)==4 && std::endian::native==std::endian::little);
            auto copy=v;
            raw(&copy,4);
            if constexpr(std::is_same_v<U,float>) require(std::isfinite(copy) && std::abs(copy)<1.e8f);
            if constexpr(std::is_same_v<U,int>) require(copy>=-1000000000 && copy<1200000000);
            if constexpr(read) v=copy;
        } else for(auto& child:v) field(child);
    }
    template<class... Ts> void operator()(Ts&... fields) { (field(fields),...); }

    unsigned count(std::size_t size,std::size_t limit) {
        if constexpr(!read) require(size<=limit);
        auto n=unsigned(size);
        field(n);
        require(n<=limit);
        return n;
    }
    template<class T,class F> void list(T& values,std::size_t limit,F callback) {
        auto n=count(values.size(),limit);
        if constexpr(read) {
            allocation+=std::size_t(n)*sizeof(typename T::value_type);
            require(n<=input.size() && allocation<=archive::maxBytes*3);
            values.resize(n);
        }
        for(auto& value:values) callback(value);
    }

    // Most vision cells stay unexplored for a long time. Pack adjacent runs
    // without re-sampling the visibility timers, including enemy fog history.
    template<class T> void runs(T& values,std::size_t expected) {
        if constexpr(read) values.resize(expected);
        require(values.size()==expected);
        for(std::size_t i=0;i<expected;) {
            unsigned n=1;
            if constexpr(!read)
                while(i+n<expected && values[i+n]==values[i]) ++n;
            auto item=values[i];
            (*this)(n,item);
            require(n && n<=expected-i);
            if constexpr(read) std::fill_n(values.begin()+i,n,item);
            i+=n;
        }
    }

    template<class... Legacy>
    std::uint32_t seal(std::uint32_t tag,Legacy... older) {
        unsigned id=tag;
        field(id);
        require(id==tag || ((id==older) || ...));
        if constexpr(read) {
            std::uint32_t sum{};
            field(sum);
            require(sum==checksum(input));
        } else {
            std::uint32_t sum=0;
            field(sum);
        }
        return id;
    }
    Bytes finish() {
        const auto sum=checksum(View(data).subspan(8));
        std::memcpy(data.data()+4,&sum,4);
        return std::move(data);
    }
};
using Writer=Codec<false>;
using Reader=Codec<true>;

// A snapshot is independent of every previous one. The short backwards
// references keep static geometry, repeated fog timestamps and idle unit
// fields cheap on the wire and in recordings. All distances are in bytes.
constexpr unsigned packedTag=0x315A4354; // TCZ1
Bytes pack(Bytes source) {
    std::vector<unsigned> dictionary(16384);
    Bytes out(12);
    out.reserve(source.size()/2);
    auto count=unsigned(source.size());
    std::memcpy(out.data(),&packedTag,4);
    std::memcpy(out.data()+4,&count,4);
    std::size_t start=0;
    auto literal=[&](std::size_t end){
        while(start<end) {
            const auto n=std::min<std::size_t>(128,end-start);
            out.push_back(std::uint8_t(n-1));
            out.insert(out.end(),source.data()+start,source.data()+start+n);
            start+=n;
        }
    };
    for(std::size_t i=0;i+4<=source.size();) {
        unsigned word{};
        std::memcpy(&word,source.data()+i,4);
        auto& slot=dictionary[(word*2654435761u)>>18];
        const auto previous=slot;
        slot=unsigned(i);
        const auto distance=i-previous;
        if(!distance || distance>65535 || std::memcmp(source.data()+i,source.data()+previous,4)!=0) {
            ++i;
            continue;
        }
        literal(i);
        const auto limit=std::min<std::size_t>(131,source.size()-i);
        std::size_t n=4;
        while(n<limit && source[i+n]==source[previous+n]) ++n;
        out.push_back(std::uint8_t(128+n-4));
        out.push_back(std::uint8_t(distance));
        out.push_back(std::uint8_t(distance>>8));
        start=i+=n;
    }
    literal(source.size());
    if(out.size()<source.size()) {
        const auto sum=checksum(View(out).subspan(12));
        std::memcpy(out.data()+8,&sum,4);
        return out;
    }
    return source;
}
View unpack(View data,Bytes& buffer) {
    Reader reader(data);
    unsigned tag{},size{};
    reader(tag,size);
    if(tag>=snapshotTag && tag<=reportTag && (tag&0xffffff)==(snapshotTag&0xffffff)) return data;
    require(tag==packedTag && size<=archive::maxBytes && size<=data.size()*44);
    unsigned sum{};
    reader(sum);
    require(checksum(reader.input)==sum);
    buffer.resize(size);
    for(std::size_t i=0;i<size;) {
        std::uint8_t token{};
        reader(token);
        if(token<128) {
            const auto n=std::size_t(token)+1;
            require(n<=size-i);
            reader.raw(buffer.data()+i,n);
            i+=n;
        } else {
            const auto n=std::size_t(token)-128+4;
            std::uint8_t lo{},hi{};
            reader(lo,hi);
            const auto distance=unsigned(lo)+256u*hi;
            require(distance && distance<=i && n<=size-i);
            for(std::size_t j=0;j<n;++j) buffer[i+j]=buffer[i+j-distance];
            i+=n;
        }
    }
    require(reader.input.empty());
    return buffer;
}

void checkPoint(Vec3 pos) {
    require(std::abs(pos.x)<=1600 && std::abs(pos.z)<=1600 && std::abs(pos.y)<=1000);
}
void roleCheck(Role r,Design design) {
    require(r<=Role::Custom);
    if(r==Role::Custom) require(!design.platform && !design.harvester);
    if(r==Role::Harvester) require(!design.platform);
}
template<class IO,class U>
void unitFields(IO& io,U& u, unsigned depth,unsigned version) {
    require(depth<=2);
    auto& k=u.kit;
    io(u.id,u.team,u.role,k.drive,k.left,k.right,k.secondary,u.design,u.pos,u.velocity,
       u.yaw,u.baseYaw,u.pitch,u.elevation,u.phase,u.hp,u.maxHp,u.recoil,u.recoilRight,
       u.heavyRecoil,u.hurt,u.speed,u.range,u.target);
    roleCheck(u.role,u.design);
    require(unsigned(k.drive)<3 && unsigned(k.left)<2 && unsigned(k.right)<2 && unsigned(k.secondary)<2);
    require(u.speed>=0 && u.speed<500 && u.range>=0 && u.range<2000 && u.maxHp>0);
    checkPoint(u.pos);
    io.list(u.path,65536,[&](auto& p){io(p);checkPoint(p);});
    io(u.attackMove,u.focus,u.lane,u.nextPath,u.nextScan,u.ready,u.incoming,u.lastKillTick,
       u.cargo,u.field,u.repairId,u.retry,u.extraction,u.leavingBay,u.waypoint,u.stalledAt,
       u.detours,u.detourUntil,u.squeezeUntil,u.returning,u.gathering,u.manualTravel,
       u.servicing,u.capturing,u.triage,u.serviceProgress,u.serviceTicks,u.dock,u.planName,
       u.richCargo,u.partialCredit,u.bombs,u.rearmTicks,u.returnTarget,u.lastContact,
       u.crossing,u.recall,u.refitPad,u.refitTicks,u.refitPaid,u.refitSequence,u.refitProgress,
       u.refitDesign,u.refitName,u.repairPad,u.repairSequence,u.rescueDeclinedAt,u.padExit,
       u.onPad,u.leavingPad,u.rescueTarget,u.retiring);
    require(u.crossing>=-1 && u.crossing<citySiteCount && u.lane>=-8 && u.lane<drillCount);
    io.list(u.passengers,u.role==Role::Carrier?1:transportCapacity(u.role),
            [&](auto& p){unitFields(io,p,depth+1,version);});
    io(u.boarding,u.boardingBlockedUntil,u.revealedUntil,u.sonarContacts,u.deployment,u.deploying,
       u.damageDealt,u.stars,u.stance);
    require(unsigned(u.stars)<=3 && u.stance<=Stance::Hold);
    io.list(u.orders,fieldOrderLimit,[&](auto& o){io(o.point,o.target,o.engage);checkPoint(o.point);});
    io(u.patrolStart,u.patrolEnd,u.post,u.patrolling,u.pursuing);
    if(version>=specialistTag) {
        io(u.stunnedUntil);
        require(u.stunnedUntil>=0 && (!humanInfantry(u.role) || !u.stunnedUntil));
    }
    checkPoint(u.patrolStart);checkPoint(u.patrolEnd);checkPoint(u.post);
}

template<class IO,class T>
void siteFields(IO& io,T& s,std::uint32_t version) {
    io(s.id,s.team,s.type,s.pos,s.hp,s.maxHp,s.progress,s.yaw,s.recoil);
    require(s.type<Structure::Count && s.maxHp>0 && s.progress>=0 && s.progress<=1);
    checkPoint(s.pos);
    io.list(s.queue,orderLimit*6,[&](auto& j){
        io(j.role,j.design,j.progress,j.planName,j.sequence);
        roleCheck(j.role,j.design);
        require(producer(j.role)==s.type && j.progress>=0 && j.progress<=1);
        if(version>=paymentTag) io(j.paid);
        else if constexpr(IO::reading) {
            // Both Flanker prices shipped with TCS6, which recorded neither
            // the price nor the build. Never refund more than the lower price.
            j.paid=j.role==Role::Flanker ? 90 : orderType(j.role,j.design).cost;
        }
        require(j.paid>0 && j.paid<=10000);
    });
    io(s.incoming,s.pitch,s.reload,s.target,s.nextScan,s.repairing,s.disabled,s.harvesterPending,
       s.rally,s.rallySet,s.rallyBlocked,s.builder,s.completedAt);
    checkPoint(s.rally);
}
} // namespace

struct Snapshot {
    template<class IO,class B,class Map>
    static void state(IO& io,B& b,Map& map) {
        auto& s=b.settings;
        // Legacy snapshots replay with no wildlife, exactly as recorded.
        const auto version=io.seal(reportTag,specialistTag,sonicTag,paymentTag,wildlifeTag,terrainTag,objectsTag,weatherTag,placementTag,snapshotTag);
        if(version>=weatherTag) io(s.weatherMode);
        if(version!=snapshotTag) {
            io(s.compact,s.positions);
            if constexpr(IO::reading) map.compact=s.compact;
        }
        require(s.compact==map.compact);
        io(map.arena,map.name,map.starts,map.drills,map.ore,map.rich);
        for(std::size_t i=0;i<map.altered.size();i++) {
            bool altered=map.altered[i];
            io(altered);
            if constexpr(IO::reading) map.altered[i]=altered;
        }
        if(version>=objectsTag)
            io.list(map.pieces,maxMapPieces,[&](auto& p){io(p.pad,p.unit,p.kind,p.pos);});
        if constexpr(IO::reading) for(auto& p:map.pieces) upgradeBunker(p);
        if(version>=terrainTag)
            io.list(map.terrain,maxTerrainStamps,[&](auto& stamp){io(stamp.tool,stamp.x,stamp.z);});
        require(map.valid());
        // Check the embedded layout on every checkpoint and replay frame,
        // even for a file copied into the demo profile from a full game.
        if constexpr(demoEdition) require(map==stockMap(map.arena,map.compact));
        if constexpr(IO::reading) b.landform=map.landform();
        io(b.arena,b.ticks,s.players,s.alliance,s.colors,s.difficulty,s.tactic,s.victory,s.doctrine,s.night);
        io(s.mission);
        // Keep the wire values of earlier saves, but retire HQ-only skirmishes.
        if constexpr(IO::reading) {
            if(!s.mission && s.victory==VictoryRule::Headquarters) s.victory=VictoryRule::AllBases;
        }
        require(unsigned(s.mission)<=trainingMission);
        if constexpr(demoEdition) require(!s.mission || s.mission==trainingMission);
        require(b.arena==map.arena && s.valid() && b.ticks>=0 && b.ticks<500000000);
        for(int i=0;i<maxPlayers;++i)
            require(s.difficulty[i]<Difficulty::Count && s.tactic[i]<Tactic::Count &&
                    s.doctrine[i]<=Doctrine::Caravan && unsigned(s.colors[i])<maxPlayers &&
                    unsigned(s.alliance[i])<maxPlayers);
        auto& w=b.weather;
        io(b.night,b.time,w.wind,w.drift,w.clouds,w.sun,w.snow,w.water,w.snowfall,w.rain);
        io(b.missionProgress);
        if(s.mission==trainingMission) require(unsigned(b.missionProgress)<=10);
        io(b.defeated,b.bases,b.credits,b.baseHitAt,b.autoplay,b.winner,
           b.productionCycle,b.nextRaid,b.nextId,b.nextOrder,b.reserveCarriers,b.fundedPads,b.replacementAt);
        require(b.winner>=-1 && b.winner<s.players && b.nextId>=1 && b.nextId<100000000 &&
                b.nextOrder>0 && b.nextOrder<1000000000);
        auto owner=[&](int i){require(i>=-1 && i<s.players);};
        auto scores=[&](auto& score) {
            io(score.built,score.kills,score.lost,score.income);
            if(version>=reportTag) {
                io(score.harvested,score.spent);
                require(score.harvested>=0 && score.spent>=0 && score.spent<1000000000);
            }
        };
        for(auto& score:b.stats) scores(score);
        if(version>=reportTag) {
            io(b.sampleInterval);
            require(b.sampleInterval>=reportInterval && b.sampleInterval<=500000000);
            int last=-1;
            io.list(b.history,reportLimit,[&](auto& point) {
                io(point.tick);
                require(point.tick>last && point.tick<=b.ticks);
                last=point.tick;
                for(int p=0;p<s.players;++p) {
                    auto& row=point.byColor[s.colors[p]];
                    scores(row.totals);
                    io(row.credits,row.units);
                    require(row.credits>=0 && row.units>=0);
                }
            });
        }
        for(auto& f:b.works) {io(f.pos,f.claimant,f.heldTicks,f.active);owner(f.claimant);checkPoint(f.pos);}
        for(auto& r:b.relays) {
            io(r.pos,r.owner,r.progress,r.capturing,r.contested);
            owner(r.owner);owner(r.capturing);checkPoint(r.pos);
        }
        for(auto& site:b.city) {
            io(site.hp,site.maxHp,site.progress,site.incoming,site.worker,site.owner,
               site.capturing,site.lastThreat,site.bridge,site.open,site.depot,site.contested,site.knownStage);
            owner(site.owner);owner(site.capturing);
            require(site.knownStage<=3);
        }
        if constexpr(IO::reading) {
            for(const auto& prop:titan::streetPlan(b.ground())) b.street.push_back({prop});
        }
        for(auto& site:b.street) {
            io(site.hp,site.incoming,site.knownGone);
            if constexpr(IO::reading) if(site.prop.omitted) {
                // Older snapshots could have live props under painted water.
                site.hp=site.incoming=0;
                site.knownGone=true;
            }
        }
        if(version>=wildlifeTag) {
            io(s.wildlifeSeed);
            io.list(b.wildlife,wildlifeLimit,[&](auto& a){
                io(a.kind,a.pos,a.home,a.hp,a.incoming,a.yaw,a.heading,a.speed,a.stride,
                   a.threat,a.decision,a.biteReady,a.deathTick);
                checkPoint(a.pos); checkPoint(a.home);
                require(a.kind<AnimalKind::Count && a.hp>=0 && a.hp<=a.stats().hp && a.incoming>=0);
                require(a.speed>=0 && a.speed<=a.stats().speed && std::abs(a.yaw)<=4 &&
                        std::abs(a.heading)<=7 && std::abs(a.stride)<=4 && a.threat>=-1);
                require(a.hp>0?a.deathTick==-1:a.deathTick>=0 && a.deathTick<=b.ticks);
            });
        }
        io.list(b.fields,65536,[&](auto& m){
            io(m.pos,m.amount,m.initial,m.deposit,m.rich);
            require(m.initial>0 && m.amount>=0 && m.amount<=m.initial);
            checkPoint(m.pos);
        });
        io.list(b.mines,65536,[&](auto& m){
            io(m.pos,m.team,m.source,m.armedAt,m.power);
            require(unsigned(m.team)<unsigned(s.players));checkPoint(m.pos);
        });
        io.list(b.buildings,15000,[&](auto& site){siteFields(io,site,version);});
        io.list(b.units,32768,[&](auto& u){unitFields(io,u,0,version);});
        auto crew=[&](auto& members){
            io.list(members,64,[&](auto& u){unitFields(io,u,0,version);});
        };
        auto groups=io.count(b.garrisons.size(),15000);
        if constexpr(IO::reading) {
            for(unsigned i=0;i<groups;++i) {
                int id{};io(id);
                auto [it,inserted]=b.garrisons.try_emplace(id);
                require(inserted);
                crew(it->second);
            }
        } else for(auto& [id,members]:b.garrisons) {io(id);crew(members);}
        auto fx=[&](auto& e){
            // In TCS1..5 effect records, 20 means no structure. New sites
            // use subsequent byte values. Keep the old wreck sentinel stable.
            constexpr int noSite=20;
            auto site=static_cast<unsigned char>(e.structure==Structure::Count?noSite:
                int(e.structure)+(int(e.structure)>=noSite));
            io(e.kind,e.from,e.to,e.team,e.age,e.duration,e.role,site,e.design,
               e.yaw,e.baseYaw,e.phase,e.extent,e.arc,e.shooter,e.shotPower);
            if constexpr(IO::reading)
                e.structure=site==noSite?Structure::Count:Structure(site-(site>noSite));
            if(e.kind==Fx::Sonic) {
                require(version>=sonicTag && e.role==Role::Resonator && e.duration>sonicCharge);
                io(e.sonicHits,e.sonicSite);
            }
            if(e.kind==Fx::Slag) require(version>=specialistTag && e.role==Role::Crucible && e.duration==slagLifetime);
            if(e.kind==Fx::Arc) require(version>=specialistTag && e.role==Role::Tempest);
            require(e.kind<=Fx::Slag && e.role<=Role::Custom && e.structure<=Structure::Count &&
                    e.duration>0 && e.duration<600 && e.age>=0);
            owner(e.team);
            checkPoint(e.from);checkPoint(e.to);
        };
        io.list(b.effects,65536,fx);
        // Older saves can contain a designator pulse in the middle of its fade.
        if constexpr(IO::reading) std::erase_if(b.effects,[](const Effect& e) {
            return e.kind==Fx::Laser && e.role==Role::Custom && e.design.roof==3;
        });
        io.list(b.remains,remainsBudget,fx);
        io.list(b.scars,scarBudget,[&](auto& mark){io(mark.pos,mark.halfX,mark.halfZ,mark.foundation);checkPoint(mark.pos);});
        const auto scar=io.count(b.nextScar,scarBudget-1);
        if constexpr(IO::reading) b.nextScar=scar;
        io.list(b.damageClaims,65536,[&](auto& h){io(h.source,h.team,h.target,h.damage);owner(h.team);});
        constexpr int cells=Battle::sightSide*Battle::sightSide;
        io.runs(b.sight,cells);
        io.runs(b.interference,cells);
        io.runs(b.lastSeen,cells*s.players);
        io.runs(b.knownOre,b.fields.size());
        // Both versions have an optional byte for an offline guest. The
        // original two-human version wrote true, which means seat one.
        if constexpr(IO::reading) {
            b.startSites=map.starts;
            if(!io.input.empty()) {
                io(b.guestLayout);
                require(b.guestLayout>0 && b.guestLayout<s.players && !s.mission);
            }
        } else if(b.guestLayout) {
            require(b.guestLayout<s.players && !s.mission);
            io(b.guestLayout);
        }
    }

    static void restore(Battle& b,const SectorMap& map) {
        const int players=b.settings.players;
        std::unordered_set<int> ids;
        auto idCheck=[&](int id,int team) {
            require(id>0 && id<b.nextId && team>=0 && team<players && ids.insert(id).second);
        };
        auto target=[&](int id) {
            require(id>=-1 && (id<cityTargetBase || id<streetTargetBase+int(b.street.size()) || b.animal(id)));
        };
        // Both lookup tables must be ordered before resolving any shelter IDs.
        // Passengers and garrison crews keep boarding order instead.
        int lastBuilding=0;
        for(auto& site:b.buildings) {
            require(site.id>lastBuilding && site.hp>0 && site.hp<=site.maxHp);
            lastBuilding=site.id;
            idCheck(site.id,site.team);
            require(site.builder>=-1 && site.builder<players);
            target(site.target);
        }
        auto checkUnit=[&](const Unit& u,auto&& self)->void {
            idCheck(u.id,u.team);
            require(u.hp>0 && u.hp<=u.maxHp);
            require(u.field>=-1 && u.field<int(b.fields.size()) && u.cargo>=0 &&
                    u.cargo<=cargoCapacity && u.richCargo>=0 && u.richCargo<=u.cargo);
            target(u.target);target(u.focus);target(u.repairId);
            for(auto& o:u.orders) target(o.target);
            for(auto& p:u.passengers) {
                require((u.role==Role::Carrier? !infantry(p.role) : infantry(p.role)) && p.team==u.team);
                self(p,self);
            }
        };
        int lastUnit=0;
        for(auto& u:b.units) {
            require(u.id>lastUnit);
            lastUnit=u.id;
            checkUnit(u,checkUnit);
        }
        for(auto& [id,crew]:b.garrisons) {
            const int owner=b.shelterOwner(id);
            const auto* site=b.building(id);
            const int limit=site && site->type==Structure::Bunker?10:
                            site && site->type==Structure::FieldBunker?6:b.seats(id);
            require(owner>=0 && !crew.empty() && int(crew.size())<=limit && b.seats(id)>0);
            for(auto& u:crew) {
                require(infantry(u.role) && u.team==owner);
                checkUnit(u,checkUnit);
            }
        }
        const auto& plots=titan::coverFor(b.ground());
        for(std::size_t i=0;i<plots.size();++i) {
            const auto kind=plots[i].kind;
            const bool bridge=kind==titan::CoverKind::NorthApproach || kind==titan::CoverKind::SouthApproach;
            auto& site=b.city[i];
            const auto expected=map.depot(int(i));
            // Old snapshots stored a one-byte service flag. The second
            // workshop is now the hospital, and quays were immutable props.
            if(expected==Hospital && site.depot==Garage) site.depot=Hospital;
            if(expected==DryDock && !site.depot && site.hp==0 && site.maxHp==0 && site.owner<0) {
                site.depot=DryDock;
                site.hp=site.maxHp=depotHealth;
            }
            require(site.bridge==bridge && site.depot==expected);
            require(site.hp>=0 && site.hp<=site.maxHp);
        }
        for(int p=0;p<players;++p) {
            require(unsigned(b.credits[p])<=1000000000u && unsigned(b.productionCycle[p])<1000000000u &&
                    unsigned(b.reserveCarriers[p])<1000000u && unsigned(b.fundedPads[p])<1000000u);
            checkPoint(b.bases[p]);
        }
        for(auto mask:b.sight) require((mask>>players)==0);
        for(auto tick:b.lastSeen) require(tick>=-1 && tick<=b.ticks);
        b.cells.resize(Battle::bins*Battle::bins);
        // Paid jobs from earlier rosters must not block a line forever.
        for(auto& site:b.buildings) {
            const auto side=b.settings.doctrine[site.team];
            std::erase_if(site.queue,[&](const Job& job) {
                const auto part=partFaction(job.design);
                const bool blueprint=job.role==Role::Helicopter && job.design.platform==2 && !job.planName.empty();
                if((availableTo(side,job.role) || blueprint) && (part<0 || part==int(side))) return false;
                auto& funds=b.credits[site.team];
                funds=std::min(1000000000,funds+job.paid);
                return true;
            });
        }
        b.refresh();
        b.buildGraph();
        // Pre-five-seat saves can contain larger squads. Return the last
        // arrivals to passable ground without applying collapse damage.
        std::vector<Vec3> taken;
        for(auto& site:b.buildings) {
            if(!bunker(site.type) || b.occupants(site.id)<=5) continue;
            if(taken.empty()) for(const auto& u:b.units) if(mobility(u)!=Mobility::Air) taken.push_back(u.pos);
            auto& squad=b.garrisons.at(site.id);
            while(squad.size()>5) {
                auto& u=b.units.emplace_back(std::move(squad.back()));
                squad.pop_back();
                u.pos=u.waypoint=b.slot(site.pos,taken);
                taken.push_back(u.pos);
                u.target=u.focus=-1;
                u.nextScan=u.stalledAt=b.ticks;
            }
        }
        if(!taken.empty()) std::sort(b.units.begin(),b.units.end(),[](const auto& a,const auto& z){return a.id<z.id;});
    }
};

archive::Bytes archive::encode(const Battle& battle,const SectorMap& map) {
    try {
        Writer io;
        io.data.reserve(65536);
        Snapshot::state(io,battle,map);
        return pack(io.finish());
    } catch(const std::exception&) { return {}; }
}
bool archive::decode(View data,Battle& out,SectorMap& map) {
    if(data.size()>maxBytes) return false;
    try {
        Bytes buffer;
        Reader io(unpack(data,buffer));
        Battle battle;
        SectorMap sector;
        Snapshot::state(io,battle,sector);
        require(io.input.empty());
        Snapshot::restore(battle,sector);
        out=std::move(battle);
        map=std::move(sector);
        return true;
    } catch(const std::exception&) { return false; }
}

namespace {
fs::path location(const Client& c,bool film,bool automatic=false) {
    const auto profile=c.profile.file.empty()?Profile::defaultPath():c.profile.file;
    require(!profile.empty());
    return profile.parent_path()/(film?"replays":automatic?"autosaves":"saves");
}

// Keep TCG1 files portable and names independent of OS path rules. Text
// entered by the player is UTF-8 encoded as hex in an optional suffix.
std::string suffix(std::string_view name) {
    if(name.empty()) return {};
    require(name.size()<=88 && Hud::supports(name));
    constexpr char digits[]="0123456789abcdef";
    std::string result="-n";
    for(unsigned char b:name) {
        result+=digits[b>>4];
        result+=digits[b&15];
    }
    return result;
}
std::string saveLabel(const fs::path& file) {
    const auto stem=file.stem().u8string();
    auto i=stem.rfind(u8"-n");
    if(i==stem.npos || stem.size()-i>178 || (stem.size()-i)%2) return {};
    auto digit=[](char8_t b) {return b>='0' && b<='9'?b-'0':b>='a' && b<='f'?b-'a'+10:-1;};
    std::string result;
    for(i+=2;i<stem.size();i+=2) {
        const int hi=digit(stem[i]),lo=digit(stem[i+1]);
        if(hi<0 || lo<0 || hi*16+lo<32) return {};
        result+=char(hi*16+lo);
    }
    return Hud::supports(result)?result:std::string{};
}
void writeAtomic(const fs::path& file,View data) {
    auto part=file;
    part+="."+std::to_string(processId())+".part";
    require(!fs::exists(fs::symlink_status(part)));
    std::ofstream out(part,std::ios::binary);
    require(bool(out));
    try {
        out.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));
        out.close();
        require(bool(out));
        fs::rename(part,file);
    } catch(...) {
        if(out.is_open()) out.close();
        std::error_code ignored;
        fs::remove(part,ignored);
        throw;
    }
}
fs::path persist(const Client& c,View data,bool film,std::string_view name={}) {
    const auto dir=location(c,film);
    fs::create_directories(dir);
    const auto now=std::chrono::system_clock::now().time_since_epoch();
    auto stem=std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
    stem+="-"+std::to_string(processId());
    const auto ending=suffix(name)+(film?".tcreplay":".tcsave");
    for(unsigned i=0;i<1000;++i) {
        auto file=dir/(stem+"-"+std::to_string(i)+ending);
        if(fs::exists(fs::symlink_status(file))) continue;
        writeAtomic(file,data);
        return file;
    }
    throw std::runtime_error("No free archive name");
}
std::vector<archive::Entry> collect(const Client& c,bool film) {
    std::vector<archive::Entry> files;
    for(bool automatic:{false,true}) {
        if(automatic && film) break;
        const auto dir=location(c,film,automatic);
        if(!fs::exists(dir)) continue;
        for(const auto& item:fs::directory_iterator(dir)) {
            if(item.path().extension()!=(film?".tcreplay":".tcsave")) continue;
            std::error_code ec;
            if(!fs::is_regular_file(item.symlink_status(ec))) continue;
            auto modified=item.last_write_time(ec);
            if(ec) continue;
            auto& e=files.emplace_back();
            e.file=item.path();
            e.modified=modified;
            e.automatic=automatic;
        }
    }
    std::sort(files.begin(),files.end(),[](const auto& a,const auto& b) {
        if(a.modified!=b.modified) return a.modified>b.modified;
        return a.file>b.file;
    });
    return files;
}
Bytes readFile(const fs::path& file,bool film) {
    require(fs::is_regular_file(fs::symlink_status(file)));
    std::ifstream in(file,std::ios::binary|std::ios::ate);
    const std::streamoff n=in.tellg();
    require(n>0 && std::uint64_t(n)<=(film?maxFilm:archive::maxBytes));
    Bytes data(static_cast<std::size_t>(n));
    in.seekg(0);
    require(bool(in.read(reinterpret_cast<char*>(data.data()),n)));
    return data;
}
Bytes readArchive(Client& c,bool film,bool previous) {
    auto& cursor=film?c.archive.playback:c.archive.checkpoint;
    const auto files=collect(c,film);
    require(!files.empty());
    auto it=std::find_if(files.begin(),files.end(),[&](const auto& f){return f.file==cursor;});
    if(!previous || it==files.end() || ++it==files.end()) it=files.begin();
    cursor=it->file;
    return readFile(cursor,film);
}

struct ViewState {
    Vec3 focus;
    int turn{},selectedBuilding=-1;
    Tab tab{};
    Formation formation{};
    std::vector<int> selected;
    std::array<std::vector<int>,10> groups;
    template<class IO> void serialize(IO& io) {
        io(focus,turn,selectedBuilding,tab,formation);
        checkPoint(focus);
        require(unsigned(turn)<4 && tab<Tab::Count && formation<=Formation::Wedge);
        auto squad=[&](auto& members){
            io.list(members,32768,[&](auto& id){io(id);require(id>=0 && id<cityTargetBase);});
        };
        squad(selected);
        for(auto& members:groups) squad(members);
    }
};
Bytes checkpoint(const Client& c) {
    auto bytes=archive::encode(c.battle,c.charts.active);
    require(!bytes.empty());
    Writer w;
    w.seal(checkpointTag);
    ViewState state{c.camera.focus,c.camera.turn,c.selectedBuilding,c.tab,c.formationMode,c.selected,c.groups};
    state.serialize(w);
    w.raw(bytes.data(),bytes.size());
    return w.finish();
}

void readCheckpoint(View bytes,ViewState& state,Battle& game,SectorMap& chart) {
    Reader reader(bytes);
    reader.seal(checkpointTag);
    state.serialize(reader);
    require(archive::decode(reader.input,game,chart));
}
// Decode everything first. A failed open cannot mutate the live match or graphics state.
void apply(Client& c,View bytes,bool refreshWorld,const fs::path* returnMapFile=nullptr,int tick=-1) {
    ViewState state;
    Battle game;
    SectorMap chart;
    readCheckpoint(bytes,state,game,chart);
    require(tick<0 || game.ticks==tick);
    if(refreshWorld) {
        auto& charts=c.charts;
        charts.chosenFile.clear();
        if(returnMapFile) charts.chosenFile=*returnMapFile;
        else if(chart!=stockMap(chart.arena,chart.compact)) {
            // Recover only an exact local match. The embedded map stays authoritative.
            charts.choice=chart;
            charts.scan();
            if(charts.choice!=chart) charts.chosenFile.clear();
        }
        c.reset(game.arena,false,game.settings,&chart);
        c.staging=false;
        c.camera.turn=state.turn;
        c.camera.center(state.focus);
    } else {
        require(chart==c.charts.active && game.ticks==c.battle.ticks);
    }
    c.battle=std::move(game);
    c.selected=std::move(state.selected);
    c.groups=std::move(state.groups);
    c.tab=state.tab;
    c.selectedBuilding=state.selectedBuilding;
    c.formationMode=state.formation;
}
void appendWord(Bytes& data,unsigned value) {
    const auto before=data.size();
    data.resize(before+4);
    std::memcpy(data.data()+before,&value,4);
}
void appendFrame(Client& c) {
    auto& a=c.archive;
    const auto tick=c.battle.ticks;
    auto bytes=checkpoint(c);
    // Several commands in one tick describe a single authoritative boundary.
    const std::size_t offset=tick==a.lastFrame ? a.lastOffset : a.film.size();
    require(offset+bytes.size()+8<=maxFilm);
    a.lastOffset=offset;
    a.film.resize(offset);
    appendWord(a.film,unsigned(tick));
    appendWord(a.film,unsigned(bytes.size()));
    a.film.insert(a.film.end(),bytes.begin(),bytes.end());
    a.lastFrame=tick;
    a.dirty=false;
}
void readFrame(Client& c,bool first) {
    auto& a=c.archive;
    Reader r(View(a.film).subspan(a.cursor));
    if(first) {
        unsigned tag{};
        r(tag);
        require(tag==filmTag);
    }
    unsigned tick{},length{};
    r(tick,length);
    require(length<=archive::maxBytes && length<=r.input.size() && tick<=500000000u);
    auto block=r.input.first(length);
    r.input=r.input.subspan(length);
    a.cursor=a.film.size()-r.input.size();
    if(!r.input.empty()) {
        r(a.nextFrame);
        require(a.nextFrame>int(tick) && a.nextFrame<=int(tick)+tickRate*2);
    } else a.nextFrame=-1;
    apply(c,block,first,nullptr,int(tick));
}
void startFilm(Client& c,Bytes film) {
    if(c.archive.recording) c.recordFrame(true);
    auto& a=c.archive;
    a.returnHome=c.mainBackground;
    a.resumeMatch=c.canContinue;
    a.returnPause=c.panel==Panel::Pause;
    a.returnStaging=c.staging;
    a.returnMapFile=c.charts.activeFile;
    a.returnResult=c.panel==Panel::Result;
    a.restore=(!c.mainBackground || c.canContinue)?checkpoint(c):Bytes{};
    a.film=std::move(film);
    a.cursor=0;
    a.playing=true;
    a.speed=1;
    a.ended=a.paused=false;
    readFrame(c,true);
}

} // namespace

void Client::recordFrame(bool finish) {
    if(!archive.recording) return;
    if(!finish && !archive.dirty && battle.ticks-archive.lastFrame<tickRate*2) return;
    try {
        appendFrame(*this);
        if(!finish) return;
        persist(*this,archive.film,true);
        commandMessage("Replay saved");
    } catch(const std::exception&) {
        commandMessage("Save failed",true);
    }
    archive.recording=false;
    Bytes{}.swap(archive.film);
}

void Client::endPlayback(bool failed) {
    if(!archive.playing) return;
    archive.playing=archive.paused=archive.stepping=archive.ended=false;
    Bytes{}.swap(archive.film);
    if(!archive.restore.empty()) apply(*this,archive.restore,true,&archive.returnMapFile);
    archive.returnMapFile.clear();
    Bytes{}.swap(archive.restore);
    if(archive.returnHome) goHome(archive.resumeMatch);
    else if(archive.returnPause) panel=Panel::Pause;
    else if(archive.returnResult) panel=Panel::Result;
    staging=archive.returnStaging;
    commandMessage(failed?"Replay unavailable":"Replay ended",failed);
}

void Client::playFrame() {
    if(archive.paused || archive.ended) return;
    try {
        for(int i=0;i<archive.speed;++i) {
            if(archive.nextFrame<0) {archive.ended=true;break;}
            require(battle.winner<0);
            archive.stepping=true;
            tick();
            archive.stepping=false;
            panel=Panel::None;
            if(battle.ticks==archive.nextFrame) readFrame(*this,false);
            if(archive.nextFrame<0) {archive.ended=true;break;}
        }
    } catch(const std::exception&) { endPlayback(true); }
}

bool Client::archiveKey(int k,bool shift) {
    if(networked) return false;
    auto& a=archive;
    if(a.playing) {
        if(k==VK_ESCAPE || k==VK_F11) endPlayback();
        else if(k==VK_SPACE) a.paused=!a.paused;
        else if(k=='1' || k=='2' || k=='4') a.speed=k-'0';
        else if(k=='Q' || k=='E') camera.turn=(camera.turn+(k=='Q'?3:1))%4;
        else if(k=='M' || k==VK_F3) return false;
        return true;
    }
    if(k!=VK_F7 && k!=VK_F8 && k!=VK_F9 && k!=VK_F11) return false;
    if(panel!=Panel::None && panel!=Panel::Main && panel!=Panel::Result && panel!=Panel::Pause)
        return false;
    const bool active=!mainBackground && battle.winner<0;
    try {
        if(k==VK_F7) {
            if(active) {
                persist(*this,checkpoint(*this),false);
                commandMessage("Battle saved");
            }
        } else if(k==VK_F8) {
            apply(*this,readArchive(*this,false,shift),true);
            commandMessage("Battle loaded");
        } else if(k==VK_F9) {
            if(a.recording) recordFrame(true);
            else if(active) {
                a.film.clear();
                a.lastFrame=-1;
                appendWord(a.film,filmTag);
                a.recording=a.dirty=true;
                recordFrame();
                if(a.recording) commandMessage("Recording replay");
            }
        } else {
            if(a.recording) recordFrame(true);
            startFilm(*this,readArchive(*this,true,shift));
        }
    } catch(const std::exception&) {
        if(a.playing) endPlayback(true);
        else commandMessage(k==VK_F8?"Load failed":k==VK_F11?"Replay unavailable":"Save failed",true);
    }
    return true;
}
#include "archive_browser.inc"
} // namespace tc
