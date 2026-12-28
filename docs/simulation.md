# Battle simulation

The [field guide](field-guide.md) lists costs, timings, weapons and controls. The simulation runs without a window or graphics device. To reproduce an AI match, create a [`tc::Battle`](../src/battle.hpp), call `reset(arena)`, set `autoplay[0] = true` and call `step()` until `winner` changes from −1. The default is a duel. For two pairs, use `reset(arena, preset(4, 2))`. For eight independent commanders use `preset(8)`. Slot 0 starts in the south. Every slot uses the same catalog.

## Combat experience and forward construction

[Combat](../src/battle.cpp) records a firing unit ID, target ID and damage after armor. Projectiles and mines retain the launch multiplier. Before the health pass, a source receives its fraction of the actual damage, capped at the target's remaining HP. Hits from fixed defenses contribute to the denominator. A simultaneous kill cannot award excess credit. Carried troops and lifted vehicles retain their original identities. Promotion changes maximum health by multiples of 10% of the base stat and keeps the same health fraction. See the [rank table](field-guide.md#combat-experience).

[Forward orders](../src/frontier.cpp) use the ordinary placement validator. The Crawler replaces its own footprint, bypassing construction radius and a second payment. The new Headquarters keeps the share of health that the Crawler had left. Wall segments require sight, charge once for a validated row and rebuild the navigation graph once per order. A segment cannot provide sight or ordinary base influence. Each mine uses its original owner's alliances. Pressure checks occur every six ticks after arming. Destruction of the Minelayer leaves live charges in play. Defeat clears them.

[Weather](weather.md) is a function of sector and battle tick. The simulation samples wet ground for movement and the terrain shaders receive the same water and snow levels. Track marks and airborne particles remain visual effects.

## Fixed steps and identity

The [desktop loop](../src/main.cpp) accumulates elapsed time during play. Each [`Battle::step()`](../src/battle.cpp) advances exactly 1/60 second. The step resolves arriving shells, runs AI decisions, advances construction and production, moves units and fires their weapons. Incoming damage accumulates until all combatants have acted. Two opponents can destroy each other on the same tick.

Unit and building IDs share one increasing sequence within a match. Keep IDs across ticks and use `find(id)` or `building(id)` to resolve them. Deployment and destruction can invalidate pointers. The `team` field on a unit or building is its owning slot. [Skirmish rules](../src/skirmish.cpp) use `settings.alliance` to decide hostility and `settings.colors` for livery. These choices never merge command, power, production or finances. Target acquisition, splash damage, defense fire and Engineer capture all respect the alliances.

A player who loses every completed Headquarters is eliminated. If at least two hostile sides remain, the eliminated army and its remaining buildings trigger the same wreck effects, sound cues and terrain marks as combat losses. Owned drills and depots go neutral. Only surviving allies in the ring can inherit that player's capture progress. A new opponent can start immediately. The local commander can watch surviving allies. The winning slot represents the remaining alliance, so the client tests `allied(0, winner)` for victory. If all sides lose their last Headquarters simultaneously, total surviving unit count decides the result, with the lowest surviving player index before that tick breaking ties.

## Computer commanders

`Skirmish::difficulty` and `Skirmish::tactic` store independent choices per player. For example, the following roster pairs a defensive ally with the player and makes two opponents cooperate with complementary strategies.

```cpp
auto match=tc::preset(4,2);
match.tactic[1]=tc::Tactic::Fortress;
match.tactic[2]=tc::Tactic::Rush;
match.difficulty[2]=tc::Difficulty::Hard;
match.tactic[3]=tc::Tactic::Economy;
tc::Battle battle;
battle.reset(tc::Arena::Wind,match);
```

`Battle::think` runs on tick one and then every 240, 120 or 60 ticks for Easy, Normal or Hard. In larger matches the schedule staggers player slots to spread route searches over several frames. Difficulty sets order depth, support behavior and time to the first assault. It grants no additional income, vision, unit health or weapon damage.

Balanced spreads the opening units among the drills and starts coordinated assaults after 75 seconds. Fortress buys a turret, cannon and Repair pad early, patrols the base and retains half of each column after assaults start at 180 seconds. Economy pursues a total of three Harvesters, buys a Silo and advances Radar, Technology center and Reactor construction. It waits 120 seconds before the first assault. Rush delays fortifications, buys short-build units and attacks after 18 seconds. Easy adds 35 seconds to these thresholds. Hard subtracts ten and can send vehicles to a scouted repair post. Actual orders follow on the next decision tick.

