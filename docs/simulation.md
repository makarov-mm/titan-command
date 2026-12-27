# Battle simulation

The [field guide](field-guide.md) lists costs, timings, weapons and controls. The simulation runs without a window or graphics device. To reproduce an AI match, create a [`tc::Battle`](../src/battle.hpp), call `reset(arena)`, set `autoplay[0] = true` and call `step()` until `winner` changes from −1. Team 0 starts in the south. Both teams use the same catalog.

## Fixed steps and identity

The [desktop loop](../src/main.cpp) accumulates elapsed time during play. Each [`Battle::step()`](../src/battle.cpp) advances exactly 1/60 second. The step resolves arriving shells, runs AI decisions, advances construction and production, moves units and fires their weapons. Incoming damage accumulates until all combatants have acted. Two opponents can destroy each other on the same tick.

Unit and building IDs share one increasing sequence within a match. Keep IDs across ticks and use `find(id)` or `building(id)` to resolve them. Deployment and destruction can invalidate pointers. The last completed headquarters determines survival. If both teams lose their final headquarters simultaneously, the larger surviving army wins, with team 0 breaking an exact tie.

## Structures and orders

`canBuild` and `canProduce` return null on success or an English message key for the [localization table](../src/i18n.cpp). The [client](../src/client.cpp) uses those queries for feedback. The simulation checks the same constraints again before spending credits. AI players use the same construction and production methods.

Each completed producer owns a FIFO queue. A `Job` stores its design and name by value. Deployment transfers both to the new unit. Editing or removing a [saved blueprint](../src/profile.cpp) leaves existing orders intact. The team queue is a summary for the HUD. `refresh()` recalculates supply, demand, radar status, storage and the summary after changes.

`gather()` handles field selection, loading, refinery docking and partial deposits. The truck deducts minerals when loading. A full account leaves excess cargo in the truck. The three drill sites use the existing `relays` array. `objectives()` updates capture each tick and grants income once per second.

## Routes and combat

[Navigation](../src/navigation.cpp) uses four movement classes. Land covers infantry, Harvesters, legs, tracks and wheels. Water covers Gunboats. Hover permits travel across both surfaces. Aircraft fly directly at a fixed altitude. Each selection is partitioned by movement class before formation slots are assigned. Incompatible move orders leave existing paths untouched. Ground and sea units can still focus fire on a target across the shoreline.

### Continuous shore checks

Each [coast definition](../titan/water.hpp) contains a directed bank and up to two circular islands. The one-metre grid stores signed horizontal distance in metres. Positive means water. This value represents distance from shore, not bathymetry. [Terrain sampling](../titan/arena/terrain.hpp) tapers hills at the water's edge. The camera, minimap, water surface and pathfinder use the same coordinates.

`buildGraph()` projects arena cover, drills and current buildings onto a two-metre lattice. Each vertex records the legal movement classes. A flood fill identifies disconnected regions after placement or destruction. A* connects the actual start and destination to nearby vertices, expands eight neighbors and removes waypoints only when the direct shortcut is legal.

A ground unit needs 4.35 m of clearance. A boat needs 5.8 m. A swept segment tests expanded solid footprints and the shoreline. The interpolated shore distance along a line is quadratic within each cell. `clearsShore` checks both ends and the interior minimum of each interval near the bank. This matters when a hull grazes a turn without its center crossing the shoreline. Spatial buckets limit collision checks to neighboring cells. Local separation uses the same surface checks as orders. Large formations can still congest narrow lanes.

### Ports and combat

`berths()` samples shoreline positions and filters them through `canBuild`. Other legal sites can be chosen manually. A Shipyard aligns its slip with the cardinal direction of the strongest waterward slope. Construction reserves the exit. A Gunboat always spawns 17 m in front of its producer. If the slip is occupied, the first job waits at 100% and the account is charged only once.

A focused attack on a target across the shore searches for a reachable firing position inside weapon range with line of sight. Gunboats cannot capture or contest drills. The skirmish AI builds a port, deploys patrol boats and produces hovercraft at its Factory. It uses the coastal drill as a patrol objective before looking for enemy buildings to shell.

Move allows fire on the march. Attack-move pauses to fight. Focus follows a specific unit or attacks a building. Stop cancels pursuit and parks Harvesters. The [Titan rig](../titan/mech/rig.cpp) supplies muzzle transforms. Direct fire resolves immediately. Howitzers check 24 segments of an arc and apply splash damage on impact.

## Verification

Run [`tests.bat`](../tests.bat) for the CPU suites. See [engineering notes](engineering.md) to enable Vulkan tests. [Battle tests](../tests/battle_tests.cpp) cover all six maps, automated HQ assaults, 64 designs, an uncapped production queue, harvesting, drill income, power loss and structure behavior. [Camera tests](../tests/camera_tests.cpp) verify projection and terrain picking. [Navigation tests](../tests/navigation_tests.cpp) cover both launch sites, blocked slips, water routes, coastline grazing, island detours, coastal fire and hover crossings. [Client tests](../tests/client_tests.cpp) exercise shipyard placement and minimap orders at three resolutions.
