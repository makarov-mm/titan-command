#include "models.hpp"
#include <algorithm>
#include <cmath>

namespace tc {
using namespace art;
namespace {
// Stationary wings surround an ambulance bay. The roof ventilator is
// lost when a third of the original structure remains.
Assembly fieldHospital(WorldData& world,int scheme) {
    Kit b(scheme),fan(scheme);
    const auto plaster=tinted(Material::FacadeConcrete,{.80f,.84f,.78f});
    const auto enamel=metal({.043f,.30f,.29f});
    const auto med=tinted(Material::Neon,{.09f,.95f,.50f});
    const auto pane=tinted(Material::WindowGlass,{.20f,.52f,.61f});
    b.plate(tinted(Material::Concrete),{0,-10,0},{9.9f,10.64f,9.9f});
    b.plate(plaster,{0,5,-2.4f},{9.16f,4.36f,6.52f},.37f);
    b.plate(enamel,{0,9.5f,-2.4f},{9.61f,.28f,6.9f},.27f);
    b.plate(steel,{0,9.85f,-2.4f},{9.17f,.11f,6.49f});
    b.plate(ivory,{0,10.03f,-2.4f},{4.66f,.13f,4.66f},.65f);
    b.plate(med,{0,10.21f,-2.4f},{1.25f,.09f,3.98f});
    for(float s:sides) b.plate(med,{s*2.615f,10.21f,-2.4f},{1.365f,.09f,1.25f});
    for(float x:sides) {
        b.plate(plaster,{x*6.6f,3.1f,6.52f},{2.54f,2.52f,2.43f});
        b.plate(b.paint.hull,{x*6.6f,5.84f,6.52f},{2.73f,.22f,2.65f},.14f);
        b.plate(pane,{x*6.6f,3.32f,9.03f},{2.16f,1.27f,.10f});
        b.plate(silver,{x*6.6f,3.32f,9.17f},{.08f,1.3f,.06f});
        for(float floor:{3.36f,7.36f}) {
            for(int j=0;j<5;++j) {
                b.plate(pane,{x*9.24f,floor,j*2.52f-7.5f},{.12f,1.16f,1.06f});
                b.plate(j==1?tinted(Material::WindowLit):pane,{x*(.96f+j*1.77f),floor,-8.99f},{.71f,1.16f,.12f});
                if(floor>5) b.plate(pane,{x*(.96f+j*1.77f),floor,4.19f},{.71f,1.02f,.11f});
            }
            b.plate(b.paint.stripe,{x*9.34f,floor-1.54f,-2.4f},{.18f,.18f,6.62f});
        }
        b.plate(navy,{x*1.22f,2.72f,4.2f},{1.22f,2.15f,.18f});
        b.plate(pane,{x*1.22f,3.24f,4.45f},{1.05f,1.31f,.09f});
        b.pipe(silver,{x*3.47f,.6f,8.48f},{x*3.47f,5.27f,8.48f},.16f);
        b.plate(hazard,{x*3.47f,.72f,7.03f},{.12f,.09f,2.85f});
        for(float z:{-5.f,-2.8f}) {
            b.stack(ivory,{x*7.68f,9.9f,z},1.95f,.9f,.9f);
            b.stack(enamel,{x*7.68f,11.87f,z},.28f,.9f,.63f);
        }
        b.pipe(silver,{x*6.7f,10.4f,-5.f},{x*6.7f,10.4f,2.f},.2f);
    }
    b.plate(enamel,{0,5.15f,6.55f},{4.07f,.31f,2.55f},.3f);
    b.plate(tinted(Material::LampCold),{0,4.78f,8.67f},{3.92f,.11f,.17f});
    b.plate(ivory,{0,6.2f,9.f},{1.42f,1.41f,.13f});
    b.plate(med,{0,6.2f,9.17f},{.36f,1.07f,.06f});
    for(float s:sides) b.plate(med,{s*.715f,6.2f,9.17f},{.355f,.36f,.06f});
    b.stack(navy,{6.99f,9.92f,1.86f},.67f,1.83f,1.83f);
    b.pipe(steel,{-7.7f,9.86f,2.7f},{-7.7f,13.43f,2.7f},.2f);
    b.stack(b.paint.lamp,{-7.7f,13.4f,2.7f},.78f,.36f,.36f);
    fan.stack(black,{0,0,0},.2f,1.61f,1.61f);
    for(int blade=0;blade<5;++blade) fan.at(ry(2*pi*blade/5),[&]{
        fan.plate(silver,{.85f,.28f,0},{.72f,.09f,.24f},.09f);
    });
    fan.stack(enamel,{0,.2f,0},.24f,.37f,.37f);
    return {b.appendTo(world),fan.appendTo(world)};
}

// A marine railway with a dry keel cradle, service gantry, winch cabin,
// ladder, safety rails and a painted anchor. Everything fits its shore lot.
Assembly dryDock(WorldData& world,int scheme) {
    Kit b(scheme),crane(scheme);
    const auto oxide=metal({.51f,.11f,.036f});
    const auto concrete=tinted(Material::ConcreteDark,{.60f,.62f,.60f});
    const auto glass=tinted(Material::WindowGlass,{.18f,.40f,.48f});
    b.plate(concrete,{0,-11,0},{9.93f,11.73f,9.89f});
    b.plate(black,{0,.81f,0},{5.84f,.12f,9.85f});
    for(float s:sides) {
        b.plate(concrete,{s*7.78f,1.89f,0},{2.12f,1.19f,9.84f});
        b.plate(steel,{s*7.79f,3.14f,0},{2.14f,.22f,9.9f});
        b.plate(silver,{s*7.9f,3.52f,0},{.26f,.17f,9.73f});
        b.plate(silver,{s*3.21f,1.26f,0},{.21f,.31f,9.85f});
        b.plate(b.paint.hull,{s*6.02f,3.54f,0},{.38f,.19f,9.82f});
        for(int j=0;j<=8;++j) {
            const float z=j*2.22f-8.88f;
            b.plate(hazard,{s*6.02f,3.77f,z},{.36f,.05f,.52f});
            b.pipe(silver,{s*9.61f,3.31f,z},{s*9.61f,4.56f,z},.07f,5);
            b.plate(steel,{s*4.74f,1.76f,z},{.76f,.79f,.25f});
            if(j%2==0) b.stack(black,{s*8.96f,3.33f,z},.77f,.35f,.48f);
        }
        b.pipe(hazard,{s*9.61f,4.53f,-8.9f},{s*9.61f,4.53f,8.9f},.11f);
        for(float z:{-2.f,2.f}) {
            const float x=s*7.9f;
            crane.plate(steel,{x,3.97f,z},{.78f,.42f,1.2f});
            crane.pipe(oxide,{x,4.15f,z},{x,12.58f,z*.32f},.51f);
            crane.pipe(hazard,{x,4.3f,z},{x,6.12f,z*.84f},.54f);
            crane.pipe(oxide,{x,9.72f,z*.55f},{s*5.2f,12.85f,z*.32f},.25f);
        }
        for(int j=0;j<8;++j)
            crane.pipe(silver,{s*8.56f,5+j*.84f,-.41f},{s*8.56f,5+j*.84f,.41f},.054f,5);
        for(float z:{-.41f,.41f})
            crane.pipe(silver,{s*8.56f,4.6f,z},{s*8.56f,11.3f,z},.066f,5);
        crane.plate(oxide,{0,12.9f,s*.7f},{8.45f,.63f,.25f});
        crane.plate(b.paint.hull,{0,13.52f,s*.7f},{8.51f,.11f,.48f});
        crane.stack(crane.paint.lamp,{s*8,13.6f,.68f},.58f,.28f,.28f);
    }
    for(float z:{-8.f,-5.7f,-3.4f,3.4f,5.7f,8.f}) {
        b.plate(oxide,{0,1.4f,z},{4.98f,.15f,.31f});
        b.plate(silver,{0,1.84f,z},{.88f,.3f,.36f});
    }
    b.plate(navy,{0,2.21f,0},{4.44f,.14f,4.94f},.25f);
    b.stack(ivory,{0,2.36f,-3.08f},.11f,1.32f,1.32f);
    b.stack(navy,{0,2.48f,-3.08f},.04f,.65f,.65f);
    b.plate(ivory,{0,2.43f,1},{.45f,.07f,3.12f});
    for(float s:sides) b.plate(ivory,{s*1.385f,2.43f,-1.23f},{.935f,.07f,.41f});
    for(float s:sides) b.cable(ivory,{{0,2.45f,3.83f},{s*2.7f,2.45f,2.62f},{s*3.48f,2.45f,.95f}},.37f);
    crane.plate(steel,{-5.58f,10.7f,0},{1.49f,1.51f,1.42f},.22f);
    crane.plate(glass,{-5.58f,10.96f,0},{1.56f,.78f,1.46f},.22f);
    crane.plate(b.paint.hull,{-5.58f,11.97f,0},{1.66f,.29f,1.56f});
    crane.plate(hazard,{3.4f,13.65f,0},{1.34f,.65f,1.22f},.19f);
    for(float s:sides) crane.pipe(black,{3.4f+s*.49f,13,0},{3.4f+s*.15f,6.25f,0},.086f);
    crane.plate(hazard,{3.4f,6,0},{.72f,.52f,.43f},.15f);
    crane.cable(silver,{{3.4f,5.68f,0},{3.4f,4.92f,0},{2.91f,4.62f,0},{2.52f,4.98f,0}},.14f);
    return {b.appendTo(world),crane.appendTo(world)};
}
} // namespace
void Models::buildDepot(titan::WorldData& world) {
    const auto paint=metal({.087f,.225f,.236f});
    const auto sign=tinted(Material::Neon,{.24f,.97f,.81f});
    for(int active:{0,1}) {
        const int scheme=active?0:2;
        depotModels[Hospital-1][active]=fieldHospital(world,scheme);
        depotModels[DryDock-1][active]=dryDock(world,scheme);
        auto& m=depotModels[Garage-1][active];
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
            b.plate(silver,{s*7.9f,9.83f,0},{.18f,.12f,9.42f});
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
    const auto& m=depotModels[d.depot-1][owner>=0];
    const auto base=T(pos)*Mat4::scale({c.half.x*.099f,std::clamp((c.half.y*2-pos.y)/14.3f,.62f,1.7f),c.half.z*.099f});
    const Vec4 ink{3,0,float(owner),0};
    frame.draws.push_back({m.body,base,ink});
    if(seen ? d.hp>d.maxHp/3.f : d.knownStage<2) {
        const auto motion=d.depot==Hospital ?
            T({6.99f,10.59f,1.86f})*ry(owner>=0?b.time*4.5f:0.f) :
            T({0,0,owner>=0?5.7f*std::sin(b.time*.58f):5.7f});
        frame.draws.push_back({m.moving,base*motion,ink});
    }
}
} // namespace tc
