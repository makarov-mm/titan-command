# Release verification · 0.3.0

The Windows x64 Release build in the repository passed all six default tests through `tests.bat`. With `TC_GPU_TESTS=ON`, **all 17 CTest checks passed**. The build used MSVC 19.52, CMake, Ninja, Vulkan SDK 1.4.350.0 and an NVIDIA GeForce RTX 4060 Laptop GPU.

| Test group | Passed | Coverage |
|---|---:|---|
| Battle | 1 | Production of all 64 designs, a 60-order infantry queue, placement, power, repairs, capture, mining, combat and headquarters victories. Both AI players deployed boats on every map. |
| Navigation | 1 | Both starting ports on every map, off-map orders, valid and invalid yards, ship orientation, blocked exits, fleet routing, island detours, shore attacks and hovercraft crossings. |
| Camera | 1 | 20,808 projections and ground intersections across six maps, four rotations and three zoom settings. |
| Input | 1 | Selection, map changes, Shipyard placement, production and minimap orders at 960 × 540, 1600 × 900 and 2560 × 1080. Saved language, UTF-8 plan names, edits, copies, removal, refunds and deployment of the original order. |
| Translations | 1 | 264 keys in seven languages, glyph atlas, compact labels, coastline agreement and 24 icons. |
| Models | 1 | 13 structure previews, both team colors, oriented docks, every custom configuration and a 128-unit draw list. |
| Presentation | 1 | 60 muted frames in a hidden Win32 window with a resize at frame 30. |
| Interface and fleet | 4 | Ukrainian Workshop, Russian production sidebar, French Shipyard placement and a Gunboat leaving Pier 07. |
| Arenas | 6 | One offscreen Vulkan capture per map after 610 simulated ticks. |

All five compiled shaders passed `spirv-val --target-env vulkan1.3`. The graphics run used the Khronos validation layer with synchronization validation enabled. A separate staged capture followed a Factory-built hovercraft from dry ground into the basin beside its Gunboat escort. A synthetic scene submitted 288 selected vehicles, 5,604 draw ranges and 2,138 ground-buffer entries before returning to a normal battlefield. This checks buffer growth and scene changes. It does not establish a frame-rate target or a limit on playable army size.

## Navigation regressions

- A straight line between two water points at Pier 07 crosses a projecting quay. The [navigation suite](../tests/navigation_tests.cpp) checks that hovercraft may take this line and Gunboats may not.
- A Gunboat near X = −86.08, Z = −32.23 on Sahara previously grazed the bank during path smoothing. The test rejects that segment even though both endpoints have sufficient clearance.
- A blocked slip must keep a paid order at 100%. The test clears the exit and checks that the second ship launches from the original yard without another charge.
- Every map must support a round trip between opposing ports, a two-ship formation and a hovercraft crossing in both directions. The tests check the allowed surface at each simulated tick.

## Scripted matches

The [battle suite](../tests/battle_tests.cpp) enables autopilot for both teams. Durations are simulated seconds. Team 0 starts in the south. The last two columns count living units when the match ends.

| Sector | Duration | Winner | South | North |
|---|---:|---|---:|---:|
| Pier 07 | 290.6 s | North | 3 | 10 |
| Red Canyon | 150.2 s | North | 10 | 13 |
| Polar Station | 329.7 s | North | 7 | 11 |
| Jungle Ruins | 328.1 s | South | 6 | 9 |
| Wind Cape | 305.5 s | South | 11 | 4 |
| Sahara | 191.0 s | North | 17 | 13 |

Each sector has one deterministic opening. These outcomes help detect regressions. Competitive balance needs human playtesting. The input suite calls the client handlers directly. Physical mouse feel, audible mix, extended sessions and other GPU models remain unverified. See [engineering notes](engineering.md) to reproduce the automated checks.
