# Eight-army simulation stress test on Windows

[simulation_stress](../tools/simulation_stress.cpp) runs the production simulation and navigation code in one process. Eight independent Hard commanders play a free-for-all with dynamic weather and the All bases rule. Seat order cycles Standard, Foundry Union and Caravan, and independently cycles Balanced, Fortress, Economy and Rush. Each round starts from the same stock map data and runs at 60 ticks per game second as fast as the CPU allows. The renderer, audio, sockets and player profile stay out of this workload.

## Mirrored faction trials

[Protocol 27 balance report](balance-27.md) · [Duel results](duels-27.csv) · [Full lobbies](starts-27.csv)

The separate `simulation_duels` target uses the same simulation library without Windows memory sampling. It runs each of the three faction pairings twice, exchanging their starts. Both sides use Hard AI and the same tactic. The default is Balanced. Victory requires destroying all bases and the weather changes during play. Each row gives the game length in 60 Hz ticks, winning side, remaining units, surviving victory buildings, income and kills. An undecided match has winning seat zero. Keep the two seat orders together when comparing builds.

```powershell
cmake --build build/Release --target simulation_duels
.\build\Release\simulation_duels.exe compact 1200 > compact.csv
.\build\Release\simulation_duels.exe fern 2700 > fern.csv
```

Choose `knife`, `fern`, `compact`, a full-size map code such as `pier`, or `all` for all nineteen maps. The second parameter limits each game to 1–7,200 simulated seconds and defaults to 1,200. Use `all 1` to check all 114 duel configurations quickly. The optional third parameter selects a shared tactic for both sides. The default is `balanced`. Keep the tactic name with each CSV because the original duel columns are unchanged.

