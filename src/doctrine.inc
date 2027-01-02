// Faction fittings share the original site, chassis and turret datums.
// Build only the extra geometry, once, independently of paint and ownership.
namespace {
constexpr Vec3 wheelHub{0,11.06f,-2.1f};
const auto iron=tinted(Material::GalvanizedSteel,{.105f,.122f,.132f});
const auto canvas=tinted(Material::Concrete,{.44f,.327f,.164f});
const auto webbing=metal({.135f,.105f,.054f});
const auto amber=tinted(Material::SignalAmber);

void millStack(Kit& b,Vec3 p,float height,Kit* lit=nullptr) {
    b.stack(iron,p,height,1.3f,.93f);
    b.stack(steel,p,1.21f,1.51f,1.42f,8);
    b.stack(b.paint.stripe,p+up*1.16f,1.36f,1.36f,1.31f);
    b.stack(silver,p+up*(height-3.18f),1.69f,1.14f,1.1f);
    b.stack(copper,p+up*(height-2.6f),.65f,1.16f,1.15f);
    b.stack(black,p+up*(height-.48f),.56f,1.28f,1.24f);
    b.stack(steel,p+up*(height+.08f),.12f,1.24f,1.14f);
    b.stack(black,p+up*(height+.2f),.06f,.94f,.94f);
    if(lit) {
        lit->stack(amber,p+up*(height+.28f),.07f,.88f,.88f);
        lit->stack(amber,p+up*(height-1.42f),.72f,1.08f,1.06f);
    }
}

// Continuous flanges with individually bolted caps on both faces.
void stiffener(Kit& b,Vec3 p,float h) {
    b.plate(iron,p+up*(h*.5f),{.44f,h*.5f,.56f},.12f);
    for(float side:sides) {
        Vec3 face=p+right*(.44f*side);
        b.plate(steel,face+up*(h*.5f),{.14f,h*.5f,.79f});
        for(float t:{.13f,.87f}) {
            auto pin=face+up*(h*t);
            b.pipe(silver,pin,pin+right*(.24f*side),.22f,6);
        }
    }
    b.plate(b.paint.stripe,p+up*h,{.63f,.16f,.8f});
}

void unionSite(Kit& b,Structure type,Kit& lit) {
    for(float side:sides) {
        if(type==Structure::HQ) {
            millStack(b,{10.51f*side,8.52f,0},side<0?10.16f:8.43f);
            for(float z:{-3.04f,3.04f}) {
                stiffener(b,{13.72f*side,.36f,z},8.48f);
                b.cable(copper,{{13.61f*side,8.82f,z},{12.73f*side,10.43f,z},
                                 {10.5f*side,10.43f,z},{10.5f*side,10.43f,0}},.32f);
            }
            b.pipe(iron,{10.51f*side,12.58f,0},{6.76f*side,12.58f,1.66f},.64f);
        } else if(type==Structure::Factory) {
            millStack(b,{side*6.92f,5.92f,3.93f},10.25f,&lit);
            for(float z:{-4.82f,.81f,5.42f}) stiffener(b,{8.96f*side,.44f,z},5.65f);
            // Copper-wound generator banks under the rear crossbeam.
            Vec3 p{side*2.7f,5.42f,4.43f};
            b.stack(navy,p,4.33f,1.5f,1.42f);
            for(int i=0;i<5;++i) b.stack(copper,p+up*(.44f+i*.71f),.41f,1.64f,1.63f);
            b.stack(b.paint.hull,p+up*4.25f,.42f,1.67f,1.45f);
            b.cable(steel,{p+up*4.6f,p+up*5.58f,{side*2.7f,11,1},{side*2.7f,10.19f,0}},.35f);
            lit.stack(amber,p+up*4.68f,.18f,1.f,.9f);
        } else if(type==Structure::Power) {
            for(float end:sides) {
                const Vec3 heel{4.83f*side,.72f,3.96f*end};
                stiffener(b,heel,3.26f);
                b.pipe(iron,heel+up*3.23f,{1.9f*side,9.71f,1.9f*end},.35f);
                b.pipe(copper,heel+up*2.43f,{1.9f*side,6.36f,1.9f*end},.26f);
            }
        } else if(type==Structure::Repair || type==Structure::Barracks) {
            const bool shop=type==Structure::Repair;
            float x=side*(shop?6.63f:5.03f);
            for(float z:{-2.25f,2.25f}) stiffener(b,{x,.66f,z},shop?2.54f:4.48f);
            b.pipe(iron,{x,3.06f,-2.11f},{x,3.06f,2.11f},.89f);
            for(int i=-2;i<=2;++i) {
                Vec3 p{x,3.06f,.71f*i};
                b.pipe(i?copper:b.paint.stripe,p-back*.21f,p+back*.21f,1.13f);
            }
        } else if(type==Structure::Refinery) {
            const float z=3.12f*side;
            stiffener(b,{-8.32f,.71f,z},5.75f);
            b.cable(steel,{{-8.32f,6.49f,z},{-7.45f,8.42f,z},{-5.06f,8.42f,z}},.33f);
        }
    }
    if(type==Structure::Power) {
        b.turntable(iron,8.91f,9.68f,3.08f,3.11f,16);
        b.turntable(b.paint.stripe,9.68f,10.09f,3.13f,3.14f,16);
    } else if(type==Structure::Factory) {
        b.plate(iron,{0,10.52f,-2.1f},{3.43f,.31f,3.36f},.27f);
        b.stack(black,wheelHub-up*.25f,.24f,3.26f,3.24f,24);
        // The safety shutter and work lamps appear only in generator mode.
        lit.plate(iron,{0,4.81f,-5.27f},{5.45f,3.88f,.17f});
        for(int i=0;i<8;++i)
            lit.plate(i==6?amber:steel,{0,1.53f+.92f*i,-5.53f},{5.22f,.28f,.12f});
    }
}

// Each canvas roof has a ridge pole, hem, tie-downs and three stitched
// seams. All clearances are measured from the supporting deck.
void awning(Kit& b,Vec3 deck,float width,float depth,float height) {
    const auto eave=deck+up*height;
    const auto ridge=eave+up*(width*.43f);
    b.pipe(steel,ridge-back*(depth+.25f),ridge+back*(depth+.25f),.15f);
    for(float s:sides) {
        const auto edge=eave+right*(s*width);
        for(float z:sides) {
            auto corner=edge+back*(z*(depth-.23f));
            b.pipe(steel,corner-up*height,corner,.119f);
            b.pipe(webbing,corner-up*height,corner+Vec3{-s*.85f,.37f,0},.072f);
        }
        b.plate(b.paint.stripe,edge-up*.19f,{.113f,.23f,depth-.035f});
        b.at(T((edge+ridge)*.5f)*rz(-.4061f*s),[&]{
            float length=width*.546f;
            b.plate(canvas,{},{length,.095f,depth});
            for(float z:{-.93f,0.f,.93f})
                b.plate(z?webbing:b.paint.stripe,{0,.102f,z*depth},{length+.018f,.046f,z?.081f:.23f});
        });
    }
}

void fieldBox(Kit& b,Vec3 floor,float width,float depth) {
    Vec3 p=floor+up*1.16f;
    b.plate(metal({.225f,.244f,.179f}),p,{width,1.16f,depth},.22f);
    for(int i=-3;i<=3;++i)
        b.plate(i?webbing:b.paint.stripe,p+Vec3{0,1.16f,depth*i*.248f},{width-.16f,.085f,.104f});
    for(float s:sides) {
        b.plate(b.paint.hull,p+back*(depth*s),{width,.99f,.09f},.07f);
        b.plate(b.paint.stripe,p+back*((depth+.11f)*s),{.24f,.96f,.03f});
    }
}

// Sling tanks mounted in pairs on the convoy's racks and vehicles.
void slingTank(Kit& b,Vec3 p,float radius,float half) {
    b.pipe(canvas,p-back*half,p+back*half,radius,10);
    for(float side:sides) {
        auto end=p+back*(half*side);
        b.pipe(steel,end,end+back*(.15f*side),radius*.87f,10);
        b.pipe(iron,end+back*(.12f*side),end+back*(.21f*side),radius*.45f);
        auto strap=p+back*(half*.59f*side);
        b.pipe(webbing,strap-back*.13f,strap+back*.13f,radius*1.065f,10);
    }
}

void jib(Kit& b,Vec3 p,Vec3 reach) {
    Vec3 top=p+up*4.82f, tip=top+reach;
    b.stack(iron,p,3.87f,.82f,.71f,8);
    b.stack(b.paint.stripe,p+up*3.54f,1.48f,.78f,.69f,8);
    b.pipe(hazard,top,tip,.45f,6);
    b.pipe(steel,top-up*1.78f,top+reach*.67f,.23f);
    b.pipe(black,tip,tip-up*2.72f,.079f);
    b.plate(hazard,tip-up*2.74f,{.36f,.42f,.29f},.13f);
    b.plate(b.paint.lamp,tip,{.3f,.29f,.3f});
}

void caravanSite(Kit& b,Structure type) {
    if(type==Structure::HQ) {
        awning(b,{-10.64f,8.52f,0},2.91f,7.63f,3.47f);
        for(float side:sides) fieldBox(b,{-10.45f,9.05f,side*3.77f},2.13f,3.07f);
        jib(b,{10.53f,8.58f,0},{1.6f,3.42f,6.47f});
        for(float x:{9.12f,11.81f}) slingTank(b,{x,10.08f,-4.47f},1.13f,2.53f);
    } else if(type==Structure::Factory) {
        awning(b,{0,5.84f,4.26f},7.56f,2.61f,3.06f);
        for(float side:sides) fieldBox(b,{6.88f*side,5.97f,4.33f},1.59f,2.14f);
        jib(b,{-6.93f,5.83f,-2.24f},{4.91f,2.85f,-5.67f});
    } else if(type==Structure::Repair) {
        for(float side:sides) {
            auto p=Vec3{6.34f*side,.76f,0};
            fieldBox(b,p,1.13f,2.41f);
            awning(b,p,1.36f,2.81f,3.04f);
        }
        jib(b,{-7.08f,.72f,4.29f},{2.92f,2.6f,1.18f});
    } else if(type==Structure::Power || type==Structure::Refinery) {
        const bool plant=type==Structure::Power;
        for(float s:sides) {
            float x=plant?6.84f*s:8.91f*s;
            auto p=Vec3{x,.73f,0};
            b.plate(steel,p,{1.15f,.14f,4.04f},.12f);
            for(float h:{1.23f,3.41f}) slingTank(b,p+up*h,1.03f,3.45f);
            for(float z:sides) {
                b.pipe(b.paint.stripe,{x+s, .76f,2*z},{x+s,4.21f,2*z},.13f);
                b.pipe(steel,{x+s,4.21f,2*z},{x-s*2.42f,3.08f,2*z},.13f);
            }
        }
    } else if(type==Structure::Barracks) {
        for(float side:sides) awning(b,{0,.68f,5.88f*side},5.26f,1.22f,3.63f);
    }
}
#include "production_models.inc"
} // namespace

