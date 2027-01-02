// Components that must read from the fixed game camera. They mount on
// existing decks, share the faction mesh and leave all routes unobstructed.
void receiver(Kit& b,Vec3 foot,float side) {
    // Radially canted flat panels with a plated spine and a pair of pick-ups.
    b.stack(navy,foot,1.42f,1.48f,1.08f,8);
    b.stack(b.paint.stripe,foot+up*1.41f,.42f,1.09f,.91f,8);
    b.at(T(foot+up*1.71f)*rz(side*.4f),[&] {
        b.plate(steel,{0,2.38f,0},{.53f,2.73f,2.31f},.23f);
        b.plate(b.paint.hull,{side*.54f,2.48f,0},{.17f,2.41f,2.22f});
        b.plate(navy,{side*.76f,2.53f,0},{.08f,1.9f,1.96f});
        for(int i=0;i<4;i++)
            b.plate(i==3?b.paint.lamp:silver,{side*.87f,1.22f+i*.88f,0},{.036f,.16f,1.73f});
        for(float z:sides) {
            b.plate(b.paint.stripe,{0,3.32f,z*2.35f},{.4f,2.1f,.12f});
            b.plate(b.paint.lamp,{0,5.46f,z*2.35f},{.35f,.13f,.13f});
        }
    });
}

void productionSites(Kit& signal,Kit& mill,Kit& camp,Structure type) {
    if(type==Structure::HQ) {
        for(float s:sides) {
            receiver(signal,{s*10.48f,8.52f,-1.62f},s);
            // The truss carries a steel gallery between the two exhaust towers.
            mill.plate(iron,{s*9.15f,13.07f,.53f},{.51f,4.59f,1.06f});
            mill.pipe(steel,{s*9,13,.4f},{s*5.8f,17.39f,.4f},.41f,6);
            mill.plate(mill.paint.hull,{s*8.46f,17.81f,.43f},{1.31f,.63f,1.35f},.19f);
        }
        mill.plate(iron,{0,17.6f,.37f},{8.27f,.61f,1.02f});
        for(float s:sides) {
            mill.plate(copper,{0,18.19f,.37f+.97f*s},{7.25f,.18f,.18f});
            for(int i=-3;i<=3;i++)
                mill.plate(i?steel:mill.paint.stripe,{i*1.78f,17.56f,.37f+1.09f*s},{.39f,.41f,.1f});
        }
        // A tarpaulin over the operators' roof station sits between the
        // existing receive dish and antenna posts, away from the deck serial.
        awning(camp,{.46f,15.63f,4.44f},3.12f,2.11f,1.54f);
        for(float z:sides) {
            camp.pipe(webbing,{3.4f,17.28f,4.45f+2.01f*z},{6.64f,15.22f,4.45f+2.93f*z},.13f,5);
            camp.plate(steel,{6.64f,15.34f,4.45f+2.93f*z},{.33f,.19f,.32f});
        }
    } else if(type==Structure::Factory) {
        for(float s:sides) {
            // Standard has a pair of swept, finned cooling banks.
            signal.plate(navy,{10.13f*s,.91f,.17f},{1.72f,.42f,5.86f},.32f);
            signal.at(T({s*10.31f,4.82f,.24f})*rz(s*.23f),[&] {
                signal.plate(signal.paint.hull,{},{1.28f,3.92f,5.21f},.68f);
                signal.plate(signal.paint.stripe,{0,3.94f,0},{1.21f,.14f,4.67f});
                for(int i=-3;i<=3;i++)
                    signal.plate(i?navy:signal.paint.lamp,{1.27f*s,1.43f,1.28f*i},{.14f,1.98f,.39f});
            });
            // The mill has a double I-beam portal. The convoy carries spare
            // power drums and a loose refitting kit on removable side skids.
            mill.plate(iron,{s*9.84f,4.41f,-5.22f},{.61f,4.17f,.93f});
            mill.plate(mill.paint.hull,{s*9.84f,8.55f,-5.22f},{.97f,.38f,1.24f});
            mill.pipe(steel,{s*9.84f,8.92f,-5.1f},{s*7,12.3f,3.91f},.48f,6);
            mill.plate(hazard,{s*9.84f,4.42f,-6.22f},{.37f,2.23f,.06f});
            camp.plate(steel,{s*10.56f,.59f,1.24f},{1.78f,.33f,4.68f});
            fieldBox(camp,{s*10.58f,.92f,3.81f},1.53f,1.87f);
            slingTank(camp,{s*10.63f,2.19f,-.79f},1.26f,2.27f);
        }
    } else if(type==Structure::Refinery) {
        // The receiving door and harvester queue face +Z. All new machinery
        // stays on the sides or behind the original processing hall.
        for(float s:sides) {
            const Vec3 p{-10.14f,.46f,s*3.06f};
            signal.stack(navy,p,2.18f,2.11f,1.69f,8);
            signal.stack(silver,p+up*2.18f,3.71f,.89f,1.98f,8);
            signal.stack(signal.paint.hull,p+up*5.89f,4.88f,1.98f,1.98f,8);
            signal.stack(signal.paint.stripe,p+up*9.16f,.74f,2.04f,2.04f,8);
            signal.stack(steel,p+up*10.77f,1.11f,2.02f,.9f,8);
            signal.stack(signal.paint.lamp,p+up*11.88f,.34f,.91f,.91f,8);
            signal.pipe(silver,p+up*8.49f,p+Vec3{5.44f,7.53f,0},.49f,6);
            mill.plate(iron,{-5.88f+s*2.07f,5.24f,-8.77f},{.34f,4.98f,1.72f});
            mill.pipe(steel,{-5.88f+s*2,3.52f,-10.54f},{-5.88f-s*2,9.7f,-10.54f},.22f,6);
            camp.plate(steel,{10.75f*s,.61f,-6.78f},{1.64f,.35f,2.44f});
            fieldBox(camp,{10.75f*s,.96f,-6.78f},1.36f,2.18f);
        }
        // Open-top ore hopper and a sloped enclosed ore feed.
        mill.plate(steel,{-5.89f,10.57f,-8.74f},{3.08f,1.34f,2.63f},.35f);
        mill.plate(mill.paint.hull,{-5.89f,11.98f,-8.74f},{3.43f,.26f,2.97f});
        mill.plate(black,{-5.89f,12.25f,-8.74f},{2.87f,.034f,2.44f});
        mill.at(T({1.63f,6.45f,-8.74f})*rz(-.66f),[&] {
            mill.plate(iron,{},{7.58f,.66f,1.23f});
            for(int i=-4;i<=4;++i)
                mill.plate(i%3?steel:hazard,{i*1.55f,.71f,0},{.27f,.14f,1.28f});
        });
        mill.plate(navy,{7.55f,.97f,-8.74f},{1.25f,.76f,1.61f});
        awning(camp,{-9.08f,.52f,-1.44f},2.91f,5.68f,6.47f);
    }
}

