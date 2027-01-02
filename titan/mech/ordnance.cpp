#include "mech/foundry.hpp"

namespace titan::mech {

void Tool::cradle(float s) {
    // Drop-in weapon cassettes share only the elevation bearing, rear
    // gearbox and coolant return. Both units have a clear forward bore.
    hull(armor,{{-1.026f,0,-.139f,.611f,1.123f,.288f},
                {-.671f,0,-.098f,.934f,1.557f,.226f},
                {.503f,0,-.078f,.958f,1.574f,.218f},
                {1.069f,0,.074f,.73f,1.241f,.325f}});
    hinge({s*.748f,0,.226f},s,.785f,.365f,foe ? copper : stripe);
    panel(iron,{0,-.066f,1.414f},{.71f,.64f,.254f},.155f);
    shutter({0,-.057f,1.692f},1.066f,.806f,6,true);
    hazard({0,-.579f,1.692f},.81f,.15f,6);
    // Staggered cowling along the upper third, split at the service doors.
    hull(shell,{{.336f,0,-.147f,.991f,1.428f,.22f},
                {.694f,0,-.089f,1.039f,1.523f,.232f},
                {1.087f,0,.078f,.841f,1.268f,.239f},
                {1.174f,0,.093f,.719f,1.116f}});
    at(T({0,1.173f,.17f}) * rx(-kPi<float>*.5f),[&]{
        shutter({},1.014f,1.044f,5);
        for(float u:{-.566f,.566f})for(float q:{-.699f,.699f})rivet({u,q,0},Z);
    });
    hull(foe ? stripe : accent,{{.658f,.217f*s,-.218f,.171f,1.421f},
                             {1.095f,.217f*s,-.063f,.171f,1.197f},
                             {1.197f,.217f*s,-.014f,.171f,1.043f}});
    at(T({s*1.011f,.069f,-1.082f})*ry(s*kPi<float>*.5f),[&]{
        panel(foe ? shell : accent,{}, {.467f,.629f,.1f},.083f);
        chevrons({0,.102f,.109f},.306f,foe ? stripe : white);
        for(float x:{-.331f,.331f}) for(float h:{-.493f,.493f}) rivet({x,h,.094f},Z,.041f);
    });
    if(fine){
        tube(cap,{{s*.613f,.687f,.976f},{s*.716f,.774f,1.306f},
              {s*.591f,.772f,1.483f},{s*.41f,.825f,1.481f},
              {s*.367f,.865f,1.422f},{s*.373f,.895f,1.063f}},.056f);
        for(float q:{-.12f,.12f}){
            tube(q<0 ? braids : iron,{{s*(.65f+q),-.114f,1.273f},
                {s*(.73f+q),-.429f,1.59f},{s*(.678f+q),-.831f,1.497f},
                {s*(.496f+q),-1.027f,1.193f},{s*(.397f+q),-.954f,.769f}},.091f);
        }
    }
    lathe(iron,{},-Z, {{.601f,1.353f},{.941f,1.471f},{.941f,1.682f},
                     {.893f,1.781f},{.851f,2.104f},{.787f,2.212f},
                     {.698f,2.231f},{.665f,2.069f}},36);
    lathe(foe ? stripe : accent,{},-Z, {{.891f,1.838f},{.906f,1.874f},
                     {.891f,2.008f},{.857f,2.045f}},32);
    if(fine) for(unsigned i=0;i<12;++i){
        at(rz(i*kPi<float>/6),[&]{panel(cap,{0,.903f,-1.584f},{.086f,.076f,.141f},.022f);});
    }
}

void Tool::rotary() {
    rod(joint,-Z*1.35f,-Z*4.200f,.226f,20);
    for(int k=0;k<6;++k) {
        at(rz(k*kPi<float>/3)*T({0,.435f,0}),[&] {
            rod(iron,-Z*1.46f,-Z*4.190f,.131f,14);
            rod(cap,-Z*2.62f,-Z*3.760f,.143f,14);
            if (fine) {
                // The turned lip and recessed liner leave a real cavity.
                lathe(iron,{},-Z, {{.137f,4.083f},{.188f,4.132f},{.188f,4.265f},
                    {.16f,4.285f},{.16f,4.320f},{.191f,4.340f},{.191f,4.390f}},20);
                lathe(cap,{},-Z, {{.191f,4.390f},{.171f,4.420f},{.139f,4.420f},{.126f,4.406f}},20);
                lathe(soot,{},-Z, {{.126f,4.406f},{.119f,4.326f},{.12f,4.198f},{0,4.198f}},20);
                lathe(copper,{},-Z, {{.162f,4.279f},{.169f,4.287f},{.169f,4.325f}},20);
                for(int n=0;n<3;++n) {
                    const float z=2.70f+.107f*n;
                    rod(iron,-Z*z,-Z*(z+.041f),.16f,16);
                }
            } else {
                rod(iron,-Z*4.090f,-Z*4.390f,.188f,14);
                rod(cap,-Z*4.360f,-Z*4.420f,.189f,14,.167f);
                rod(soot,-Z*4.410f,-Z*4.429f,.127f,14);
            }
        });
    }
    for(float z:{2.702f,4.010f}) {
        rod(iron,-Z*(z-.109f),-Z*(z+.104f),.687f,32);
        rod(cap,-Z*(z-.041f),-Z*(z+.044f),.696f,32);
    }
    if(fine) for(int j=0;j<6;++j) {
        at(rz((j+.5f)*kPi<float>/3),[&] {
            panel(copper,{0,.572f,-3.372f},{.048f,.047f,.679f},.022f);
        });
    }
}

void Tool::laser(float s) {
    // Broad square optical jacket with a split heat sink and a deep
    // resonator. Neon strips on the rear keep the kit identifiable in play.
    const Color lens=coat(Arc,foe ? Vec3{1,.143f,.012f} : Vec3{.015f,.81f,.96f});
    rod(iron,-Z*1.49f,-Z*3.786f,.58f,18);
    rod(lens,-Z*2.176f,-Z*3.797f,.611f,18);
    for(int j=0;j<6;++j) {
        const float z=-2.214f-.249f*j;
        panel(armor,{0,0,z},{.784f,.742f,.095f},.082f);
        panel(iron,{0,0,z-.066f},{.806f,.765f,.037f},.031f);
    }
    for(float side:{-1.f,1.f}){
        panel(shell,{0,.735f*side,-3.024f},{.594f,.183f,1.103f},.136f);
        panel(armor,{0,.897f*side,-3.233f},{.292f,.066f,.64f},.055f);
        panel(lens,{0,.961f*side,-3.194f},{.128f,.017f,.574f});
        rod(copper,{side*.658f,.404f,-2.015f},{side*.658f,.404f,-3.912f},.061f,10);
    }
    panel(joint,{0,0,-3.861f},{.815f,.801f,.219f},.146f);
    panel(steel,{0,0,-4.051f},{.732f,.703f,.055f},.049f);
    panel(soot,{0,0,-4.116f},{.644f,.572f,.042f},.028f);
    panel(lens,{0,0,-4.153f},{.518f,.201f,.027f},.024f);
    panel(coat(Lamp),{0,0,-4.176f},{.366f,.049f,.016f});
    for(float d:{-1.f,1.f}){
        panel(copper,{0,d*.323f,-4.172f},{.548f,.044f,.054f},.043f);
        panel(iron,{0,d*.456f,-4.153f},{.541f,.061f,.034f},.021f);
    }
    // Side capacitors bolted to the standard interface, each with a
    // chamfered conductive collar visible at both ends.
    for(float h:{-.272f,.272f}){
        const Vec3 p{s*1.119f,h,.436f};
        rod(armor,p-Z*1.027f,p+Z*1.209f,.251f,14);
        rod(lens,p-Z*.839f,p+Z*1.283f,.193f,14);
        for(float z:{-.874f,.031f,1.136f})
            rod(copper,p+Z*z,p+Z*(z+.091f),.268f,14);
        rod(lens,p+Z*1.191f,p+Z*1.276f,.217f,14);
        rod(cap,p+Z*1.267f,p+Z*1.31f,.107f,12);
        panel(lens,p+X*(.253f*s),{.024f,.061f,.644f});
    }
    tube(iron,{{1.11f*s,.263f,-.559f},{1.042f*s,.265f,-1.63f},
                   {.92f*s,.421f,-2.017f},{.647f*s,.42f,-2.451f}},.085f);
}

void Tool::rack() {
    // One cross-pin supports either the four-cell cassette or the
    // hydraulic recoil saddle. Bearing cheeks stay fixed to the roof.
    rod(iron,-X*1.311f,X*1.311f,.327f,24);
    for(float s:{-1.f,1.f}){
        rod(copper,X*(s*.87f),X*(s*.955f),.411f,20);
        panel(armor,{s*.81f,0,.014f},{.117f,.468f,.779f},.103f);
    }
}

void Tool::missiles() {
    // Outdoor sealed box launcher with individually collared tubes. Four
    // ports are on the physical launch line x = ±0.44 and ±1.32 metres.
    panel(armor,{0,0,-.071f},{1.996f,.739f,1.263f},.203f);
    panel(iron,{0,0,-1.256f},{1.936f,.613f,.131f},.113f);
    hull(shell,{{.182f,0,-.069f,2.107f,1.245f,.09f},
                {.618f,0,-.041f,2.097f,1.259f,.09f},
                {.797f,0,.014f,1.931f,1.098f,.13f}});
    for(int i=0;i<4;++i){
        const float x=(i-1.5f)*.88f;
        const Vec3 p{x,0,-1.334f};
        rod(soot,p+Z*.046f,p-Z*.081f,.417f,20);
        lathe(cap,p,-Z,{{.415f,.014f},{.415f,.116f},{.381f,.159f},
                          {.345f,.159f},{.337f,.029f}},20);
        rod(foe ? stripe : white,p-Z*.043f,p-Z*.209f,.268f,16,.129f);
        rod(accent,p-Z*.204f,p-Z*.264f,.136f,16,.041f);
        rod(coal,{x,0,1.131f},{x,0,1.312f},.391f,16);
        shutter({x,0,1.311f},.634f,.503f,4);
        panel(iron,{x,.789f,.04f},{.388f,.055f,.841f},.037f);
        panel(armor,{x,.854f,.038f},{.322f,.024f,.796f});
        if(fine)for(float t:{-.22f,.22f})for(float q:{-.621f,.621f})
            rivet({x+t,.881f,q},Y,.043f);
    }
    for(float s:{-1.f,1.f}) {
        panel(foe ? stripe : accent,{s*1.979f,.056f,-.054f},{.167f,.637f,1.206f},.118f);
        at(T({s*2.145f,.104f,-.039f})*ry(s*kPi<float>*.5f),[&]{
            panel(armor,{}, {.754f,.342f,.034f},.028f);
            serial(Z*.039f,.474f,4,white);
            for(float q:{-1.f,1.f})rivet(X*(.58f*q)+Z*.04f,Z,.057f);
        });
    }
    hazard({0,-.528f,1.208f},2.974f,.134f,16);
}

void Tool::breech() {
    hull(armor,{{-.688f,0,-.354f,.598f,.984f},
                {-.387f,0,-.249f,.843f,1.232f,.174f},
                {.527f,0,-.243f,.836f,1.239f,.183f},
                {.817f,0,-.218f,.601f,.951f}});
    hull(shell,{{.122f,0,-.389f,.905f,1.126f},
                {.657f,0,-.382f,.916f,1.146f},
                {.898f,0,-.287f,.638f,.921f}});
    panel(iron,{0,.029f,.931f},{.684f,.58f,.223f},.153f);
    rod(joint,Z*1.048f,Z*1.187f,.472f,18);
    rod(foe ? stripe : accent,Z*1.179f,Z*1.219f,.39f,16);
    rod(iron,Z*1.214f,Z*1.244f,.319f,12);
    hazard({0,0,1.255f},.511f,.166f,4);
    for(float s:{-1.f,1.f}){
        const Vec3 p{s*.587f,.224f,0};
        rod(iron,p,p-Z*2.432f,.177f,16);
        rod(copper,p-Z*1.634f,p-Z*1.753f,.203f,16);
        rod(steel,p-Z*1.72f,p-Z*3.289f,.117f,16);
        panel(armor,{s*.79f,.14f,-1.343f},{.131f,.486f,.506f},.102f);
        if(fine){
            tube(cap,{{s*.406f,.74f,-.762f},{s*.434f,1.018f,-.699f},
                {s*.439f,1.056f,-.592f},{s*.438f,1.056f,.057f},
                {s*.434f,.996f,.182f},{s*.427f,.758f,.214f}},.059f);
        }
    }
    at(T({0,.909f,-.26f}) * rx(-kPi<float>*.5f),[&]{
        shutter({},.674f,1.222f,7);
    });
}

void Tool::barrel() {
    // Sliding barrel sleeve and recoil rod yoke. The large angular brake
    // uses spaced pairs of baffles with open lateral gas paths.
    rod(iron,-Z*.475f,-Z*3.285f,.501f,28,.443f);
    rod(cap,-Z*2.943f,-Z*6.546f,.416f,28,.309f);
    panel(armor,{0,.053f,-3.167f},{.739f,.516f,.234f},.156f);
    rod(foe ? stripe : accent,-Z*3.347f,-Z*3.744f,.492f,28);
    rod(iron,-Z*3.735f,-Z*5.859f,.469f,28,.394f);
    for(float z:{3.824f,4.087f,4.349f,5.699f,6.037f}) {
        rod(z<5.f ? cap : copper,-Z*z,-Z*(z+.096f),z<5.f ? .49f : .411f,24);
    }
    for(float s:{-1.f,1.f}) {
        panel(shell,{s*.385f,.056f,-4.975f},{.113f,.228f,.739f},.091f);
        panel(iron,{0,s*.392f,-6.808f},{.639f,.146f,.613f},.096f);
    }
    rod(armor,-Z*6.227f,-Z*6.412f,.617f,8);
    rod(soot,-Z*6.333f,-Z*7.201f,.376f,20);
    for(float z:{6.641f,7.088f}){
        panel(iron,{0,0,-z},{.718f,.448f,.093f},.081f);
    }
    lathe(cap,{},-Z, {{.469f,7.082f},{.51f,7.153f},{.51f,7.323f},
                       {.458f,7.393f},{.358f,7.393f},{.327f,7.167f}},28);
    rod(soot,-Z*7.121f,-Z*7.252f,.352f,20);
    lathe(iron,{},-Z,{{.517f,7.179f},{.517f,7.278f},{.512f,7.302f}},28);
}
} // namespace titan::mech