When placing a building, the AI searches outward from the requested cell. It first tries to leave a lane between foundations. On crowded plots it can reduce the spacing while keeping Barracks and Factory exits clear. If a planned vehicle is unlocked but too expensive, the commander keeps the order in its production cycle and saves for it. Aircraft can escort a column, but they do not count toward the force holding a drill.

## Sector layout

The playable square extends from −600 to +600 m on X and Z. [Sector plans](../titan/arena/sector.hpp) reserve eight sites. [Deployment](../src/deployment.cpp) chooses the occupied sites for each roster size. The duel uses opposite coastal bases at Z = ±460 m. Larger matches add inland yards and inner roads. The same cover footprints feed rendering, collision, routing and weapon visibility. All layouts support 24 fields. In larger matches two fields are assigned to each potential yard and eight more lie between them. The five drills are ordered west to east on both coast orientations.

[Terrain](../titan/arena/terrain.hpp) samples a 4 m grid on Red Canyon, Polar Station, Jungle Ruins, Wind Cape and Sahara. Each cell has two triangles. Rendering, placement, terrain picking and projectile sweeps use the same diagonal and height interpolation. All eight starting yards and the waterline have level ground. Pier 07 uses a level concrete deck. Surface bumps and movement marks affect shading only. Every six ticks the client samples visible land units. Cars and crawlers lay paired tracks, while walkers stamp individual shoes from the animated rig and infantry alternate feet. Mud leaves the strongest impression, followed by soil and roads. At most 4,096 marks survive for up to nine seconds. Hovercraft, ships and aircraft leave no ground marks.

Ruined tenements, broken viaduct approaches and exposed rocks occlude fire and affect routes. Sector generation keeps their footprints away from the roads. Units can drive along the road between severed bridge approaches. Restoring a crossing also opens the approach footprints to traffic. Both paths use the same ground navigation layer.

### City damage and repair posts

[City simulation](../src/city.cpp) associates a `CitySite` with each of the 144 cover positions. A target ID uses `cityTargetBase + index`. A building retains its footprint through damage stages at two thirds and one third of its health. [District geometry](../titan/arena/district.hpp) lowers the remaining roof and its firing obstruction together. Collapse removes the obstruction. Only the last observed stage appears in explored areas. An Engineer needs 480 uninterrupted ticks at a viaduct approach. Both abutments share the same progress and work order, so a click on the far ramp does not restart it. A lost worker, nearby opponent or hit on the worker interrupts work. Submarines can contest the approaches only while detected by the worker's team. A completed crossing stays open. Changes to movement clearance trigger a navigation rebuild.

[Deployment](../src/deployment.cpp) converts two compact tenement lots into 1,400 HP service posts. [Capture](../src/skirmish.cpp) requires 300 ticks in a 30 m ring. Two hostile sides in the ring suspend both capture and repair. An approaching opponent can take the post away from its owner, while allied occupants preserve ownership and can continue a claim. The post of a defeated player becomes neutral without resetting a capture in progress. Destroyed posts lose ownership and all service capability.

An allied post contributes 76 m of sight. A single stationary allied ground or hover vehicle within 36 m receives 70 HP per second, free of charge. The lowest fraction of health goes first. An active enemy takeover suspends service immediately. The wrench searches for a reachable powered Repair pad or an eligible post. If neither is available, the client can dispatch an idle Engineer or Repair truck.

## Shared reconnaissance

[Vision](../src/vision.cpp) stores one bit per commander on each 8 m cell. The simulation computes sight after movement and drill capture. Allies share those bits. The previous visibility mask supplies a per-player timestamp when a cell drops from sight. The map remembers the ground, while active contacts require current sight. Local ore amounts are cached on observation.

The first drill capture assigns each cell to its nearest drill by squared horizontal distance from the cell center. The lower drill index wins a tie. The resulting sectors are fixed for the match. On each tick a drill adds its owner's alliance mask to every cell of its sector before jammer suppression. Opposing troops in the capture ring leave the feed active until ownership changes. When the signal is lost, the normal sight and map memory rules apply.

