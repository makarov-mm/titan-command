#pragma once
#include "battle.hpp"
#include <algorithm>

namespace tc::convoy {
// Order is part of the save format. The original three IDs remain the opening act.
enum class Goal { Center, Three, Command, Relay, Relief, Fleet, Two, Foundry, Steel, Income,
                  Salvage, Scouts, Extraction, Four };
struct Mission {
    const char* title;
    const char* briefing;
    const char* task;
    Arena arena;
    Doctrine side;
    Goal goal;
    int target;
    Tactic enemy;
    WeatherMode sky;
    bool night;
    int opponents;
};
inline constexpr Mission missions[]={
    {"The last shipment","The port is cut off. Secure fuel for the convoy.","Hold drill C for 45 seconds.",
     Arena::Pier,Doctrine::Union,Goal::Center,45,Tactic::Balanced,WeatherMode::Dynamic,false,1},
    {"Black ice","The convoy made it north. Keep the pumps running.","Hold three drills for 60 seconds.",
     Arena::Polar,Doctrine::Caravan,Goal::Three,60,Tactic::Balanced,WeatherMode::Dynamic,true,1},
    {"Break the siege","Two garrisons block the pass. Open the road home.","Destroy both enemy headquarters.",
     Arena::Canyon,Doctrine::Union,Goal::Command,0,Tactic::Balanced,WeatherMode::Dynamic,false,2},
    {"Dead air","A distress call from the mills cuts out at dusk.","Power a signal station and hold drill C for 60 seconds.",
     Arena::Wind,Doctrine::Standard,Goal::Relay,60,Tactic::Economy,WeatherMode::Rain,true,1},
    {"Evacuation","The last tram needs six minutes to clear the city.","Keep your headquarters alive for 6 minutes.",
     Arena::Concrete,Doctrine::Standard,Goal::Relief,360,Tactic::Rush,WeatherMode::Dynamic,false,2},
    {"The channel","The ferries need escorts before they can sail.","Launch three corvettes and hold two drills for 45 seconds.",
     Arena::Archipelago,Doctrine::Standard,Goal::Fleet,45,Tactic::Fortress,WeatherMode::Clear,false,1},
    {"Crossfire","The northern road is mined. Secure both flanks.","Hold drills B and D for 90 seconds.",
     Arena::Jungle,Doctrine::Standard,Goal::Two,90,Tactic::Rush,WeatherMode::Rain,false,1},
    {"After midnight","The blockade is blind until dawn. Strike both camps.","Destroy both enemy headquarters.",
     Arena::Flooded,Doctrine::Standard,Goal::Command,0,Tactic::Economy,WeatherMode::Rain,true,2},
    {"Cold furnace","The rolling mill needs power before the next shift.","Run a Walker forge and two factories for 60 seconds.",
     Arena::Industrial,Doctrine::Union,Goal::Foundry,60,Tactic::Rush,WeatherMode::Dynamic,false,1},
    {"The iron road","The mill is working. Equip the escort column.","Field four Ramparts and hold drill C for 45 seconds.",
     Arena::Autumn,Doctrine::Union,Goal::Steel,45,Tactic::Fortress,WeatherMode::Clear,false,1},
    {"Whiteout","The escort is trapped. Keep the pass open.","Hold three drills for 60 seconds.",
     Arena::Polar,Doctrine::Union,Goal::Three,60,Tactic::Rush,WeatherMode::Snow,false,2},
    {"Seed money","Buy the farms enough diesel for the return trip.","Earn 6000 credits from deliveries and field income.",
     Arena::Breadbasket,Doctrine::Caravan,Goal::Income,6000,Tactic::Economy,WeatherMode::Dynamic,false,1},
    {"Spare parts","Recover the convoy wrecks before the sand buries them.","Run a Reclamation yard and hold two drills for 75 seconds.",
     Arena::Desert,Doctrine::Caravan,Goal::Salvage,75,Tactic::Rush,WeatherMode::Clear,false,1},
    {"Night watch","The lake is rising. Map the safe way across.","Deploy two Surveyors and hold drill C for 60 seconds.",
     Arena::Flooded,Doctrine::Caravan,Goal::Scouts,60,Tactic::Fortress,WeatherMode::Dynamic,true,1},
    {"The crossing","Move the survivors off the islands under escort.","Launch two landing craft and hold two drills for 60 seconds.",
     Arena::Archipelago,Doctrine::Caravan,Goal::Extraction,60,Tactic::Balanced,WeatherMode::Dynamic,false,2},
    {"Closing ranks","All three columns meet outside the capital.","Hold four drills for 60 seconds.",
     Arena::Concrete,Doctrine::Standard,Goal::Four,60,Tactic::Economy,WeatherMode::Dynamic,true,2},
    {"The home port","The convoy is back. End the blockade for good.","Destroy both enemy headquarters.",
     Arena::Pier,Doctrine::Union,Goal::Command,0,Tactic::Rush,WeatherMode::Rain,false,2}
};
static_assert(std::size(missions)==campaignCount);

inline Skirmish rules(int number) {
    const auto& m=missions[number-1];
    auto config=preset(m.opponents+1);
    config.mission=number;
    config.night=m.night;
    config.weatherMode=m.sky;
    config.doctrine[0]=m.side;
    config.doctrine[1]=m.side==Doctrine::Caravan?Doctrine::Union:Doctrine::Caravan;
    if(number>3 && m.side!=Doctrine::Standard && number%2) config.doctrine[1]=Doctrine::Standard;
    config.difficulty[1]=number==1?Difficulty::Easy:Difficulty::Normal;
    config.tactic[1]=m.enemy;
    if(m.goal==Goal::Command || m.goal==Goal::Relief) config.victory=VictoryRule::Headquarters;
    if(m.opponents==2) {
        config.alliance[2]=1;
        config.difficulty[2]=number==campaignCount?Difficulty::Normal:Difficulty::Easy;
        config.tactic[2]=m.goal==Goal::Relief?Tactic::Rush:Tactic::Fortress;
        config.doctrine[2]=Doctrine(3-int(m.side)-int(config.doctrine[1]));
    }
    return config;
}

inline void advance(Battle& b) {
    const int n=b.settings.mission;
    if(n<1 || n>campaignCount || b.winner>=0 || b.defeated[0]) return;
    const auto& mission=missions[n-1];
    if(mission.goal==Goal::Command) return; // Normal HQ victory rules.
    const auto drills=std::count_if(b.relays.begin(),b.relays.end(),[](auto& r){return r.owner==0;});
    const auto site=[&](Structure type) {
        return std::count_if(b.buildings.begin(),b.buildings.end(),[&](const Building& v) {
            return !v.team && v.type==type && v.progress>=1 && v.hp>0 && !v.disabled;
        });
    };
    const auto alive=[&](Role role) {
        return std::count_if(b.units.begin(),b.units.end(),[&](const Unit& u) {
            return !u.team && u.role==role && u.hp>0 && (role!=Role::Surveyor || u.deployment>=1);
        });
    };
    const bool center=b.relays[2].owner==0;
    bool hold=false;
    switch(mission.goal) {
    case Goal::Center: hold=center;break;
    case Goal::Three: hold=drills>=3;break;
    case Goal::Relay: hold=center && !b.lowPower() && site(Structure::RelayPost)>0;break;
    case Goal::Relief: hold=site(Structure::HQ)>0;break;
    case Goal::Fleet: hold=drills>=2 && alive(Role::Corvette)>=3;break;
    case Goal::Two: hold=b.relays[1].owner==0 && b.relays[3].owner==0;break;
    case Goal::Foundry: hold=!b.lowPower() && site(Structure::Forge)>0 && site(Structure::Factory)>=2;break;
    case Goal::Steel: hold=center && std::count_if(b.units.begin(),b.units.end(),[](const Unit& u) {
            return !u.team && u.hp>0 && u.role==Role::Custom && u.design==signature(Doctrine::Union);
        })>=4;break;
    case Goal::Income:
        b.missionProgress=std::clamp(b.stats[0].income,0,mission.target);
        if(b.missionProgress>=mission.target) b.winner=0;
        return;
    case Goal::Salvage: hold=!b.lowPower() && drills>=2 && site(Structure::SalvageYard)>0;break;
    case Goal::Scouts: hold=center && alive(Role::Surveyor)>=2;break;
    case Goal::Extraction: hold=drills>=2 && alive(Role::LandingCraft)>=2;break;
    case Goal::Four: hold=drills>=4;break;
    case Goal::Command: return;
    }
    const int limit=mission.target*tickRate;
    b.missionProgress=hold?std::clamp(b.missionProgress,0,limit)+1:0;
    if(b.missionProgress>=limit) b.winner=0;
}
} // namespace tc::convoy
