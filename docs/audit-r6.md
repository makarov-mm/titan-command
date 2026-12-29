# Audit R6

The four findings below refer to the current-issues section of the 0.13.1 R6 report. The opening list in that report describes retests of earlier fixes.

## Findings

| ID | Resolution | Regression coverage |
|---|---|---|
| M1 | Both editor views and the file loader use the same [lot rules](../src/map.cpp) as deployment. Two repair depots are marked with crosses in the overview and cannot become starting rubble. Every lot must fit inside the playable square, including both ends of a crossing. | [Editor tests](../tests/editor_tests.cpp) compare the protected lots with the deployed city across fourteen layouts and check compact boundaries and invalid alterations. |
| L1 | Quick load and replay exit recover the active custom map by content. An exact remembered copy takes precedence over duplicates. A custom name stays literal even if it matches a translation key. Stock network eligibility checks the data even when the file is absent. | [Archive tests](../tests/archive_tests.cpp) exercise matching titles, different ore, identical copies, missing files and a reinstalled map. [Duel tests](../tests/duel_tests.cpp) cover both network entry points. |
| L2 | Switching to the duel ore layer previews its default pair without overwriting the actual setup. A nonstandard start pairing still uses the squad deposits in the match. | [Editor tests](../tests/editor_tests.cpp) move a commander to another pad, inspect the duel preview and deploy with the user's choice. |
| L3 | A surviving Shipyard can spend available credits on a Submarine under the same reinforcement rule as other ships after HQ loss. HQ replacement and mining reserves keep priority. The [coverage table](verification.md#current-windows-test-coverage) distinguishes twelve landscapes and two compact maps. Historical run results retain their original protocol numbers. | [Skirmish tests](../tests/skirmish_tests.cpp), [strategy tests](../tests/strategy_tests.cpp) and [translation tests](../tests/translation_tests.cpp). |

## Gameplay checks

* [Field editing](map-editor.md#field-view) runs a separate, frozen deployment. Tests place a Power plant and infantry, reject an overlap, erase a unit, undo a brush stroke, change ore in the rendered view and deploy with swapped owners. TCMAP 3 and TCS4 store authored objects. Older maps without additions keep their existing formats. Custom maps are local.
* Normal and stronger opponents can dispatch two nearby missile teams against a visible air raid. Tests cover a retreating aircraft, a hidden threat and paid reinforcements from either a Barracks or a Factory. Easy retains its separate behavior.
* A Line tank fires every 65 simulation ticks instead of 75. At 60 Hz and 100 damage per hit, sustained damage rises from 80 to about 92 per second before modifiers. In isolated Pier 07 engagements starting at 30, 44, 53, 65 and 80 m, the Line tank now beats the cheaper Flanker at all five distances and still loses to Brawlers and Marksmen. These are controlled one-on-one comparisons. They do not measure faction win rates.
* Match protocol 13 covers the changed combat cadence and AI decisions. See [network checks](engineering.md#build-and-test) for the automated room setups and [verification](verification.md#audit-r6) for the run scope.

## Visibility benchmark

The [visibility update](../src/vision.cpp) caches sector coverage until a drill's audience changes and skips unchanged blocks of 32 cells when updating sight-loss timestamps. Terrain visibility still respects jammers, local sight, allied vision and changes of ownership.

The Windows Release comparison used Pier 07, eight commanders, 160 units and all five drills. Each update displaced one unit by 8 m. Drill control rotated every 600 updates. Runs alternated in the order optimized, baseline, baseline, optimized. Each build supplied eight timed samples of 12,000 updates. Rolling checks of visibility, last-seen timestamps and remembered ore matched across corresponding samples.

| Median time per visibility update | Baseline | Optimized |
|---|---:|---:|
| Windows x64 Release | 242.57 microseconds | 200.23 microseconds |

This workload spent about 17.5% less time updating visibility. The measurement excludes rendering and all other simulation work.
