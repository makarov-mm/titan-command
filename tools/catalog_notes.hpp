#pragma once
#include "battle.hpp"
#include <string_view>

namespace tc::catalog {

// Keep the translation beside the entry it describes. Shared weapons use the
// same notes in the Workshop and on the corresponding emplacements.
struct Notes {
    std::string_view en,ru;
};

inline constexpr Notes rotaryBattery{
    "Twin six-barrel guns fire ten bursts per second. A hit deals 22 damage to aircraft or 13 to surface targets. About 95% of bursts hit.",
    "Два шестиствольных пулемёта дают десять очередей в секунду. Попадание наносит 22 урона авиации или 13 целям на суше и воде. Точность около 95%."};
inline constexpr Notes flakBattery{
    "Fires once every two seconds with about 70% accuracy. A shell deals 210 damage to aircraft or 130 to surface targets.",
    "Стреляет раз в две секунды с точностью около 70%. Снаряд наносит 210 урона авиации или 130 целям на суше и воде."};
inline constexpr Notes navalFlak{
    "Fires once per second with 70% accuracy at up to 78 m before the Radar bonus. A hit deals 210 damage to aircraft or 175 to surface targets.",
    "Стреляет раз в секунду с точностью 70% на дальность до 78 м без бонуса радара. Попадание наносит 210 урона авиации или 175 целям на суше и воде."};
inline constexpr Notes shipMissiles{
    "Fires a missile every 1.5 seconds for 178 damage against aircraft, ships and targets on shore.",
    "Раз в 1,5 секунды выпускает ракету с уроном 178. Поражает авиацию, корабли и цели на берегу."};

inline Notes notes(Structure site) {
    switch(site) {
    case Structure::HQ:
        return {"You start with one HQ. In All bases mode, deploy an HQ crawler to rebuild after the last HQ falls.",
                "В начале боя у вас один штаб. В режиме «Все базы» после потери последнего штаба можно развернуть новый из мобильного штаба."};
    case Structure::Power:
        return {"Keep a spare plant away from the others. A power shortage silences defenses and slows production to 35% of normal speed.",
                "Постройте резервную станцию в стороне от остальных. Нехватка энергии отключает орудия и снижает скорость производства до 35%."};
    case Structure::Refinery:
        return {"Includes a Harvester. Leave the unloading bay clear so trucks can turn mineral loads into credits.",
                "В комплекте идёт сборщик. Оставьте проезд к разгрузочной площадке, чтобы машины могли сдавать кристаллы и получать кредиты."};
    case Structure::Barracks:
        return {"Trains soldiers, specialists and infantry bots. A second Barracks runs a second training line in parallel.",
                "Готовит солдат, специалистов и пехотных роботов. Две казармы могут одновременно обучать двух бойцов."};
    case Structure::Factory:
        return {"Builds vehicles, walkers and saved ground designs. Shut down a Foundry Union line to generate 45 power.",
                "Выпускает технику, шагоходы и машины по вашим чертежам. Отключённый завод Союза вырабатывает 45 единиц энергии."};
    case Structure::Silo:
        return {"Adds room for 2,500 credits. Harvesters wait at the unloading bay when storage fills up.",
                "Увеличивает вместимость хранилищ на 2500 кредитов. Когда они заполнены, сборщики ждут на разгрузке."};
    case Structure::Radar:
        return {"Adds 8 m to weapon range and watches a 202 m radius while powered. Extra Radars provide backup without stacking the bonus.",
                "При наличии энергии даёт обзор на 202 м и увеличивает дальность огня на 8 м. Бонусы нескольких радаров не суммируются."};
    case Structure::Repair:
        return {"Grants a rescue Carrier. Services one vehicle at a time at 85 HP/s or fits compatible weapons in six seconds.",
                "Даёт спасательный транспорт. Ремонтирует по одной машине со скоростью 85 ОЗ/с или за шесть секунд меняет вооружение."};
    case Structure::Shipyard:
        return {"Builds surface ships and submarines. Place the yard across the shoreline with a clear launch lane into open water.",
                "Строит надводные корабли и подлодки. Разместите верфь на берегу со свободным выходом в открытую воду."};
    case Structure::Helipad:
        return {"Builds aircraft and rearms returning bombers in three seconds. Keep one near the front to shorten the round trip.",
                "Выпускает авиацию и за три секунды пополняет боезапас бомбардировщика. Площадка рядом с фронтом сокращает время перелёта."};
    case Structure::Tech:
        return {"Unlocks the Reactor, jamming equipment, Strider and advanced aircraft parts.",
                "Открывает реактор, средства радиоэлектронной борьбы, тяжёлого шагохода и улучшенные компоненты авиации."};
    case Structure::Reactor:
        return {"Generates more power than four basic plants combined. Keep backup power ready in case a raid cuts the supply.",
                "Вырабатывает больше энергии, чем четыре обычные электростанции. Держите резерв на случай налёта."};
    case Structure::Jammer:
        return {"Disrupts enemy vision within 126 m while powered. Nearby enemy scouts can still see their immediate surroundings.",
                "При наличии энергии мешает противнику видеть местность в радиусе 126 м. Вражеские разведчики по-прежнему видят всё вблизи себя."};
    case Structure::Turret:
        return {"Rapid fire deals 30 damage per hit to infantry and 14 to vehicles. Cover narrow approaches with overlapping fields of fire.",
                "Каждое попадание наносит 30 урона пехоте и 14 технике. Прикройте узкий проход перекрёстным огнём."};
    case Structure::Cannon:
        return {"Fires a 180-damage shell every 1.33 seconds. Give the gun a clear line of sight down a road or across a crossing.",
                "Раз в 1,33 секунды выпускает снаряд с уроном 180. Обеспечьте прямую видимость вдоль дороги или через переправу."};
    case Structure::Missile:
        return {"Guided missiles deal 390 damage to aircraft or 210 to surface targets. A coastal battery can outrange a Corvette.",
                "Самонаводящаяся ракета наносит 390 урона авиации или 210 целям на земле и воде. С берега батарея может стрелять дальше корвета."};
    case Structure::RotaryBattery:
        return rotaryBattery;
    case Structure::Flak:
        return flakBattery;
    case Structure::LaserTower:
        return {"Requires a Signal station. Each beam deals 100 damage to an air, land or sea target. Fires every 0.7 seconds.",
                "Требуется станция связи. Каждые 0,7 секунды луч наносит 100 урона воздушной, наземной или морской цели."};
    case Structure::FlameTurret:
        return {"Fires four times a second. A direct hit deals 80 damage to infantry or 39 to vehicles and buildings. Other exposed units in the jet take 42 damage for infantry or 17 for vehicles.",
                "Стреляет четыре раза в секунду. Прямое попадание наносит 80 урона пехоте или 39 технике и зданиям. Другие пехотинцы в струе получают 42 урона, техника получает 17."};
    case Structure::Wall:
        return {"Extend a wall by up to seven cells. Finish the anchor before building beyond base or drill range. Machine guns deal only 15% of their usual damage.",
                "Стену можно продлить на семь клеток. Вне радиуса базы или буровой дождитесь завершения опорной секции. Пулемёты наносят ей лишь 15% обычного урона."};
    case Structure::WireWall:
        return {"A light barrier. Shots above 2.6 m pass through the wire. Each section costs half as much as a regular wall and has half its HP.",
                "Лёгкое заграждение. Выстрелы выше 2,6 м проходят через проволоку. Секция вдвое дешевле обычной стены и вдвое менее прочная."};
    case Structure::Bunker:
        return {"Shelters five infantry who fire their own weapons. Place it within your base perimeter to cover a narrow approach.",
                "Вмещает пять пехотинцев. Гарнизон ведёт огонь из своего оружия. Стройте у базы, чтобы прикрыть узкий проход."};
    case Structure::SteelBunker:
        return {"A steel frame protects five infantry. Costs 50% more than the Standard bunker and withstands 50% more damage.",
                "Стальной каркас защищает пятерых бойцов. Бункер на 50% дороже и на 50% прочнее обычного."};
    case Structure::SandbagBunker:
        return {"Sandbags provide cover for five infantry at half the price and half the durability of the Standard bunker.",
                "Огневая точка из мешков с песком для пяти бойцов. Вдвое дешевле и вдвое слабее обычного бункера."};
    case Structure::FieldBunker:
        return {"Shelters five infantry. The Bunker truck deploys at no extra cost and keeps its remaining health percentage.",
                "Вмещает пять бойцов. Машина-бункер разворачивается бесплатно и сохраняет оставшийся процент прочности."};
    case Structure::RelayPost:
        return {"Unlocks the Resonator, Scout legs, the Target designator and the Laser tower. Watches a 180 m radius with sufficient power.",
                "Открывает «Резонатор», ноги разведчика, целеуказатель и лазерную башню. При достаточном питании даёт обзор в радиусе 180 м."};
    case Structure::Forge:
        return {"Unlocks the Crucible, Siege legs and the Heavy mortar. Power the forge to raise damage reduction for anchored walkers from 25% to 35%.",
                "Открывает «Тигель», осадные ноги и тяжёлый миномёт. С работающей кузницей закрепившиеся шагоходы снижают входящий урон на 35% вместо 25%."};
    case Structure::SalvageYard:
        return {"Unlocks the Tempest, Half-tracks and the Recovery crane. A powered yard doubles the salvage payment from 12.5% to 25% of a vehicle's price.",
                "Открывает «Грозу», полугусеницы и ремонтный кран. При наличии энергии плата за сбор обломков вырастает с 12,5% до 25% цены машины."};
    case Structure::CounterBattery:
        return {"A powered detector marks enemy artillery launches within 320 m for five seconds. Allies share the last firing position. The contact grants no sight and cannot track a moving gun.",
                "При наличии энергии на пять секунд отмечает позиции стрелявшей артиллерии в радиусе 320 м. Метку видят союзники. Она не даёт обзора и не следует за целью."};
    case Structure::Count:
        return {};
    }
    return {};
}

inline Notes notes(Role role) {
    switch(role) {
    case Role::Brawler:
        return {"Heavy walker with twin rotary guns. A four-rocket salvo every five seconds lets it fight aircraft as well as ground units.",
                "Тяжёлый шагоход с двумя пулемётами. Каждые пять секунд выпускает четыре ракеты по наземной или воздушной цели."};
    case Role::Flanker:
        return {"Tracked scout with 151 m sight, a laser, a rotary gun and rockets. Hunt exposed Harvesters. The same Workshop loadout costs just as much.",
                "Гусеничный разведчик с обзором 151 м, лазером, пулемётом и ракетами. Охотьтесь на сборщиков без прикрытия. Такая же сборка в мастерской стоит столько же."};
    case Role::Marksman:
        return {"Light walker with rockets and twin lasers. Each laser deals 20 damage per hit from beyond most infantry weapons.",
                "Лёгкий шагоход с ракетами и двумя лазерами. Каждый лазер наносит 20 урона за выстрел с безопасной для большинства пехотинцев дистанции."};
    case Role::Artillery:
        return {"Lobs a shell every six seconds for up to 180 damage in an 18 m radius. Twin rotary guns guard the last 40 m.",
                "Каждые шесть секунд выпускает снаряд с уроном до 180 в радиусе 18 м. На дистанции до 40 м подключаются пулемёты."};
    case Role::Rifleman:
        return {"Fires five rounds per second for 9 damage each. Occupy a house to cover a street or send a squad to claim a drill.",
                "Делает пять выстрелов в секунду по 9 урона. Займите дом для обстрела улицы или отправьте отряд захватить буровую."};
    case Role::Rocketeer:
        return {"Fires a rocket for 108 damage every 1.5 seconds. Place a few behind the front line to cover it against aircraft.",
                "Выпускает ракету с уроном 108 раз в 1,5 секунды. Несколько ракетчиков во второй линии прикроют войска от авиации."};
    case Role::Grenadier:
        return {"Throws a grenade every two seconds if the arc clears nearby cover. The blast deals up to 125 damage in a 10 m radius.",
                "Раз в две секунды бросает гранату, если траектория свободна. Взрыв наносит до 125 урона в радиусе 10 м."};
    case Role::Engineer:
        return {"Repairs machines at 35 HP/s and rebuilds bridges. A three-second building repair or five-second capture consumes the Engineer.",
                "Чинит технику со скоростью 35 ОЗ/с и восстанавливает мосты. После ремонта здания за три секунды или захвата за пять инженер исчезает."};
    case Role::Harvester:
        return {"Carries 220 crystals to a Refinery per full load. Standard crystals pay one credit each and rich crystals pay three.",
                "Перевозит до 220 кристаллов за рейс. За обычный кристалл даётся один кредит, за цветной три."};
    case Role::Gunboat:
        return {"Light patrol boat with 127 m sight. Its deck gun deals 83 damage every 0.75 seconds to surface targets.",
                "Лёгкий патрульный катер с обзором 127 м. Палубная пушка наносит 83 урона наземным и морским целям каждые 0,75 секунды."};
    case Role::Helicopter:
        return {"Light gunship with 143 m sight. Its rotary gun can engage enemy aircraft, making it a useful bomber escort.",
                "Лёгкий боевой дрон с обзором 143 м. Пулемёт может сбивать авиацию, поэтому дрон хорошо подходит для сопровождения бомбардировщиков."};
    case Role::Rotorcraft:
        return {"A conventional helicopter with a main and tail rotor. Matches the Warden's flight performance, armor and gun.",
                "Обычный вертолёт с несущим и хвостовым винтами. По лётным характеристикам, броне и вооружению совпадает со «Стражем»."};
    case Role::RepairTruck:
        return {"Repairs machines at 110 HP/s. A stationary Caravan truck reserves nine seconds for a refit starting within 18 m.",
                "Восстанавливает технику со скоростью 110 ОЗ/с. Машина Каравана на стоянке может за девять секунд перевооружить технику в пределах 18 м. В это время ремонт приостановлен."};
    case Role::Crucible:
        return {"A Walker forge and Radar unlock this mortar. Every 5 s it lobs molten metal into a 12 m radius. Leave the hot ground before the next half-second pulse.",
                "Термитная мортира. Нужны кузница шагоходов и радар. Каждые 5 с накрывает расплавом участок радиусом 12 м. В течение 3 с жар наносит урон каждые полсекунды."};
    case Role::Tempest:
        return {"Requires a Reclamation yard. Its arc deals 65 damage and stops one machine for 2 s. Includes aircraft and infantry bots. Humans are immune.",
                "Нужен цех переработки. Разряд снимает 65 ОЗ и останавливает технику на 2 с. Действует на авиацию и роботов-пехотинцев. Люди невосприимчивы."};
    case Role::Resonator:
        return {"A widening ultrasonic pulse strikes up to three surface targets for 210, 145 and 95 damage every 3 s. Aim along a column. Structures take 60% damage.",
                "Каждые 3 с посылает расширяющуюся волну ультразвука. Урон по трём целям в колонне — 210, 145 и 95. Строения получают 60% урона."};
    case Role::FlameTank:
        return {"Sprays fire four times a second. Attack along a line of infantry to catch several soldiers in one burst.",
                "Бьёт струёй огня четыре раза в секунду. Заходите с фланга, чтобы одним залпом накрыть сразу нескольких бойцов."};
    case Role::Corvette:
        return shipMissiles;
    case Role::GatlingBoat:
        return rotaryBattery;
    case Role::FlakBoat:
        return navalFlak;
    case Role::Bomber:
        return {"Drops three bombs for up to 245 damage each. Returns to a Helipad to rearm and resumes the attack if the target survives.",
                "Сбрасывает три бомбы с уроном до 245 каждая. Возвращается на площадку за боезапасом и повторяет атаку, если цель уцелела."};
    case Role::Strider:
        return {"Heavy walker with a howitzer and two 69 m lasers. Each laser deals 38 damage per hit. A deployed Caravan Surveyor boosts its owner’s howitzers to 140 m, up to 324 damage every 4 s.",
                "Тяжёлый шагоход с гаубицей и двумя лазерами дальностью 69 м. Каждый лазер наносит 38 урона за попадание. Развёрнутый «Дозор» Каравана усиливает гаубицы шагоходов владельца до 140 м и 324 урона раз в 4 с."};
    case Role::Carrier:
        return {"Automatically airlifts vehicles at 30% HP or less. Lost craft return at 30-second intervals up to one per Repair pad.",
                "Эвакуирует машины с 30% прочности и ниже. Потери восполняются раз в 30 секунд до одного транспорта на ремонтную площадку."};
    case Role::APC:
        return {"Armored transport for six infantry. Unload five at a bunker and send the sixth to scout the next approach.",
                "Перевозит шесть пехотинцев под бронёй. Пятерых можно оставить в бункере, а шестого отправить на разведку."};
    case Role::Dropship:
        return {"Flies eight infantry over water and blocked roads. Scout the landing zone for anti-air guns before committing.",
                "Перевозит восемь бойцов над водой и завалами. Перед высадкой проверьте, нет ли в районе вражеских зениток."};
    case Role::LandingCraft:
        return {"Moves twelve infantry across water. Bring escorts to secure the beach before unloading the landing party.",
                "Перевозит по воде двенадцать бойцов. Перед высадкой прикройте берег боевыми катерами."};
    case Role::Submarine:
        return {"Sonar detects other submarines within 120 m. Each missile deals 176 damage and reveals the boat for 2.5 seconds.",
                "Сонар обнаруживает другие подлодки на расстоянии до 120 м. Каждый выстрел наносит 176 урона и выдаёт лодку на 2,5 секунды."};
    case Role::Bastion:
        return {"The mobile cannon hits for 162 damage. Press R to deploy in 2.5 seconds and lob shells for up to 490 damage at 34 to 145 m.",
                "В походном режиме наносит 162 урона. Нажмите R для развёртывания за 2,5 секунды. Осадное орудие наносит до 490 урона на дистанции 34–145 м."};
    case Role::AtlasLauncher:
        return {"Press R to raise a missile in 2.5 seconds. Range is 45–185 m. The blast deals up to 800 damage within 22 m. Reload takes eight seconds.",
                "Нажмите R, чтобы за 2,5 секунды поднять ракету. Дальность 45–185 м. Взрыв наносит до 800 урона в радиусе 22 м. Перезарядка длится восемь секунд."};
    case Role::Surveyor:
        return {"Press R to deploy. Reveals terrain within 265 m, boosts your Strider howitzers and marks enemy artillery launches within 320 m for five seconds. Multiple dishes do not stack.",
                "Нажмите R для развёртывания. Открывает местность в радиусе 265 м, усиливает гаубицы ваших шагоходов и на пять секунд отмечает выстрелы артиллерии в радиусе 320 м. Бонусы не суммируются."};
    case Role::Listener:
        return {"Press R to raise the mast in 2.5 seconds. Marks enemy artillery launches within 320 m for five seconds. Unarmed, with normal vehicle sight and no howitzer bonus.",
                "Нажмите R, чтобы за 2,5 секунды поднять мачту. На пять секунд отмечает позиции стрелявшей артиллерии в радиусе 320 м. Безоружен, имеет обычный обзор и не усиливает гаубицы."};
    case Role::Tank:
        return {"Tracked tank with a 100-damage cannon firing every 1.08 seconds. Union armor trades speed for HP and Caravan does the reverse.",
                "Гусеничный танк наносит 100 урона каждые 1,08 секунды. У Союза усилена броня, а у Каравана выше скорость."};
    case Role::Medic:
        return {"Treats wounded soldiers at 48 HP/s. Keep the Medic near human infantry and send damaged bots to a Repair truck.",
                "Лечит солдат со скоростью 48 ОЗ/с. Держите медика рядом с живой пехотой. Для роботов нужна ремонтная машина."};
    case Role::GunnerBot:
        return {"Armored infantry bot with a six-barrel machine gun. Deals 22 damage four times a second and can hold a firing port in a garrison.",
                "Бронированный пехотный робот с шестиствольным пулемётом. Наносит по 22 урона четыре раза в секунду. Может вести огонь из здания."};
    case Role::Minelayer:
        return {"Lays one mine every six seconds. Mines arm in two seconds and hit enemy land units for up to 900 damage in a 13 m radius.",
                "Устанавливает мину раз в шесть секунд. Мина взводится за две секунды и наносит до 900 урона наземным целям в радиусе 13 м."};
    case Role::Crawler:
        return {"Deploys into a permanent Headquarters on clear ground, even beyond your base. Damage carries over to the new building.",
                "Разворачивается в постоянный штаб на свободной земле даже за пределами базы. Повреждения переносятся на новое здание."};
    case Role::FlameBot:
        return {"Projects a cone of fire every 0.4 seconds. Guard doorways and corners where infantry must come close.",
                "Выпускает струю пламени каждые 0,4 секунды. Охраняйте проходы и углы, где пехоте приходится подходить вплотную."};
    case Role::LaserBot:
        return {"Fires a 52-damage laser every 0.6 seconds. Cover a long street from a garrison or shoot from behind a tank.",
                "Каждые 0,6 секунды бьёт лазером с уроном 52. Контролируйте длинную улицу из здания или ведите огонь из-за танка."};
    case Role::BunkerTruck:
        return {"Deploys permanently as a Field bunker on open land. Send five infantry with it to man the firing ports.",
                "На свободной земле превращается в полевой бункер. Вернуть машину нельзя. Отправьте с ней пятерых бойцов для гарнизона."};
    case Role::Custom:
        return {};
    }
    return {};
}

inline Notes notes(Doctrine faction) {
    switch(faction) {
    case Doctrine::Standard:
        return {"Scout legs give 184 m sight. A Target designator helps allied shells lead moving targets and deal 15% more damage. Twin guns reach 40 m.",
                "Ноги разведчика дают обзор на 184 м. По метке целеуказателя союзная артиллерия стреляет с упреждением и наносит на 15% больше урона. Дальность пулемётов 40 м."};
    case Doctrine::Union:
        return {"Siege legs and a Heavy mortar. Press R to anchor in 2.5 seconds. Range rises to 135 m and damage taken drops by 25%, or 35% with a powered forge.",
                "Осадные ноги и тяжёлый миномёт. Нажмите R для закрепления за 2,5 секунды. Дальность вырастет до 135 м. Урон по машине снизится на 25%, с работающей кузницей на 35%."};
    case Doctrine::Caravan:
        return {"Half-tracks with a Recovery crane. Press R to deploy. Repairs allies at 72 HP/s within 36 m and claims scrap within 44 m.",
                "Полугусеницы и ремонтный кран. Нажмите R для развёртывания. Чинит союзников на расстоянии до 36 м со скоростью 72 ОЗ/с и собирает обломки в радиусе 44 м."};
    }
    return {};
}
} // namespace tc::catalog
