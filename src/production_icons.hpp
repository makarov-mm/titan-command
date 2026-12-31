#pragma once
#include "client.hpp"
#include <initializer_list>

namespace tc {

// Side elevations face right. The walker and Warden are shown head-on to
// separate the paired guns and rotors even on a tab with an order count.
inline void productionIcon(Hud& hud,Tab tab,Vec2 center,float size,Ink ink,Ink cutout) {
    constexpr float grid=24;
    const float k=size/grid;
    const auto origin=center-Vec2{size*.5f,size*.5f};
    const auto block=[&](float x,float y,float w,float h,bool cut=false) {
        hud.rect({origin.x+x*k,origin.y+y*k,w*k,h*k},cut?cutout:ink);
    };
    const auto plate=[&](std::initializer_list<Vec2> edge) {
        const auto point=[&](Vec2 p){return origin+p*k;};
        const auto first=point(*edge.begin());
        for(auto it=edge.begin()+2;it<edge.end();++it)
            hud.tri(first,point(it[-1]),point(*it),ink);
    };
    switch(tab) {
    case Tab::Base: // Command post with a pennant, observation slit and motor bay.
        block(5,1,2,11);
        plate({{7,1},{16,2},{16,6},{7,5}});
        block(1,9,10,13);
        block(3,12,6,2,true);
        plate({{10,12},{16,9},{23,13},{23,22},{10,22}});
        block(13,15,7,7,true);
        break;
    case Tab::Defense: // Counterweighted gun on a cast concrete plinth.
        plate({{3,19},{20,19},{23,23},{0,23}});
        plate({{4,17},{4,11},{8,8},{13,8},{17,12},{17,17}});
        plate({{11,10},{20,2},{23,5},{14,13}});
        plate({{17,3},{20,0},{24,4},{21,7}});
        hud.circle(origin+Vec2{10,13}*k,2*k,cutout);
        break;
    case Tab::Designs: // Brawler with a recessed visor and twin arm guns.
        block(9,1,6,4);
        plate({{6,4},{18,4},{16,14},{8,14}});
        block(9,7,6,2,true);
        plate({{0,6},{4,6},{5,15},{0,15}});
        plate({{20,6},{24,6},{24,15},{19,15}});
        plate({{7,16},{11,16},{11,23},{3,23}});
        plate({{13,16},{17,16},{21,23},{13,23}});
        break;
    case Tab::Infantry: // Rifleman's helmet, cheek guard and high collar.
        plate({{4,9},{5,5},{9,2},{15,2},{19,5},{20,9}});
        block(3,8,19,2);
        plate({{6,12},{17,12},{20,15},{13,18},{8,16}});
        block(13,15,5,3);
        plate({{2,23},{3,20},{7,18},{13,20},{18,23}});
        block(2,13,2,9);
        break;
    case Tab::Vehicles: // Low hull and exposed running gear.
        block(7,4,4,3);
        plate({{3,11},{5,6},{13,6},{16,11}});
        block(13,7,11,2);
        block(21,6,3,4);
        plate({{0,13},{17,13},{23,16},{19,21},{4,21},{0,17}});
        for(float x:{5.f,11.f,17.f}) hud.circle(origin+Vec2{x,17}*k,1.8f*k,cutout);
        break;
    case Tab::Naval: // Patrol boat with a radar mast and a raised bow.
        block(7,1,2,9);
        block(4,3,8,2);
        plate({{3,13},{5,7},{12,7},{15,13}});
        block(8,9,4,2,true);
        plate({{16,13},{17,11},{23,8},{24,10},{19,13}});
        plate({{0,15},{24,15},{18,20},{3,20}});
        block(1,22,6,2);
        block(9,22,6,2);
        block(17,22,6,2);
        break;
    case Tab::Air: // Warden rotor shrouds on either side of the cockpit.
        block(0,5,9,2);
        block(15,5,9,2);
        block(3,3,3,7);
        block(18,3,3,7);
        plate({{0,9},{24,9},{22,13},{2,13}});
        plate({{7,9},{10,7},{14,7},{17,9},{14,20},{10,20}});
        block(9,10,6,3,true);
        block(3,15,3,4);
        block(18,15,3,4);
        break;
    case Tab::Count: break;
    }
}

} // namespace tc