void Models::buildFittings(WorldData& world) {
    Kit active(0),wheel(0),skirts(0),packs(0),truck(0),bay(0);
    for(auto type:{Structure::HQ,Structure::Factory,Structure::Power,
                   Structure::Refinery,Structure::Barracks,Structure::Repair}) {
        Kit mill(0),camp(0),signal(0);
        unionSite(mill,type,active);
        caravanSite(camp,type);
        productionSites(signal,mill,camp,type);
        standard.sites[int(type)]=signal.appendTo(world);
        foundry.sites[int(type)]=mill.appendTo(world);
        convoy.sites[int(type)]=camp.appendTo(world);
    }
    Kit gantry(0),welder(0),rails(0);
    workshopTools(gantry,welder);
    beam=gantry.appendTo(world);
    tooling=welder.appendTo(world);
    generator=active.appendTo(world);
    const Vec2 rim[]{{2.57f,0},{3.1f,0},{3.1f,.57f},{2.57f,.57f},{2.57f,0}};
    wheel.color=copper;
    wheel.lathe(rim,24);
    wheel.turntable(steel,-.14f,.79f,.96f,.87f);
    wheel.turntable(wheel.paint.stripe,.79f,.94f,.74f,.74f);
    for(int i=0;i<6;++i) wheel.at(ry(i*pi/3),[&]{
        wheel.plate(i%2?steel:wheel.paint.hull,{1.69f,.27f,0},{1.03f,.23f,.27f},.088f);
        wheel.plate(i%2?iron:wheel.paint.stripe,{2.82f,.62f,0},{.24f,.07f,.32f});
    });
    flywheel=wheel.appendTo(world);
    for(float s:sides) {
        // Keep the gun ring clear and the track shoes visible underneath.
        for(int i=-2;i<=2;++i) {
            Vec3 p{s*3.77f,2.49f,1.51f*i};
            skirts.plate(iron,p,{.52f,.61f,.72f},.15f);
            skirts.plate(i==0?skirts.paint.stripe:steel,p+up*.61f,{.55f,.13f,.62f},.072f);
            for(float z:sides) {
                auto bolt=p+Vec3{.48f*s,.25f,.38f*z};
                skirts.pipe(silver,bolt,bolt+right*(.129f*s),.097f,6);
            }
        }
        auto p=Vec3{s*3.37f,3.24f,2.09f};
        slingTank(packs,p,.67f,1.42f);
        packs.plate(webbing,{p.x,2.81f,-1.15f},{.69f,.22f,1.25f},.13f);
        for(int i=0;i<2;++i)
            packs.plate(i?packs.paint.stripe:canvas,{p.x,3.18f,-1.74f+1.16f*i},{.63f,.34f,.52f},.11f);
        slingTank(truck,{2.78f*s,6.24f,1.59f},.66f,1.95f);
        truck.plate(truck.paint.stripe,{2.78f*s,5.76f,1.59f},{.74f,.17f,2.08f},.13f);
        // Deployed stabilisers and work lights mark an active field refit.
        for(float z:sides) {
            auto foot=Vec3{4.67f*s,.28f,2.54f*z};
            bay.pipe(steel,foot+up*.87f,{s*3.48f,3.23f,foot.z},.23f);
            bay.stack(black,foot-up*.28f,.48f,.64f,.53f);
            bay.stack(hazard,foot,.94f,.34f,.34f);
            bay.stack(amber,foot+up*.94f,.26f,.3f,.23f);
        }
    }
    trackFittings(rails,skirts,packs);
    standard.tracks=rails.appendTo(world);
    foundry.tracks=skirts.appendTo(world);
    convoy.tracks=packs.appendTo(world);
    fieldKit=truck.appendTo(world);
    deployedBay=bay.appendTo(world);
}

void Models::dressSite(Frame& frame,Structure type,Doctrine side,const Mat4& deck,Vec4 tint,
                       bool shadow,bool generating,float time) const {
    emit(frame,fittingsFor(side).sites[int(type)],deck,tint,shadow);
    if(side!=Doctrine::Union || type!=Structure::Factory) return;
    if(generating) tint.w=1;
    const auto rotation=generating?ry(3.1f*time):Mat4{};
    emit(frame,flywheel,deck*T(wheelHub)*rotation,tint,shadow);
    if(generating) emit(frame,generator,deck,tint,shadow);
}
