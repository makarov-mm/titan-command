// Direct sunlight, the two ends of the sky gradient and the light returned
// by the open ground of each arena.
GLOBAL vec3 sunBeam, skyZenith, skyHorizon, skyBounce;
void setDaylight(int arena) {
    sunBeam=vec3(3.42,2.86,2.18);
    skyZenith=vec3(.30,.47,.78);
    skyHorizon=vec3(.60,.70,.80);
    skyBounce=vec3(.25,.235,.215);
    if(arena==1) {
        sunBeam=vec3(3.62,2.90,2.05);
        skyZenith=vec3(.31,.45,.72);
        skyHorizon=vec3(.74,.66,.58);
        skyBounce=vec3(.45,.25,.14);
    }
    if(arena==2) {
        sunBeam=vec3(2.72,2.40,2.02);
        skyZenith=vec3(.27,.45,.80);
        skyHorizon=vec3(.58,.71,.90);
        skyBounce=vec3(.38,.47,.60);
    }
    if(arena==3) {
        sunBeam=vec3(3.30,2.88,2.02);
        skyZenith=vec3(.25,.42,.56);
        skyHorizon=vec3(.50,.62,.62);
        skyBounce=vec3(.13,.17,.075);
    }
    if(arena==4) {
        sunBeam=vec3(2.98,2.62,2.14);
        skyZenith=vec3(.31,.46,.70);
        skyHorizon=vec3(.58,.68,.77);
        skyBounce=vec3(.19,.20,.17);
    }
    if(arena==5) {
        sunBeam=vec3(3.70,2.98,2.06);
        skyZenith=vec3(.33,.46,.72);
        skyHorizon=vec3(.80,.70,.56);
        skyBounce=vec3(.50,.35,.19);
    }
}
vec3 skyRadiance(vec3 direction,float rough) {
    vec3 above=mix(skyHorizon,skyZenith,smoothstep(.02,.70,direction.y));
    return mix(skyBounce*.75,above,smoothstep(-.10-.45*rough,.14+.40*rough,direction.y));
}
// Diffuse shading for geometry that is only seen in a reflection.
vec3 distantLight(vec3 albedo,vec3 normal,float sun,float lamp) {
    vec3 sky=mix(skyBounce,mix(skyHorizon,skyZenith,.5+.5*normal.y),smoothstep(-.7,.7,normal.y));
    return albedo*(sky+sunBeam*sun+V3(3.7*lamp));
}