A powered jammer denies a disk of radius 126 m. Mobile jammers cover 94 m. A unit's 68 m local radius or a building's 38 m local radius overrides hostile interference. Jamming suppresses map memory without erasing timestamps. Visibility gates attack orders, autonomous targeting and placement feedback. Weapon obstruction still uses the continuous terrain and cover tests. The AI knows public spawn and drill positions and searches other drills when it finds an abandoned start.

## Structures and orders

`canBuild` and `canProduce` return null on success or an English message key for the [localization table](../src/i18n.cpp). The [client](../src/client.cpp) uses those queries for feedback. The simulation checks the same constraints again before spending credits. AI players use the same construction and production methods. `Battle::erect` searches their sites outwards on the construction lattice. It first looks for a plot with one open cell around every foundation. On a cramped plot it keeps at least the yard in front of a Factory or Barracks free.

Each completed producer owns a FIFO queue. A `Job` stores its design and name by value. Deployment transfers both to the new unit. Editing or removing a [saved blueprint](../src/profile.cpp) leaves existing orders intact. The team queue is a summary for the HUD. `refresh()` recalculates supply, demand, radar status, storage and the summary after changes. The AI also computes the net supply after the structures under construction finish. Only completed structures affect current power.

A rally point belongs to a building ID. [Dispatch](../src/battle.cpp) reads the launching building after producer assignment and before a unit's first movement step. The included Refinery truck uses the same dispatch from [logistics](../src/logistics.cpp). The flag is validated against land, sea or air navigation. An invalid request preserves the existing destination. The actual departure route starts from the new unit's spawn position and accounts for nearby friendly destinations. A later blockade allows normal exit behavior if no route remains. The order never moves an existing unit. Harvesters use manual travel until arrival and then resume gathering. A captured site loses its flag.

A production card matches queued jobs by role. Saved designs additionally require an exact name and component match. `Battle::pending` counts all matching local jobs. A sequence number identifies the most recent matching purchase across all producers for `cancelOrder`. Batch operations repeat the one-job operation up to five times, stopping at the first rejection. A cancellation refunds the original price even if another order has advanced at the same producer.

The Radar unlocks a Technology center and the first tier of components. Advanced designs require both buildings. `techIssue` checks the producer and the full design. Only completed, enabled prerequisites count. An unmet requirement freezes an affected construction site or the first job in a queue until the prerequisite returns. A power shortage slows production, while manually disabling the Radar or Technology center revokes its unlocks.

Construction uses a common 10 m lattice. `snapBuild` rounds odd-sized foundations to cell centers and even-sized foundations to intersections. The preview, placement validator, AI, starting positions and berth finder use that rule. `foundation` supplies the movement obstacle. It leaves the Refinery’s southern receiving lane open. Projectiles use each structure’s actual upper body.

Every slot starts with 1,400 credits, one completed Headquarters, two Line tanks and three Riflemen. No production line or miner exists at tick zero. Each new Refinery includes one light wheeled Harvester in its 400-credit cost. The AI counts this truck while the site is under construction or waiting for the bay. The delivery takes no production slot and cannot be canceled for a refund.

On the completion tick, [logistics](../src/logistics.cpp) checks the marked bay after damage, captures and separation. A surviving, enabled site releases its truck when the unloading point is passable and clear of surface units. Aircraft can fly over the bay. A blocked or disabled Refinery retries each tick. The truck starts in automatic gathering mode. Sale, destruction or capture cancels an outstanding delivery. Repairs and power cycling never generate another truck.

[Deployment](../src/deployment.cpp) grows 24 patches of 40 dry, traversable cells. Neighbor density determines the four grades of 200, 150, 100 and 40 pieces per cell. A seam holds 4,800 pieces. Six seams in duels and four in larger matches contain colored ore worth three credits per piece. [Logistics](../src/logistics.cpp) steers each working Harvester within 2 m of the cell center and extracts one piece per tick. The next destination favors an unclaimed neighboring cell. Full trucks return to the nearest enabled Refinery belonging to that player and compete for the last 14 m of the approach. Transfer requires getting within 2.6 m of the unloading point 13 m south of the building center. The truck clears the lane after discharge if another truck is approaching, and returns to work after three seconds at the latest. The truck deducts minerals when loading. The bay unloads up to five pieces per tick, paying rich ore first. If storage fills partway through paying for a crystal, the truck remembers the partial credit until it can finish the transfer. The five drill sites use the `relays` array. `objectives()` updates capture each tick and grants income once per second. The owner of a contested drill keeps its income. Only an uncontested drill the player owns extends the 54 m construction radius. Finished structures other than Walls support further construction independently.

