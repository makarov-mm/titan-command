#include "battle.hpp"
#include "obstacle_grid.hpp"
#include "arena/district.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <optional>

namespace tc {
namespace {
constexpr float spacing=buildCell/3.f, limit=titan::kLimit, boatRadius=5.8f;
constexpr int side=int(2*limit/spacing+.5f)+1, nodeCount=side*side;
using obstacle_grid::bin;
using obstacle_grid::binCount;
constexpr float tau=2*titan::kPi<float>;
using Links=std::array<unsigned char,routeModes>;
// Clockwise, starting east. Opposite headings differ by four.
constexpr int strides[]={1,1+side,side,side-1,-1,-1-side,-side,1-side};
static_assert((side-1)*spacing==2*limit && spacing<unitRadius);
constexpr unsigned char bit(Mobility m) {return static_cast<unsigned char>(1<<int(m));}
float radius(Mobility m) {return m==Mobility::Water?boatRadius:unitRadius;}
int axis(float x) {return std::clamp(int((x+limit)/spacing+.5f),0,side-1);}
Vec3 cell(int i) {return {spacing*(i%side)-limit,0,spacing*(i/side)-limit};}
float distance2(Vec3 a,Vec3 b) {return titan::sq(a.x-b.x)+titan::sq(a.z-b.z);}
float distanceXZ(Vec3 a,Vec3 b) {return std::sqrt(distance2(a,b));}
Vec3 direction(float angle) {return {titan::syncmath::sin(angle),0,-titan::syncmath::cos(angle)};}
Vec3 point(titan::Ground arena,Vec3 p,Mobility mode) {
    return mode==Mobility::Air?Vec3{p.x,24,p.z}:onGround(arena,p);
}
bool inBounds(Vec3 p,float r,float extent) {
    return std::abs(p.x)<=extent-r && std::abs(p.z)<=extent-r;
}
bool surfaceOK(titan::Ground arena,Vec3 p,Mobility m) {
    if(m==Mobility::Hover || m==Mobility::Air) return true;
    const float d=waterDepth(arena,p);
    return m==Mobility::Water?d>=boatRadius:d<=bankLimit(arena.arena,m);
}

bool shorePath(titan::Ground g,Vec3 a,Vec3 b,Mobility m) {
    if(m==Mobility::Hover) return true;
    const bool wet=m==Mobility::Water;
    return titan::clearsShore(g,a,b,wet?1.f:-1.f,wet?boatRadius:-bankLimit(g.arena,m));
}

// Cache the fixed parts of a sector. Rebuilding after construction only
// needs to stamp the expanded rectangular footprints and relabel regions.
struct CoastGrid {
    std::vector<unsigned char> mask;
    std::vector<Links> edges;
    std::vector<titan::Cover> slopes;
    CoastGrid(titan::Ground arena,float extent):mask(nodeCount),edges(nodeCount) {
        for(int i=0;i<nodeCount;++i) {
            Vec3 p=cell(i);
            if(!inBounds(p,unitRadius,extent)) continue;
            const float depth=waterDepth(arena,p);
            mask[i]=bit(Mobility::Hover);
            for(auto m:{Mobility::Land,Mobility::Tracks,Mobility::Walker})
                if(depth<=bankLimit(arena.arena,m)) mask[i]|=bit(m);
            if(depth>=boatRadius && inBounds(p,boatRadius,extent)) mask[i]|=bit(Mobility::Water);
        }
        // Survey steep, unpaved faces once per terrain mesh. Each patch
        // covers two terrain triangles per axis. The mesh remains the sole
        // source of ballistic cover. Solid cliffs are distinct obstacles.
        if(hasTerrain(arena)) {
            constexpr float pitch=8.f;
            for(float z=-extent+4;z<extent;z+=pitch) for(float x=-extent+4;x<extent;x+=pitch) {
                const Vec3 p{x,0,z};
                if(groundNormal(arena,p,4.f).y>.933f) continue;
                if((arena.layer && arena.layer->road(p)) || titan::touchesRoad(arena.arena,p,{4,0,4})) continue;
                slopes.push_back(titan::block(x,z,4,4,0));
            }
        }
        // A nonempty mask implies a full ring of in-bounds indices around
        // this node. Only the four forward edges need a shoreline query.
        for(int i=0;i<nodeCount;++i) if(mask[i]) {
            const Vec3 p=cell(i);
            const bool nearBank=std::abs(waterDepth(arena,p))<=std::max(boatRadius,bankLimit(arena.arena,Mobility::Walker))+2*spacing;
            for(int d=0;d<4;++d) {
                const int j=i+strides[d];
                int common=mask[i]&mask[j];
                while(common) {
                    const int m=std::countr_zero(unsigned(common));
                    common&=common-1;
                    if(nearBank && !shorePath(arena,p,cell(j),Mobility(m))) continue;
                    edges[i][m]|=1<<d;
                    edges[j][m]|=1<<(d+4);
                }
            }
        }
    }
};

const CoastGrid& coastGrid(Arena a,int compact,const std::shared_ptr<const titan::TerrainLayer>& layer) {
    if(layer) {
        static thread_local std::weak_ptr<const titan::TerrainLayer> last;
        static thread_local std::unique_ptr<CoastGrid> overlay;
        static thread_local int extent{};
        if(last.lock()!=layer || extent!=compact) {
            overlay=std::make_unique<CoastGrid>(titan::Ground{a,layer.get()},sectorLimit(compact));
            last=layer;
            extent=compact;
        }
        return *overlay;
    }
    static thread_local std::array<std::unique_ptr<CoastGrid>,titan::arenaCount+2> grids;
    auto& grid=grids[compact?titan::arenaCount+(compact==4):int(a)];
    if(!grid) grid=std::make_unique<CoastGrid>(a,sectorLimit(compact));
    return *grid;
}

// Keep heap memory and search records across orders. Generation tags make
// the cost of a new route proportional to visited nodes, not sector area.
struct Search {
    struct Record {unsigned stamp; int cost,parent;};
    struct Entry {
        int f,h,index;
        bool operator<(const Entry& b) const {
            if(f!=b.f) return f>b.f;
            return h!=b.h?h>b.h:index>b.index;
        }
    };
    unsigned stamp{};
    std::vector<Record> records;
    std::vector<Entry> open;
    void begin() {
        stamp+=2; // The following odd value denotes a closed node.
        if(!stamp) {records.clear();stamp=2;}
        records.resize(nodeCount);
        open.clear();
    }
};
}

Mobility mobility(const Unit& u) {
    if(u.role==Role::Helicopter || u.role==Role::Rotorcraft || u.role==Role::Bomber || u.role==Role::Carrier || u.role==Role::Dropship) return Mobility::Air;
    if(u.role==Role::Gunboat || escort(u.role) || u.role==Role::LandingCraft || u.role==Role::Submarine) return Mobility::Water;
    if(!infantry(u.role)) {
        const auto drive=baseDrive(u.design.drive);
        if(drive==3) return Mobility::Hover;
        if(drive==2) return Mobility::Walker;
        if(drive==1) return Mobility::Tracks;
    }
    return Mobility::Land;
}

bool Battle::sheltered(Vec3 p) const {
    if(movementBins.empty()) return false;
    const size_t firstBuilding=obstacles.size()-buildings.size();
    const auto cliffEnd=citySiteCount+titan::cliffsFor(ground()).size();
    for(size_t id:movementBins[bin(p.z)*binCount+bin(p.x)]) {
        if(id>=firstBuilding) {
            const auto& site=buildings[id-firstBuilding];
            const auto half=spec(site.type).half;
            if(std::abs(p.x-site.pos.x)<half.x && std::abs(p.z-site.pos.z)<half.z) return true;
        } else if(id<cliffEnd) {
            const auto& box=obstacles[id];
            const auto d=p-box.center;
            if(id<citySiteCount) {
                if(coverActive(int(id)) && std::abs(d.x)<box.half.x && std::abs(d.z)<box.half.z) return true;
            } else if(std::abs(d.x)<=box.half.x && std::abs(d.z)<=box.half.z) return true;
        }
    }
    return false;
}

bool Battle::passable(Vec3 p,Mobility m) const {
    const float r=radius(m);
    if(!inBounds(p,r,sectorLimit(settings.compact))) return false;
    if(m==Mobility::Air) return true;
    if(!surfaceOK(ground(),p,m)) return false;
    if(movementBins.empty()) return true;
    for(int id:movementBins[bin(p.z)*binCount+bin(p.x)]) {
        if(id>=slopeFirst && id<slopeEnd && m==Mobility::Walker) continue;
        const auto& box=obstacles[id];
        if(std::abs(p.x-box.center.x)<=box.half.x+r &&
           std::abs(p.z-box.center.z)<=box.half.z+r) return false;
    }
    return true;
}

bool Battle::traversable(Vec3 a,Vec3 b,Mobility m) const {
    const float r=radius(m);
    const auto extent=sectorLimit(settings.compact);
    if(!inBounds(a,r,extent) || !inBounds(b,r,extent)) return false;
    if(m==Mobility::Air) return true;
    if(!surfaceOK(ground(),a,m) || !surfaceOK(ground(),b,m)) return false;

    const Vec3 delta=b-a;
    const float ax=std::abs(delta.x),az=std::abs(delta.z);
    const bool clear=obstacle_grid::clear(movementBins,a,b,[&](int id) {
        if(id>=slopeFirst && id<slopeEnd && m==Mobility::Walker) return false;
        const auto& box=obstacles[id];
        const float dx=a.x-box.center.x,dz=a.z-box.center.z;
        const float w=box.half.x+r,h=box.half.z+r;
        // Test original endpoints to keep grazing hulls consistent with passable().
        const float bx=b.x-box.center.x,bz=b.z-box.center.z;
        if((dx>w && bx>w) || (dx<-w && bx<-w) || (dz>h && bz>h) || (dz<-h && bz<-h)) return false;
        return (std::abs(bx)<=w && std::abs(bz)<=h) || (std::abs(dx)<=w && std::abs(dz)<=h) ||
               std::abs(dx*delta.z-dz*delta.x)<=w*az+h*ax;
    });
    if(!clear) return false;
    return shorePath(ground(),a,b,m);
}

void Battle::buildGraph() {
    const auto& cover=titan::coverFor(ground());
    obstacles.assign(cover.begin(),cover.end());
    rubble.clear();
    for(int i=0;i<citySiteCount;++i)
        if(city[i].maxHp>0 && !city[i].bridge && city[i].hp<=0) rubble.push_back(cover[i]);
    for(int i=0;i<citySiteCount;++i)
        obstacles[i]=titan::damagedPlot(ground(),cover[i],city[i].stage(),city[i].depot);
    const auto& cliffs=titan::cliffsFor(ground());
    obstacles.insert(obstacles.end(),cliffs.begin(),cliffs.end());
    for(const Relay& r:relays) obstacles.push_back({r.pos+Vec3{0,3,0},{2,3,2}});
    for(int i=0;i<2;++i) if(works[i].active) obstacles.push_back(worksLot(works[i],i));
    const auto& coast=coastGrid(arena,settings.compact,landform);
    // The banks of the cut never disappear. Only the two roadway spans
    // are removed from the movement graph when the crew pins the deck.
    for(const auto& ramp:cover) if(ramp.kind==titan::CoverKind::NorthApproach) {
        using namespace titan::crossing;
        const auto p=titan::crossing::center(ramp);
        for(float bankSide:{-1.f,1.f})
            obstacles.push_back(titan::block(p.x+bankSide*(reach+halfLane)*.5f,p.z,
                                             (reach-halfLane)*.5f,halfCut,0.f));
    }
    slopeFirst=int(obstacles.size());
    for(const auto& bank:coast.slopes) {
        // Keep both ends of a restored crossing and the construction
        // apron around a drill accessible to every land chassis.
        // Compact battlefields and custom starts can use different
        // aprons from the eight pads graded into the stock landscape.
        const auto yard=[&](Vec3 start) {
            return (start.x!=0 || start.z!=0) && std::abs(start.x-bank.center.x)<76 &&
                   std::abs(start.z-bank.center.z)<66;
        };
        if(std::any_of(startSites.begin(),startSites.end(),yard)) continue;
        const auto near=[&](const auto& r){return distance2(bank.center,r.pos)<36.f*36.f;};
        // Keep the apron after capture or destruction. Otherwise vehicles
        // inside the claim ring could be trapped by a newly blocked cell.
        if(std::any_of(relays.begin(),relays.end(),near) ||
           std::any_of(works.begin(),works.end(),[&](const auto& w){return w.pos.x!=0 && near(w);})) continue;
        const auto approach=[&](const auto& lot) {
            return (lot.kind==titan::CoverKind::NorthApproach || lot.kind==titan::CoverKind::SouthApproach) &&
                    std::abs(lot.center.x-bank.center.x)<36 && std::abs(lot.center.z-bank.center.z)<36;
        };
        if(std::none_of(cover.begin(),cover.end(),approach)) obstacles.push_back(bank);
    }
    slopeEnd=int(obstacles.size());
    for(const auto& b:buildings) obstacles.push_back(foundation(b));
    navigation=coast.mask;
    links=coast.edges;
    movementBins.resize(binCount*binCount);
    for(auto& bucket:movementBins) bucket.clear();
    for(int id=0;id<int(obstacles.size());++id) {
        // Keep cover indices stable for line-of-fire exclusions. Only the
        // live obstacles enter the graph and the sweep buckets.
        if(id<citySiteCount && !coverActive(id)) continue;
        const auto& box=obstacles[id];
        const float x=box.center.x,z=box.center.z;
        const float w=box.half.x+boatRadius,h=box.half.z+boatRadius;
        for(int row=bin(z-h);row<=bin(z+h);++row)
            for(int col=bin(x-w);col<=bin(x+w);++col)
                movementBins[row*binCount+col].push_back(id);

        // A blocked vertex also removes diagonal shortcuts between its
        // cardinal neighbors. All inflated footprints exceed one grid cell.
        for(int row=axis(z-h);row<=axis(z+h);++row)
        for(int col=axis(x-w);col<=axis(x+w);++col) {
            const int i=row*side+col;
            if(!navigation[i]) continue;
            const Vec3 p=cell(i);
            for(int m=0;m<routeModes;++m) {
                if(id>=slopeFirst && id<slopeEnd && m==int(Mobility::Walker)) continue;
                const float r=radius(Mobility(m));
                if(!(navigation[i]&(1<<m)) || std::abs(p.x-x)>box.half.x+r ||
                   std::abs(p.z-z)>box.half.z+r) continue;
                navigation[i]&=~(1<<m);
                links[i][m]=0;
                for(int d=0;d<8;++d) {
                    auto& opposite=links[i+strides[d]][m];
                    opposite&=~(1<<(d^4));
                    if(!(d&1)) opposite&=~((1<<((d+3)&7))|(1<<((d+5)&7)));
                }
            }
        }
    }

    // Keep collision queries current, even between consecutive builds.
    // Label only the movement modes that need a non-direct route.
    for(auto& labels:regions) labels.clear();
}

const std::vector<unsigned short>& Battle::components(int m) const {
    auto& labels=regions[m];
    if(!labels.empty()) return labels;
    labels.resize(nodeCount);
    flood.clear();
    unsigned short region=0;
    for(int i=0;i<nodeCount;++i) {
        if(!(navigation[i]&(1<<m)) || labels[i]) continue;
        labels[i]=++region;
        flood.push_back(i);
        while(!flood.empty()) {
            const int v=flood.back();
            flood.pop_back();
            for(unsigned bits=links[v][m];bits;bits&=bits-1) {
                const int n=v+strides[std::countr_zero(bits)];
                if(labels[n]) continue;
                labels[n]=region;
                flood.push_back(n);
            }
        }
    }
    return labels;
}

std::vector<Vec3> Battle::route(Vec3 from,Vec3 dest,Mobility m) const {
    dest=point(ground(),dest,m);
    if(traversable(from,dest,m)) return {dest};
    if(navigation.empty() || m==Mobility::Air || !passable(dest,m) || !passable(from,m)) return {};
    const int mode=int(m);
    const auto& labels=components(mode);
    auto anchor=[&](Vec3 p,int component,std::optional<Vec3>& turn) {
        const int x=axis(p.x),z=axis(p.z);
        int nearest=-1;
        float best=std::numeric_limits<float>::max();
        for(int ring=0;ring<=2 && nearest<0;++ring) {
            for(int row=std::max(0,z-ring);row<=std::min(side-1,z+ring);++row)
            for(int col=std::max(0,x-ring);col<=std::min(side-1,x+ring);++col) {
                const int i=row*side+col;
                if(!labels[i] || (component && labels[i]!=component)) continue;
                const float d=distance2(p,cell(i));
                if(d<best && traversable(p,cell(i),m)) {best=d;nearest=i;}
            }
        }
        if(nearest>=0) return nearest;
        // A legal alley between two buildings can be narrower than the
        // sampling interval. Try leaving it along the footprint's axes,
        // then make a short lateral step onto the first visible grid row.
        for(int ring=1;ring<=6;++ring) for(int s:{-ring,ring})
        for(int drift:{0,-1,1}) for(bool vertical:{false,true}) {
            const int row=z+(vertical?s:drift),col=x+(vertical?drift:s);
            if(row<0 || row>=side || col<0 || col>=side) continue;
            const int i=row*side+col;
            if(!labels[i] || (component && labels[i]!=component)) continue;
            const Vec3 v=cell(i);
            const Vec3 corner=vertical?Vec3{p.x,0,v.z}:Vec3{v.x,0,p.z};
            if(traversable(p,corner,m) && traversable(corner,v,m)) {turn=corner;return i;}
        }
        return -1;
    };
    std::optional<Vec3> firstTurn,lastTurn;
    const int start=anchor(from,0,firstTurn);
    if(start<0) return {};
    const int goal=anchor(dest,labels[start],lastTurn);
    if(goal<0) return {};

    // Weighted octile A*. Slightly favor closing distance to the target
    // over expanding a wide front on long open-ground formation orders.
    static thread_local Search work;
    work.begin();
    auto visit=[&](int i,int via,int cost) {
        auto& state=work.records[i];
        if(state.stamp==work.stamp+1 || (state.stamp==work.stamp && state.cost<=cost)) return;
        state={work.stamp,cost,via};
        const int dx=std::abs(i%side-goal%side),dz=std::abs(i/side-goal/side);
        const int h=11*std::max(dx,dz)+4*std::min(dx,dz);
        work.open.push_back({cost+h,h,i});
        std::push_heap(work.open.begin(),work.open.end());
    };
    visit(start,-1,0);
    while(!work.open.empty()) {
        std::pop_heap(work.open.begin(),work.open.end());
        const int i=work.open.back().index;
        work.open.pop_back();
        auto& current=work.records[i];
        if(current.stamp!=work.stamp) continue;
        ++current.stamp;
        if(i==goal) {
            std::vector<Vec3> path,result;
            for(int v=goal;v>=0;v=work.records[v].parent) path.push_back(cell(v));
            if(firstTurn) path.push_back(*firstTurn);
            std::reverse(path.begin(),path.end());
            if(lastTurn) path.push_back(*lastTurn);
            path.push_back(dest);
            // Probe ahead exponentially, then refine the first blocked
            // interval. Every final segment uses the same sweep as movement.
            for(int next=0,end=int(path.size());next<end;) {
                int good=next,bad=end;
                if(!traversable(from,path[good],m)) return {};
                for(int skip=1;good+1<end;skip*=2) {
                    const int trial=std::min(end-1,next+skip);
                    if(!traversable(from,path[trial],m)) {bad=trial;break;}
                    good=trial;
                }
                while(bad-good>1) {
                    const int test=(bad+good)/2;
                    if(traversable(from,path[test],m)) good=test;
                    else bad=test;
                }
                from=path[good];
                result.push_back(point(ground(),from,m));
                next=good+1;
            }
            return result;
        }
        for(unsigned bits=links[i][mode];bits;bits&=bits-1) {
            const int d=std::countr_zero(bits);
            visit(i+strides[d],i,current.cost+((d&1)?14:10));
        }
    }
    return {};
}

// Factory vehicles need a clear path out of the bay. A formation's
// map-wide fallback would allow a blocked factory to deploy across walls.
bool Battle::launchSlot(Vec3 exit,const std::vector<Vec3>& taken,Mobility m,Vec3& dest) const {
    if(!passable(exit,m)) return false;
    for(int ring=0;ring<=7;++ring) {
        const int n=std::max(1,ring*6);
        for(int i=0;i<n;++i) {
            const Vec3 p=exit+(ring*2.f)*direction(tau*i/n);
            if(std::any_of(taken.begin(),taken.end(),[&](Vec3 q){return distance2(p,q)<100.f;})) continue;
            if(traversable(exit,p,m)) {
                dest=point(ground(),p,m);
                return true;
            }
        }
    }
    return false;
}

Vec3 Battle::slot(Vec3 desired,const std::vector<Vec3>& taken,Mobility m) const {
    const float edge=sectorLimit(settings.compact)-radius(m);
    desired.x=std::clamp(desired.x,-edge,edge);
    desired.z=std::clamp(desired.z,-edge,edge);
    const float separation2=m==Mobility::Water?144.f:100.f;
    auto free=[&](Vec3 p) {
        return std::none_of(taken.begin(),taken.end(),[&](Vec3 q){return distance2(p,q)<separation2;});
    };
    // Two-metre local rings retain precise factory, formation and docking
    // positions even when they fall between navigation vertices.
    for(int ring=0;ring<=7;++ring) {
        const int n=std::max(1,ring*6);
        for(int i=0;i<n;++i) {
            Vec3 p=desired+(ring*2.f)*direction(tau*i/n);
            if(passable(p,m) && free(p)) return point(ground(),p,m);
        }
    }
    const int x=axis(desired.x),z=axis(desired.z);
    float best=std::numeric_limits<float>::max();
    Vec3 result=desired;
    auto consider=[&](int col,int row) {
        if(col<0 || col>=side || row<0 || row>=side) return;
        const int i=row*side+col;
        if(m!=Mobility::Air && (navigation.empty() || !(navigation[i]&bit(m)))) return;
        const auto p=cell(i);
        const float d=distance2(p,desired);
        if(d<best && inBounds(p,radius(m),sectorLimit(settings.compact)) && free(p)) {best=d;result=p;}
    };
    for(int ring=0;ring<side;++ring) {
        for(int j=-ring;j<=ring;++j) {
            consider(x+j,z-ring);
            if(ring) consider(x+j,z+ring);
        }
        for(int j=1-ring;j<ring;++j) {
            consider(x-ring,z+j);
            consider(x+ring,z+j);
        }
        if(best<=titan::sq((ring+.5f)*spacing)) break;
    }
    return point(ground(),result,m);
}

// Bound the search by the weapon's actual reach around the target footprint.
// Only test line of fire on the nearest viable positions first.
std::vector<Vec3> Battle::firingPosition(const Unit& u,Vec3 hit,int target,float reach) const {
    const auto m=mobility(u);
    const auto* structure=building(target);
    const auto half=structure?spec(structure->type).half:Vec3{};
    using Candidate=std::pair<float,int>;
    std::vector<Candidate> candidates;
    for(int row=axis(hit.z-half.z-reach);row<=axis(hit.z+half.z+reach);++row)
    for(int col=axis(hit.x-half.x-reach);col<=axis(hit.x+half.x+reach);++col) {
        const int i=row*side+col;
        if(!(navigation[i]&bit(m))) continue;
        const Vec3 p=cell(i);
        const float x=std::max(0.f,std::abs(p.x-hit.x)-half.x);
        const float z=std::max(0.f,std::abs(p.z-hit.z)-half.z);
        const float d=std::sqrt(x*x+z*z);
        if(d<reach-.5f) candidates.emplace_back(distanceXZ(u.pos,p)+.2f*d,i);
    }
    std::make_heap(candidates.begin(),candidates.end(),std::greater<Candidate>());
    // Account for gun offsets and hull height at the destination, after
    // the vehicle has come to rest and its weapons have traversed.
    Unit trial=u;
    trial.velocity={};
    trial.recoil=trial.recoilRight=trial.heavyRecoil=trial.hurt=0;
    int attempts=0;
    while(!candidates.empty()) {
        std::pop_heap(candidates.begin(),candidates.end(),std::greater<Candidate>());
        Vec3 p=onGround(ground(),cell(candidates.back().second));
        candidates.pop_back();
        if(distance2(p,u.pos)<.25f) continue;
        trial.pos=p;
        const Vec3 aim=target>=cityTargetBase?cityAim(target-cityTargetBase,p):hit;
        const float gap=titan::syncmath::hypot(std::max(0.f,std::abs(p.x-aim.x)-half.x),
                                   std::max(0.f,std::abs(p.z-aim.z)-half.z));
        if(!fireLines(trial,aim,target,gap,true).any()) continue;
        auto path=route(u.pos,p,m);
        if(!path.empty()) return path;
        if(++attempts>=6) break;
    }
    return route(u.pos,slot(hit,{},m),m);
}

float Battle::shipyardYaw(Vec3 p) const {
    // Orthogonal piers keep the model, collision rectangle and launch lane
    // aligned. Sample across the whole slip rather than one point at its lip.
    float best=-1.e6f,heading=0;
    for(int i=0;i<4;i++) {
        float angle=i*tau*.25f;
        Vec3 step=direction(angle)*8.f;
        float slope=waterDepth(ground(),p+step)-waterDepth(ground(),p-step);
        if(slope>best) {best=slope;heading=angle;}
    }
    return heading;
}
Vec3 Battle::launchPoint(Vec3 pos) const {
    const auto p=pos+direction(shipyardYaw(pos))*17.f;
    return {p.x,0,p.z};
}


std::vector<Vec3> Battle::berths(int team) const {
    std::vector<Vec3> sites;
    if(techIssue(Structure::Shipyard,team) || credits[team]<spec(Structure::Shipyard).cost) return sites;
    // Search precisely the same lattice as the placement cursor. Even footprints
    // straddle the join between four cells, including on an oblique shoreline.
    auto nearby=[&](Vec3 center) {
        if(std::abs(waterDepth(ground(),center))>buildRadius+6.f) return;
        const Vec3 origin=snapBuild(Structure::Shipyard,center);
        for(int z=-6;z<=6;++z) for(int x=-6;x<=6;++x) {
            Vec3 p=origin+Vec3{x*buildCell,0,z*buildCell};
            if(distance2(center,p)>buildRadius*buildRadius || std::abs(waterDepth(ground(),p))>5.1f) continue;
            if(std::any_of(sites.begin(),sites.end(),[&](Vec3 q){return distance2(p,q)<1;})) continue;
            if(!canBuild(Structure::Shipyard,p,team)) sites.push_back(onGround(ground(),p));
        }
    };
    for(const auto& b:buildings) if(b.team==team && b.progress>=1) nearby(b.pos);
    for(const auto& r:relays) if(r.owner==team && !r.contested) nearby(r.pos);
    auto score=[&](Vec3 p){return std::abs(waterDepth(ground(),p))+.012f*distanceXZ(bases[team],p);};
    std::stable_sort(sites.begin(),sites.end(),[&](Vec3 p,Vec3 q){return score(p)<score(q);});
    return sites;
}
} // namespace tc
