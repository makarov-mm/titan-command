#include "mech/foundry.hpp"

namespace titan::mech {

// A recessed optical bench lives in the dark seam between the upper
// glacis and the bumper. Its only degree of freedom is vertical tracking.
void Tool::sensors() {
    at(ry(kPi<float>), [&] {
        panel(coal, {}, {1.56f,.409f,.27f},.12f);
        panel(visor, Z*.272f, {1.43f,.342f,.085f},.068f);
        const float side=foe ? -1.f : 1.f;
        const Vec3 scope{-.72f*side, 0, .35f};
        // Offset stabilized objective, two small range apertures and the
        // narrow tracking slit are mounted behind the same protective lip.
        rod(iron,scope-Z*.05f,scope+Z*.102f,.346f,24);
        rod(seal,scope+Z*.10f,scope+Z*.146f,.302f,28);
        lathe(copper,scope,Z,{{.301f,.112f},{.292f,.16f},{.258f,.16f},{.249f,.12f}},28);
        jewel(scope+Z*.109f,.241f,power);
        jewel({-1.169f*side,.107f,.362f},.108f,power);
        jewel({-1.169f*side,-.11f,.362f},.082f,visor);
        panel(coal,{.479f*side,.009f,.366f},{.784f,.17f,.039f},.036f);
        panel(power,{.479f*side,.056f,.408f},{.732f,.059f,.024f},.016f);
        for(int i=0;i<5;++i){
            const float dx=side*(.078f+.241f*i);
            panel(i<2 ? power : iron,{dx,-.084f,.41f},{.086f,.021f,.017f});
        }
        if(fine) for(float s:{-1.f,1.f}) for(float h:{-.229f,.229f})
            rivet({s*1.351f,h,.346f},Z,.038f);
    });
}

void Tool::platform() {
    // Cast rotating bearing and a separate bolted adapter at the joint to
    // the undercarriage. The deck is a wedge, broadest just above its keel.
    rod(joint,-Y*.137f,Y*.513f,1.72f,36);
    lathe(iron,{},Y,{{1.55f,-.163f},{1.91f,-.047f},{1.93f,.086f},{1.78f,.142f},{1.78f,.31f}},44);
    if(fine)for(int j=0;j<28;++j){
        at(ry(j*kPi<float>/14.f),[&]{
            panel(j%4==0 ? copper : cap,{0,.17f,1.803f},{.117f,.084f,.056f},.013f);
        });
    }
    hull(armor,{{.025f,0,.147f,1.73f,1.44f,.42f},
                {.336f,0,.064f,2.38f,2.04f,.36f},
                {.883f,0,.028f,2.854f,2.41f,.254f},
                {2.01f,0,.032f,2.99f,2.411f,.184f},
                {2.76f,0,.097f,2.79f,2.28f,.22f},
                {3.17f,0,.234f,2.432f,1.911f,.255f}});
    // A real gap across the front lets the optics pivot well inside the
    // two fixed lips. It also keeps the undercut in the far silhouette.
    hull(joint,{{1.012f,0,-1.99f,1.72f,.584f},
                {2.244f,0,-1.96f,1.82f,.551f}});
    hull(shell,{{.328f,0,-1.673f,1.61f,.69f},
                {.77f,0,-1.908f,2.26f,1.057f,.213f},
                {1.005f,0,-1.955f,2.25f,1.171f,.192f},
                {1.109f,0,-1.974f,2.161f,1.111f,.184f}});
    hull(armor,{{1.037f,0,-2.36f,1.78f,.739f,.129f},
                {1.186f,0,-2.351f,1.714f,.706f,.15f}});
    at(T({0,.833f,-2.996f})*ry(kPi<float>)*rx(-.47f),[&]{
        panel(armor,{}, {1.20f,.172f,.061f},.052f);
        hazard(Z*.063f,1.71f,.194f,11);
        for(float s:{-1.f,1.f})rivet({s*1.064f,0,.061f},Z,.063f);
    });
    // Folded roof plate. The front facet projects over the armored glass.
    const float prow=foe ? -3.25f : -3.367f;
    hull(iron,{{2.052f,0,-1.618f,1.87f,1.563f,.178f},
               {2.176f,0,-1.652f,2.04f,1.676f,.189f}});
    hull(shell,{{2.145f,0,-1.631f,2.062f,-prow-1.631f,.168f},
                {2.363f,0,-1.572f,2.101f,-prow-1.565f,.182f},
                {3.125f,0,-1.123f,1.95f,1.32f,.242f},
                {3.343f,0,-.939f,1.741f,1.027f,.278f}});
    // Offset recognition stripe bends around the corner of the glacis.
    const float band = foe ? -.95f : 1.064f;
    hull(foe ? stripe : accent,{{2.146f,band,-2.95f,.286f,-prow-2.932f,.061f},
                {2.363f,band,-2.87f,.286f,-prow-2.84f,.064f},
                {3.127f,band,-2.1f,.286f,.37f,.081f},
                {3.364f,band,-1.43f,.283f,.56f,.086f}});
    at(T({foe ? .496f : -.447f,2.738f,(prow-2.449f)*.5f})*ry(kPi<float>)*rx(-.849f),[&]{
        panel(armor,{}, {.612f,.393f,.062f},.041f);
        serial(Z*.067f,.614f,foe ? 42 : 7,white);
        for(float s:{-1.f,1.f})for(float h:{-.275f,.275f})rivet({s*.514f,h,.065f},Z,.037f);
    });
    for(float s:{-1.f,1.f}){
        // Cheek casemates taper towards the nose. Removable slabs protect
        // the trunnion cylinder without interfering with the gun carriage.
        const float rake = s * (foe ? .17f : -.187f);
        hull(foe || s>0 ? shell : accent,{
            {.536f,s*1.868f,-1.36f,.51f,1.23f,.22f},
            {.934f,s*2.091f,-1.427f,.831f,1.39f,.203f},
            {1.387f,s*2.271f,-1.459f,.847f,1.565f,.186f},
            {2.129f,s*2.274f,-1.324f,.819f,1.517f,.197f,rake*.34f},
            {2.712f,s*2.152f,-1.16f,.737f,1.287f,.236f,rake},
            {3.095f,s*2.048f,-.862f,.641f,.996f,.365f,rake}});
        hull(foe ? stripe : armor,{
            {.872f,s*2.107f,-2.092f,.588f,.73f,.125f},
            {1.1f,s*2.176f,-2.114f,.764f,.815f,.146f},
            {1.211f,s*2.208f,-2.146f,.741f,.826f,.164f}});
        at(T({s*2.268f,1.751f,-2.934f})*ry(kPi<float>)*rx(.225f),[&]{
            panel(iron,{}, {.436f,.234f,.057f},.052f);
            panel(soot,Z*.054f,{.361f,.177f,.032f},.027f);
            for(float q:{-.173f,.173f}) jewel({q,0,.083f},.127f,q*s>0 ? power : coat(Lamp));
            if(fine){
                tube(cap,{{-.416f,.171f,-.086f},{-.416f,.221f,.12f},
                    {-.362f,.231f,.154f},{.359f,.231f,.154f},{.416f,.221f,.12f},{.416f,.171f,-.086f}},.035f);
                clampPlate({0,-.468f,-.02f},.636f);
            }
        });
        // Deep side frame carries the gun pin and the curved supply hose.
        const Vec3 pin{2.96f*s,1.45f,-.29f};
        rod(joint,pin-X*s*.28f,pin+X*s*.70f,.884f,24);
        rod(iron,pin+X*s*.031f,pin+X*s*.49f,.931f,24);
        rod(copper,pin+X*s*.16f,pin+X*s*.226f,.956f,20);
        for(float u:{0.f,.213f}){
            tube(u==0.f?iron:braids,{{2.35f*s,.48f,.65f+u},{2.85f*s,.21f,.802f+u},
                {3.23f*s,.245f,.742f+u},{3.446f*s,.654f,.564f+u},{3.477f*s,1.23f,.356f+u}},.115f);
        }
        at(T({2.212f*s,2.716f,.991f})*rz(-s*.062f)*rx(-kPi<float>*.5f),[&]{
            panel(shell,{}, {.718f,1.124f,.261f},.159f);
            shutter(Z*.281f,1.034f,1.619f,8);
        });
        // Hood handles clear the tube when the guns elevate.
        if (fine) {
            tube(cap,{{s*1.647f,2.926f,-1.93f},{s*1.647f,3.349f,-1.997f},
                {s*1.647f,3.437f,-1.87f},{s*1.647f,3.454f,-1.337f},
                {s*1.647f,3.39f,-1.247f},{s*1.647f,3.124f,-1.246f}},.051f);
            at(T({2.231f*s,2.57f,-2.554f}) * ry(kPi<float>) * rx(-.66f),[&]{
                clampPlate({},.93f);
            });
        }
        powerPack(s);
    }

    // Cast-in deck bearing and twin upright ears for both the rack and
    // artillery carrier. Breech swings in the gap between the supports.
    rod(iron,{0,2.779f,.42f},{0,3.32f,.42f},1.502f,32);
    rod(armor,{0,3.293f,.42f},{0,3.467f,.42f},1.388f,32);
    rod(copper,{0,3.318f,.42f},{0,3.387f,.42f},1.403f,32);
    for(float s:{-1.f,1.f}){
        // Raised welds at the feet of the two artillery brackets.
        const float toe=s*1.52f;
        rod(soot,{toe,3.18f,-.56f},{toe,3.18f,1.39f},.102f,6);
        for(int i=0;i<4;i++) {
            const float z=-.51f+i*.47f;
            rod(cap,{toe,3.25f,z},{toe,3.25f,z+.34f},.064f,5);
        }
        hull(iron,{{3.11f,s*1.184f,.42f,.372f,1.091f},
                   {3.58f,s*1.184f,.42f,.27f,.986f},
                   {4.412f,s*1.184f,.42f,.241f,.474f}});
        hinge(RackPivot+X*(1.215f*s),s,.493f,.274f,accent);
    }
    // Rear service spine between the turbines. Twin rows of horizontal
    // intercooler fins are visible from the third-person camera.
    hull(iron,{{.513f,0,2.04f,.518f,.518f},
               {.936f,0,2.229f,.757f,.646f},
               {2.589f,0,2.104f,.89f,.771f},
               {3.164f,0,1.949f,.831f,.734f}});
    shutter({0,1.306f,2.917f},1.159f,1.264f,7,true);
    panel(foe ? shell : accent,{0,2.42f,2.886f},{.809f,.488f,.106f},.098f);
    serial({0,2.464f,2.996f},.629f,foe ? 42 : 7,white);
    for(float s:{-1.f,1.f}){
        for(float h:{2.146f,2.749f})rivet({s*.63f,h,2.994f},Z,.055f);
        tube(cap,{{s*.671f,.681f,2.774f},{s*.702f,.729f,2.984f},
            {s*.751f,.849f,3.04f},{s*.751f,1.723f,3.069f},{s*.771f,1.839f,2.986f},
            {s*.778f,1.878f,2.707f}},.063f);
    }
    at(T({-2.373f,2.827f,1.754f})*rz(.093f)*rx(.17f),[&]{
        // Shock mount, loaded telescopic whip and two-tine radio tip.
        rod(armor,-Y*.14f,Y*.53f,.282f,8,.239f);
        rod(copper,Y*.4f,Y*1.01f,.167f,8);
        for(int i=0;i<4;i++) rod(seal,Y*(.52f+.14f*i),Y*(.595f+.14f*i),.207f,8);
        rod(iron,Y*.98f,Y*2.71f,.138f,8,.096f);
        rod(accent,Y*2.62f,Y*2.94f,.177f,8);
        rod(steel,Y*2.94f,Y*4.29f,.095f,8,.066f);
        for(float side:{-1.f,1.f}) rod(iron,Y*3.48f,Y*3.99f+X*(side*.46f),.078f,6,.059f);
        rod(power,Y*4.29f,Y*4.61f,.132f,8,.085f);
    });
}

void Tool::powerPack(float s) {
    // Removable, insulated turbine banks feed the lateral jets during a
    // dash. The lip location matches the exhaust emitter in the VFX pass.
    at(T({s*1.72f,1.56f,2.08f})*ry(s*.057f),[&]{
        hull(armor,{{-1.306f,0,-.26f,.735f,.592f},
                    {-.692f,0,-.116f,1.013f,.979f},
                    {.70f,0,-.108f,1.045f,.968f},
                    {1.447f,0,-.292f,.884f,.769f}});
        hull(shell,{{.326f,0,-.107f,1.097f,.953f},
                    {.826f,0,-.111f,1.069f,1.047f},
                    {1.289f,0,-.183f,.983f,.939f},
                    {1.61f,0,-.219f,.738f,.631f}});
        hull(foe ? stripe : accent,{{1.188f,0,.102f,1.011f,.717f},
                                 {1.304f,0,.124f,.994f,.676f}});
        rod(soot,Z*.407f,Z*.942f,.795f,28);
        lathe(iron,{},Z, {{.856f,.52f},{.942f,.689f},{.944f,.93f},{.855f,1.107f},
                    {.819f,1.177f},{.739f,1.213f},{.658f,1.213f},{.571f,.922f}},36);
        lathe(cap,{},Z, {{.866f,1.091f},{.824f,1.192f},{.773f,1.226f},{.736f,1.217f}},36);
        lathe(power,{},Z, {{.674f,1.154f},{.622f,1.149f},{.496f,1.05f},{.467f,.963f}},36);
        rod(iron,.916f*Z,1.054f*Z,.387f,26,.211f);
        rod(power,1.049f*Z,1.074f*Z,.154f,24);
        if(fine)for(int i=0;i<16;++i){
            at(rz(i*kPi<float>/8),[&]{
                at(T({0,.354f,.995f})*ry(.52f),[&]{panel(cap,{}, {.034f,.151f,.034f});});
                panel(i%4==0 ? copper : iron,{0,.916f,.868f},{.088f,.061f,.183f},.017f);
            });
        }
        shutter({0,-.994f,.678f},1.14f,.447f,4);
        panel(armor,{0,1.173f,.83f},{.601f,.175f,.073f},.041f);
        panel(power,{0,1.173f,.911f},{.483f,.044f,.017f});
        for(int i=0;i<2;++i){
            const float x=s*(.748f+.194f*i);
            tube(i==0?copper:braids,{{x,-.187f,.489f},{x+s*.179f,-.561f,.802f},
                {x+s*.231f,-.94f,.758f},{x+s*.171f,-1.21f,.49f},
                {x,-1.28f,.216f},{x,-1.081f,-.192f}},.089f);
        }
    });
}
} // namespace titan::mech
