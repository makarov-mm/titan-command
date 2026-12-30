// Included from battle.cpp. Wildlife never consumes production IDs or the
// combat random stream. Every choice is a function of map, seed, slot and tick.
void Battle::spawnWildlife() {
    using enum AnimalKind;
    wildlife.clear();
    const float limit=sectorLimit(settings.compact)-18;
    titan::Rng rng(titan::hash32(int(arena),settings.compact,settings.wildlifeSeed));
    auto add=[&](AnimalKind kind,int n) {
        if(settings.compact) n=(n+1)/2;
        for(int j=0;j<n && wildlife.size()<wildlifeLimit;++j) {
            Animal a;
            a.kind=kind;
            a.hp=a.stats().hp;
            const auto m=a.aquatic()?Mobility::Water:Mobility::Land;
            for(int attempt=0;attempt<500;++attempt) {
                Vec3 p{rng.range(-limit,limit),0,rng.range(-limit,limit)};
                if(a.aquatic() && attempt<350)
                    p.x=titan::coasts[int(arena)].side*rng.range(limit*.55f,limit);
                if(!passable(p,m)) continue;
                if(!a.aquatic() && (currentSurface(p)==Surface::Road ||
                   (a.predator() && std::abs(p.x)<75 && std::abs(p.z)<75))) continue;
                if(std::any_of(units.begin(),units.end(),[&](const auto& u){
                    return range(u.pos,p)<(a.predator()?150.f:48.f);
                })) continue;
                if(std::any_of(wildlife.begin(),wildlife.end(),[&](const auto& other){
                    return range(other.pos,p)<58;
                })) continue;
                if(std::any_of(relays.begin(),relays.end(),[&](const auto& rig){
                    return range(rig.pos,p)<50;
                })) continue;
                if(std::any_of(fields.begin(),fields.end(),[&](const auto& ore){
                    return range(ore.pos,p)<12;
                })) continue;
                a.yaw=a.heading=rng.range(-tau*.5f,tau*.5f);
                if(!traversable(p,p+forward(a.yaw)*12,m)) continue;
                a.pos=a.home=a.aquatic()?p:onGround(ground(),p);
                a.speed=a.aquatic()?5.f:2.f;
                a.decision=20+rng.index(70);
                wildlife.push_back(a);
                break;
            }
        }
    };
    switch(arena) {
    case Arena::Blossom: add(Deer,5);add(Boar,2);add(Bear,1);break;
    case Arena::Timberland: add(Bear,2);add(Deer,5);add(Orca,2);break;
    case Arena::Pripyat: add(Boar,3);add(Deer,3);add(Bear,1);break;
    case Arena::Icebreaker: case Arena::Polar: add(Orca,4);add(PolarBear,2);break;
    case Arena::Giza: case Arena::Desert: case Arena::Canyon: add(Gazelle,6);break;
    case Arena::Jungle: add(Tapir,4);add(Boar,2);break;
    case Arena::Archipelago: add(Orca,3);add(Tapir,3);break;
    case Arena::Autumn: case Arena::Breadbasket: add(Deer,4);add(Boar,3);break;
    case Arena::Wind: add(Orca,3);add(Deer,3);break;
    case Arena::Flooded: case Arena::Industrial: case Arena::Concrete: add(Boar,3);break;
    case Arena::Pier: add(Orca,2);break;
    default:break;
    }
}

void Battle::updateWildlife() {
    for(int i=0;i<int(wildlife.size());++i) {
        auto& a=wildlife[i];
        if(a.hp<=0) continue;
        const bool alarm=a.incoming>0;
        a.hp=std::max(0.f,a.hp-a.incoming);
        a.incoming=0;
        if(a.hp<=0) {
            a.deathTick=ticks;
            a.threat=-1;
            a.speed=0;
            continue;
        }
        const auto m=a.aquatic()?Mobility::Water:Mobility::Land;
        auto& p=a.pos;
        // A newly placed foundation can cover a grazing animal. Move it
        // clear without reserving space or affecting an army's path graph.
        if(!passable(p,m)) {
            const auto q=slot(p,{},m);
            if(!passable(q,m)) continue;
            p=a.aquatic()?Vec3{q.x,0,q.z}:onGround(ground(),q);
            a.home=p;
            a.decision=ticks;
        }
        const bool scan=(ticks+i)%10==0 || alarm;
        if(scan) {
            const Unit* nearest=nullptr;
            float best=a.predator()?27.f:a.aquatic()?54.f:42.f;
            for(const auto& u:units) {
                if(u.hp<=0 || air(u) || (a.aquatic()!=(mobility(u)==Mobility::Water) &&
                   !(a.aquatic() && mobility(u)==Mobility::Hover))) continue;
                if(a.predator() && (!humanInfantry(u.role) || range(u.pos,a.home)>74.f)) continue;
                const float d=range(p,u.pos);
                if(d<best && (!a.predator() || traversable(p,u.pos,m))) {
                    best=d;
                    nearest=&u;
                }
            }
            a.threat=nearest?nearest->id:-1;
        }
        const auto* close=a.threat>=0?find(a.threat):nullptr;
        if(close && close->hp>0 && (!a.predator() || humanInfantry(close->role))) {
            a.heading=heading(a.predator()?close->pos-p:p-close->pos);
            a.speed=a.stats().speed;
            a.decision=ticks+(a.predator()?5:65);
            if(a.predator() && range(p,close->pos)<4.4f &&
               clearFire(a.aim(),centerOfUnit(*close),animalTargetBase+i,close->id)) {
                a.speed=0;
                if(ticks>=a.biteReady) {
                    dealDamage(-1,-1,close->id,110);
                    a.biteReady=ticks+tickRate;
                }
            }
        } else if(alarm || ticks>=a.decision) {
            a.threat=-1;
            titan::Rng rng(titan::hash32(ticks,i,settings.wildlifeSeed));
            const bool returnHome=range(p,a.home)>36.f;
            a.heading=returnHome?heading(a.home-p):a.yaw+rng.range(-1.35f,1.35f);
            a.speed=alarm?a.stats().speed:a.aquatic()?rng.range(3.f,6.f):
                    !returnHome && rng.chance(.38f)?0.f:rng.range(1.3f,3.8f);
            a.decision=ticks+75+rng.index(130);
        }
        turn(a.yaw,a.heading,a.aquatic()?1.8f:7.f);
        a.yaw=titan::wrapAngle(a.yaw);
        if(!a.speed) continue;
        const auto dir=forward(a.yaw);
        const auto q=p+dir*(dt*a.speed);
        if(!passable(q,m)) {
            a.heading=a.yaw+(i%2?1.f:-1.f)*2.3f;
            a.speed=0;
            a.decision=ticks+24;
            continue;
        }
        p=a.aquatic()?q:onGround(ground(),q);
        a.stride=titan::wrapAngle(a.stride+dt*a.speed*(a.aquatic()?.38f:1.55f));
    }
}
