# Field orders

Select the units first. **F1** lists the tactical shortcuts. The same keys work on Windows and macOS.

## Waypoints

Right-click the first destination. Append legs while the squad is still travelling.

| Input | Order |
| --- | --- |
| Shift + right-click on open ground | Add an attack-move. The squad pauses to engage targets it can hit. |
| Ctrl + Shift + right-click on open ground | Add a move. The squad can fire while travelling. |
| Shift + right-click on a visible enemy | Add a focus attack. This also overrides an Engineer's usual capture action. |
| T, then left-click | Issue an immediate attack-move or force an attack on the target. |
| B | Stop, clear the route and end a patrol. |

An idle unit starts its first leg immediately. Each unit can hold 32 additional movement or attack orders. A normal right-click replaces the orders of units that can carry it out. Specialist commands such as boarding, repair and refitting use their own rules. A queued attack is checked again on arrival. If the target has disappeared into fog, the crew skips it. The route marker keeps its original location, so it cannot track hidden units.

The selected column shows a representative route. Red marks attack orders and blue marks travel. Each leg runs through pathfinding independently. A new wall or a destroyed bridge may force a detour.

## Patrol

Point at the desired turnaround point on the terrain or minimap and press **P**. Each unit alternates between its starting position and its assigned slot at the far end. The patrol will stop to fight. A replacement order or **B** ends the patrol. A queued order takes over at the next turnaround. Harvesters keep their industrial orders.

## Stance

Press **K** to cycle the selected combat units through the following settings. A mixed selection follows the first armed unit's next setting. Hover over a single combat unit's portrait to read its stance.

| Stance | Behavior |
| --- | --- |
| Defensive | The default. Engage enemies in range and chase only explicit targets. |
| Aggressive | Idle combat units can pursue a visible enemy up to 32 m from their post. They return if the target breaks contact. Bombers and deployed Bastions keep their usual flight and firing rules. |
| Hold position | Halt and cover the current position. Only targets within firing range are eligible for focus fire. A new movement order can still move the unit. |

## Formations

Press **L** to cycle through box, line, column and wedge. The next movement or patrol order uses the selected formation. A line faces the direction of travel. Use a column for a narrow street and a wedge to advance with one vehicle ahead. The formation specifies arrival slots. Units can break formation to navigate obstacles. Ground, hover, sea and air groups each choose compatible slots.

## Field repair

An idle Repair truck checks for damaged friendly machinery within crane reach every 12 simulation ticks. It works on the most damaged unit by health percentage first. It needs a clear line to the hull. Automatic service stays in place. Right-click a damaged vehicle to follow it instead. A truck busy refitting a vehicle cannot provide automatic repairs at the same time.

## Computer commanders

Easy keeps its slow opening and small raids. On Hard and Very Hard, Balanced and Economy commanders can send a fast scout into unexplored terrain before the main attack. A Fortress keeps its garrison at home during the build-up. A Rush commits its opening force to the assault.

On Hard and Very Hard two slots in each eight-unit production cycle can respond to current contacts. Aircraft draw rocket-equipped Flankers, a concentration of infantry draws Flame tanks, and heavy vehicles or several defensive batteries draw Artillery. A commander must have the technology, resources and production building for the counter. If a target disappears into the fog, its composition no longer influences new orders.

Allies share sight. Commanders spread their patrols across drills and can reinforce an ally already attacking a visible headquarters. A mobile wing can take a second approach with two attack-move legs. When an enemy start is empty, patrols look beyond the drills, check other starts and revisit previously explored areas for relocated bases. They do not learn the position of a new headquarters from the victory rules.

Hard and Very Hard commanders with a working Barracks and enough income can fund one troop shuttle after the first offensive and the two-minute mark. Known anti-air batteries favour an APC. A well-funded commander with a Helipad can use a Dropship. The nearest eligible infantry form a squad of up to three and walk to the ramp. The shuttle waits up to 18 seconds before leaving with the troops on board. It compares four landing approaches against visible, powered defenses, unloads on open ground and returns for another squad. A blocked landing keeps the passengers aboard. Intercepting the transport destroys the troops inside.

On Hard and Very Hard, Standard prioritizes hostile air defenses when directing artillery. Foundry Union keeps a tighter assault group and pulls heavy machines back earlier. Caravan sends a larger flanking group around the outside. A Fortress commander with enough cash can add a faction bunker after the opening defenses.

## Tactical playtests · 0.11.0

The [field guide](field-guide.md) covers controls and unit statistics. The recorded duels below used version 0.11.0. In 0.13.0 every army opens with one Headquarters, two Line tanks and three Riflemen. Establish mining before committing to a second front. The last section proposes future variations.

## Open a second mining route

Hold a drill near a distant mineral field. Spend 400 credits on a Refinery within 54 m of the uncontested drill and leave its southern striped bay clear. The truck included with the building automatically seeks ore. Escort it with a Flanker and keep a Rocketeer near the unloading point. A second truck ordered at your existing Refinery costs 180 credits but still has to haul ore back to the original bay.

The stronger base buildings make a mining raid a practical alternative to an early headquarters assault. A 5,400 HP Refinery can survive a short raid. Its light wheeled Harvester has 1,400 HP and carries up to 660 credits of rich ore. Intercept the returning truck or occupy the bay just before the new building opens to delay its first delivery.