### Building commands

The [structure catalog](../src/battle.cpp) sets maximum health. The 13 base buildings have twice their 0.10 durability. Headquarters now have 13,000 HP and Refineries have 5,400 HP. The four defensive weapons and neutral city structures retain their earlier health. Each construction site starts at 20% and earns the remaining 80% in proportion to progress. Damage during construction carries over.

The local commander can toggle repair on an owned, completed, damaged structure. Every six ticks the work consumes up to five credits for ten HP, capped by the damage and balance. Switching off a power consumer stops its operation and demand while preserving orders. Restarting power resumes the queue. Enabling autopilot restores switched-off consumers at its next decision. Selling removes the site, reopens its footprint and pays half the original cost scaled by health, rounded down with a one-credit minimum. The refund includes all pending paid orders. Selling the last completed Headquarters is blocked.

### Independent producers

Every commissioned, enabled producer advances its own front job on the simulation tick. The initial dispatch picks a shortest queue. Refreshing economic state also assigns an idle line the oldest compatible job behind a front job. A transfer preserves the order sequence, plan snapshot and original charge. The active job stays on its current line. An obstructed launch still occupies that line.

### Recovery, boarding and deployment

[Recovery logic](../src/rescue.cpp) counts reserve and airborne Carriers per owner. A completed pad increases the funded complement by one. Paid aircraft enter the reserve on completion at a Helipad. A loss below the funded complement starts a 1,800-tick replacement interval. Complete power loss suspends dispatch. Direct repair orders reserve the chosen pad by sequence. Only one customer enters the bay. Vehicles are served in the order of their requests. If the next one is still more than 60 m away, a Carrier waiting with a load goes first. Repair, departure and aircraft holding use the pad's physical center and legal exits. A new task cancels a vehicle's outstanding reservation. Routing and cancellation use the same exit. A blocked entry sends the vehicle to a clear spot near the pad. When a pad disappears the customer returns to ground level in place, including a sale during staging.

[Transport and siege logic](../src/special.cpp) stores passengers as owned unit records outside the active array. The same mechanism carries an APC with its crew under an evacuation aircraft. Embarked units cannot be hit independently or supply vision. Restored IDs are merged in order for binary search. Disembarking requires passable space and a valid ramp, with 22 m of reach for landing craft. Bastion deployment uses 150 simulation ticks per direction and suspends motion and firing during the transition.

[Submarine detection](../src/vision.cpp) keeps a per-hull alliance mask for sonar contacts. A shot exposes the attacker for 150 ticks, refreshed on each launch. Use `canSeeUnit` to decide whether to target or show a unit. Terrain visibility still uses `canSee`. See [battlefield effects](effects.md) for debris, tread transfer and long-lived scars.

### Field repairs and capture

Right-clicking a friendly vehicle with an Engineer or Repair truck starts a service order. A moving or unreachable target pauses repairs. An Engineer needs 180 uninterrupted ticks to restore a completed building or 300 to capture it. `finishService` runs after incoming damage, before removal of casualties. A surviving Engineer enters the building without generating a wreck. A captured site drops pending production and switches power, storage and Radar ownership. Targeting orders against the new ally are canceled. Survival is checked after transfers as well as destruction.

### Ground vehicle refits

