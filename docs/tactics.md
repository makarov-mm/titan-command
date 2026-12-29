# Tactical playtests · 0.11.0

The [field guide](field-guide.md) covers controls and unit statistics. The recorded duels below used version 0.11.0. In 0.13.0 every army opens with one Headquarters, two Line tanks and three Riflemen. Establish mining before committing to a second front. The last section proposes future variations.

## Open a second mining route

Hold a drill near a distant mineral field. Spend 400 credits on a Refinery within 54 m of the uncontested drill and leave its southern striped bay clear. The truck included with the building automatically seeks ore. Escort it with a Flanker and keep a Rocketeer near the unloading point. A second truck ordered at your existing Refinery costs 180 credits but still has to haul ore back to the original bay.

The stronger base buildings make a mining raid a practical alternative to an early headquarters assault. A 5,400 HP Refinery can survive a short raid. Its light wheeled Harvester has 1,400 HP and carries up to 660 credits of rich ore. Intercept the returning truck or occupy the bay just before the new building opens to delay its first delivery.

## Take a repair post

Start on Wind Cape. Send a Flanker to scout the central neighborhoods. Right-click a visible repair post with a ground unit to approach the capture ring, then defend it for five seconds. Use a second unit to intercept enemies near the roads. Once you hold the yard, bring damaged vehicles within 36 m and stop them. Only one vehicle receives service at a time.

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
