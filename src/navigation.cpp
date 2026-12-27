#include "battle.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>

namespace tc {
namespace {
constexpr float spacing=2.f;
constexpr int side=121, nodeCount=side*side;
constexpr float edge=titan::kLimit-unitRadius;
constexpr float tau=2*titan::kPi<float>;
constexpr int bit(Mobility m) {return 1<<int(m);}
Vec3 cell(int i) {return {spacing*(i%side)-120,0,spacing*(i/side)-120};}
float distanceXZ(Vec3 a, Vec3 b) {return std::sqrt(titan::sq(a.x-b.x)+titan::sq(a.z-b.z));}
Vec3 direction(float angle) {return {std::sin(angle),0,-std::cos(angle)};}
Vec3 point(Arena arena,Vec3 p,Mobility mode) {
    return mode==Mobility::Air?Vec3{p.x,24,p.z}:onGround(arena,p);
}
}

Mobility mobility(const Unit& u) {
    if(u.role==Role::Helicopter) return Mobility::Air;
    if(u.role==Role::Gunboat) return Mobility::Water;
    if(u.role==Role::Custom && u.design.drive==3) return Mobility::Hover;
    return Mobility::Land;
}

void Battle::buildGraph() {
    const auto& cover=titan::coverFor(arena);
    obstacles.assign(cover.begin(),cover.end());
    for(const Relay& r:relays) obstacles.push_back({r.pos+Vec3{0,3,0},{2,3,2}});
    for(const auto& b:buildings) {
        const auto h=spec(b.type).half;
        obstacles.push_back({b.pos+Vec3{0,h.y,0},h});
    }
    navigation.assign(nodeCount,0);
    for(int i=0;i<nodeCount;++i) {
        const auto p=cell(i);
        if(!passable(p,Mobility::Hover)) continue;
        int mask=bit(Mobility::Hover);
        if(passable(p)) mask|=bit(Mobility::Land);
        if(passable(p,Mobility::Water)) mask|=bit(Mobility::Water);
        navigation[i]=static_cast<unsigned char>(mask);
    }
    // A compact flood fill rules out isolated islands and closed courtyards
    // without exhausting the entire search space for each targeting update.
    regions.assign(nodeCount,{});
    std::vector<int> flood;
    for(int m=0;m<3;++m) {
        unsigned short region=0;
        for(int i=0;i<nodeCount;++i) {
            if(!(navigation[i]&(1<<m)) || regions[i][m]) continue;
            regions[i][m]=++region;
            flood.push_back(i);
            while(!flood.empty()) {
                const int v=flood.back();
                flood.pop_back();
                for(int n:{v-side,v+side,v-1,v+1}) {
                    if(!(navigation[n]&(1<<m)) || regions[n][m]) continue;
                    regions[n][m]=region;
                    flood.push_back(n);
                }
            }
        }
    }
}

// Link continuous endpoints to the lattice. Both the A* edges and the longer
// shortcuts pass the same swept-hull test used by live movement and separation.
std::vector<Vec3> Battle::route(Vec3 from,Vec3 dest,Mobility m) const {
    dest=point(arena,dest,m);
    if(traversable(from,dest,m)) return {dest};
    if(navigation.empty() || !passable(dest,m) || !passable(from,m)) return {};
    if(m==Mobility::Air) return {};
    auto component=[&](Vec3 p) {
        const int col=int(std::round((p.x+120)/spacing));
        const int row=int(std::round((p.z+120)/spacing));
        const int center=row*side+col;
        for(int i:{center,center-side,center+side,center-1,center+1,
                   center-side-1,center-side+1,center+side-1,center+side+1}) {
            if(regions[i][int(m)] && traversable(p,cell(i),m))
                return int(regions[i][int(m)]);
        }
        return 0;
    };
    const int origin=component(from);
    if(!origin || origin!=component(dest)) return {};
    using Node=std::pair<float,int>;
    std::priority_queue<Node,std::vector<Node>,std::greater<Node>> open;
    std::vector<float> costs(nodeCount,std::numeric_limits<float>::max());
    std::vector<int> parent(nodeCount,-1);
    auto visit=[&](int i,int via,float cost) {
        if(regions[i][int(m)]!=origin || cost+.0001f>=costs[i]) return;
        const auto p=cell(i);
        if(!traversable(via<0?from:cell(via),p,m)) return;
        parent[i]=via;
        costs[i]=cost;
        open.emplace(cost+distanceXZ(p,dest),i);
    };
    int x=int(std::round((from.x+120)/spacing));
    int z=int(std::round((from.z+120)/spacing));
    for(int row=z-1;row<=z+1;row++) for(int col=x-1;col<=x+1;col++) {
        const int i=row*side+col;
        visit(i,-1,distanceXZ(from,cell(i)));
    }
    std::vector<bool> closed(nodeCount);
    while(!open.empty()) {
        auto [estimate,i]=open.top();
        open.pop();
        const Vec3 p=cell(i);
        const float left=distanceXZ(p,dest);
        if(closed[i] || estimate>costs[i]+left+.0001f) continue;
        closed[i]=true;
        if(left<=4.f && traversable(p,dest,m)) {
            std::vector<Vec3> reverse{dest},result;
            for(;i>=0;i=parent[i]) reverse.push_back(onGround(arena,cell(i)));
            // Keep the farthest visible waypoint in each run, preserving
            // precise user destinations even near a bend or a pier.
            while(!reverse.empty()) {
                auto it=std::find_if(reverse.begin(),reverse.end(),[&](Vec3 q){return traversable(from,q,m);});
                if(it==reverse.end()) return {};
                result.push_back(*it);
                from=*it;
                reverse.erase(it,reverse.end());
            }
            return result;
        }
        // The outermost two rows never pass the map-edge clearance test.
        for(int dz=-1;dz<=1;++dz) for(int dx=-1;dx<=1;++dx) {
            if(dx||dz) visit(i+dz*side+dx,i,costs[i]+(dx&&dz?2.8284271f:spacing));
        }
    }
    return {};
}

Vec3 Battle::slot(Vec3 desired,const std::vector<Vec3>& taken,Mobility m) const {
    desired.x=std::clamp(desired.x,-edge,edge);
    desired.z=std::clamp(desired.z,-edge,edge);
    auto free=[&](Vec3 p) {
        return std::none_of(taken.begin(),taken.end(),[&](Vec3 q){
            return distanceXZ(p,q)<(m==Mobility::Water?12.f:10.f);
        });
    };
    for(int ring=0;ring<=7;++ring) {
        int n=std::max(1,ring*6);
        for(int i=0;i<n;++i) {
            Vec3 p=desired+(ring*spacing)*direction(tau*i/n);
            if(passable(p,m) && free(p)) return point(arena,p,m);
        }
    }
    float best=1.e6f;
    Vec3 result=desired;
    for(int i=0;i<int(navigation.size());++i) {
        if(!(navigation[i]&bit(m)) && m!=Mobility::Air) continue;
        const auto p=cell(i);
        const float d=distanceXZ(p,desired);
        if(d<best && passable(p,m) && free(p)) {best=d;result=p;}
    }
    return point(arena,result,m);
}

// When focusing a target on the other side of a bank, approach a firing
// position in our own medium. Never route a ship to a land target's center.
std::vector<Vec3> Battle::firingPosition(const Unit& u,Vec3 hit,int target,float reach) const {
    const auto m=mobility(u);
    const auto* structure=building(target);
    const auto half=structure?spec(structure->type).half:Vec3{};
    std::vector<std::pair<float,int>> candidates;
    for(int i=0;i<int(navigation.size());++i) {
        if(!(navigation[i]&bit(m))) continue;
        const Vec3 p=cell(i);
        const float x=std::max(0.f,std::abs(p.x-hit.x)-half.x);
        const float z=std::max(0.f,std::abs(p.z-hit.z)-half.z);
        const float d=std::sqrt(x*x+z*z);
        if(d<reach-.5f) candidates.emplace_back(distanceXZ(u.pos,p)+.2f*d,i);
    }
    std::sort(candidates.begin(),candidates.end());
    const Vec3 lift=centerOfUnit(u)-u.pos;
    int attempts=0;
    for(auto candidate:candidates) {
        Vec3 p=onGround(arena,cell(candidate.second));
        if(!u.kit.secondary && !clearFire(p+lift,hit,u.id,target)) continue;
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
        float slope=waterDepth(arena,p+step)-waterDepth(arena,p-step);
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
    if(team<0 || team>1 || credits[team]<spec(Structure::Shipyard).cost) return sites;
    std::vector<std::pair<float,int>> matching;
    for(int i=0;i<nodeCount;++i) {
        Vec3 p=cell(i);
        const float distance=std::abs(waterDepth(arena,p));
        if(distance>3.f || canBuild(Structure::Shipyard,p,team)) continue;
        matching.emplace_back(distance + distanceXZ(bases[team],p)*.012f,i);
    }
    std::sort(matching.begin(),matching.end());
    for(auto entry:matching) {
        Vec3 p=cell(entry.second);
        if(std::none_of(sites.begin(),sites.end(),[&](Vec3 q){return distanceXZ(p,q)<18;}))
            sites.push_back(onGround(arena,p));
    }
    return sites;
}
} // namespace tc
