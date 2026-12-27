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

`buildGraph()` connects corners around [arena cover](../titan/layout.hpp), drills and building footprints expanded by 4.35 m. Placing or losing a structure rebuilds the graph. A* finds paths on the XZ plane and [terrain sampling](../titan/arena/terrain.hpp) sets ground height. Helicopters fly directly. Ground units share conservative clearance, including infantry. Spatial buckets limit contact checks to neighboring cells. Local separation reduces overlaps, but dense formations can still stall in narrow passages.

Move allows fire on the march. Attack-move pauses to fight. Focus follows a specific unit or attacks a building. Stop cancels pursuit and parks Harvesters. The [Titan rig](../titan/mech/rig.cpp) supplies muzzle transforms. Direct fire resolves immediately. Howitzers check 24 segments of an arc and apply splash damage on impact.

## Verification

Run [`tests.bat`](../tests.bat) for the CPU suites. See [engineering notes](engineering.md) to enable Vulkan tests. [Battle tests](../tests/battle_tests.cpp) cover all six maps, automated HQ assaults, 64 designs, an uncapped production queue, harvesting, drill income, power loss and structure behavior. [Camera tests](../tests/camera_tests.cpp) verify projection and terrain picking. [Client tests](../tests/client_tests.cpp) exercise input separately.