// One moving bridge per construction site. Its normalized span follows
// the two long scaffold rails. The factory tool head runs on a separate rail.
void workshopTools(Kit& bridge,Kit& tool) {
    bridge.plate(iron,{},{1.05f,.37f,.59f});
    for(float s:sides) {
        bridge.plate(hazard,{0,.17f,.62f*s},{.92f,.27f,.075f});
        bridge.plate(steel,{s,.13f,0},{.081f,.61f,1.04f});
        bridge.plate(bridge.paint.lamp,{s,.77f,0},{.06f,.09f,.82f});
    }
    bridge.plate(bridge.paint.hull,{0,.36f,0},{.22f,.65f,.91f});
    for(int i=-2;i<=2;++i)
        bridge.plate(i?steel:bridge.paint.lamp,{.074f*i,1.07f,0},{.022f,.081f,.73f});

    tool.plate(steel,{},{1.38f,.76f,.91f},.24f);
    tool.plate(hazard,{0,.76f,0},{1.27f,.16f,.81f});
    tool.plate(tool.paint.lamp,{0,.07f,-.92f},{.99f,.29f,.07f});
    tool.stack(navy,{0,-1.68f,0},1.09f,.44f,.67f,8);
    tool.stack(tool.paint.lamp,{0,-1.94f,0},.29f,.32f,.45f,8);
    for(float s:sides) {
        tool.pipe(copper,{s*.81f,-.62f,0},{s*.81f,-1.77f,0},.218f,6);
        tool.pipe(steel,{s*.81f,-1.77f,0},{s*.29f,-2.61f,0},.16f,6);
    }
}

void trackFittings(Kit& rail,Kit& plate,Kit& kit) {
    for(float s:sides) {
        // Paired ranging strips, spare tread links and strapped tool rolls
        // sit on the outer fenders, clear of the common turret ring.
        rail.plate(navy,{s*3.58f,2.62f,.72f},{.45f,.34f,2.77f},.19f);
        rail.plate(rail.paint.stripe,{s*3.57f,2.97f,.72f},{.38f,.07f,2.33f});
        rail.plate(rail.paint.lamp,{s*3.58f,2.67f,-2.07f},{.31f,.15f,.055f});
        for(float z:{-.83f,1.57f}) {
            rail.plate(steel,{s*3.58f,3.07f,z},{.44f,.11f,.17f});
            plate.plate(plate.paint.hull,{s*3.77f,3.32f,z},{.48f,.12f,.62f});
            plate.plate(iron,{s*3.77f,3.47f,z},{.23f,.075f,.33f});
        }
        for(float z:{-1.74f,-.58f})
            kit.plate(webbing,{s*3.37f,3.53f,z},{.63f,.067f,.09f});
    }
}