For the [Flanker comparison](verification.md#flanker-price), run the four tactics at each price. Keep the source revision, compiler options, OS, AI, maps, tick limit and settings identical. Change only the stock Flanker price in the unit catalog. Use a separate control build with the price set to 90. Leave Workshop costs unchanged. The production price is 115.

```powershell
foreach ($tactic in 'balanced','fortress','economy','rush') {
    .\build\Release\simulation_duels.exe all 4200 $tactic > "duels-$tactic.csv"
}
```

Pair rows by map, tactic, seat 1 faction and seat 2 faction. Each price should have 456 distinct rows, including 76 games per faction per tactic. A later finish counts only once. Report undecided matches separately. In the [paired CSV](flanker-duels.csv), the suffixes `_90` and `_115` identify the stock price. Fields ending in 1 or 2 before that suffix refer to the corresponding seat. Each row represents two matches.

On macOS, after configuring the Release tree, run the following from the repository root.

```sh
cmake --build build/macOS/Release --target simulation_duels
for tactic in balanced fortress economy rush; do
    build/macOS/Release/simulation_duels all 2700 "$tactic" > "duels-$tactic.csv"
done
build/macOS/Release/simulation_duels all 180 starts > starts.csv
```

The `starts` mode runs a separate free-for-all for each faction on each map. All commanders in that game use the same faction and Balanced tactics. Every start is occupied, including all four on Fern Basin. The 57 games produce 426 player rows. Seat and physical pad numbers are one-based. Compare early income within the same game and check the unit, kill and defeat columns for signs of combat. An opening sample cannot establish final win rates. In particular, full-size maps use a different resource layer for the default duel than for eight armies.

[Measured compact-map results](verification.md#compact-map-duels)

## Separating starting terrain from seat order

The [duel runner](../tools/simulation_duels.cpp) accepts a fourth argument, `reverse`. It swaps the two deployment markers while preserving the order of the commanders, their factions and the dedicated duel ore layer. The reverse CSV adds the two one-based map pad IDs. The first marker is pad 1 and the opposite marker is pad 5. The ordinary output retains its previous columns.

```powershell
foreach ($tactic in 'balanced','rush','fortress','economy') {
    .\build\Release\simulation_duels.exe all 4200 $tactic > "default-$tactic.csv"
    .\build\Release\simulation_duels.exe all 4200 $tactic reverse > "reverse-$tactic.csv"
    .\build\Release\simulation_duels.exe all 180 $tactic > "default-180s-$tactic.csv"
    .\build\Release\simulation_duels.exe all 180 $tactic reverse > "reverse-180s-$tactic.csv"
}
.\build\Release\simulation_duels.exe all 4200 starts > "starts.csv"
.\build\Release\simulation_duels.exe all 60 starts > "starts-60s.csv"
.\build\Release\simulation_duels.exe all 180 starts > "starts-180s.csv"
```

Match the two runs by battlefield, tactic and **ordered** faction pair. If the winner changes, both games went to the same physical starting pad. If the winner stays the same, compare the other two games with factions exchanged to check seat order. One quartet per pairing and tactic cannot estimate human win probabilities. Income per minute reflects both control of terrain and the outcome of combat.

The separate `starts` mode runs the map at full player capacity with identical factions and Balanced AI. It produces one row per commander. Group by map and faction to count games. Full-size battlefields use the squad ore layout in this mode.

## Weapon trials

Build the optional `weapon_trials` target against the same Release simulation as the duels. Run `build/macOS/Release/weapon_trials > weapons.csv` on macOS or `build\Release\weapon_trials.exe > weapons.csv` on Windows.

Each row covers one stock weapon, deployed Bastion, defense or valid Workshop loadout. Land part numbers are zero-based in Workshop order. The ship or aircraft module is in the left column. The target stays stationary on a clear test lane. The fixture runs the production weapon code for 30 seconds, then allows four seconds for projectiles to land. It resets incoming damage after every tick to keep the target alive. There is no Radar, veterancy, terrain cover, movement or return fire.

Damage columns are total HP removed. The near column gives the close trial distance in meters. Further trials use armor at 48 and 90 m and aircraft and ships at 38 m. A zero may mean insufficient range or an ineligible target. The last column divides close armor damage by 30 seconds and by price in hundreds of credits. Compare like roles. A bomber gets one magazine and a Minelayer one mine. A jammer ship is unarmed. Spotting, repairs, mobility, interception, damage to secondary targets and the price of prerequisites are outside this measure.

## Build and short run

From an x64 Visual Studio developer PowerShell at the repository root, use the [Windows build prerequisites](engineering.md#build-and-test). This target is opt-in.

```powershell
cmake -S . -B build/Release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/Release --target simulation_stress --parallel 8
$exe = ".\build\Release\simulation_stress.exe"
& $exe --rounds 2 --max-private-mib 512
& $exe --arena all --round-seconds 1
```

The first command after the build runs two six-minute games on Industrial Wasteland. The second runs one game second on each full-size map. Use `--help` for the map codes. Without options the program runs one round on Industrial Wasteland.

## Four- or eight-hour run

Use a fresh output file and an idle machine on mains power. The following example rotates through all full-size maps for four wall-clock hours. Use 28800 seconds for eight hours. To isolate one workload, replace `all` with `industrial`.

```powershell
$log = Join-Path $env:TEMP ("titan-stress-" + (Get-Date -Format yyyyMMdd-HHmmss) + ".csv")
& $exe --arena all --seconds 14400 --max-private-mib 512 > $log
if ($LASTEXITCODE -ne 0) { throw "Simulation stress test failed ($LASTEXITCODE)" }
Import-Csv $log | Select-Object -Last 12
```

- `--rounds N` fixes the number of games. `--seconds N` fixes the wall-clock budget. These options are mutually exclusive.
- `--round-seconds N` limits a round to 1–3,600 game seconds. A victory can end it sooner. Each reset reuses the process. The final row can have `complete=0` if wall time runs out mid-match.
- `--max-private-mib N` is an optional failure threshold for sampled private commit. The 512 MiB example is a guardrail for a headless test. Pick a threshold suitable for the build and host.
- Exit 0 indicates success, 1 indicates a run failure, and 2 indicates invalid arguments. Diagnostics go to stderr. Standard output contains a CSV header and one flushed row per round. Each repeated complete round on a given map must reproduce the tick count, winner, final unit and building counts, built total and kills. These totals complement the network tests that compare simulation fingerprints.

## Reading the CSV

`wall_s` is cumulative elapsed time. `reset_ms` measures map and match initialization. `steps_ms`, `mean_ms`, `p95_ms`, `p99_ms` and `worst_ms` measure calls to `Battle::step` only. Percentiles use nearest ranks. `late_ticks` counts calls longer than 16.67 ms. OS scheduling and parallel workloads affect elapsed time. The unit, building and effect peaks count entries in their active simulation lists. `winner=-1` means the match was still in progress at the cutoff.

The tool samples Windows process counters after reset, every five game seconds and at the end of each round. `private_mib`, `working_mib` and `handles` are the final private commit, resident working set and handle count for that round. `round_peak_private_mib` is the highest sampled private commit during that round. `process_peak_working_mib` is the Windows high-water mark over the process lifetime. The tool reuses a single round of timing samples.

Compare complete rounds on the same map after at least one warm-up rotation. A rising process high-water mark alone does not establish a leak. Investigate sustained growth in final private commit or handle counts across repeated identical rounds. Short spikes can fall between memory samples.

## Four-hour results on Windows x64

Two overlapping processes each ran continuously for 14,400 wall-clock seconds on the same Ryzen 9 7940HX. Both rotated through the 17 full-size stock maps with eight armies. They exited with code zero, empty error logs and unchanged per-map totals across complete rounds. The first run preceded the final change that preserves stall time across repeated movement orders. The second used the final simulation code. The runs used different round lengths and overlapped other tests, so their timings cannot measure the speedup from any one change.

| Metric | First pass | Final simulation |
|---|---:|---:|
| Game seconds per round | 360 | 720 |
| Complete rounds | 1,477 | 777 |
| Simulation ticks including partial round | 31,915,760 | 33,588,988 |
| Mean step, ms | 0.448 | 0.427 |
| Median of complete rounds' P99 step time, ms | 2.326 | 2.056 |
| Longest step, ms | 1,211.79 | 398.19 |
| Steps above 16.67 ms | 10,705 (0.034%) | 8,166 (0.024%) |
| Highest sampled private commit, MiB | 120.18 | 120.22 |
| Final private commit, MiB | 119.93 | 120.22 |
| Final working set, MiB | 117.23 | 118.59 |
| Process peak working set, MiB | 122.57 | 123.01 |
| Handles at all round boundaries | 55 | 55 |

Each recording ends with one partial round as the wall-clock budget expired. All complete rounds reached the simulated time cutoff. The final process completed 45 or 46 rounds per map and peaked at 105 units, 119 buildings and 88 effects. Median private commit in the second full rotation was 119.54 MiB and the last 17 complete rounds had a median of 120.22 MiB. No large sustained rise or handle leak was apparent. Small changes and individual slow steps warrant monitoring on an idle machine. An eight-hour continuous run is still untested.

The [separate graphics and audio run](verification.md#rendered-endurance-run) used an active 4v4 match, ray tracing and the WASAPI mixer. The four-hour results above do not measure graphics or sound resources.

## Earlier short Windows check

A Release run on an AMD Ryzen 9 7940HX used two Industrial Wasteland rounds with the default six game minutes and a 512 MiB limit. Other work was running on the machine. Both rounds reached 21,600 ticks with 72 active units, 93 buildings and 160 kills at the end. Peaks reached 79 units and 119 buildings.

| Round | Reset ms | Step total ms | P99 ms | Worst ms | Late ticks | Final private MiB | Final working MiB | Handles |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 195.95 | 10608.37 | 2.31 | 146.76 | 18 | 15.32 | 19.16 | 52 |
| 2 | 5.56 | 11920.22 | 2.51 | 70.67 | 2 | 15.57 | 19.37 | 52 |

The one-second sweep covered all 12 maps. The wall-clock cutoff, invalid argument handling and a deliberately low 1 MiB threshold also behaved as expected. These historical results cover CPU simulation only.