`Battle::refit` requires a standard combat vehicle or custom rig, a compatible saved land design and an accessible enabled Repair pad. The Strider uses a fixed armament. Matching drive and hull are required. The simulation snapshots the new weapons and plan name, assigns a route and charges the player at dispatch. See [field service](field-guide.md#refitting-weapons) for prices. Each pad processes one arrived order at a time. Fitting takes 360 ticks within 20 m of the pad center. Disabled power, insufficient power or a missing component prerequisite pauses work.

An order to move, attack or stop cancels the refit and refunds the fee. Loss of the pad also refunds a surviving vehicle. Destruction of the vehicle loses the payment. During refitting, the pad suspends normal healing for that vehicle. Completion changes the weapon kit and range, sets the role to Custom and preserves the ID, damage, maximum health, speed, cooldowns and group assignments.

## Routes and combat

[Navigation](../src/navigation.cpp) uses four movement classes. Land covers infantry, legs, tracks and wheels. Harvesters use the movement class of their chosen drive. Water covers both ship decks. Hover permits travel across both surfaces. Aircraft fly directly at a fixed altitude. Each selection is partitioned by movement class before formation slots are assigned. Incompatible move orders leave existing paths untouched. Ground and sea units can still focus fire on a target across the shoreline.

The pathfinder plans for legal clearance. It does not optimize travel time across materials. `surfaceAt` and `speedFactor` apply the [drive multipliers](field-guide.md#terrain-and-speed) on every movement tick. The terrain shader and radar use the same road layout and wet patches. A truck can move across live mineral cells. A route through mud can be slower than a manually chosen road.

### Continuous shore checks

Each [coast definition](../titan/water.hpp) contains a directed bank and up to two circular islands. The one-metre grid stores signed horizontal distance in metres. Positive means water. This value represents distance from shore, not bathymetry. [Terrain sampling](../titan/arena/terrain.hpp) tapers hills at the water's edge. The camera, minimap, water surface and pathfinder use the same coordinates.

`buildGraph()` projects arena cover, drills and current buildings onto a 361 × 361 lattice with three intervals per construction cell. Each vertex records the legal movement classes. A flood fill identifies disconnected regions after placement or destruction. The search connects the actual start and destination to nearby vertices, including off-grid approach points in narrow gaps. Weighted A* expands eight neighbors. Path smoothing removes waypoints only when the direct shortcut is legal.

A ground unit needs 4.35 m of clearance. A boat needs 5.8 m. A swept segment checks the starting point before traversing the shoreline grid and also tests expanded solid footprints. The interpolated shore distance along a line is quadratic within each cell. `clearsShore` checks both ends and the interior minimum of each interval near the bank. This matters when a hull grazes a turn without its center crossing the shoreline. Obstacle checks use 32 m spatial buckets. Unit separation tracks the occupied cells of a separate grid. Local separation uses the same surface checks as orders. If one half-step is blocked, the other unit can keep its legal half-step. Rolling back an obstructed movement step still leaves the firing phase of that tick available.

`unjam` handles traffic. A unit without two metres of progress in 75 ticks first checks whether it is close enough to a destination that others already occupy. The tolerance grows with every attempt. Otherwise it steps aside, preferably to the right, or backs out of a single-file lane if the unit ahead has the lower ID. Trucks may pass through allied hulls for a moment instead, so a walled-in receiving bay cannot stop an economy. Large formations still need time in narrow lanes.

### Ports and combat

`berths()` samples the shoreline near completed friendly structures and held drills and filters the candidate positions through `canBuild`. Other legal sites can be chosen manually. A Shipyard aligns its slip with the cardinal direction of the strongest waterward slope. Construction reserves the exit. A Gunboat always spawns 17 m in front of its producer. If the slip is occupied, the first job waits at 100% and the account is charged only once.

A focused attack on a target across the shore searches for a reachable firing position inside weapon range with line of sight. Gunboats cannot capture or contest drills. The skirmish AI builds a port, deploys patrol boats and produces hovercraft at its Factory. It uses the coastal drill as a patrol objective before looking for enemy buildings to shell.

Move allows fire on the march. Attack-move pauses to fight. Focus follows a specific unit or attacks a building. Stop cancels pursuit and parks Harvesters. The [Titan rig](../titan/mech/rig.cpp) supplies muzzle transforms. [Gunboat geometry](../src/gunboat.hpp) supplies the stabilized muzzle position, including hull pitch, roll, aim and recoil.

Aircraft targeting uses the same eligibility check for explicit orders, AI orders, target retention and automatic acquisition. Rocketeers, missile ships, gun and laser drones, and vehicles carrying roof rockets can select aircraft. A vehicle attacking a drone holds its side weapons and fires the roof rack alone. Bombers and vehicles with a jammer or howitzer have no anti-air weapon. Area damage still uses the blast distance.

Direct fire resolves immediately. Target selection and route searches test the aimed pose, including barrel elevation, side arms, roof mounts and boat motion. A direct shot requires a clear view from the hull and an unobstructed path from hull to muzzle and from muzzle to target. An open gun keeps the unit in place while it reloads. If all firing lines are blocked during a focused attack, mobile units seek a different angle. At release, each ready weapon checks its actual muzzle. A deployed Bastion and a roof howitzer check the launch segment before following the shell arc.

Custom vehicles have a separate range for their side arms. Zero, one and two lasers give both arms 40, 48 and 69 m respectively. A howitzer can reach 94 m without extending the side weapons. Powered Radar adds 8 m. A structure comes into range at its nearest wall.

Howitzers check 24 segments of the intended arc. If a segment hits cover, eight bisections locate the impact. For a surviving fraction *f* of the flight, the effect uses the new endpoint, duration scaled by *f* with a one-tick minimum, and arc height scaled by *f²*. This keeps the original curve up to contact. The 18 m blast uses three-dimensional distance to a unit or the closest point on a building, including its roof.

### Platforms and sorties

Below half health, machinery carries a fractional wear value in the draw parameters while the integer part still identifies the paint mode. Local coordinates anchor soot and exposed metal to hull panels. The effect clock and unit ID control smoke, sparks and flames. Repairing to half health clears all three, and hidden units cannot emit visible particles.

A saved Design stores the platform family, chassis and mission parts. A ship or drone uses the drive index for its deck or airframe, and the left slot for the payload. Gunboat and Warden are the underlying deployed roles. Corvette and Bomber are factory presets. A jammer ship trades its weapon for interference. A mobile ground jammer replaces only the roof mount. The Strider uses its own four-legged rig with dual lasers and an independent howitzer.

A bomb rack carries three bombs. The last drop records the target and its last seen position, then sends the aircraft to the closest completed, enabled Helipad. It checks pad availability throughout the return. Without a pad it waits for one. After 180 ticks within 12 m the rack refills. If the assigned target survives and remains hostile, the aircraft revisits its last observed position. Tracking resumes when allied sight returns. A fresh order can change or cancel the assignment.

### Autonomous defenses

Each completed defense scans every six ticks and rechecks eligibility when ready to fire. Units take priority over structures. Only Missile batteries can select aircraft. Flame jets apply a direct hit and test a widening ground strip for additional exposed enemies every 15 ticks at full power. The range check includes the outer boundary and measures distance to a structure's footprint. A powered Radar adds 8 m. A blocked line to the nearest target leaves other targets eligible. Guns track yaw and pitch between shots. The [mount geometry](../src/battery.hpp) determines the muzzle position for the effects.

A power deficit reduces the amount of reload progress per tick to 0.35. Normal progress resumes on the next powered tick. Damage per shot stays constant. The same factor slows production.

## Verification

[Strategy tests](../tests/strategy_tests.cpp) exercise mixed queues, exact cancellation and refunds, compatible refits, depot capture and destruction, AI priorities and reaction times. [Vision tests](../tests/vision_tests.cpp) check shared sight, drill sectors, masking, map memory, rich seams and exact payouts. [Model tests](../tests/model_tests.cpp) check wear thresholds and compare all 96 land loadouts, two ship decks and two airframes with every payload and all three cargo appearances. Run [`tests.bat`](../tests.bat) for the CPU suites. See [engineering notes](engineering.md) to enable Vulkan tests. [Logistics tests](../tests/logistics_tests.cpp) cover one-cell routes, docking, blocked Refinery deliveries, AI recovery, multiple trucks, modular Harvesters, repair, capture and flame damage. [Traffic tests](../tests/traffic_tests.cpp) cover the layout of computer bases, crowded Refineries, shared destinations and opposing columns in a narrow passage. [Battle tests](../tests/battle_tests.cpp) cover all six maps, anti-air eligibility, automated HQ assaults, bomb sorties, technology loss and restoration, an uncapped production queue, harvesting, drill income, power loss and structure behavior. [Camera tests](../tests/camera_tests.cpp) verify projection and terrain picking. [Navigation tests](../tests/navigation_tests.cpp) cover both launch sites, blocked slips, water routes, coastline grazing, island detours, coastal fire and hover crossings. [Client tests](../tests/client_tests.cpp) exercise movement marks, shipyard placement and minimap orders at three resolutions.
