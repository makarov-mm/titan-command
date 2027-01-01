# Faction and starting position trials · protocol 27

Caravan won **337 of 608** appearances (55.4%), Standard **297** (48.8%) and Foundry Union **278** (45.7%). The biggest differences occurred on particular battlefields. Foundry Union won 7/32 in the Sahara and 24/32 in the Flooded District. On Fern Basin, the army at pad 5 won 41/48 games across the factions. Test the opening routes on these maps before changing faction prices for every battlefield.

## How to read the results

The Windows Release simulation ran [912 duels](duels-27.csv) across the 19 stock maps. Both commanders used the same Hard tactic, dynamic weather and the All bases victory rule. Each of three faction pairs played in both seat orders with both assignments of pads 1 and 5, once for each of four tactics. Matches ended in victory or after 4,200 seconds. All finished, with a median time of 14:46 and a longest time of 45:14. See the [reproduction commands](stress.md#separating-starting-terrain-from-seat-order).

Seat identifies the controller. Pad identifies its physical starting location. Reversing the pad assignment while keeping both commanders fixed changed the winner in 250 of 456 pairs. In those pairs the same pad won twice. Pad 1 won 484 of 912 games overall, seat 1 won 472. Averages across maps conceal strong advantages in opposite directions. The simulations are deterministic. These are counts of scenarios, not independent samples of human win rates.

| Matchup | Wins, first faction | Wins, second faction |
|---|---:|---:|
| Standard vs Foundry Union | 155 | 149 |
| Standard vs Caravan | 142 | 162 |
| Foundry Union vs Caravan | 129 | 175 |

## Tactics and economy

Each faction played 152 times per tactic. Caravan's largest lead came in Rush, while Economy finished within four wins across all three factions. Foundry Union's median income per minute in Fortress games was 1,122 credits, against 1,602 for Standard and 1,637 for Caravan. Check whether slow deployments expose the first expansion to raids.

| Shared tactic | Standard wins | Foundry Union wins | Caravan wins | Pad 1 wins / 228 | Seat 1 wins / 228 | Median duration |
|---|---:|---:|---:|---:|---:|---:|
| Balanced | 67 | 77 | 84 | 129 | 113 | 11:02 |
| Rush | 74 | 60 | 94 | 138 | 126 | 8:09 |
| Fortress | 78 | 65 | 85 | 96 | 114 | 26:24 |
| Economy | 78 | 76 | 74 | 121 | 119 | 18:02 |

The side with higher total income won 890 of 912 games. Surviving longer and holding more ground also increase earnings. The median income per game minute was 1,390 credits for Standard, 1,337 for Foundry Union and 1,447 for Caravan. The rates below use income from the entire match, including time lost to combat.

### First three minutes

The columns ending in `_180s` record each scenario repeated to three minutes or victory. One Rush game on Knife Pass ended at tick 10,692 (2:58.2). Across 912 openings, the side ahead on income won 552, lost 321 and the remaining 39 openings had equal income. A lead at three minutes predicted the outcome in 63.2% of games with unequal earnings.

| Map | Pad with more opening leads | Leads in 48 games | Wins for this pad | Wins for the side with higher opening income |
|---|---:|---:|---:|---:|
| Knife Pass | 1 | 46 | 37 | 37 |
| Fern Basin | 5 | 43 | 41 | 40 |
| Wind Cape | 1 | 41 | 38 | 39 |
| Pripyat | 1 | 48 | 24 | 24 |

Review the two compact maps and Wind Cape first. Compare the first Harvester round trip and access to contested drills on both starts. On Pripyat the opening income lead translated into a win only half the time, so moving resources based on the opening alone could introduce a new bias.

## Map results

Each row covers 48 games. Each faction played 32 times. Pad 1 and seat 1 each played 48 times. The opposite pad won the remaining games.

| Battlefield | Standard | Foundry Union | Caravan | Pad 1 | Seat 1 | Median income/min, pads 1 / 5 | Median time |
|---|---:|---:|---:|---:|---:|---:|---:|
| Fern Basin | 15 | 19 | 14 | 7 | 25 | 896 / 1845 | 9:53 |
| Knife Pass | 13 | 19 | 16 | 37 | 25 | 1631 / 965 | 8:44 |
| Archipelago | 14 | 18 | 16 | 17 | 29 | 1194 / 1647 | 19:10 |
| Autumn Frontier | 16 | 18 | 14 | 19 | 29 | 1373 / 1699 | 14:16 |
| Blossom Pass | 18 | 15 | 15 | 26 | 26 | 1652 / 1682 | 19:20 |
| Breadbasket | 15 | 11 | 22 | 29 | 25 | 1521 / 1472 | 16:42 |
| Red Canyon | 13 | 15 | 20 | 32 | 24 | 1572 / 1286 | 10:34 |
| Concrete Jungle | 20 | 11 | 17 | 22 | 24 | 1173 / 1384 | 15:58 |
| Sahara | 23 | 7 | 18 | 32 | 26 | 1694 / 1357 | 16:43 |
| Flooded District | 9 | 24 | 15 | 27 | 21 | 1172 / 1181 | 19:30 |
| Giza Plateau | 11 | 15 | 22 | 32 | 22 | 1881 / 1246 | 11:59 |
| Icebreaker | 16 | 14 | 18 | 14 | 24 | 1107 / 1664 | 11:38 |
| Industrial Wasteland | 13 | 12 | 23 | 23 | 25 | 1339 / 1296 | 13:46 |
| Jungle Ruins | 20 | 15 | 13 | 21 | 23 | 1412 / 1572 | 17:29 |
| Pier 07 | 15 | 15 | 18 | 27 | 23 | 1470 / 1518 | 15:17 |
| Polar Station | 19 | 8 | 21 | 23 | 25 | 1305 / 1265 | 14:33 |
| Pripyat | 17 | 12 | 19 | 24 | 22 | 1392 / 1566 | 17:05 |
| Timberland | 16 | 13 | 19 | 34 | 32 | 1745 / 1139 | 16:51 |
| Wind Cape | 14 | 17 | 17 | 38 | 22 | 1824 / 1291 | 14:27 |

## Full lobbies

The [full-capacity results](starts-27.csv) contain 426 player records across 57 free-for-alls. Each map hosted three games, one per faction. All commanders in each game used that faction and Balanced tactics. The 17 full-size maps use their eight-player ore layout. In all **51 eight-player games**, a corner player won (pads 1, 2, 5 or 6). No player on pads 3, 4, 7 or 8 won. Median income per minute was 822 in the corners and 302 for the remaining positions, including time after elimination. On Pier 07, Autumn Frontier and Blossom Pass the same corner won all three games. The six compact games used two or four players and are outside the eight-player counts.

Repeating the same scenarios to 60 and 180 seconds separates the opening from the final score. The columns ending in `_60s` and `_180s` in the player records contain these snapshots. Combat had already started at 60 seconds. In all 51 eight-player openings the four corners together had more units left at 180 seconds than the four side positions combined.

| Opening | Pads | Players | Median credits earned | Median units left | Eliminations |
|---|---|---:|---:|---:|---:|
| 60 s | Corners | 204 | 1,102.5 | 6 | 0 |
| 60 s | Sides | 204 | 1,100 | 5 | 0 |
| 180 s | Corners | 204 | 4,400 | 14 | 0 |
| 180 s | Sides | 204 | 4,095 | 7 | 16 |

These free-for-alls used the default seat order throughout. The result warrants testing exposure to neighboring armies, early expansion distance, path congestion and target choice. Changing one of those factors at a time and replaying both seat orders will help separate their effects. No prices, unit statistics or map layouts were adjusted based on this trial.

## Run integrity

During parallel execution a Windows process for Archipelago with Economy tactics stopped after three rows with exit code `0xC0000409`. A standalone six-game rerun reproduced those rows and supplied the complete set used here. The fourth game also finished separately. Eight simultaneous Release processes then repeated all six games each. All 48 results matched the standalone run field for field. The six-game rerun and the traffic and strategy suites passed under MSVC AddressSanitizer. These runs did not establish the cause of the original exit.
