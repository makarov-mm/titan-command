# Fighting in ruined districts

Every sector contains four pairs of broken road approaches and two neutral Repair depots. Scouts reveal the sites and their current condition. Both banks of a crossing share progress. A destroyed apartment or depot leaves a traversable rubble lot.

## Clear a line of fire

Select armed units and **right-click a visible apartment block** to focus fire on it. The health bar appears when the building takes damage. Artillery shells and dropped bombs also damage nearby masonry. If the firing lane is blocked by another structure, approach from a different angle or use indirect fire.

| Remaining health | Result |
|---|---|
| Above two thirds | The original silhouette provides full cover. Some buildings are already missing walls at the start of the match. |
| At most two thirds | The top floor collapses. Windows, signage and roof equipment break away. Shots above the shortened roof can now pass. |
| At most one third | The remaining shell is reduced to its lower stories. Smoke and fire mark the breach. |
| Zero | The structure collapses. Infantry, vehicles and hovercraft can cross the plot. A clear path also exposes forces that were sheltering behind it. |

Apartment blocks and Repair depots are destructible. Rocks, shipping containers, industrial scenery and other local landmarks remain fixed. A building's solid footprint blocks ground movement until the last stage. A passage through rubble can still be closed by another obstacle or a newly constructed building.

### One block on Wind Cape

The firing position and camera stay fixed. The same building loses floors in two steps. The blast leaves the road behind it exposed.

| [Before the attack](../preview/Tower.png) | [Upper floor lost](../preview/Breach.png) | [Lower shell](../preview/Shell.png) |
|---|---|---|
| ![Apartment cover](../preview/Tower.png) | ![Shorter silhouette](../preview/Breach.png) | ![Last intact walls](../preview/Shell.png) |

[Final collapse](../preview/Demolition.png) · [Passable rubble](../preview/Rubble.png)

## Restore an assault route

1. Select an Engineer. In sight, each damaged approach displays **Rebuild crossing**.
2. **Right-click either approach**. The Engineer walks to a work position outside its footprint. Keep both approaches clear of enemy patrols.
3. Protect the Engineer for **eight uninterrupted seconds**. The workers clear broken concrete, lay rails and install a temporary deck. Only one Engineer is required.
4. Green edge lights signal that the route is open. Issue a move order across the repaired span. The Engineer survives and can start the next job.

An enemy ground patrol within 12 m of either approach stops work and resets progress. Hitting the Engineer also resets progress. If the Engineer survives and keeps the order, work resumes when the area is safe. Moving the Engineer away, pressing **B**, giving another service order or losing the Engineer cancels the job.

The repair opens an east-west lane through both formerly solid approaches. A low field deck crosses the existing road at grade, so traffic from all directions shares the junction. This route stays open for the rest of the skirmish. It is not a second elevated navigation layer or a bridge over navigable water.

| [Blocked approaches](../preview/Closed.png) | [Work in progress](../preview/Crossing.png) | [Column crossing](../preview/Open.png) |
|---|---|---|
| ![Broken viaduct](../preview/Closed.png) | ![The Engineer lays the deck](../preview/Crossing.png) | ![Vehicles taking the new road](../preview/Open.png) |

## Control a Repair depot

Look for a wrench on the roof and a cross above the building. **Right-click the depot** to send troops toward it. Ground units or hovercraft within 30 m of the center can capture or recapture it after five uncontested seconds. Enemy presence interrupts service. A captured depot grants 76 m of allied sight.

Stop a damaged vehicle within 36 m of an allied depot. The crew restores 70 HP per second to one stationary vehicle at a time, prioritizing the lowest fraction of remaining health. A mint beam and sparks identify the vehicle being repaired. No Engineer or credits are consumed. A depot can service your allies as well. Aircraft and ships cannot use it.

If the enemy controls the route, select armed units, press **T** and click a visible hostile or neutral depot to demolish it. Each depot has 1,400 HP. Destruction ends repairs and removes the capture point permanently. An allied depot cannot be deliberately targeted.

[Capturing the post](../preview/Claim.png) · [Repairing a vehicle](../preview/Depot.png)

## Implementation and tests

- [City simulation](../src/city.cpp) keeps the cover index stable as a building takes damage. Attack orders, area damage, Engineer work and movement clearance use the same site state.
- [Street geometry](../titan/arena/city.inc) builds the original block, damaged variants and debris. [Floor heights](../titan/arena/district.hpp) are shared with ballistics. The renderer uses the last visible stage until the site is scouted again.
- [Movement](../src/navigation.cpp) removes opened plots from obstacle buckets and rebuilds route connectivity. Demolishing multiple buildings on one tick requires a single city graph refresh.
- [Depot control](../src/skirmish.cpp) handles contest, recapture and repairs. [Visual effects](../src/effects.cpp) and [debris](../src/models.cpp) use the simulation clock.
- [City tests](../tests/city_tests.cpp) cover all six sectors, direct fire, blast damage, missing upper floors, blocked and restored routes, interrupted repairs and match resets.
