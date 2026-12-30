#include "models.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
using namespace art;
// City service sites are built into an existing collision box. The two
// finishes share a workshop floor, roller shutters and a travelling hoist.
void Models::buildDepot(titan::WorldData& world) {
    const auto paint=metal({.087f,.225f,.236f});
    const auto sign=tinted(Material::Neon,{.24f,.97f,.81f});
    for(int active:{0,1}) {
        const int scheme=active?0:2;
        auto& m=depotModels[active];
        Kit b(scheme);
        b.plate(navy,{0,-11,0},{9.86f,11.76f,9.86f},.33f);
        b.plate(steel,{0,.86f,0},{9.82f,.16f,9.82f});
        b.plate(black,{0,4.35f,0},{9.08f,3.54f,8.94f},.49f);
        for(float s:sides) {
            b.at(ry(s<0?pi:0.f),[&] {
                for(float x:{-8.6f,0.f,8.6f}) {
                    b.plate(b.paint.hull,{x,4.8f,9.14f},{.66f,3.92f,.61f},.21f);
                    for(int j=0;j<3;j++)
                        b.plate(j==1?black:hazard,{x,1.64f+.67f*j,9.73f},{.61f,.31f,.09f});
                }
                for(float x:{-4.3f,4.3f}) {
                    for(int j=0;j<7;j++)
                        b.plate(j==6?b.paint.stripe:steel,{x,3.48f+j*.52f,9.08f},{3.59f,.208f,.12f});
                    b.plate(sign,{x,7.22f,9.49f},{2.84f,.15f,.12f});
                    b.plate(hazard,{x,1.06f,9.37f},{2.92f,.06f,.26f});
                }
                b.plate(paint,{9.24f,4.7f,0},{.4f,3.71f,8.6f});
                for(int j=0;j<8;j++) {
                    const float z=j*2.f-7;
                    b.plate(silver,{9.68f,4.3f,z},{.13f,3.43f,.079f});
                    b.plate(black,{9.71f,6.45f,z+.91f},{.11f,.87f,.82f});
                }
                for(float z:{-5.f,4.f})
                    b.pipe(copper,{9.93f,1,z},{9.93f,8.9f,z},.21f);
            });
        }
        b.plate(b.paint.hull,{0,8.36f,0},{9.92f,.73f,9.9f},.3f);
        b.plate(navy,{0,9.13f,0},{9.66f,.19f,9.67f});
        for(float s:sides) {
            b.plate(hazard,{s*7.9f,9.53f,0},{.34f,.23f,9.46f});
            b.plate(silver,{s*7.9f,9.83f,0},{.18f,.12f,9.46f});
            for(int j=0;j<5;++j) b.plate(steel,{s*6,9.51f,j*.75f-2.f},{.93f,.16f,.19f});
        }
        // A mint socket wrench, visible from every camera turn.
        b.at(T({0,9.42f,0})*ry(-.58f),[&]{
            b.plate(sign,{0,0,.4f},{.91f,.08f,4.74f});
            b.stack(sign,{0,-.05f,4.81f},.16f,1.72f,1.72f);
            b.stack(navy,{0,.12f,4.81f},.04f,.78f,.78f);
            b.plate(sign,{0,0,-3.49f},{2.26f,.11f,.84f});
            for(float s:sides) b.plate(sign,{s*1.73f,0,-5.f},{.62f,.1f,1.55f});
        });
        m.body=b.appendTo(world);
        Kit crane(scheme);
        for(float s:sides) {
            crane.plate(steel,{s*7.9f,10.36f,0},{.7f,.55f,1.98f},.25f);
            crane.plate(hazard,{s*7.9f,11.65f,0},{.41f,1.42f,.54f});
            crane.stack(crane.paint.lamp,{s*7.9f,13.55f,0},.69f,.32f,.32f);
        }
        crane.plate(hazard,{0,13.f,0},{8.58f,.63f,.73f},.19f);
        crane.plate(black,{0,13.68f,0},{8.21f,.09f,.64f});
        crane.plate(crane.paint.hull,{3.4f,13.52f,0},{1.34f,.73f,1.01f},.17f);
        m.moving=crane.appendTo(world);
    }
}
void Models::drawDepot(Frame& frame,const titan::WorldData&,const Battle& b,int index) const {
    const auto& d=b.city[index];
    const auto& c=titan::coverFor(b.ground())[index];
    const Vec3 pos=onGround(b.ground(),c.center);
    const bool seen=b.canSee(0,c.center);
    const int owner=seen?d.owner:-1;
    const auto& m=depotModels[owner>=0];
    const auto base=T(pos)*Mat4::scale({c.half.x*.099f,std::clamp((c.half.y*2-pos.y)/14.3f,.62f,1.7f),c.half.z*.099f});
    const Vec4 ink{3,0,float(owner),0};
    frame.draws.push_back({m.body,base,ink});
    if(seen ? d.hp>d.maxHp/3.f : d.knownStage<2)
        frame.draws.push_back({m.moving,base*T({0,0,owner>=0?5.7f*std::sin(b.time*.58f):5.7f}),ink});
}
} // namespace tc
