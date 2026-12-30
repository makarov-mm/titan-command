#pragma once

#include "models.hpp"
#include "arena/arena.hpp"
#include <algorithm>
#include <stdexcept>
#include <string>

namespace tc::catalog {

// The depot and drill are animated by Models::draw. Keep the fixture empty
// except for one objective so no nearby objects enter its portrait.
template<class Emit>
void neutralSites(Emit emit) {
    constexpr auto arena=Arena::Pier;
    const auto& plots=titan::coverFor(arena);
    titan::WorldData world;
    Models models;
    models.build(world);
    Battle scene;
    scene.arena=arena;
    Camera camera;
    Frame frame;
    for(auto& drill:scene.relays) drill.pos={4*titan::kLimit,0,0};
    scene.relays.front().pos={};
    models.draw(frame,world,scene,camera);
    emit(world,frame,"Drill site","—","Hold 18 m for 5 s",
         "Earn 5 credits per second while storage allows. The captured drill reveals its sector and lets you build nearby.",
         "Приносит 5 кредитов в секунду, пока есть место в хранилищах. Захватите буровую, чтобы открыть сектор и строить рядом.");
    scene.relays.front().pos=scene.relays.back().pos;

    for(int i=0;i<2;++i) {
        const auto type=worksType(i);
        frame.draws.clear();
        models.preview(frame,type,{},true);
        const auto hp=std::to_string(int(spec(type).hp));
        const auto hold="Hold "+std::to_string(int(claimRange))+" m for "+std::to_string(claimTicks/tickRate)+" s";
        emit(world,frame,i?"Neutral airfield":"Neutral factory",hp.c_str(),hold.c_str(),
             i?"Capture a completed Helipad with a ground unit or hovercraft. Aircraft still cost credits."
              :"Capture a completed Factory with a ground unit or hovercraft. It adds a production line near the front.",
             i?"Займите площадку наземным отрядом или техникой на воздушной подушке. Сама площадка бесплатна, а за авиацию нужно платить."
              :"Захватите завод наземным отрядом или техникой на воздушной подушке. Получите дополнительную производственную линию у фронта.");
    }

    // Use the stock city's actual HP and the exact lots chosen for depots.
    Battle match;
    match.reset(arena);
    scene.city=match.city;
    const auto service=[&](ServiceKind kind,const char* en,const char* ru) {
        const auto post=std::find_if(scene.city.begin(),scene.city.end(),[&](const auto& c){return c.depot==kind;});
        if(post==scene.city.end()) throw std::runtime_error("Missing service lot");
        const int index=int(post-scene.city.begin());
        world.cityLots.emplace_back().index=index;
        camera.focus=titan::onGround(arena,plots[index].center);
        frame.draws.clear();
        models.draw(frame,world,scene,camera);
        for(auto& draw:frame.draws) draw.model=art::T(-camera.focus)*draw.model;
        const auto hp=std::to_string(int(post->maxHp));
        const auto hold="Hold "+std::to_string(int(depotRadius(kind)))+" m for 5 s";
        emit(world,frame,serviceName(kind),hp.c_str(),hold.c_str(),en,ru);
        world.cityLots.clear();
    };
    service(Garage,
         "Repairs one stationary allied ground vehicle, hovercraft or infantry bot within 36 m at 70 HP/s. Enemy presence interrupts service.",
         "Ремонтирует одну неподвижную союзную машину, технику на воздушной подушке или робота-пехотинца в радиусе 36 м со скоростью 70 ОЗ/с. Враг в зоне захвата прерывает ремонт.");
    service(Hospital,
         "Heals one stationary allied human soldier within 36 m at 70 HP/s. The most severely wounded take priority. Treatment stops during a contest.",
         "Лечит одного неподвижного союзного солдата в радиусе 36 м со скоростью 70 ОЗ/с. Приоритет у тяжелораненых. Враг в зоне захвата прерывает лечение.");
    service(DryDock,
         "Capture from land or sea. Repairs one stationary allied ship or submarine within 48 m at 70 HP/s. Hostile units in the capture area interrupt repairs.",
         "Можно захватить с суши или с воды. Ремонтирует один неподвижный союзный корабль или подлодку в радиусе 48 м со скоростью 70 ОЗ/с. Враг в зоне захвата прерывает ремонт.");

    // City meshes already use world coordinates. Join both approaches of
    // the same crossing and remove the shared ground offset only once.
    titan::buildArena(world,arena);
    const auto lot=[&](auto matches)->const titan::CityLot& {
        for(const auto& item:world.cityLots) if(matches(item.index)) return item;
        throw std::runtime_error("Missing city geometry for catalog");
    };
    const auto& house=lot([&](int i){return match.seats(cityTargetBase+i)>0;});
    frame.draws.clear();
    frame.draws.push_back({house.stages[0],art::T(-titan::onGround(arena,plots[house.index].center)),{}});
    emit(world,frame,"Civilian building","Varies","Garrison with infantry",
         "Holds 4–10 troops. A building has 510 HP plus 90 per floor. Survivors lose 15% of their current health when it collapses.",
         "Вмещает от 4 до 10 бойцов. Прочность дома равна 510 ОЗ плюс 90 за этаж. При обрушении бойцы теряют 15% оставшегося здоровья.");

    const auto& north=lot([&](int i){return plots[i].kind==titan::CoverKind::NorthApproach;});
    const auto& south=lot([&](int i){return i==north.index+1 && plots[i].kind==titan::CoverKind::SouthApproach;});
    const auto mid=(plots[north.index].center+plots[south.index].center)*.5f;
    const auto origin=art::T(-titan::onGround(arena,mid));
    frame.draws.clear();
    for(const auto* half:{&north,&south}) frame.draws.push_back({half->stages[3],origin,{}});
    const auto bridgeHp=std::to_string(int(crossingHealth));
    emit(world,frame,"Bridge",bridgeHp.c_str(),"Engineer · 8 s",
         "Reconnect a road across a drainage cut from either bank. Hostile troops near either approach or damage to the Engineer reset progress.",
         "Восстанавливает дорогу через канал с любого берега. Если противник подойдёт к одному из въездов или ранит инженера, ремонт придётся начинать заново.");
}

} // namespace tc::catalog