## Take a Garage

Start on Wind Cape. Send a Flanker to scout the central neighborhoods. Right-click a visible Garage with a ground unit to approach the capture ring, then defend it for five seconds. Use a second unit to intercept enemies near the roads. Once you hold the yard, bring damaged vehicles within 36 m and stop them. Only one vehicle receives service at a time.

A damaged Strider can withdraw to a safe base or wait near the front while its escort holds the ring. An opponent can raid that ring to force a retreat. Destroying a yard denies both sides a place to repair. This draws on the territorial pressure in *Z* and gives the district a purpose after its ore is gone.

## Refit a surviving machine

Select a starting Brawler, open the Workshop and install one laser in place of a rotary gun. Keep the heavy hull and legs, name the design and save it. Build a Repair pad, then right-click the pad with that same Brawler and choose the plan. The conversion costs 45 credits and occupies the bay for six seconds after arrival.

Protect the pad and route during conversion. The same unit keeps its control groups and damage. An alternative is to order a whole replacement from the Factory while the Brawler stays on patrol. The trade-off puts the modular design approach of *Warzone 2100* to use during a battle.

## Open a second approach

On Red Canyon, scout a pair of damaged viaduct approaches, send an Engineer to one end and protect both. Work needs eight uninterrupted seconds. Take the new route with a tracked column while fast units flank on the road. Opponents can send a patrol close to either approach or fire on the Engineer to reset progress. The shortcut stays open for everyone after completion.

## Cover a drill against air raids

Capture a drill with a ground patrol. The alliance immediately sees every sight cell closer to that drill than to any other. Check the coast too. A hostile jammer can leave a blind spot inside your sector. Send a scout close to it before committing a column.

Bring Rocketeers or vehicles with roof rockets to the ring. A machine gun or flamethrower can defend against ground troops but cannot hit drones. At the coast a missile boat can cover the shoreline. A gun or laser drone can intercept aircraft, whereas a bomber requires an escort.

## Twelve automated duels

These historical results use the original difficulty names. Choose Normal, Hard and Very Hard today for the former Easy, Normal and Hard decision schedules.

The 2026-12-27 runs used the 0.11.0 Release simulation with the new building health and Refinery deliveries. Each pair used the same map, southern AI and northern play style. Only the northern difficulty changed. Both players used the standard starting roster and economy. The southern commander was slot 0 with autopilot enabled. Each run allowed up to 1,800 simulated seconds at 60 ticks per second. Every duel ended in a headquarters victory.

| Sector | South | North | Winner | Game seconds | Post used for repair |
|---|---|---|---|---:|---|
| Pier 07 | Hard Rush | Normal Fortress | North | 348.3 | South |
| Pier 07 | Hard Rush | Hard Fortress | North | 338.9 | North |
| Red Canyon | Hard Fortress | Normal Rush | South | 331.4 | South |
| Red Canyon | Hard Fortress | Hard Rush | South | 295.5 | North |
| Polar Station | Normal Balanced | Easy Rush | South | 167.8 | Neither |
| Polar Station | Normal Balanced | Normal Rush | North | 109.6 | Neither |
| Jungle Ruins | Hard Rush | Normal Balanced | South | 133.1 | Neither |
| Jungle Ruins | Hard Rush | Hard Balanced | South | 234.0 | Both |
| Wind Cape | Hard Fortress | Normal Economy | South | 347.0 | South |
| Wind Cape | Hard Fortress | Hard Economy | North | 1,038.7 | Both |
| Sahara | Normal Rush | Easy Economy | South | 296.9 | Neither |
| Sahara | Normal Rush | Normal Economy | South | 327.2 | Neither |

Sampling every simulated second recorded captured posts in ten matches and an active repair in seven. Changing the northern difficulty reversed the result on Polar Station and Wind Cape. Fortress defended successfully against Rush in the four tested encounters. These are deterministic examples. More starts, mirrored matchups and player trials are necessary to assess overall balance.

The longest fight occurred on Wind Cape. With Economy at Normal, the first observed headquarters damage came at 293 seconds and Fortress won at 347.0 seconds. With Economy at Hard, the first observed damage came at 291 seconds, but the northern commander won after more than 17 minutes. Both sides used field repairs in that duel.

To reproduce a row in 0.11.0, follow the [simulation example](simulation.md#computer-commanders) with `tc::preset(2)`. Set `match.difficulty[0]`, `match.tactic[0]`, `match.difficulty[1]` and `match.tactic[1]` from the row. Call `battle.reset(arena,match)`, set `battle.autoplay[0]=true` and call `battle.step()` until `battle.winner>=0`. Use `battle.time` for the duration. After the first step and every 60 steps thereafter, inspect living `battle.city` depots. Record the owner when `owner >= 0` and count service for that owner when `worker >= 0`. The table shows which commander received a sampled repair at least once.

## Further experiments

- Try a naval refit at the Shipyard that occupies the launch slip. Compare the time to change a missile corvette into a jammer with the time to build its replacement.
- Test a short local sensor blackout as a way to break long sieges. A stationary signal vehicle would need to hold an exposed relay for eight seconds. Signal flares would reveal its position, giving the enemy time to interrupt the channel. The blackout would affect distant sight for twelve seconds while preserving the vision of troops at close range. It would do no damage and leave production running.
