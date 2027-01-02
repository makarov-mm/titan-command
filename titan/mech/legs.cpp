#include "mech/locomotion.hpp"

namespace titan::mech {

void Tool::pelvis() {
    // Bridge beam under the slew ring. Its ends are the bearings of the
    // reverse rockers or the locking lugs of the crawler's deck.
    rod(iron,-X*2.15f,X*2.15f,.59f,22);
    hull(armor, {{-.81f,0,.03f,1.08f,.69f}, {-.42f,0,0,1.64f,1.14f},
                 {.49f,0,0,1.78f,1.24f}, {.69f,0,0,1.51f,1.11f}});
    lathe(iron,{},Y,{{1.45f,.48f},{1.68f,.61f},{1.68f,.76f},{1.56f,.80f},
                     {1.56f,1.22f},{1.81f,1.26f},{1.81f,1.45f}},36);
    rod(copper,Y*.86f,Y*.92f,1.59f,36);
    rod(power,Y*.95f,Y*.99f,1.581f,36);
    for (int i=0;i<24 && fine;++i)
        at(ry(i*kPi<float>/12.f),[&]{panel(cap,{0,.70f,1.68f},{.071f,.073f,.041f},.013f);});
    for (float s:{-1.f,1.f}) {
        hinge(X*HipOffset*s,s,.87f,.88f,armor);
        hull(shell, {{-.30f,2.01f*s,-.02f,.37f,.94f,.32f,-s*.058f},
                     {.14f,1.99f*s,-.08f,.56f,1.11f,.31f,-s*.092f},
                     {.72f,1.92f*s,-.10f,.58f,1.06f,.32f,-s*.18f},
                     {.91f,1.76f*s,-.07f,.54f,.75f,.33f,-s*.11f}});
        at(T({1.92f*s,.37f,1.002f})*rz(-s*.17f),[&]{
            panel(armor,{}, {.34f,.13f,.069f},.048f);
            panel(accent,Z*.073f,{.26f,.093f,.03f},.022f);
            panel(power,Z*.111f,{.19f,.028f,.012f});
        });
        tube(braids, {{s*.71f,1.32f,1.18f},{s*.91f,1.25f,1.39f},{s*1.25f,1.01f,1.34f},{s*1.44f,.53f,.72f}},.10f);
    }
    shutter({0,.02f,1.188f},1.31f,.69f,5,true);
    at(T({0,.04f,-1.207f})*ry(kPi<float>),[&]{
        panel(iron,{}, {.812f,.246f,.052f},.029f);
        hazard(Z*.054f,1.29f,.19f,9);
        for(float s:{-1.f,1.f}) for(float h:{-.17f,.17f}) rivet({.681f*s,h,.051f},Z,.031f);
    });
}

void Tool::upperLeg(float s) {
    // Heavy box-section rocker and its pair of exposed hydraulic returns.
    rod(joint,-Y*.09f,-Y*Femur,.58f,18);
    hull(iron, {{-3.10f,0,0,.57f,.62f}, {-2.14f,0,.04f,.71f,.71f}, {-.40f,0,0,.78f,.69f}});
    hull(armor, {{-2.61f,0,-.12f,.64f,.68f,.27f,.10f*s}, {-2.28f,0,-.10f,.78f,.76f,.29f,.08f*s},
                 {-1.19f,0,-.16f,.86f,.91f,.30f}, {-.51f,0,-.09f,.77f,.73f,.37f}});
    hull(shell, {{-2.38f,0,-.73f,.46f,.16f},{-2.01f,0,-.83f,.72f,.28f},
                 {-1.13f,0,-.91f,.70f,.33f},{-.64f,0,-.78f,.56f,.27f}});
    at(T({0,-1.62f,-1.176f})*ry(kPi<float>)*rx(.144f),[&]{
        panel(armor,{}, {.46f,.24f,.071f},.032f);
        hazard(Z*.074f,.79f,.25f,6);
        for(float x:{-.341f,.341f}) rivet({x,.186f,.076f},Z,.032f);
    });
    const auto stud = RamTop(s);
    rod(iron,stud-X*s*.35f,stud+X*s*.18f,.255f);
    rivet(stud+X*s*.18f,X*s,.103f);
    for (float x:{-.33f,.33f}) {
        rod(iron,{x,-.60f,.70f},{x,-1.81f,.81f},.21f);
        rod(steel,{x,-1.56f,.79f},{x,-2.91f,.44f},.134f);
        rod(copper,{x,-1.66f,.799f},{x,-1.83f,.807f},.235f);
        if(fine) tube(braids,{{x,-.25f,.42f},{x,-.42f,.79f},{x,-.55f,.845f},
                              {x,-.68f,.874f},{x,-.94f,.75f}},.084f);
    }
    panel(armor,{0,-2.45f,.62f},{.64f,.14f,.177f},.054f);
    panel(power,{0,-2.45f,.801f},{.33f,.027f,.013f});
    if (fine) for(int j=0;j<4;++j)
        panel(cap,{0,-2.56f-.071f*j,-.66f},{.40f,.021f,.088f});
}

void Tool::lowerLeg(float s) {
    // Outboard final drive at the high rear pivot, intake and work lamps
    // visible from the chase camera, forked armor around the shin ram.
    hinge({},s,.90f,.93f,foe ? copper : stripe);
    hull(armor, {{-.87f,0,.56f,.68f,.43f},{-.16f,0,.75f,.94f,.58f,.33f},
                 {.44f,0,.66f,.81f,.52f},{.85f,0,.42f,.62f,.34f}});
    at(T({0,-.02f,1.286f})*rx(.235f),[&]{
        shutter({},1.13f,.68f,5);
        for(float x:{-.436f,.436f}) {
            panel(iron,{x,-.389f,-.076f},{.148f,.084f,.098f},.014f);
            panel(power,{x,-.390f,.028f},{.121f,.044f,.019f});
        }
    });
    rod(steel,-Y*.19f,-Y*Tibia,.47f,20);
    hull(armor, {{-3.18f,0,0,.64f,.55f},{-2.58f,0,.04f,.78f,.69f},
                 {-1.37f,0,.02f,.86f,.77f},{-.35f,0,0,.71f,.71f}});
    const auto stud = RamBottom(s);
    rod(iron,stud-X*s*.26f,stud+X*s*.153f,.196f);
    rivet(stud+X*s*.153f,X*s,.086f);
    rod(iron,CuffTop-.52f*X,CuffTop+.52f*X,.253f);
    for(float side:{-1.f,1.f}) {
        hull(shell, {{-2.92f,.50f*side,-.41f,.25f,.46f,.34f,-s*.13f},
                     {-2.66f,.62f*side,-.41f,.34f,.68f,.32f,-s*.09f},
                     {-1.29f,.63f*side,-.32f,.33f,.71f,.30f,.04f*s},
                     {-.61f,.48f*side,-.34f,.22f,.53f}});
        hull(foe ? iron : armor, {{-2.91f,.64f*side,.35f,.159f,.30f},
            {-2.72f,.71f*side,.42f,.249f,.37f},{-1.65f,.71f*side,.37f,.249f,.41f},{-1.47f,.64f*side,.31f,.16f,.24f}});
        if(fine) {
            panel(cap,{side*.71f,-2.14f,.79f},{.136f,.32f,.038f},.025f);
            for(float q:{-1.f,1.f}) rivet({side*.71f,-2.14f+q*.219f,.827f},Z);
            tube(braids, {{side*.41f,-.32f,.28f},{side*.52f,-.61f,.84f},{side*.58f,-.89f,.88f},
                {side*.56f,-1.21f,.82f},{side*.64f,-1.71f,.51f}},.081f);
        }
    }
    hull(accent, {{-3.14f,0,-.36f,.61f,.48f,.34f,-s*.12f},
                  {-2.91f,0,-.35f,.82f,.66f,.34f,-s*.13f},{-2.72f,0,-.30f,.86f,.68f,.32f,-s*.09f}});
    at(T({s*.945f,-2.03f,-.33f})*ry(s*kPi<float>*.5f),[&]{
        panel(armor,{}, {.41f,.31f,.055f},.036f);
        serial(Z*.058f,.453f,foe ? 42 : 7,white);
        clampPlate({0,-.422f,.006f},.60f);
    });
    at(T({0,-1.86f,.72f})*rx(.04f),[&]{
        panel(iron,{}, {.409f,.51f,.065f},.055f);
        chevrons({0,.01f,.067f},.298f,white);
        clampPlate({0,-.31f,.069f},.505f);
    });
}

void Tool::shoe(float s) {
    // Short, wide four-corner ground shoe. The cast saddle carries two
    // splayed leading blocks, separate trailing pads and a heel bumper.
    hinge(Y*Ankle,s,.55f,.98f,armor);
    hull(iron, {{.16f,0,-.09f,.88f,1.51f},{.48f,0,-.09f,1.09f,1.61f},
                {.76f,0,-.12f,.91f,1.38f},{1.04f,0,-.16f,.69f,.76f}});
    rod(iron,CuffBottom-.70f*X,CuffBottom+.70f*X,.237f);
    panel(armor,{0,.41f,1.28f},{1.09f,.27f,.42f},.11f);
    panel(seal,{0,.153f,1.291f},{1.08f,.153f,.44f},.055f);
    hazard({0,.411f,1.71f},1.62f,.235f,8);
    for(float side:{-1.f,1.f}) {
        const float x = side*.607f;
        hull(armor, {{.067f,x,-.92f,.51f,1.14f,.22f},{.31f,x,-.98f,.58f,1.19f,.23f},
                     {.52f,x,-.93f,.54f,1.07f,.27f},{.81f,x,-.66f,.42f,.71f}});
        hull(shell, {{.39f,x,-1.14f,.51f,.96f,.27f},{.61f,x,-.99f,.49f,.88f},
                     {.85f,x*.89f,-.90f,.42f,.58f},{.97f,x*.78f,-.84f,.30f,.41f}});
        panel(iron,{x,.38f,-2.102f},{.39f,.128f,.075f},.063f);
        if (fine) {
            for(float q:{-.23f,.23f}) rivet({x+q,.36f,-2.17f},-Z,.06f);
            at(T({x,.731f,-1.72f})*ry(kPi<float>)*rx(-.91f),[&]{clampPlate({},.574f);});
            for(int j=0;j<9;++j)
                panel(seal,{x,.094f,-1.94f+j*.308f},{.50f,.094f,.126f},.027f);
        } else panel(seal,{x,.079f,-.76f},{.503f,.079f,1.30f});
        panel(iron,{1.f*side,.361f,.45f},{.119f,.29f,.326f},.051f);
        if(fine) at(T({1.11f*side,.35f,.45f}) * ry(side*kPi<float>*.5f),[&]{
            panel(joint,{}, {.212f,.157f,.026f},.015f);
            for(float dx:{-.122f,.122f}) rivet({dx,0,.026f},Z,.053f);
        });
    }
}
namespace {
// Reinforcement kit. The same load-bearing struts remain visible below the
// bolt-on ballistic fairings, roller covers and widening sole plates.
void reinforce(Tool& t, Link part, float s) {
    constexpr float pi = kPi<float>;
    if (part==HeavyThighL || part==HeavyThighR) {
        t.hull(t.armor, {{-2.85f,.25f*s,-.79f,.79f,.38f},{-2.45f,.34f*s,-.86f,1.05f,.58f},
                         {-1.16f,.31f*s,-.94f,1.11f,.66f},{-.43f,.21f*s,-.87f,.92f,.50f}});
        t.hull(t.shell, {{-2.68f,.36f*s,-1.15f,.76f,.30f,.39f,-s*.25f},
                         {-2.29f,.42f*s,-1.23f,.95f,.48f,.36f,-s*.18f},
                         {-1.07f,.40f*s,-1.25f,1.02f,.51f,.31f,-s*.14f},
                         {-.71f,.27f*s,-1.17f,.91f,.41f,.21f,-s*.11f}});
        t.at(T({s*.41f,-1.69f,-1.747f})*ry(pi)*rx(.043f),[&]{
            t.panel(t.accent,{}, {.612f,.286f,.046f},.036f);
            t.hazard(Z*.054f,1.06f,.274f,7);
            for (float j:{-.425f,.425f}) t.rivet({j,.206f,.058f},Z);
        });
        t.rod(t.iron, {s*.65f,-2.31f,-.41f},{s*1.35f,-2.31f,-.41f},.38f,16);
        t.rod(t.stripe,{s*1.32f,-2.31f,-.41f},{s*1.40f,-2.31f,-.41f},.27f,12);
        t.rod(t.joint, {s*1.395f,-2.31f,-.41f},{s*1.44f,-2.31f,-.41f},.19f,6);
    } else if (part==HeavyShinL || part==HeavyShinR) {
        // Canted glacis over the exposed ram, rear vent stack and protruding drive cap.
        t.hull(t.iron, {{-2.89f,.09f*s,-.81f,.82f,.56f},{-2.17f,.13f*s,-.97f,1.11f,.69f},
                        {-.92f,.11f*s,-.93f,1.12f,.58f},{-.52f,.11f*s,-.81f,.87f,.44f}});
        t.hull(t.shell, {{-2.77f,.18f*s,-1.17f,.89f,.49f,.31f,s*.24f},
                         {-2.11f,.27f*s,-1.31f,1.11f,.56f,.31f,s*.16f},
                         {-1.15f,.25f*s,-1.19f,1.09f,.51f,.29f,s*.08f},
                         {-.89f,.19f*s,-1.07f,.90f,.41f}});
        t.at(T({.24f*s,-1.84f,-1.836f})*ry(pi)*rx(-.16f),[&]{
            t.panel(t.armor,{}, {.64f,.337f,.068f},.048f);
            t.serial(Z*.072f,.526f,t.foe?42:7,t.white);
            for(float q:{-.53f,.53f}) for(float h:{-.235f,.235f}) t.rivet({q,h,.076f},Z);
        });
        t.hull(t.armor, {{-1.11f,.14f*s,.81f,.93f,.59f},{-.51f,.21f*s,1.05f,1.10f,.70f},
                         {.60f,.18f*s,.94f,1.04f,.65f},{1.09f,.09f*s,.70f,.89f,.49f}});
        t.at(T({.19f*s,-.06f,1.669f})*rx(.143f),[&]{
            t.shutter({},1.44f,.813f,6,true);
            t.panel(t.stripe,{0,.497f,.04f},{.70f,.046f,.06f},.018f);
        });
        t.rod(t.iron,X*s*.87f,X*s*1.20f,1.02f,24);
        t.rod(t.armor,X*s*1.18f,X*s*1.42f,.90f,12,.84f);
        t.rod(t.stripe,X*s*1.416f,X*s*1.45f,.673f,24);
        t.rod(t.coal,X*s*1.44f,X*s*1.47f,.52f,24);
        t.rod(t.cap,X*s*1.46f,X*s*1.59f,.36f,6,.338f);
        for(int i=0;i<8;i++) {
            const float a = pi*.25f*i;
            t.rivet({s*1.427f,.757f*std::cos(a),.757f*std::sin(a)},X*s,.052f);
        }
    } else {
        for(float q:{-1.f,1.f}) {
            t.hull(t.armor, {{.083f,q*1.184f,-.13f,.256f,1.917f},{.367f,q*1.20f,-.236f,.343f,2.079f},
                {.66f,q*1.175f,-.22f,.33f,1.774f},{.917f,q*1.085f,-.11f,.261f,1.17f}});
            t.panel(t.seal,{q*1.26f,.09f,-.18f},{.215f,.09f,1.875f},.02f);
            t.panel(t.accent,{q*1.438f,.423f,-.223f},{.122f,.123f,1.33f},.062f);
            for(int j=0;j<4;++j)
                t.rivet({q*1.556f,.417f,-1.36f+j*.745f},X*q,.072f);
        }
        t.panel(t.iron,{0,.379f,-2.16f},{1.30f,.286f,.248f},.105f);
        for(int i=-2; i<=2; ++i)
            t.at(T({.483f*i,.316f,-2.42f})*rx(-.52f),[&]{
                t.panel(t.cap,{}, {.166f,.239f,.137f},.055f);
            });
    }
}

// The end wheels carry repeating articulated tread plates. The exposed
// straight run translates by one pitch and recycles behind the last tooth.
// The upper return runs under a continuous armor skirt.
void grouser(Tool& t, bool straight) {
    // The moving belt laps the first shoe on the sprocket. Recess its
    // side faces so the two shoes never present the same end plate.
    t.panel(t.iron,{}, {straight?1.115f:1.135f,.105f,.165f});
    if (t.fine) {
        for(float s:{-1.f,1.f}) {
            t.at(T({s*.522f,-.135f,0})*ry(s*.109f),[&]{
                t.panel(t.seal,{}, {.503f,straight?.065f:.052f,.100f});
            });
            t.panel(t.cap,{s*(straight?1.045f:1.065f),-.124f,0},{.068f,.047f,.092f});
        }
        const float pin=straight?1.155f:1.175f;
        t.rod(t.joint,{-pin,.021f,.152f},{pin,.021f,.152f},.069f,6);
    } else {
        t.panel(t.seal,{0,-.135f,0},{straight?1.045f:1.065f,straight?.065f:.052f,.105f});
    }
}

void wheel(Tool& t, float s, bool roller, bool rear) {
    const Vec3 out = X*s;
    const float r = roller ? .525f : 1.f;
    t.rod(t.seal, out*(-1.021f), out*1.027f, r*.985f, 30);
    t.rod(t.iron, out*1.006f, out*1.097f, r*.852f, 26, r*.805f);
    t.rod(rear?t.accent:t.armor, out*1.09f, out*1.128f, r*.712f, 24);
    t.rod(t.coal, out*1.111f, out*1.132f, r*.584f, 24);
    if (!roller) {
        for (int j=0;j<Teeth;++j) {
            t.at(rx(j*2.f*kPi<float>/Teeth)*T(-Y*SprocketRadius),[&]{
                grouser(t,false);
            });
        }
        t.rod(t.iron, out*(-1.029f),out*(-1.063f),.813f,24);
        t.rod(t.armor,out*(-1.059f),out*(-1.112f),.598f,16);
    }
    for (int j=0;j<6;++j) {
        t.at(rx(j*kPi<float>/3.f),[&]{
            t.panel(t.iron, out*1.143f+Y*(r*.427f),{.057f,r*.225f,r*.087f}, .019f);
            t.rivet(out*1.202f+Y*(r*.534f),out,.048f*r);
            if(t.fine && !roller) {
                t.panel(t.soot,out*1.097f+Y*.755f,{.009f,.044f,.137f});
                t.rivet(out*1.134f+Y*.664f,out,.043f);
            }
        });
    }
    t.rod(t.cap,out*1.135f,out*1.224f,r*.313f,14,r*.281f);
    t.rod(t.iron,out*1.219f,out*1.254f,r*.218f,6);
    t.rod(t.copper,out*1.248f,out*1.273f,r*.115f,8);
}

void crawler(Tool& t) {
    const float pi=kPi<float>;
    t.hull(t.iron, {{.56f,0,0,1.34f,2.77f},{.93f,0,0,1.79f,3.53f},
                    {2.07f,0,0,2.17f,3.98f},{2.63f,0,0,1.96f,3.75f}});
    t.hull(t.armor, {{2.31f,0,.24f,2.62f,3.35f},{2.71f,0,0,2.40f,3.79f},
                     {3.43f,0,0,1.91f,2.70f},{3.74f,0,0,1.34f,2.09f}});
    t.rod(t.iron,Y*3.23f,Y*3.72f,2.32f,24);
    t.rod(t.coal,Y*3.69f,Y*3.79f,2.19f,32);
    t.rod(t.stripe,Y*3.784f,Y*3.837f,1.98f,32);
    t.shutter({0,1.58f,3.808f},2.12f,.943f,7,true);
    t.hazard({0,2.21f,3.934f},2.02f,.173f,11);
    t.at(T({0,1.85f,-3.919f})*ry(pi)*rx(-.355f),[&] {
        t.panel(t.armor,{}, {1.19f,.607f,.151f},.11f);
        t.chevrons(Z*.155f,.367f,t.white);
        for(float s:{-1.f,1.f}) {
            t.clampPlate({.821f*s,.186f,.158f},.552f);
            t.hazard({.768f*s,-.193f,.163f},.662f,.146f,5);
        }
    });
    for(float side:{-1.f,1.f}) {
        t.at(T(X*TrackGauge*side),[&] {
            // Fixed underframe, tensioner, sprung bogies and side skirts.
            t.panel(t.joint,{0,1.45f,0},{.926f,.769f,3.028f},.21f);
            t.panel(t.seal,{0,.327f,0},{1.022f,.099f,HalfRun});
            t.panel(t.iron,{0,1.92f,0},{1.105f,.156f,3.018f},.079f);
            for(float q:{-1.f,1.f}) {
                const Vec3 axle{0,.91f,q*1.157f};
                t.rod(t.seal,axle-X*.89f,axle+X*.89f,.516f,18);
                t.rod(t.iron,axle+X*.88f*side,axle+X*1.065f*side,.462f,16,.446f);
                t.rod(t.armor,axle+X*1.06f*side,axle+X*1.16f*side,.307f,12);
                t.rod(t.cap,axle+X*1.137f*side,axle+X*1.229f*side,.174f,8);
                t.at(T(axle+Vec3{1.033f*side,.451f,q*.118f})*rx(.27f*q),[&]{
                    t.panel(t.armor,{}, {.122f,.480f,.12f},.055f);
                });
                t.rod(t.iron,{-side*1.72f,AxleHeight,q*HalfRun},{0,AxleHeight,q*HalfRun},.316f,18);
            }
            t.hull(t.armor, {{2.03f,0,0,1.17f,2.46f,.15f},{2.46f,0,0,1.27f,3.91f,.18f},
                             {2.78f,0,0,1.24f,3.77f,.18f},{3.22f,0,0,.84f,2.95f,.25f}});
            for(int i=-2; i<=2; ++i) {
                t.at(T({side*1.20f,2.202f,float(i)*1.358f})*ry(side*pi*.5f),[&]{
                    const Color c=i==-1?t.accent:t.shell;
                    t.hull(c, {{-.692f,0,.006f,.481f,.135f},{-.476f,0,.056f,.657f,.18f},
                               {.334f,0,.044f,.655f,.16f},{.535f,0,-.099f,.578f,.206f}});
                    t.panel(t.iron,{0,.222f,.218f},{.435f,.071f,.077f},.026f);
                    if (i==0) t.serial({0,-.193f,.235f},.42f,t.foe?42:7,t.foe?t.white:t.armor);
                    else if (i==2 || i==-2) t.hazard({0,-.164f,.239f},.949f,.212f,6);
                    else t.clampPlate({0,-.16f,.238f},.712f);
                    for(float q:{-1.f,1.f}) for(float h:{-.386f,.33f})
                        t.rivet({.52f*q,h,h<0?.239f:.201f},Z,.044f);
                });
            }
            for (float end:{-1.f,1.f}) {
                t.at(T({0,2.67f,3.638f*end})*ry(end<0?pi:0.f),[&]{
                    t.panel(t.shell,{}, {.973f,.264f,.403f},.12f);
                    t.panel(t.armor,{0,.008f,.403f},{.768f,.169f,.066f},.033f);
                    t.hazard({0,0,.478f},.72f,.175f,5);
                    for(float q:{-1.f,1.f}) t.jewel({.568f*q,0,.464f},.146f,end<0?t.power:t.stripe);
                });
                if(t.fine) {
                    t.at(T({.144f*side,3.199f,end*2.166f})*rx(-pi*.5f),[&]{
                        t.shutter({},1.054f,1.26f,8);
                    });
                }
            }
        });
    }
}
} // namespace

void driveGeometry(Tool& t, Link part) {
    const float s = ((part-ThighL)&1) ? 1.f : -1.f;
    switch(part) {
    case Pelvis: t.pelvis(); break;
    case ThighL: case ThighR: t.upperLeg(s); break;
    case ShinL: case ShinR: t.lowerLeg(s); break;
    case ShoeL: case ShoeR: t.shoe(s); break;
    case CaseL: case CaseR: t.ram(1.09f,.169f,true); break;
    case PlungerL: case PlungerR: t.ram(1.05f,.106f,false); break;
    case SleeveL: case SleeveR:
        t.rod(t.cap,{},-Y*(2*SleeveHalf),.136f,16);
        t.rod(t.copper,-Y*1.021f,-Y*1.11f,.149f,16);
        break;
    case HeelL: case HeelR: t.ram(2.11f,.223f,true); break;
    case RodL: case RodR: t.ram(1.94f,.144f,false); break;
    case HeavyThighL: case HeavyThighR: case HeavyShinL: case HeavyShinR: case HeavyShoeL: case HeavyShoeR:
        reinforce(t,part,s); break;
    case Crawler: crawler(t); break;
    case BeltL: case BeltR:
        for(int i=1;i<=16;++i)
            t.at(T({0,AxleHeight-SprocketRadius,-HalfRun+i*Pitch}),[&]{grouser(t,true);});
        break;
    case IdlerL: case IdlerR: case DriveL: case DriveR: case RollerL: case RollerR:
        wheel(t, ((part-BeltL)&1)?1.f:-1.f, part>=RollerL, part==DriveL||part==DriveR);
        break;
    default: break;
    }
}

} // namespace titan::mech
