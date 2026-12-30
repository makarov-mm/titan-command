// Outcrops between street cuts. Keep the two sides of each pass readable
// from the game camera. Every slice is both a rock profile and a solid
// footprint for the routing graph, including the low ends of a fold.
struct CliffPlan {
    std::vector<Cover> sections;
    std::vector<std::size_t> ends;
};

CliffPlan surveyCliffs(Arena arena) {
    CliffPlan plan;
    constexpr float elevation[]={11,19,16,17,13,16,11,15,9,10,8,16,23,12,14,18,8};
    static_assert(std::size(elevation)==arenaCount);
    auto fold=[&](std::initializer_list<Vec2> trace) {
        const auto first=plan.sections.size();
        Rng rng(hash32(int(arena),int(first),932));
        for(auto p=trace.begin()+1;p!=trace.end();++p) {
            const auto v=*p-*(p-1);
            // Consecutive sections overlap, even on a 45 degree diagonal.
            const int count=int(std::ceil(std::max(std::abs(v.x),std::abs(v.y))/12.f));
            for(int j=p==trace.begin()+1?0:1;j<=count;++j) {
                const auto q=*(p-1)+v*(float(j)/count);
                const float w=rng.range(8.5f,11.8f);
                const float taper=(j==0 || (p+1==trace.end() && j==count))?.51f:1.f;
                const float h=elevation[int(arena)]*rng.range(.71f,1.05f)*taper;
                plan.sections.push_back(block(q.x,q.y,w,w,h));
            }
        }
        plan.ends.push_back(plan.sections.size());
    };
    // These surveyed centerlines leave the highways, bridge approaches,
    // start aprons, drills and mineral sites open, including the inner maps.
    switch(arena) {
    case Arena::Pier:
        fold({{-370,60},{-340,30},{-260,30},{-230,60}});
        fold({{35,225},{55,225},{90,190},{170,190}});
        fold({{110,-130},{110,-80},{60,-30}});
        fold({{-270,-290},{-285,-255},{-285,-215},{-310,-190}});
        fold({{-125,-255},{-115,-255},{-80,-290},{-35,-290}});
        fold({{125,30},{125,50},{75,100}});
        fold({{100,-240},{150,-290},{170,-290}});
        fold({{-170,-45},{-125,-45},{-100,-70}});
        fold({{-245,220},{-245,290}});
        fold({{-170,-475},{-35,-475}});
        fold({{-560,95},{-530,65},{-430,65}});
        fold({{-525,-35},{-470,-90},{-430,-90}});
        fold({{-270,350},{-270,395},{-320,445}});
        break;
    case Arena::Canyon:
        fold({{-155,80},{-45,80}});
        fold({{245,140},{350,140}});
        fold({{310,-280},{290,-255},{290,-180}});
        fold({{45,-235},{135,-235}});
        fold({{-115,210},{-115,300}});
        fold({{140,200},{140,250},{165,275}});
        fold({{-305,-240},{-240,-240}});
        fold({{135,85},{135,140}});
        fold({{-155,-225},{-100,-225}});
        fold({{445,60},{485,60},{560,135}});
        fold({{60,-560},{90,-530},{90,-510},{125,-475}});
        fold({{275,360},{300,385},{300,420},{275,445}});
        fold({{-60,-420},{-60,-340}});
        fold({{-130,400},{-90,400},{-55,365}});
        fold({{475,240},{475,275},{450,300}});
        break;
    case Arena::Polar:
        fold({{-345,-270},{-285,-210},{-250,-245},{-245,-259},{-245,-275}});
        fold({{-280,-115},{-315,-80},{-270,-35},{-270,-10}});
        fold({{-60,-275},{-60,-260},{-80,-240},{-80,-170}});
        fold({{290,215},{290,310}});
        fold({{120,-10},{170,-10},{195,-35}});
        fold({{-50,75},{-50,150}});
        fold({{-105,240},{-75,270},{-75,310}});
        fold({{60,210},{130,210}});
        fold({{-35,-80},{-35,-10}});
        fold({{-545,365},{-405,365}});
        fold({{-345,310},{-230,310}});
        fold({{-540,45},{-515,70},{-515,150}});
        fold({{-300,-420},{-300,-330}});
        break;
    case Arena::Jungle:
        fold({{-330,-160},{-190,-160}});
        fold({{-130,320},{-100,320},{-55,275},{-40,275},{5,320}});
        fold({{70,-210},{95,-185},{160,-185},{180,-205},{210,-205}});
        fold({{70,90},{145,90},{180,55},{200,55}});
        fold({{-265,220},{-265,295},{-240,320}});
        fold({{135,-80},{135,-30},{165,0}});
        fold({{-50,-80},{5,-80}});
        fold({{-190,55},{-190,110}});
        fold({{-330,-560},{-290,-520},{-230,-520},{-190,-480}});
        fold({{-530,405},{-500,375},{-415,375}});
        fold({{-505,-65},{-390,-65}});
        fold({{-490,-265},{-455,-230},{-390,-230}});
        fold({{-130,-350},{-75,-350},{-55,-370}});
        break;
    case Arena::Wind:
        fold({{-115,-70},{-85,-70},{-65,-50},{20,-50}});
        fold({{285,225},{285,325}});
        fold({{-115,300},{-65,300},{-30,255}});
        fold({{-180,65},{-180,160}});
        fold({{85,130},{120,165},{175,165}});
        fold({{-315,-220},{-240,-220}});
        fold({{110,-35},{180,-35}});
        fold({{285,-210},{285,-155}});
        fold({{125,-255},{125,-205}});
        fold({{85,-475},{120,-510},{220,-510}});
        fold({{285,-20},{310,5},{405,5}});
        fold({{525,-420},{525,-400},{485,-360},{485,-315}});
        fold({{140,425},{185,425},{220,390}});
        fold({{-60,-315},{-5,-315},{20,-340}});
        break;
    case Arena::Desert:
        fold({{-75,-75},{-30,-30},{5,-30},{30,-55}});
        fold({{100,-245},{140,-205},{140,-145}});
        fold({{-190,-85},{-165,-60},{-165,15}});
        fold({{300,-245},{300,-145}});
        fold({{-305,-210},{-245,-210},{-210,-245}});
        fold({{100,310},{135,310},{150,295},{175,295},{190,310}});
        fold({{135,75},{135,155}});
        fold({{-40,75},{-15,100},{30,100}});
        fold({{-90,260},{-65,235},{-25,235}});
        fold({{-80,-510},{30,-510}});
        fold({{520,235},{560,275},{560,335}});
        fold({{345,-85},{345,15}});
        fold({{-70,445},{30,445}});
        fold({{345,75},{345,90},{350,95},{350,175}});
        fold({{335,235},{335,285},{330,290},{330,335}});
        fold({{540,-420},{515,-395},{515,-340}});
        break;
    case Arena::Industrial:
        fold({{110,-190},{230,-190}});
        fold({{110,-30},{160,-30},{195,-65}});
        fold({{110,205},{130,225},{215,225}});
        fold({{-40,-40},{-20,-60},{15,-60}});
        fold({{-215,65},{-175,65},{-150,90}});
        fold({{340,55},{450,55}});
        fold({{25,445},{25,370},{45,350}});
        fold({{185,445},{185,370},{205,350}});
        fold({{-95,510},{-40,510},{-15,535}});
        fold({{135,-420},{220,-420}});
        fold({{-90,-420},{-90,-375},{-65,-350}});
        fold({{-245,-130},{-225,-110},{-190,-110}});
        fold({{-240,265},{-220,245},{-190,245}});
        break;
    case Arena::Autumn:
        fold({{-80,-45},{20,-45}});
        fold({{-200,-125},{-180,-105},{-180,-20}});
        fold({{-230,215},{-210,195},{-135,195}});
        fold({{155,260},{265,260}});
        fold({{-250,-340},{-135,-340}});
        fold({{-445,-285},{-335,-285}});
        fold({{125,-255},{220,-255}});
        fold({{-335,355},{-335,445}});
        fold({{-15,295},{5,275},{60,275}});
        fold({{-25,-285},{60,-285}});
        fold({{-15,405},{5,425},{60,425}});
        fold({{-400,65},{-355,65},{-335,85}});
        fold({{-200,365},{-180,385},{-135,385}});
        break;
    case Arena::Flooded:
        fold({{-70,-75},{5,-75},{30,-50}});
        fold({{-270,215},{-125,215}});
        fold({{25,-255},{25,-170}});
        fold({{135,75},{190,75}});
        fold({{-70,-365},{20,-365}});
        fold({{-205,-370},{-125,-370}});
        fold({{-470,-350},{-450,-330},{-410,-330}});
        fold({{-270,-220},{-205,-220}});
        fold({{-55,-535},{-55,-475}});
        fold({{180,265},{235,265}});
        fold({{0,365},{0,420}});
        fold({{-460,-70},{-460,-15}});
        fold({{-360,260},{-360,310}});
        break;
    case Arena::Concrete:
        fold({{-55,215},{55,215},{85,245}});
        fold({{-20,-30},{20,-30},{50,-60}});
        fold({{150,-265},{150,-160}});
        fold({{285,-105},{285,0}});
        fold({{240,215},{240,300},{260,320}});
        fold({{-55,500},{85,500}});
        fold({{385,-320},{440,-320},{490,-370}});
        fold({{-20,-320},{85,-320}});
        fold({{390,315},{490,315}});
        fold({{415,-20},{470,-20},{490,0}});
        fold({{150,-385},{190,-385},{210,-405}});
        fold({{-150,375},{-150,445}});
        fold({{-175,0},{-110,0}});
        break;
    case Arena::Breadbasket:
        fold({{160,-15},{180,5},{300,5}});
        fold({{15,-255},{15,-150}});
        fold({{0,-70},{20,-50},{65,-50}});
        fold({{-240,-10},{-185,-10},{-155,-40}});
        fold({{10,65},{10,130}});
        fold({{160,500},{275,500},{300,525}});
        fold({{385,330},{475,330},{495,310}});
        fold({{5,-475},{55,-475},{100,-520}});
        fold({{15,325},{35,305},{100,305}});
        fold({{-190,225},{-100,225}});
        fold({{220,-365},{240,-345},{300,-345}});
        fold({{195,225},{235,225},{260,250}});
        fold({{160,-535},{180,-515},{215,-515}});
        break;
    case Arena::Archipelago:
        fold({{-105,-80},{-105,-30}});
        fold({{-400,-40},{-340,-40},{-320,-20}});
        fold({{-200,95},{-180,115},{-180,145}});
        fold({{-30,-215},{20,-215}});
        fold({{-180,-240},{-120,-240}});
        fold({{-180,-385},{-105,-385}});
        fold({{-30,395},{40,395}});
        fold({{-330,265},{-330,335}});
        fold({{-485,280},{-485,335}});
        fold({{-515,105},{-515,155}});
        break;
    case Arena::Blossom:
        fold({{330,220},{215,220},{185,250}});
        fold({{-215,215},{-120,215},{-90,185}});
        fold({{-415,-560},{-315,-560},{-270,-515}});
        fold({{-415,-295},{-305,-295},{-270,-260}});
        fold({{-270,560},{-385,560},{-415,530}});
        fold({{-215,-60},{-80,-60}});
        fold({{-400,25},{-310,25},{-270,65}});
        fold({{-180,-185},{-95,-185},{-70,-210}});
        fold({{-295,345},{-340,390},{-415,390}});
        fold({{320,-240},{195,-240}});
        fold({{125,395},{75,445},{20,445}});
        fold({{105,-385},{65,-345},{10,-345}});
        fold({{-470,-100},{-525,-100},{-560,-135}});
        break;
    case Arena::Giza:
        fold({{-5,-180},{120,-180},{140,-200}});
        fold({{-5,195},{80,195},{115,230}});
        fold({{335,-20},{200,-20}});
        fold({{200,-560},{265,-560},{325,-500}});
        fold({{240,225},{275,260},{340,260}});
        fold({{430,-90},{495,-90},{540,-45}});
        fold({{405,90},{540,90}});
        fold({{505,530},{425,530},{395,560}});
        fold({{250,-245},{275,-270},{340,-270}});
        fold({{395,390},{460,390},{495,355}});
        fold({{-5,525},{60,525},{95,560}});
        fold({{-160,-105},{-160,-40},{-140,-20}});
        fold({{395,-390},{515,-390}});
        break;
    case Arena::Timberland:
        fold({{-45,70},{-150,70},{-190,110}});
        fold({{-190,-390},{-70,-390},{-45,-365}});
        fold({{-45,365},{-165,365},{-190,390}});
        fold({{240,225},{275,260},{355,260}});
        fold({{355,-85},{320,-50},{215,-50}});
        fold({{-115,-270},{-115,-230},{-175,-170}});
        fold({{70,-275},{70,-210},{110,-170}});
        fold({{-45,205},{-105,205},{-145,245}});
        fold({{150,510},{100,560},{35,560}});
        fold({{410,390},{500,390},{525,365}});
        fold({{410,-390},{545,-390}});
        fold({{95,205},{95,285},{120,310}});
        fold({{460,-30},{500,-70},{555,-70}});
        break;
    case Arena::Icebreaker:
        fold({{-380,0},{-250,0},{-230,-20}});
        fold({{-380,270},{-260,270},{-235,295}});
        fold({{-125,-245},{-85,-205},{-30,-205}});
        fold({{-230,560},{-350,560},{-380,530}});
        fold({{165,375},{55,375},{20,410}});
        fold({{-145,-560},{-100,-515},{-30,-515}});
        fold({{-265,-265},{-350,-265},{-380,-235}});
        fold({{55,-385},{125,-385},{165,-345}});
        fold({{60,-85},{60,-35},{95,0}});
        fold({{-560,-105},{-560,-25},{-535,0}});
        fold({{-90,320},{-90,255},{-70,235}});
        fold({{-560,-320},{-560,-395},{-535,-420}});
        fold({{-435,375},{-495,375},{-515,395}});
        break;
    case Arena::Pripyat:
        fold({{-365,-40},{-255,-40},{-220,-5}});
        fold({{-220,560},{-345,560},{-365,540}});
        fold({{60,-95},{85,-70},{175,-70}});
        fold({{175,275},{85,275},{60,300}});
        fold({{-250,330},{-250,260},{-285,225}});
        fold({{165,-310},{55,-310},{35,-330}});
        fold({{-560,330},{-560,245},{-540,225}});
        fold({{-270,-420},{-320,-420},{-365,-375}});
        fold({{350,-255},{350,-180},{330,-160}});
        fold({{-560,-420},{-560,-310}});
        fold({{-80,-560},{-80,-510},{-115,-475}});
        fold({{-505,-530},{-450,-530},{-420,-560}});
        break;
    default:break;
    }
    return plan;
}

