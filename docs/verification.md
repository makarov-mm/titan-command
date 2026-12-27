# Release verification · 0.2.0

A clean Windows x64 Release build in the repository passed the five default tests through `tests.bat`. With `TC_GPU_TESTS=ON`, **all 14 CTest checks passed**. The build used MSVC 19.52, CMake, Ninja, Vulkan SDK 1.4.350.0 and an NVIDIA GeForce RTX 4060 Laptop GPU.

| Test group | Passed | Coverage |
|---|---:|---|
| Battle | 1 | Production of all 64 designs, a 60-order infantry queue, placement, power, repairs, capture, mining, combat and victory on all six maps |
| Camera | 1 | 20,808 projections and ground intersections across maps, rotations and zoom settings |
| Input | 1 | Orders and map changes at 960 × 540, 1600 × 900 and 2560 × 1080. Placement, refunds, saved language, UTF-8 plan names, edits, copies, removal and deployment of the original order |
| Translations | 1 | 254 keys in seven languages, glyph atlas, compact labels and 24 icons |
| Models | 1 | 13 structure previews, both team colors, all custom vehicles and a 128-unit draw list |
| Presentation | 1 | 60 muted frames in a hidden Win32 window with a resize at frame 30 |
| Interface | 2 | Ukrainian Workshop and Russian production sidebar |
| Arenas | 6 | One offscreen Vulkan capture per map after 610 simulated ticks |

All five compiled shaders passed `spirv-val --target-env vulkan1.3`. The graphics run used the Khronos validation layer with synchronization validation enabled. Additional offscreen captures covered the seven interface languages, including the French field manual, Spanish defense panel and Italian end screen.

A separate renderer exercise switched between three custom designs, placed two orders and observed both named vehicles deploy. A synthetic scene then submitted 288 selected vehicles, 5,600 draw ranges and 2,144 ground-buffer entries before returning to a normal battlefield. The validation log was empty. This checks buffer growth and scene changes. It does not establish a frame-rate target or a limit on playable army size.

## Scripted matches

The [battle suite](../tests/battle_tests.cpp) enables autopilot for both teams and checks that every sector reaches a headquarters victory. Durations are simulated seconds. Team 0 starts in the south. The last two columns count living units when the match ends.

| Sector | Duration | Winner | South | North |
|---|---:|---|---:|---:|
| Pier 07 | 239.7 s | North | 6 | 8 |
| Red Canyon | 152.4 s | North | 8 | 11 |
| Polar Station | 130.8 s | South | 12 | 8 |
| Jungle Ruins | 137.2 s | South | 8 | 5 |
| Wind Cape | 251.9 s | South | 18 | 4 |
| Sahara | 125.2 s | South | 15 | 8 |

Each sector has one deterministic opening. These outcomes are useful for regression checks. Competitive balance needs human playtesting. The input suite calls the client handlers directly. Physical mouse feel, audible mix, extended sessions and other GPU models remain unverified. See [engineering notes](engineering.md) to reproduce the automated checks.