// Lots need the horizontal footprints before terrain exists. Only the
// finished collision boxes and visible ridges need ground elevations.
CliffPlan elevateCliffs(Arena arena) {
    auto plan=arenaData<surveyCliffs>(arena);
    for(auto& c:plan.sections)
        c.center.y=c.half.y=c.half.y+.5f*groundHeight(arena,c.center);
    return plan;
}

const CliffPlan& cliffPlan(Arena arena) {
    return arenaData<elevateCliffs>(arena);
}

void escarpments(WorldData& w,Ground ground) {
    const Arena arena=ground.arena;
    struct Stone { Vec3 face,cap; };
    constexpr Stone stone[]={
        {{.16f,.18f,.18f},{.29f,.30f,.28f}}, // quarried basalt
        {{.41f,.14f,.069f},{.62f,.35f,.17f}},
        {{.21f,.275f,.33f},{.73f,.84f,.92f}},
        {{.15f,.16f,.119f},{.113f,.19f,.048f}},
        {{.28f,.22f,.17f},{.27f,.26f,.13f}},
        {{.45f,.266f,.132f},{.67f,.46f,.24f}},
        {{.106f,.098f,.086f},{.22f,.17f,.11f}}, // slag
        {{.21f,.134f,.091f},{.26f,.19f,.069f}},
        {{.16f,.165f,.159f},{.11f,.15f,.083f}},
        {{.15f,.169f,.175f},{.29f,.30f,.29f}},
        {{.245f,.168f,.094f},{.253f,.235f,.083f}},
        {{.22f,.206f,.194f},{.12f,.217f,.066f}},
        {{.154f,.137f,.15f},{.18f,.26f,.104f}},
        {{.52f,.31f,.176f},{.748f,.57f,.352f}},
        {{.156f,.164f,.139f},{.072f,.14f,.056f}},
        {{.207f,.435f,.56f},{.77f,.924f,.984f}},
        {{.15f,.144f,.123f},{.16f,.166f,.079f}}
    };
    static_assert(std::size(stone)==arenaCount);
    // The eroded ledge below the cap casts a narrow shadow. Wider bands
    // are interspersed with dark seams that track the whole length of a cut.
    struct Bed {float extent,lift,light;};
    constexpr Bed beds[]={
        {1.f,0,.54f},{.83f,.21f,.82f},{.71f,.39f,.66f},
        {.65f,.43f,.47f},{.73f,.48f,.65f},{.63f,.78f,.98f},
        {.53f,.84f,.5f},{.6f,.87f,.82f},{.43f,.975f,1.05f}
    };
    constexpr int mid=int(std::size(beds));
    using Profile=std::array<Vec3,2*mid+1>;
    const auto& plan=cliffPlan(arena);
    const auto& palette=stone[int(arena)];
    if(ground.layer) for(const auto& stamp:ground.layer->stamps) {
        const auto center=stamp.pos();
        Yard b;
        if(stamp.tool==TerrainTool::Rock) {
            Rng random(hash32(stamp.x,stamp.z,4728));
            // An angular cap above several broken, tilted shelves. Its
            // silhouette stays inside the same 12 m obstacle used by AI.
            const auto peak=onGround(ground,center)+up*9;
            const auto root=onGround(ground,center)-up*2;
            Vec3 base=root;
            float radius=5.9f;
            for(int j=0;j<5;++j) {
                Vec3 end=lerp(root,peak,(j+1)*.2f);
                end+=Vec3{random.range(-.68f,.68f),0,random.range(-.68f,.68f)};
                const float taper=radius*random.range(.73f,.98f);
                b.paint(j==4?palette.cap:palette.face*random.range(.67f,1.15f),M::Concrete);
                b.cylinder(base-up*.16f,end,radius,taper,7);
                radius=taper;
                base=end;
            }
            for(int n=0;n<12;++n) {
                const auto p=onGround(ground,center+Vec3{std::cos(n*2.4f),0,std::sin(n*2.4f)}*random.range(3.9f,5.2f));
                b.paint(palette.face*random.range(.55f,1.34f),M::Concrete);
                b.cylinder(p-up*.45f,p+up*random.range(.48f,3.8f),1.25f,.53f,5);
            }
            chunk(w,b);
        } else if(stamp.tool==TerrainTool::Road) {
            // The one-metre patches follow the simulation's diagonal,
            // including at the boundary between two graded sections.
            auto corner=[&](float x,float z) {
                return onGround(ground,center+Vec3{x,0,z})+up*.04f;
            };
            const bool alongX=ground.layer->road(center+right*10) || ground.layer->road(center-right*10);
            for(int j=-5;j<5;++j) for(int i=-5;i<5;++i) {
                const auto a=corner(float(i),float(j)),c=corner(i+1.f,j+1.f);
                const auto d=corner(float(i),j+1.f),e=corner(i+1.f,float(j));
                const float wear=.93f+.14f*fbm(a.x*.6f,a.z*.6f,2,486);
                b.paint(Vec3{.094f,.101f,.104f}*wear,M::ConcreteDark);
                b.quad(a,d,c,e);
            }
            b.paint({.46f,.45f,.37f},M::Concrete);
            const auto stripePoint=[&](float u,float v) {
                return (alongX?corner(u,v):corner(v,-u))+up*.024f;
            };
            for(int i=-2;i<2;++i) b.quad(stripePoint(float(i),-.11f),stripePoint(float(i),.11f),
                                          stripePoint(i+1.f,.11f),stripePoint(i+1.f,-.11f));
            chunk(w,b,false);
        }
    }
    std::size_t first=0;
    for(const auto end:plan.ends) {
        Yard b;
        Rng rng(hash32(int(arena),int(first),693));
        Rng trees(hash32(int(arena),int(first),1637));
        Profile prev{},next{};
        const Vec3 tint=palette.face*rng.range(.79f,1.16f);
        const auto point=[&](std::size_t i) {
            Vec3 v=plan.sections[i].center;
            v.y=0;
            return v;
        };
        auto section=[&](Vec3 center,Vec3 axis,float width,float roof,bool buried) {
            const Vec3 normal{-axis.z,0,axis.x};
            const float floor=groundHeight(arena,center);
            const float crown=buried?floor-5.f:roof-rng.range(.03f,1.1f);
            const float tilt=rng.range(-.11f,.11f);
            const Vec3 crest=center+normal*(width*tilt);
            next[mid]=crest+up*crown;
            for(int s:{-1,1}) {
                const float cut=width*s*rng.range(.74f,1.06f);
                const float crack=rng.range(-.042f,.042f);
                for(int j=0;j<mid;++j) {
                    const auto& bed=beds[j];
                    Vec3 v=lerp(center,crest,bed.lift)+normal*(cut*(bed.extent+rng.range(-.044f,.044f)));
                    const float toe=groundHeight(arena,v);
                    v.y=buried || !j ? toe-2.f : lerp(toe,crown,bed.lift+crack);
                    next[mid+s*(mid-j)]=v;
                }
                if(buried) continue;
                // Fallen blocks at the foot of the cliff follow the local
                // ground, including steep dune slopes on the desert map.
                for(int n=0;n<3;++n) {
                    const float r=rng.range(.25f,1.7f);
                    const Vec3 base=onGround(arena,center+normal*cut*.9f+axis*rng.range(-1.6f,1.6f));
                    b.paint(tint*rng.range(.61f,1.1f),M::Concrete);
                    b.cylinder(base-up*(.6f*r),base+up*r*rng.range(.4f,1.55f)+axis*(.32f*r),
                               r,r*rng.range(.32f,.74f),5);
                }
            }
        };
        for(std::size_t i=first;i<=end;++i) {
            const bool start=i==first,finish=i==end;
            const auto a=start?first:i-1,bx=finish?end-1:i;
            const auto& left=plan.sections[a];
            const auto& rightBox=plan.sections[bx];
            const auto tangent=[&](std::size_t j) {
                return normalize(point(std::min(j+1,end-1))-point(j==first?first:j-1));
            };
            const int cuts=start?1:finish?2:4;
            for(int n=1;n<=cuts;++n) {
                const float t=float(n)/cuts;
                const Vec3 axis=normalize(lerp(tangent(a),tangent(bx),t));
                const float offset=start?-9.f:finish?t*9:0.f;
                section(lerp(point(a),point(bx),t)+axis*offset,axis,
                        lerp(left.half.x,rightBox.half.x,t),2*lerp(left.half.y,rightBox.half.y,t),
                        start || (finish && n==cuts));
                if(!start) {
                    const float fault=rng.range(.76f,1.08f);
                    for(int j=0;j<2*mid;++j) {
                        const int bed=std::min(j,2*mid-1-j);
                        const Vec3 base=(bed==mid-1?palette.cap:tint);
                        b.paint(base*(beds[bed].light*fault*rng.range(.91f,1.09f)),M::Concrete);
                        b.quad(prev[j],prev[j+1],next[j+1],next[j]);
                    }
                }
                // Grow trees inside the existing rock footprint. Use a
                // separate stream so adding vegetation cannot change a cut.
                if(!start && !finish && (arena==Arena::Blossom || arena==Arena::Timberland) &&
                   trees.chance(arena==Arena::Timberland?.72f:.40f)) {
                    const auto edge=next[mid+(trees.chance(.5f)?1:-1)];
                    ridgeGrowth(b,arena,lerp(next[mid],edge,trees.range(.05f,.97f)),axis,trees);
                }
                prev=next;
            }
        }
        chunk(w,b);
        first=end;
    }
}
