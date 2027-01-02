# Release verification · 0.15.0

Titan Command ships as one Windows x64 executable with all four graphics backends. The [graphics test configuration](engineering.md#build-and-test) includes the CPU suites, hidden-window presentation and image captures. The [GPU compatibility guide](GPU_COMPATIBILITY.md) covers individual adapters, startup logs, performance and hardware limitations.

## Crucible and Tempest on macOS arm64 · protocol 29

All 128 extended checks passed, including Metal and OpenGL, loopback relay matches and the full battle suite. After the movement and transport fixes, eight focused checks passed again for strategy, combat, network orders, effects, archives, translations, the map editor and the catalog. All five Demo checks passed. Both macOS archives passed CRC checks and included all 16 Metal shaders, verified against the build outputs.

On Apple M5, three controlled Metal RT scenes ran at 1440 × 1080 with 4× MSAA. A Crucible round hit a stationary Line tank for 165 and the cooling field applied six further hits of 32. The tank finished at 893 of 1,250 HP. Separate tests verified that leaving the area avoids later damage and that a hit on water leaves no molten pool.

A Tempest stopped a moving Line tank and a Laser bot in separate scenes. The tank lost 65 HP, held its position during the 120-tick lockout and resumed its route. Both nearby Riflemen retained all 410 HP. Additional checks included a helicopter, gunboat, all three infantry robots, all five human infantry types and resistance to repeat shocks. These controlled scenes do not measure faction win rates or sustained frame rate. Windows binaries were not built in this run.

## Resonator on macOS arm64 · protocol 28

The extended Release configuration passed all 128 checks. After final visual and test adjustments, all 12 focused checks passed again, covering combat, effects, production, strategy, models, audio, localization, the menu, map editing, network orders, saves and the illustrated catalog. Demo passed 5 of 5. Both macOS ZIP archives passed CRC checks.

In a controlled Metal RT scene on Apple M5 at 1440 × 1080 with 4× MSAA, a Standard Resonator fired at three stationary enemy Line tanks along one road. The pulse started on tick 41. On ticks 63, 70 and 77 the targets fell from 1,250 HP each to 1,040, 1,105 and 1,155 HP respectively. This confirms the three successive hits in that formation. Faction win rates and Windows builds were not measured in this run.

## macOS arm64 · protocol 27

All 128 Release checks passed across the initial test run and targeted reruns. The initial run passed 123 checks. The four loopback relay tests passed after selecting a Python 3.12 environment with websockets 15.0.1. The battle suite exceeded the initial 220-second test timeout under load and then passed as a standalone executable on all 17 full-size maps. Demo passed 5 of 5. Both ad hoc signed archives passed CRC and resource checks, including all 186 German calls and 16 Metal shaders in each archive. The full edition also includes the 19 map files.

On an Apple M5, the unpacked Release application ran the [eight-army benchmark](engineering.md#measuring-an-eight-army-battle-on-macos) on Giza Plateau at a 1920 × 1080 backing resolution. With rain, a start at tick 7,200, adaptive Metal RT and the default 60% minimum scale, the world reached 1152 × 648 with lighting at 607 × 342. A 900-frame sample measured 57.82 submissions per second and 57.87 displayed FPS across 895 intervals. Display P95 was 16.7 ms and P99 was 33.3 ms. Thirty-one intervals exceeded 20 ms. AudioQueue mixed 818,176 active stereo frames into silenced buffers. Other applications and a concurrent build shared the machine. This short run does not establish sustained performance over a full match.

The OpenGL run with dynamic weather advanced the simulation to the first victory at tick 30,726, then rendered the next round. AudioQueue mixed 450,048 active stereo frames. The nine raster comparisons between Metal and OpenGL averaged at most 0.0134 RGB levels of difference per channel out of 255.

For a simulation comparison, six Balanced duels on Fern Basin used reversed pads, first with a 180-second limit and then with a 4,200-second limit. Each opening matched the income, unit and kill counts in the [Windows CSV](duels-27.csv). All six completed duels matched every field emitted by the Mac runner, including victory tick and winner.

## Windows x64 · protocol 27

The Release build passed **109/109** checks with `TC_GPU_TESTS` and `TC_RELAY_TESTS` enabled. Demo passed **5/5**. No MSVC build warnings were recorded. The suite exercised four graphics APIs, WARP, simulated device loss, migration between hosts and loopback relay rooms with four and eight clients. All 14 SPIR-V modules passed validation. A separate 3440 × 1440 Vulkan run with ray tracing, validation and synchronization checks logged no errors. The hardware available for this pass covered NVIDIA and AMD. Intel GPUs, physical device removal, macOS and a public relay across separate networks still need testing.

The archive suite used a disposable profile for the upgrade. It checked preferences and Workshop plans from the older format, campaign progress, a custom map, a saved battle, a replay and recovery of a damaged save from a separate copy. The profile now has an [automatic recovery copy](archive.md#profile-recovery). Preserve independent backups for saves, replays and maps.

See the [balance report](balance-27.md) for all 912 duels, 57 full lobbies, opening samples and an unresolved abnormal exit during the parallel tournament. The affected scenario and the traffic and strategy suites later passed under AddressSanitizer.

### Eight armies on Giza Plateau

Start with `--battle-benchmark --ticks 7200 --arena giza --weather rain --benchmark 900`. The match uses four Hard Rush commanders per team. The camera follows action at the normal scale. Set `--width` and `--height` to the output dimensions. On the GeForce RTX 4060 Laptop GPU these runs used `--rt on` with the default 60% minimum scale. The heads-up display stays at output resolution. Vulkan ran hidden. DirectX 12 used a visible non-activating window with `--display-stats` for the DXGI measurements.

| API and output | Run | Submissions/s | P95 / P99 submission interval, ms | Matched DXGI pairs | Display FPS for matched pairs | P95 / P99 display interval, ms |
|---|---|---:|---:|---:|---:|---:|
| DirectX 12 · 1920 × 1080 | 1 | 19.39 | 99.5 / 124.0 | 806 | 19.26 | 100.0 / 120.8 |
| DirectX 12 · 1920 × 1080 | 2 | 52.05 | 34.2 / 52.5 | 849 | 51.81 | 33.3 / 54.1 |
| DirectX 12 · 3440 × 1440 | 1 | 11.71 | 120.7 / 143.6 | 852 | 11.38 | 120.8 / 145.8 |
| DirectX 12 · 3440 × 1440 | 2 | 36.57 | 42.9 / 74.2 | 857 | 36.58 | 45.6 / 75.0 |
| Vulkan · 1920 × 1080 | 1 | 78.52 | 16.4 / 18.3 | — | — | — |
| Vulkan · 1920 × 1080 | 2 | 82.62 | 15.9 / 17.8 | — | — | — |
| Vulkan · 3440 × 1440 | 1 | 30.95 | 48.0 / 66.3 | — | — | — |
| Vulkan · 3440 × 1440 | 2 | 55.72 | 24.6 / 26.0 | — | — | — |

The DXGI column uses consecutive observed presents whose refresh counts matched timestamps. Missing observations cannot establish which individual frames were dropped. The GPU was shared. During the first wide DX12 pass, adapter-wide use reached about 4.4 GiB, then fell to about 2.1 GiB when the AMD tests ran. Other CPU simulations were also active. These are repeat runs on a working machine. The variation does not establish a performance change between builds.

The physical Radeon 610M ran the same scene at 1280 × 720 with `--adapter 1 --rt off --benchmark 480`. The hidden D3D11 run averaged 17.58 submissions/s (P95 73.1 ms, P99 83.6 ms). D3D12 averaged 13.49 (94.0 and 103.9 ms). Neither reached 30 submissions/s. Adapter indices depend on the machine. Check the first-frame log to confirm the renderer and GPU.

### Rendered endurance run

A separate hidden 1920 × 1080 pass used `--dx12 --rt on --battle-benchmark --ticks 7200 --arena giza --weather dynamic --benchmark 54000 --benchmark-audio`. It submitted 54,000 frames over 781 seconds (69.14/s). Submission intervals reached 17.4 ms at P95, 17.9 ms at P99 and 79.41 ms at maximum. No draws were skipped. The first match ended at tick 30,726 and the next match ran to tick 23,347. The simulation peaked at 97 units and 86 effects. WASAPI mixed 37,634,976 active stereo frames into silenced output buffers. This verifies mixer activity, not perceived sound quality.

| Counter | Sample range | Final sample |
|---|---:|---:|
| Private commit, MiB | 625.0–863.2 | 683.9 |
| Working set, MiB | 339.0–482.2 | 340.6 |
| Handles | 455–468 | 455 |
| Local GPU memory, MiB | 332.2–433.4 | 403.7 |

These 61 samples cover the first frame and every 900th frame. An earlier 54,000-frame run during concurrent balance trials recorded an 829.83 ms outlier. It did not recur here. Its cause is unknown. The [two four-hour runs](stress.md#four-hour-results-on-windows-x64) covered 2,254 complete rounds of CPU simulation and two partial rounds. Each process maintained 55 handles at every round boundary. Final simulation peak private commit reached 120.22 MiB. These shorter rendered measurements cannot rule out a slower GPU or audio leak.

### Windows package contents

Both game archives passed CRC and byte-for-byte checks against the outputs and installed files. Their only root entries are `TitanCommand.exe` and `assets/`. The demo uses built-in maps and cannot load external maps. After extraction to temporary paths with spaces and Cyrillic characters, both executables completed a hidden 15-frame smoke run and rendered a separate 1280 × 720 Giza Plateau capture in DirectX 12. Install the matching protocol 27 relay when testing rooms.

| Package | Files | ZIP bytes | Uncompressed bytes |
|---|---:|---:|---:|
| Universal | 234 | 14,363,511 | 18,551,852 |
| Demo | 215 | 14,331,709 | 18,488,390 |

The separate relay ZIP contains 13 files and occupies 188,277 bytes. The local packaging check verified its CRC, server version, file list and server source against this tree. No public deployment was performed.

## Adaptive Vulkan and DirectX 12 · earlier Windows x64 build

The MSVC x64 Release build passed 109 of 109 checks with `TC_GPU_TESTS` and `TC_RELAY_TESTS` enabled. Demo passed 5 of 5, including its access restrictions. These runs covered simulated device loss with Vulkan, Direct3D 11, Direct3D 12, OpenGL and WARP, the in-game graphics test, host migration and local relay rooms with four and eight clients. Both Windows ZIPs passed CRC and extracted-file comparisons. Each contains `TitanCommand.exe` and `assets/`, including all 186 German radio lines. The audio source tests use a substitute encoder to exercise ordering, preservation of the 13 clips without WAV masters and failure handling.

All 14 Vulkan modules passed SPIR-V validation. A separate 3440 × 1440 run with the Vulkan validation layer and synchronization checks exercised downscaling, changes in shadow size and a subsequent increase in scene resolution. The logs contained no validation errors or synchronization hazards. This Windows run did not exercise macOS or physical device removal.

### Ray tracing performance on a GeForce RTX 4060 Laptop GPU

The Windows benchmark ran in a hidden window on Pier 07 with `--demo --ticks 620 --weather rain --rt on`, one renderer at a time. Use `--vulkan` or `--dx12` and set `--width`, `--height` and `--benchmark` to match the table. The engine times the frame loop after five warm-up frames. These figures measure submission throughput. They do not measure display cadence or guarantee a minimum frame rate.

| Output | API | Frames per run | Runs | FPS (median across runs) | FPS range | ms/frame (median across runs) |
|---|---|---:|---:|---:|---:|---:|
| 1920 × 1080 | Vulkan | 240 | 3 | 65.23 | 59.09–80.13 | 15.33 |
| 1920 × 1080 | DirectX 12 | 240 | 3 | 60.53 | 50.28–80.12 | 16.52 |
| 3440 × 1440 | Vulkan | 240 | 1 | 73.93 | — | 13.53 |
| 3440 × 1440 | DirectX 12 | 240 | 1 | 44.39 | — | 22.53 |
| 3440 × 1440 | Vulkan | 1800 | 1 | 100.07 | — | 9.99 |
| 3440 × 1440 | DirectX 12 | 1800 | 1 | 66.00 | — | 15.15 |

For context, one 240-frame run per API on the previous Windows build (`be121bc`) gave 56.27 FPS on Vulkan and 47.59 on DX12 at 1920 × 1080. The earlier build rendered the world at full size with 4× MSAA. The new one used 2× MSAA for the world and retained a native HUD. At 1080p the world started at 1491 × 839. DX12 reached 960 × 540 during two of the three short runs. At 3440 × 1440 both started at 1728 × 723. Both reached 1113 × 466 and subsequently returned to 1728 × 723 in their longer runs. The lower settings can soften small details even while interface text stays sharp. Given the different scene budgets, changes in effects and run-to-run variation, the measurements cannot isolate the speedup of a single change.

## Adaptive Metal and Balanced with reflections · Apple M5

The arm64 Release build passed 121 of 122 checks on the first run. The catalog check detected the changed model sources. Regenerating the illustrated catalog and rerunning that check completed the set. Demo passed 5 of 5 checks. Both signed application archives passed extraction, signature and CRC checks. Both included all 186 German radio clips. The nine Metal and OpenGL raster comparisons at 960 × 540 differed by at most 0.0134 RGB levels per channel on average. Both renderers presented again after simulated device loss.

The graphics test held the world at 1491 × 839 and lighting at 980 × 551 for all three 1920 × 1080 passes. Its short submission-rate estimate cannot establish actual display cadence during a complete game.

### Four versus four on Giza Plateau

Three instrumented Release runs on battery used a partially visible window with a 1920 × 1080 backing surface, eight Hard AI players using Rush in two teams, normal speed, fixed camera scale and an automatic camera following visible concentrations of units and effects. The runs used the benchmark path with audio muted. Each reached a winner at tick 32,663, about 9 minutes and 4 seconds, with a peak of 93 units. All three kept shadows, reflections and adaptive Metal RT enabled. The intervals below come from all recorded drawable presentation timestamps, including startup.

| Run | MSAA | Display FPS | P95 ms | P99 ms | Maximum ms | Intervals over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| After preset, test lock, culling and SDK changes | 4× | 51.66 | 33.33 | 50.00 | 83.34 | 5,106 / 28,109 |
| Revised renderer and effects | 2× | 59.68 | 16.67 | 16.67 | 116.66 | 119 / 32,480 |
| Same build with process monitoring | 2× | 50.76 | 33.33 | 50.00 | 216.67 | 3,351 / 27,635 |

The second run used a 960 × 540 world for 32,415 of 32,487 submissions. Lighting at that step was 607 × 342. The HUD remained at display resolution. Minute nine averaged 57.33 FPS and contained 102 of the 119 long intervals. In a separate replay of the last 94 seconds, the revised build averaged 54.90 FPS with a 66.67 ms P99. GPU utilization before that replay was 75%.

GPU utilization before the three complete matches was 62%, 27% and 30%, respectively. During the third match OctaneRivals was active in 30 of 36 process samples taken about 15 seconds apart. Pausing one instance around 4:14 did not prevent new instances from starting. Minute nine averaged 29.14 FPS. A separate attempt at isolation ended early after OctaneRivals appeared in all three initial samples. These measurements do not establish a locked 60 FPS or isolate the effect of the renderer changes.

The unpacked Release application loaded the bundled Vorbis library and rendered a rainy Pier 07 capture at tick 500 with Metal RT, a 1920 × 1080 scene and 4× MSAA. Still captures use a different rendering budget from interactive play.

The macOS host compiled and validated the 14 Vulkan modules and cross-compiled 14 regular and Lite HLSL variants to SPIR-V with glslang. Native Windows compilation, DXR and Windows runtime testing remain unverified for this revision.

## Graphics test, device recovery and adaptive music · Windows x64

The Release build passed **44/44** standard checks. After adjusting the below-target recommendation, the menu, translations, audio, Vorbis and combat effects suites passed again. The menu checks exercise cancellation, applying settings, restoring the saved values and keeping the active match unchanged. The audio checks cover changes in combat intensity, crossfades, missing recordings and loops using the shipped music.

An injected device loss during a battle led to successful presentation again on Vulkan RT, DX11, DX12 RT, OpenGL and WARP. All 14 SPIR-V modules passed validation. A separate Vulkan run with synchronization validation reported no errors. At 1920 × 1080 a loss during the graphics test restarted the measurements and all three presets completed. These checks used simulated faults on Windows. Physical device removal, macOS recovery and a listening review remain unverified.

## Xiph.Org decoder · Windows x64

The Release and Demo builds completed with MSVC 19.52 without compiler or linker warnings. The standard [Release tests](../tests.bat) passed **44/44** and the offline demo passed **5/5**, including campaign, networking and map editor restrictions. CMake also generated the Visual Studio 2026 x64 project and MSBuild built its `XiphVorbisFile` target. Both editions use `/MT`. For each packaged DLL, `dumpbin /dependents` listed only `KERNEL32.dll`. Neither EXE imports the decoder at startup.

| Windows 0.15.0 | Files | ZIP bytes | Extracted bytes | DLL bytes |
|---|---:|---:|---:|---:|
| Universal | 221 | 14,148,891 | 18,256,495 | 347,648 |
| Demo | 202 | 14,117,417 | 18,191,497 | 347,648 |

Both ZIPs passed CRC checks. Every entry matched the extracted copy and build output byte for byte. Both packaged games launched from a different working directory, loaded the local decoder and displayed a Vulkan skirmish. Separate presentation runs covered Vulkan and DX12 with ray tracing on and off, DX11, DX11 Lite, OpenGL, WARP and the Safe mode fallback. Each reached a frame and exited cleanly.

### Audio checks

- The 51 vendor files matched the Octane Rivals source tree. SHA-256 checks confirmed all 182 Ogg files and eight source PCM files were unchanged. The packages use three PCM machinery loops and the 182 Ogg recordings.
- Compared with the previous decoder, all 41,220,991 interleaved PCM16 samples retained their positions and lengths. The largest absolute difference was one PCM step. The largest change in per-channel RMS level was below 0.00028 dB. One sequential file-read and decode pass took 1.47 seconds with Xiph and 1.27 seconds previously. This work runs during asset loading.
- The [decoder tests](../tests/vorbis_tests.cpp) checked five real song transitions including both playlist wraps. The extra step at a join, relative to the incoming track itself, stayed below 0.000008 of full scale. The mixer tests exercised voice playback, stereo pan, sampled shots, reflections and procedural fallback. These were digital output checks without a speaker listening test.
- Truncated data, a bad page checksum, incorrect sample rates or channel counts and excess PCM lengths were rejected. With a missing DLL, an invalid file or a library without Vorbis exports, the real EXE logged a warning, presented a DX11 frame and exited normally even with a valid library available through the working directory and `PATH`.

The packaging script passed a Bash syntax check on Windows. The Apple M5 results above cover the subsequent macOS library build, signing and rendering checks.

## Windows instances, materials and effects · protocol 26

The Windows x64 Release and Demo builds use the same material library, model batches and particle projection as Metal. The Windows test machine used a GeForce RTX 4060 Laptop GPU with driver 616.64. The reference build was the previous Windows executable with the original shader set. The map layouts, gameplay and camera settings were unchanged.

### Release checks

All **98 Windows checks** passed across the complete run and targeted rerun. The first run passed 93. Four relay tests needed the pinned websockets dependency. The Vulkan and OpenGL raster comparison caught missing post-process uniforms on OpenGL. The build again maps Vulkan pass constants to ordinary OpenGL uniforms and rejects a program with missing parameters. All 15 checks in the rerun passed, including the four private relay tests with CPython 3.12 and the bundled websockets 15.0.1 wheel. The offline demo passed **1/1**. Multiplayer checks used local processes, including eight seats and host migration.

At tick 500 of a rainy Pier 07 match the new 960 × 540 image checks measured a mean absolute difference of 0.175 RGB levels per channel between Vulkan and OpenGL and 0.232 between Direct3D 11 and 12. The comparison disables ray tracing. The same rain scene also rendered with Direct3D 11 Lite on the integrated Radeon 610M at 1280 × 720. This was an image check only. WARP passed its presentation and resize test.

### Command counts

A CPU probe counted the original draw list and the new batches on **the same 180 frames**. It built the Pier 07 exhibition at 1920 × 1080, uploaded part bounds to [InstanceBatches](../src/batches.hpp), advanced the client by 0.1 seconds per sample and prepared each composed frame. The camera column counts nonempty visible groups. The shadow column counts groups with shadow casters, including those outside the camera.

| Indexed geometry per frame | Original | Instanced |
|---|---:|---:|
| Camera | 1,477.4 | 232.1 |
| Shadow | 1,412.9 | 218.7 |
| Combined | 2,890.3 | 450.8 |

The two passes needed 84.4% fewer indexed commands. This count excludes reflections, post-processing, HUD, particles and acceleration structure builds. It measures command submission work, not GPU time.

### Windows frame timing

Both executables ran Pier 07 with eight computer players, four per team, at 1920 × 1080. Each hidden-window run started at tick 460 with five warm-up frames followed by 240 timed frames. Use the same command with the renderer and ray tracing flags in the table.

~~~powershell
.\build\Release\bin\TitanCommand.exe --vulkan --rt on --demo --teams 11112222 --arena pier --ticks 460 --width 1920 --height 1080 --benchmark 240
~~~

Each cell is average FPS. The first pair ran the reference executable first during other checks. The second pair ran the updated executable first after the suite. Neither pass isolates the GPU from other applications. Hidden-window frame submission does not measure monitor refresh or displayed frame intervals. The simulation also advances with elapsed time, so slower runs cover more ticks.

| Renderer | First pair, previous | First pair, updated | Reverse order, previous | Reverse order, updated |
|---|---:|---:|---:|---:|
| Vulkan RT | 53.65 | 60.35 | 34.68 | 37.20 |
| Vulkan raster | 37.98 | 84.13 | 81.98 | 81.75 |
| Direct3D 12 DXR | 51.34 | 27.43 | 30.62 | 31.91 |
| Direct3D 12 raster | 24.09 | 64.52 | 75.99 | 39.98 |
| Direct3D 11 | 102.56 | 90.47 | 105.94 | 110.18 |
| OpenGL | 41.64 | 67.18 | 44.12 | 36.17 |

The large variation prevents a general performance claim. For example, the first DXR pair began with system GPU utilization at 65% and 84%. The repeat started at 4% for the updated game and 7% for the reference. The command counts above compare identical geometry across frames and do not depend on clock speed or background work.

### Stress and compatibility

The [effects replay](effects.md#repeat-the-checks) ran 1,800 offscreen frames at 1280 × 720 with Vulkan RT and synchronization validation enabled. All twelve DXGI samples reported 365.7 MiB of local usage. The particle allocation settled at 2,398 records and stayed there through the second pass. Private commit ranged from 580.2 to 681.8 MiB. The test also submitted 20,480 impact events, 51,200 wrecks and 150 saturated dust frames.

The Vulkan presentation and lobby tests also passed with Khronos validation and synchronization checks enabled. No validation diagnostics appeared in the logs. All 14 Vulkan modules passed SPIR-V validation for Vulkan 1.3. Seven affected Metal shader variants translated to MSL with SPIRV-Cross on Windows. The native macOS application still needs a hardware run after the shared shader changes.

## Metal batches and vehicle materials · protocol 26

The macOS Release configuration passed **119/119** checks, including the four loopback relay checks. The offline demo passed **1/1**. The [batch test](../tests/batches_tests.cpp) checks stable instance order, caster and fade groups, camera culling, packed particle attributes and the shared particle limit. Release and Demo archives passed SHA-256 checks. Both extracted applications passed strict signature verification and launched on Metal and OpenGL.

On Apple M5, the [effects replay](effects.md#repeat-the-checks) completed 1,800 offscreen frames with Metal API validation enabled. Metal RT used 1280 × 720 output, 1200 × 675 lighting and 4× MSAA. The second pass sampled 1,010.8–1,012.7 MiB of process memory and retained space for 2,048 particle records. In a separate rainy Pier 07 capture at tick 500, Metal raster and OpenGL differed by 0.028 RGB levels per channel on average at 960 × 540.

For a pass breakdown, a diagnostic build split the GPU work into serial command buffers. At 1491 × 839 scene resolution and 980 × 551 lighting, the next 75 frames after five warm-up frames averaged 0.61 ms for acceleration structures, 0.97 ms for shadows, 1.83 ms for surface data, 1.80 ms for ray lighting, 7.06 ms for the main scene and particles, and 2.78 ms for intermediate post-processing. The sample started at tick 13,400 on Giza Plateau and preceded the final camera culling change. These measurements exclude the final composite and HUD. Serializing the passes prevents their normal overlap.

Two instrumented Release runs played the same Giza Plateau 4v4 match with eight Hard Rush AI commanders, dynamic weather and the camera following visible combat. The 960 × 540-point window used 1920 × 1080 output, 4× MSAA and Balanced Metal RT. The window was partially offscreen and audio was muted. Both games ended at tick 32,663 and peaked at 93 units. For 17,229 samples matching the tick, camera position and number of submitted objects, mean indexed geometry commands fell from 1,203 to 434 per frame, including a drop from 392 to 163 in the shadow pass.

| Full match | Presented FPS | p95 | p99 | Intervals over 20 ms |
|---|---:|---:|---:|---:|
| Before | 52.65 | 33.33 ms | 50.00 ms | 2,930 / 28,749 |
| With batches and material detail | 43.87 | 50.00 ms | 83.33 ms | 5,984 / 23,942 |

Neither run sustained 60 FPS. Background rendering and compilation varied between runs. The first six system-wide GPU utilization samples after the second game exited ranged from 84% to 100%. The match results describe those concurrent workloads and cannot isolate the time cost of the new renderer.

Short replays starting from tick 15,400 also varied with system load. In a reverse-order pair of 1,200-frame tests, the updated build delivered 54.51 FPS and the original delivered 59.85 FPS. A final updated run started when GPU utilization fell to 28%. It delivered 58.72 FPS with a 16.67 ms p95, 33.33 ms p99 and 18 of 1,194 intervals over 20 ms. The utilization reading describes the start of the test only.

All 14 Vulkan modules, including ray queries, passed SPIR-V validation. The 14 Vulkan modules and 14 HLSL variants compiled to byte-identical SPIR-V compared with commit `9de6601` using the same glslang tools. This comparison excludes DXR and the native Windows toolchain. The Windows executable was not built or run on this Mac.

## Terrain and editor audit · protocol 26

The 0.15.0 audit was checked against the working tree with protocol 25 and TCS7. Protocol 26 keeps the TCMAP 4 and TCS7 formats. All players and the relay need the same protocol because edits can affect fire lines, targets and neutral production sites.

| Finding | Change and verification |
|---|---|
| M1 · Walkers and tracks | The animation rig, track sampler and muzzle solver receive the edited ground. The [city suite](../tests/city_tests.cpp) places light and heavy walkers and a tracked vehicle on a slope over flat Pier 07. It checks both feet and the chassis normal. |
| M2 · Civilian buildings | Floors, podiums, rubble, billboards, shelter capacity, firing heights, selection and HP markers use the same local elevation as damage and navigation. The health and cover test uses an elevated four-story house and verifies the remaining roof after damage and a graph rebuild. The editor normally keeps a House stamp separate from a hill stamp. The test constructs the height field directly to exercise this case. |
| M3 · Foundations and neutral sites | The old editor rejected all building overlap with Raise or Lower. The [map suite](../tests/map_tests.cpp) checks that a silo fits on a summit while a larger factory fails the corner test. Erasing or repainting terrain revalidates existing structures. A neutral factory moves when a painted road intersects its foundation or an exit. |
| L1 · Scenery | Street and coast objects, lights and verge plants follow local ground. Displaced props retain inert slots so saved street targets keep their IDs. The [model suite](../tests/model_tests.cpp) restores a match with old street state and verifies the edited positions and hidden objects. |
| L2 · Replay on quit | The [editor suite](../tests/editor_tests.cpp) suspends an F9 recording, starts a test with F5, quits and reopens the original replay. It checks the final state and verifies that a second shutdown creates no duplicate file. |
| L3 · Camera input | The editor test exercises Windows scan codes for AZERTY and Dvorak, a changed combat binding and text input. Physical keyboards were not switched during the test. |
| L4 · Ray tracing | Metal waits for outstanding submissions before discarding acceleration structures during fallback. This path was reviewed in source only. The reflection shaders for Vulkan, DX12 and Metal skip the shadow map lookup when shadows are off. |
| L5 · Documentation | The field guide lists 17 campaign operations. Both demo guides list 19 maps. The Russian network guide now calls for matching builds. |

The editor overview and file writer now derive the map format number from the same function. A separate Windows check loaded [Mill Pond](examples/mill-pond.tcmap), built its scene and ran 600 ticks with four AI players. It repeated the check after adding Raise and Lower edits. Both runs retained the two authored houses.

The Windows x64 Release build passed **91/91** checks with `TC_GPU_TESTS` and `TC_RELAY_TESTS` enabled, including host migration and four- and eight-client loopback rooms. The offline Demo passed **1/1**. The illustrated catalog was regenerated and passed its consistency check.

On the GeForce RTX 4060 Laptop GPU, Vulkan validation and synchronization checks reported no errors in the presentation and lobby tests, Blossom Pass with RT, Icebreaker with raster lighting and the Autumn Frontier terrain editor. A separate Giza Plateau smoke test confirmed DX12 RT. All 14 SPIR-V modules in each Windows build passed validation against Vulkan 1.3. No macOS build or public Internet server was used.

### macOS arm64 · protocol 26

Release passed **118/118** distinct checks in two runs (109 existing checks and nine new interface checks). Demo passed **1/1**. The multi-process tests covered a Metal and OpenGL cooperative session, host migration, eight clients, mixed seats and a local relay with four and eight peers. All peers ran on one Mac. Cross-platform play and public Internet connectivity remain unverified.

The Apple M5 build uses the same protocol and map formats as the Windows build above. We loaded Mill Pond, built its scene and ran four computer players for 600 ticks. We repeated the run after adding Raise and Lower edits. Both authored houses remained intact and blocked movement in each run.

The Russian title screen, eight-seat setup and vehicle sidebar now have paired Metal and OpenGL capture tests. With ray tracing off at 960 × 540, their mean absolute RGB differences were 0.0132, 0.0017 and 0.0055 on a 0–255 scale. The vehicle card showed 115 credits for the Flanker.

Two separate diagnostic builds ran with Metal API validation. One simulated a ray preparation failure while another submission was still retained. The renderer waited for completion and continued presenting raster frames. The other rendered Icebreaker at tick 1560 with traced reflections enabled and shadows disabled. Neither run produced a validation error. The packaged builds contain no fault injection.

The extracted Release and Demo apps passed strict ad hoc signature checks and launched on Metal and OpenGL. Release contained 19 map files. Demo contained the credits and decoder license, used built-in maps and rejected the editor. Both apps included 16 Metal shader sources.

## Flanker price

The stock Flanker now costs 115 credits, matching its Workshop loadout. Production still takes six seconds. The [firing trials](stress.md#weapon-trials) checked 336 cases on Windows x64. Both versions of this vehicle delivered 3,534 damage in 30 seconds at 22 m against armor. That is 117.8 DPS, or 102.4 DPS per 100 credits at 115 compared with 130.9 at 90. The change reduces damage per credit by 21.7% without altering the weapon.

We ran the same 456 Hard AI duels twice on Windows x64. Both builds used the revised repair routing. The control changed only the stock Flanker to 90 credits. All 19 maps, four shared tactics, three faction pairings and both start orders were included. Each faction played 76 times per tactic. Matches used dynamic weather and All Bases. [Reproduction steps](stress.md#mirrored-faction-trials) · [Paired match data](flanker-duels.csv)

| Faction | Wins at 90 | Wins at 115 | Change in percentage points | Gained wins | Lost wins |
|---|---:|---:|---:|---:|---:|
| Standard | 156/304 (51.3%) | 167/304 (54.9%) | +3.6 | 69 | 58 |
| Foundry Union | 141/304 (46.4%) | 139/304 (45.7%) | −0.7 | 57 | 59 |
| Caravan | 159/304 (52.3%) | 150/304 (49.3%) | −3.0 | 55 | 64 |

The winner changed in 181 of 456 paired scenarios. A second run of 42 control matches reproduced the same winners, finish ticks and end-of-match statistics. These repeats were counted only once. The spread between the highest and lowest win rates grew from 5.9 to 9.2 percentage points. Caravan had the largest drop in Rush, from 44 wins to 34. Its Balanced result held at 43. Standard gained six Rush wins. Foundry Union lost five Fortress games on net but gained four Rush wins. These results describe fixed AI matchups. Human players may adapt their build orders differently.

The next table shows wins at **90 → 115** credits. Each tactic has 76 games per faction.

| Faction | Balanced | Fortress | Economy | Rush | Overall |
|---|---:|---:|---:|---:|---:|
| Standard | 34 → 37 | 43 → 45 | 39 → 39 | 40 → 46 | 156 → 167 |
| Foundry Union | 37 → 34 | 38 → 33 | 36 → 38 | 30 → 34 | 141 → 139 |
| Caravan | 43 → 43 | 33 → 36 | 39 → 37 | 44 → 34 | 159 → 150 |

At 115 credits, Standard beat Foundry Union 83–69 and Caravan 84–68. Caravan beat Foundry Union 82–70. All 456 matches ended within 45 minutes. The median duration was 15:28 and the longest match lasted 40:36. Seat one won 249 games (54.6%), up from 222 (48.7%). Each faction occupied each seat equally often. Foundry Union won only 3 of 16 games on each of Breadbasket, Concrete Jungle and Polar Station. These small map samples warrant more starts and tactics before changing unit stats.

## Windows x64 · protocol 25

The Release build passed **91/91** tests via `tests.bat` with GPU and relay checks enabled. These covered 39 standard suites, 43 graphics and presentation checks, five local multi-process matches including host migration and four loopback relay tests including four- and eight-client rooms. The offline Demo passed **1/1**. All 14 SPIR-V modules passed validation for Vulkan 1.3. The catalog regenerated with 86 entries and 33 Workshop parts. This run did not test macOS or a public relay.

* Two allied Laser bots each dealt 52 damage in the same tick. The team readout was 104 and each bot received credit for 52. The free-for-all test kept opponents' hits separate. Simultaneous hits on an 85 HP deer capped the number at 85 and awarded no experience. A mixed shell and laser volley credited only the laser share to the readout.
* A Hard commander routed a damaged attacker to the next accessible powered pad when walls enclosed the closest one.
* A TCS6 snapshot produced by `b6d0f84` contained a 90-credit Flanker, a 115-credit Workshop design and a 130-credit Line tank. Loading it, ordering a new Flanker, saving and reloading TCS7, then cancelling all four jobs restored exactly 1,400 starting credits. [Legacy files](archive.md) cannot identify Flankers bought at 115 before TCS7.

## Metal lighting and computer commanders · protocol 24

This earlier run used the 90-credit stock Flanker. The revised Hard AI played each of the 19 stock maps, all three faction pairings and both start orders with each of four shared tactics. All Bases and dynamic weather were enabled. The [456 duels](stress.md#mirrored-faction-trials) are deterministic scenarios. Each faction played 304 times. At the 45-minute cutoff 452 games had a winner. Four extended runs reproduced both armies' unit and base counts, income and kills at the cutoff and finished by 50:07. Each contributes one result.

| Faction | Balanced | Fortress | Economy | Rush | Overall | Previous |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 34 | 43 | 39 | 40 | 156/304 (51.3%) | 58.9% |
| Foundry Union | 37 | 38 | 36 | 30 | 141/304 (46.4%) | 42.4% |
| Caravan | 43 | 33 | 39 | 44 | 159/304 (52.3%) | 48.7% |

Seat one won 222 games. Union still struggles in Rush (30/76) and on Pripyat (4/16 across tactics). These figures describe these commanders and scenarios. They cannot establish human win rates. In the separate stock mirror checks, Desert and Autumn ended at ticks 92,222 and 105,568. The test checks for kills in the last two minutes at the original 25-minute cutoff and requires a winner by 30 minutes.

The [firing trials](stress.md#weapon-trials) cover 288 unique ground designs, ten naval and six air designs, plus 32 stock, deployed and defensive cases. At the time of this test, the stock Flanker delivered 117.8 close DPS for 90 credits. Its 115-credit Workshop counterpart has the same HP, speed, range and damage. In 3,276 separate attack-move fights, 14 homogeneous groups faced each other with reversed sides on open lanes on Pier, Polar and Desert. Initial separations were 42 and 100 m and budgets were 720, 900 and 1,100 credits, rounded down to whole units. At 45 seconds the Flanker had 407 wins, no losses and 61 undecided fights. Changing only its group size to simulate a 115-credit price produced 207 wins, 199 losses and 62 undecided fights. The experiment excludes production time, mixed armies and siege objectives. The experiment did not modify the production build.

On M5, an instrumented Release build played Giza Plateau 4v4 with Hard Rush and the same roster as the previous run. At normal speed the game ended on tick 29,675 and peaked at 96 units. Metal Balanced, 4× MSAA, 1920×1080 output, 1491×839 world and 980×551 lighting ran in a partially offscreen window with muted audio. The camera tracked visible combat. Other simulation and build jobs were active. After five warm-up presentations, 29,656 intervals averaged 59.986 FPS with p99 16.671 ms. Seven intervals exceeded 20 ms, all between 283 and 286 seconds, with a maximum of 33.333 ms. Replaying from tick 16,500 at the same settings yielded 1,074 intervals at 60.001 FPS with none above 20 ms.

## Wildlife, wind and road bridges · macOS arm64

The final Release build passed **105/105** CTest checks, with four relay checks and one demo check run separately. The unpacked, ad hoc signed 0.15.0 app contained 19 map files and 16 Metal shaders. It presented frames using both Metal RT and OpenGL, and its Giza Plateau capture matched the separate clean build byte for byte. On this Mac, glslang compiled 14 Vulkan variants and 14 raster HLSL variants. All Vulkan outputs passed SPIR-V validation. Native Windows builds, DirectX and public relay hosting were outside this run.

The Apple M5 Release run covered Metal, OpenGL 4.1, the three Metal lighting modes, renderer fallback and local multi-process matches. The offline demo passed its separate check. All four loopback relay tests passed with Python 3.12 and websockets 15.0.1. The server test now avoids closing an already terminated transport twice after rejecting an oversized frame. Ten consecutive server runs passed after this change.

The additional raster comparisons use the same tick, camera and weather on both backends. On Blossom Pass, Giza Plateau, Timberland, Icebreaker and Pripyat the mean absolute RGB channel difference at 960×540 stayed below 0.011 on a 0–255 scale. Metal RT images were inspected separately. The five scenes are part of the macOS GPU test configuration.

An instrumented Release build played a complete four-versus-four game on Giza Plateau at normal speed with eight Hard AI commanders using Rush. Each team used Standard, Foundry Union, Caravan and Standard in that order. Dynamic weather and All Bases were enabled. The camera followed visible combat every four seconds after the first 15 seconds. The match ended at tick 25,619 (7:07) and peaked at 98 units.

Metal Balanced used 4× MSAA, a 960×540-point window with 1920×1080 output, a 1491×839 scene and 980×551 lighting. Audio was muted and the window was partially offscreen. With five warm-up presentations removed, Metal reported 25,604 display intervals in 426.75 seconds, averaging 59.998 FPS. Both p95 and p99 were 16.67 ms. One interval reached 33.33 ms at 298.8 seconds and all others were below 20 ms. This single run does not characterize fullscreen performance or every map.

### Faction and starting-position checks · protocol 23

The [simulation tool](stress.md#mirrored-faction-trials) ran 456 Hard AI duels in 228 pairs. On each of the 19 maps all three faction pairings exchanged starts for each of the four shared tactics. With a 45-minute limit, 454 games finished. Two repeats reproduced both armies' unit and base counts, income and kills at the original cutoff. Caravan defeated Foundry Union at 45:27 on Polar Station and 46:35 on Red Canyon. Counting each game once gives the following wins out of 76 per tactic per faction.

| Faction | Balanced | Fortress | Economy | Rush | Overall |
|---|---:|---:|---:|---:|---:|
| Standard | 39 | 45 | 44 | 51 | 179/304 (58.9%) |
| Foundry Union | 32 | 35 | 38 | 24 | 129/304 (42.4%) |
| Caravan | 43 | 34 | 32 | 39 | 148/304 (48.7%) |

The first duel start won 227 games and the second won 229. That aggregate conceals local differences. First versus second wins were 18–6 on Red Canyon, 6–18 on Fern Basin, 7–17 on both Polar Station and Icebreaker, and 13–11 on Industrial Wasteland. These are deterministic samples with one tactic shared by both armies. They cannot separate a physical advantage from player order or establish competitive win rates.

The separate opening check filled every start for 180 seconds with Hard, Balanced AI. All commanders used the same faction in each game. Three factions across 19 maps yielded 57 games and 426 seat observations. Three low-income positions were checked in all eight cyclic rotations of player numbers per faction, including the original order. These are full-size eight-player free-for-alls, with a different ore layer from the default duels.

| Map and physical pad (one-based) | Eliminations by 3 min | Mean income | Map mean | Mean income with other armies idle |
|---|---:|---:|---:|---:|
| Concrete Jungle 3 | 21/24 | 1,155 | 3,976 | 6,137 |
| Jungle Ruins 7 | 18/24 | 1,848 | 4,147 | 6,687 |
| Polar Station 7 | 9/24 | 1,930 | 3,829 | 6,712 |

In the last column only the measured player ran the AI. Other armies could return fire. Each of the three factions survived at these positions in that control. Early pressure merits investigation alongside terrain and targeting. Income stops growing after elimination, so this measure alone cannot identify a mining problem. This verification pass kept layouts and combat stats unchanged.

## Wildlife, wind and road bridges · Windows x64

The Release build passed **39/39** checks from `tests.bat`. The [wildlife tests](../tests/strategy_tests.cpp) cover habitat, reproducible spawning, flight, predation, deliberate attacks and death. The [network tests](../tests/duel_tests.cpp) compare the negotiated wildlife seed. The [city suite](../tests/city_tests.cpp) covers repair and demolition. All four ground chassis traversed the restored crossings across the 17 full-size sectors. The compact sectors remain separate layouts.

The first run found two regressions. The minimap test expected only ridges to interrupt the terrain. It now also checks drainage cuts. A Timberland match exceeded the autonomous match limit. Moving the northern reserve ore field onto the refinery axis resolved the stalemate. Both computers launched ships and the test finished after 444.4 simulation seconds with the original time limit.

A separate Windows build passed **54/54** checks including four protocol 23 loopback relay tests, five multi-process sessions, eight renderer startup checks, 35 captures and the weather and model suites. The latter two overlap the main suite. This run preceded the final ray-reflection shading adjustment and the Timberland field move. The final Release build passed all 14 Vulkan module validations with `spirv-val --target-env vulkan1.3`. Rechecked the five new sectors in Release at 1920 × 1080, with extra Vulkan ray tracing captures of Blossom Pass, Icebreaker and Pripyat on a GeForce RTX 4060 Laptop GPU. Physical Mac hardware and a public relay were not tested.

The [illustrated catalog](catalog.html#wildlife) now contains 86 field entries and 33 Workshop parts in 14 tables. Each of the seven wildlife portraits uses the in-game model.

## Earlier verification of five additional battlefields and field services · Windows x64

The standard Release build passed all 39 checks from `tests.bat`. These cover all 19 maps, including routing, skirmish openings, city access, repair queues, saved matches, the map editor, selection, localization and the catalog. The [navigation suite](../tests/navigation_tests.cpp) exercises shared orders to two different wading limits. [Vision tests](../tests/vision_tests.cpp) cover artillery reports, jamming and allied detection. The initial catalog for this build contained 79 field entries and 33 Workshop parts in 13 tables.

The optional GPU and process configuration adds 48 checks. All 35 image captures and all eight presentation tests completed successfully, including the reruns below. All 14 Vulkan modules passed `spirv-val --target-env vulkan1.3`. Reviewed the opening view at 1920 × 1080 and sector captures taken at the regular gameplay scale with editor markers hidden.

- The first parallel OpenGL presentation run exited with an invalid handle event in `ntdll.dll` (`0xc0000008`). Three isolated and three further runs in a batch with other renderers passed. The original cause remains unconfirmed.
- The restricted PowerShell environment blocked the five process scripts before launch. The same CTest entries passed outside that environment, including an eight-client room and host migration. Four further relay checks ran against a local server with protocol 22.
- The Windows checks do not establish macOS compatibility or replay compatibility for every older custom layout. In particular, verify older saves with a user-placed lot that coincides with a new Dry Dock before distributing an update.

## Offline demo on Windows x64

The separate 0.15.0 Release demo passed [its automated suite](../tests/demo_tests.cpp) and the standard build passed all 39 CPU suites. The demo checks disabled controls, mouse and keyboard entry, command-line options, both map directories, the Workshop, Training, an eight-seat skirmish, checkpoints and replays. A separate cross-build check wrote three snapshots in the full game. The demo loaded the unchanged skirmish and rejected the campaign and the modified layout. The full game read all three.

All 14 demo SPIR-V files passed `spirv-val`. Eight Vulkan captures covered the main menu, setup with two and eight seats, gameplay, Training and the Workshop. The validation layer with synchronization checks reported no errors or warnings. The full game's `vk_present` and `lobby_view` also passed. See the [title screen](../preview/DemoTitle.png) and [locked controls in match setup](../preview/DemoSkirmish.png).

The Windows demo ZIP tested before the [Xiph.Org migration](engineering.md#ogg-vorbis-decoder) had two top-level entries, `TitanCommand.exe` and `assets/`. Its 200 files were the executable, 182 Ogg files, three PCM recordings and 14 SPIR-V shaders. The executable contained the stock maps, audio credits and the former decoder license. The demo suite passed. All extracted files matched the build. The extracted copy started the menu and eight-seat setup on Vulkan RT, Russian Training on DX11 and an eight-player AI exhibition on Archipelago on DX12 RT. The log went to the demo profile.

The previous Windows packager rejected a full-game executable supplied with `-Demo`. Hidden-window smoke runs from that extraction presented frames for the main menu, Archipelago with eight seats, Russian Training, the Workshop, French map setup and a Direct3D 11 match on Knife Pass. The executable refused campaign, host, internet, lobby and both tested editor launches. macOS packaging scripts passed a shell syntax check only.

## Windows 0.15.0 · Internet rooms and terrain

The Windows x64 Release build passed **86 distinct tests**. The first run used `tests.bat` with [TC_RELAY_TESTS](../relay/README.md#automated-checks) enabled. The ordinary build keeps the 39 checks that do not need a Python relay. The separate GPU tree added 43 tests. The validation run repeats existing graphics cases.

| Check | Result | Elapsed |
|---|---:|---:|
| Release including relay server, lobby and two room tests | 43/43 | 292.07 s |
| Presentation, multi-process games and 30 captures | 43/43 | 497.99 s |
| Vulkan validation with synchronization checks | 15/15 | 106.79 s |

The Khronos layer loaded in all 15 validation scenes. No validation errors, warnings or synchronization hazards were reported. All 14 SPIR-V files passed `spirv-val --target-env vulkan1.3`. Inspected all twelve full-size map views, both network tabs, a live local room and the field editor. The English and Russian checks included a 960 × 540 Russian UI. Saved [Mill Pond](examples/mill-pond.tcmap), reloaded it and rendered the result on Vulkan. The terrain tests cover the height grid, water traversal by mobility type, road materials, solid obstacles, houses, placement protection, stroke undo and save compatibility.

**Loopback network tests.** The [lobby test](../tests/relay_tests.cpp) checked a public room, a private room, a custom layout with a painted road, chat, shared pause ownership, a forced guest WebSocket disconnection, recovery of the original seat and denial of late entry. The [room runner](../relay/room_test.py) used eight separate game clients and then four clients with four computer commanders. In each scenario the host dropped at tick 181 and the remaining players issued new orders before reaching the same scripted result at tick 302. These are native simulation clients on one Windows machine. The tests use temporary ports and leave no server running.

Repeated the eight-client check with 65 ms of additional delay per outbound delivery and the mixed room with 100 ms. Both passed. To reproduce, run the following from the repository root with a Python environment set up for the relay and a Ninja Release tree configured with `TC_RELAY_TESTS=ON`.

```powershell
python -B relay/room_test.py --game build/Release/room_process.exe --peers 8 --delay-ms 65 --output build/Release/delay-eight
python -B relay/room_test.py --game build/Release/room_process.exe --peers 4 --delay-ms 100 --output build/Release/delay-four
```

An early delay experiment let timer callbacks with the same deadline overtake each other during handover. The runner now preserves WebSocket delivery order for every peer. Simulated delay cannot establish performance on the public Internet. Public WSS deployment, Docker Compose, NATs on separate networks and the macOS transport still require testing.

**Profile persistence.** The first full run missed a keyboard setting after a remap. A separate probe held a read handle without delete sharing for 20 ms and reproduced a failed replacement. Windows now retries a briefly blocked atomic replacement. The probe persisted the new binding after the change. The new regression test and full suite passed. The reason for the original transient file contention was not established.

**Packages.** The extracted Windows game contained 224 files. Its executable matched the Release binary and exited cleanly after launching the Internet tab. The extracted local server passed its eight Python checks. The relay archive includes the pinned websockets wheel and requires a separate Python runtime.

| Windows archive | SHA-256 |
|---|---|
| TitanCommand-0.15.0-Universal-Win64.zip | `5d13611a0388eb75bc8c585e84511b1b2136dee112ebd6cfa539810e153ab32b` |
| TitanCommand-0.15.0-Relay-Win64.zip | `68d17986d6c385fc3b2a4159e2252ab424a54dab1d5502e6f292b01fa34c03c1` |

## Windows 0.14.0 playtest build

The Windows x64 Release build passed **80 distinct tests** across the two configurations below. The CPU suite ran with `tests.bat`. The expanded run used the first 38 shared test entries and final catalog test from the CPU suite and the 41 additional entries from the GPU tree. The validation run repeats existing scenes and does not increase the test count.

| Check | Result | Elapsed |
|---|---:|---:|
| Release CPU, simulation, UI and catalog | 39/39 | 299.71 s |
| Presentation, multi-process games and 28 captures | 41/41 | 372.11 s |
| Vulkan validation with synchronization checks | 13/13 | 122.68 s |

The Khronos layer loaded for all thirteen checks. There were no reported VUIDs, validation warnings, errors or synchronization hazards. All 14 SPIR-V files passed `spirv-val --target-env vulkan1.3`. Inspected the main screens, lobby, layouts and all twelve full-size map captures. After the initial extended run, the campaign objective regained its text outline and enlarged purchase cards and saved designs began sharing one size. The affected battle HUD was checked again in the validation subset and in English and Russian campaign captures. The HTML catalog loaded 108 images in headless Chrome with no page errors. Tested the faction filter, Workshop parts and Russian text.

The operations suite exercises Training through a real delivery, Workshop save, production, capture, garrison, repair and defense. It injects the last hit against the enemy headquarters to check the debrief. The campaign tests validate all seventeen rule sets with controlled objective states, including interrupted holds and the transition back to the main menu. They do not measure the difficulty or length of seventeen human playthroughs.

One intermediate run of the menu suite failed to read back the expected profile. Three consecutive repeats, the full Release run and eight further isolated runs passed. Keep the profile round trip on the playtest checklist. The five network runs used separate local processes on one computer. Neither long-haul internet play nor a current Windows-to-Mac match has been certified. See [settings](settings.md), the [load test](stress.md) and [remaining release checks](playtest.md).

The Windows ZIP contains 224 files. Its extracted executable matched the Release EXE byte for byte and exited cleanly after the main menu smoke test. ZIP SHA-256 `f7239a286f956d81169431cbdaeec5c3bc6095d444b1e26f9d14bcb06f8aa9d3`.

### Compact-map duels

The first pass tested each faction pairing in both seat orders on Knife Pass and Fern Basin. Both commanders ran Hard, Balanced AI. The scenario used All Bases, dynamic weather and a twenty-minute time limit. A timeout counts for both participating factions. Two-player games use the first two active markers of Fern Basin. These are deterministic starting-position checks.

| Faction | Wins | Losses | Timed out |
|---|---:|---:|---:|
| Standard | 2 | 5 | 1 |
| Foundry Union | 4 | 1 | 3 |
| Caravan | 3 | 3 | 2 |

Seven of the nine decided games went to seat two, including five of six on Knife Pass. Keep all starts in the next balance pass before changing unit prices. The larger faction results in the 0.13.1 section below predate the current AI.

Replayed the three unfinished games to a 45-minute ceiling. All three reproduced their unit counts at minute 20 and ended before minute 28. A diagnostic copy of the simulation checked reachable firing positions and air access at minute 20. The losing armies still held 14, 6 and 14 victory buildings respectively. In all three games, damage to those buildings continued. These were prolonged assaults.

| First seat on Fern Basin | Second seat | Winner | Game clock |
|---|---|---|---|
| Foundry Union | Standard | Foundry Union | 27:53.95 |
| Foundry Union | Caravan | Foundry Union | 21:01.75 |
| Caravan | Foundry Union | Caravan | 23:47.63 |

Counting each match once after extension gives 6 wins for Foundry Union, 4 for Caravan and 2 for Standard. The second starting position won seven of twelve. Standard lost all four of its Fern Basin duels. Compare additional tactics and full-size sectors before changing prices. The [mirrored duel tool](stress.md#mirrored-faction-trials) reproduced all six Knife Pass results to the tick and ran a one-second startup sweep of all 84 seat and map combinations.

## R7 follow-up on Windows x64 · protocol 20

The [R7 review](audit-r7.md) started at `bd9707f`. The updated Release build passed **78 of 78 distinct Windows tests**. The test names from both runs matched the complete CTest list in the graphics configuration. The final build logs contained no MSVC warnings.

| Run | Result | Elapsed |
|---|---:|---:|
| `tests.bat` with five CTest workers | 39/39 | 229.49 s |
| Extended tests in `build/gpu`, including 8 presentation checks, 5 multi-process games and 26 captures | 39/39 | 282.03 s |
| Repeat of six Vulkan scenarios with Khronos validation and synchronization checks | 6/6 | 42.20 s |

Vulkan 1.3 RT ran on a GeForce RTX 4060 Laptop GPU. All 14 shader modules passed `spirv-val --target-env vulkan1.3`. The validation layer loaded for presentation, the field editor, Workshop, the production sidebar, the fleet and the lobby. The final run logged no validation warnings, errors or synchronization hazards. All 26 captures were reviewed and used 8-bit RGB without an alpha channel. The [field editor screenshot](../preview/FieldEditor.png) shows all eight available owners in a four-player preview.

The two eight-seat rooms ran on loopback with eight human clients and with four clients plus four bots. After the host closed, all surviving clients agreed on seat 1 as successor and on the result at tick 302. Separate checks covered a duel, co-op and host migration through the pause menu. This pass did not exercise a physical LAN, a Mac client or a mixed-platform match.

A browser check decoded all 108 [catalog](catalog.html) images and exercised faction filters, part lists, Russian search, sorting and detail dialogs. A separate check forced save and replay renames to fail and found no leftover `.part` files. The Mac packaging check covered shell syntax and copying root and nested resources under Git Bash. The macOS results below come from earlier runs.

## R7 performance and faction tests on macOS · protocol 20

### Performance on Apple M5

We compared Release builds immediately before and after the performance changes. The table gives medians of three fresh processes per build (A/B, B/A, A/B). Each reset set up Industrial Wasteland for eight Hard AI players across all three factions and four tactics. Simulation time covers six minutes of game time at 60 ticks per second. The audio test mixed two synthetic stereo test signals in blocks of 512 frames, including transitions and output limiting, without opening the audio device. Peak resident memory covers the test process without a renderer.

| Measurement | Before | After | Change |
|---|---:|---:|---:|
| Reset and initialize (ms) | 485.530 | 45.400 | -90.6% |
| 21,600 simulation ticks (ms) | 2936.550 | 2488.160 | -15.3% |
| 99th percentile tick (ms) | 0.604 | 0.599 | -0.8% |
| Longest tick per run (ms) | 12.629 | 12.511 | -0.9% |
| 20,000 stereo mixer blocks (ms) | 102.950 | 35.820 | -65.2% |
| Peak process memory (MiB) | 86.406 | 21.938 | -74.6% |

The same eight-player scenario ran for six simulated minutes on each of the 12 full-size maps. All 43,212 turn fingerprints, including tick zero on each map, matched the previous build. This covers the fields checked by the network protocol.

### Metal presentation

The packaged game ran with balanced ray tracing, adaptive resolution and 4× MSAA. The following windows start at different times in an eight-player demo on Industrial Wasteland. Only the display timestamps count toward the presentation rate.

| Starting tick | Output | Display intervals | FPS | 99th percentile | Over 20 ms |
|---:|---|---:|---:|---:|---:|
| 14,400 | 3372 × 1914 | 894 | 60.00 | 16.67 ms | 0 |
| 36,000 | 1920 × 1080 | 444 | 60.00 | 16.67 ms | 0 |

The earlier build also reached 60 FPS in the first scene at 3372 × 1918. The window size was constrained by the desktop. Two longer attempts at tick 36,000 returned only 1,007 intervals for 3,600 frames and 486 for 900 frames. These samples cannot establish a full-match minimum. A separate 1920 × 1080 Metal capture at tick 460 on each build differed in four pixels by at most one 8-bit channel value. The packaged OpenGL renderer also produced a frame.

### Faction results

The Release simulation ran 360 Hard AI duels in 180 mirrored pairs on the 12 full-size maps. Each matchup switched starts with its tactics unchanged. The 288 same-tactic games covered all four tactics. The other 72 rotated the ordered pairs of different tactics. Games used daylight, dynamic weather, normal starting credits and All Bases victory. The 83 games still running after 25 minutes were replayed with a 45-minute limit.

Each cell gives wins / losses / unfinished games and the win rate among decided games. Each faction played 240 games.

| Faction | 25 minutes | 45 minutes |
|---|---:|---:|
| Standard | 95 / 89 / 56 (51.6%) | 131 / 109 / 0 (54.6%) |
| Union | 82 / 103 / 55 (44.3%) | 112 / 128 / 0 (46.7%) |
| Caravan | 100 / 85 / 55 (54.1%) | 117 / 123 / 0 (48.8%) |

| Matchup | First faction wins | Second faction wins | Unfinished at 45 minutes |
|---|---:|---:|---:|
| Standard vs Union | 67 | 53 | 0 |
| Standard vs Caravan | 64 | 56 | 0 |
| Union vs Caravan | 59 | 61 | 0 |

The first start won 192 games and the second won 168. All 360 games finished. Results describe these AI matchups and do not establish equal strength in human matches.

Caravan won 33 of its 48 games when both commanders rushed and 16 of 48 when both focused on the economy. Union won 16 of 48 games when both rushed. These are small, tactic-specific samples. The performance pass kept unit prices and combat stats unchanged.

All 81 macOS Release tests passed. The Windows shaders were checked with glslang for 14 Vulkan variants and four raster HLSL variants. Native Windows and DirectX ray tracing were outside this run.

## Starting positions on macOS · protocol 18

We compared the default duel starts on all 14 stock maps with the protocol 17 sample below. Each row uses the same 54 Hard AI scenarios before and after the change. Every cell counts southern wins / northern wins / games still running after 45 minutes. The 24 mirrors use each faction and tactic with both assignments of player numbers. The other 30 games exchange the opposing factions and tactics between starts. We used some of the mirror games to choose layouts. These deterministic results describe this schedule. Human games may play out differently.

We replayed all 54 scenarios for each edited layout. The unchanged rows for Polar Station, Jungle Ruins, Wind Cape and Industrial Wasteland retain the previous results.

| Map | Previous total | Updated mirrors | Updated different factions | Updated total | Paired check (24) |
|---|---:|---:|---:|---:|---:|
| Pier 07 | 41 / 13 / 0 | 14 / 10 / 0 | 15 / 15 / 0 | 29 / 25 / 0 | 15 / 9 / 0 |
| Red Canyon | 36 / 18 / 0 | 11 / 13 / 0 | 13 / 17 / 0 | 24 / 30 / 0 | 18 / 6 / 0 |
| Polar Station | 30 / 24 / 0 | 15 / 9 / 0 | 15 / 15 / 0 | 30 / 24 / 0 | 15 / 9 / 0 |
| Jungle Ruins | 28 / 26 / 0 | 12 / 12 / 0 | 16 / 14 / 0 | 28 / 26 / 0 | 16 / 8 / 0 |
| Wind Cape | 27 / 26 / 1 | 12 / 12 / 0 | 15 / 14 / 1 | 27 / 26 / 1 | 8 / 16 / 0 |
| Sahara | 22 / 32 / 0 | 14 / 10 / 0 | 15 / 15 / 0 | 29 / 25 / 0 | 13 / 11 / 0 |
| Industrial Wasteland | 28 / 26 / 0 | 10 / 14 / 0 | 18 / 12 / 0 | 28 / 26 / 0 | 16 / 8 / 0 |
| Autumn Frontier | 21 / 33 / 0 | 11 / 13 / 0 | 16 / 14 / 0 | 27 / 27 / 0 | 13 / 11 / 0 |
| Flooded District | 33 / 21 / 0 | 11 / 13 / 0 | 14 / 15 / 1 | 25 / 28 / 1 | 11 / 13 / 0 |
| Concrete Jungle | 21 / 33 / 0 | 15 / 9 / 0 | 12 / 18 / 0 | 27 / 27 / 0 | 9 / 15 / 0 |
| Breadbasket | 35 / 19 / 0 | 11 / 13 / 0 | 18 / 12 / 0 | 29 / 25 / 0 | 9 / 15 / 0 |
| Archipelago | 43 / 11 / 0 | 13 / 9 / 2 | 16 / 14 / 0 | 29 / 23 / 2 | 12 / 11 / 1 |
| Knife Pass | 18 / 36 / 0 | 12 / 11 / 1 | 14 / 16 / 0 | 26 / 27 / 1 | 12 / 11 / 1 |
| Fern Basin | 49 / 5 / 0 | 10 / 14 / 0 | 14 / 16 / 0 | 24 / 30 / 0 | 14 / 10 / 0 |

The last column reports a separate check on all 14 maps. Each pair of factions played Balanced against Economy and Defense against Rush on both sides. Reversing player numbers while keeping each army on the same geographic start gave another 12 matches per map. The original numbering produced 93 / 73 / 2 and the reversed numbering produced 88 / 80 / 0. Twelve of these 336 runs repeated scenarios from the main table. Read the columns separately. Red Canyon still favored the south 18 / 6 in the paired check. Breadbasket went from 7 / 5 to 2 / 10 on reversing player numbers. The main table alone can hide a strong dependence on tactics or seat assignment.

In Fern Basin the northwestern headquarters left no room for the opening refinery on its western side. Both default duel starts are now on the east bank. The two nearest ore seams sit inland. Both AIs completed shipyards in all 24 mirrors, up from 24 southern and zero northern shipyards. Mean cumulative income at two minutes changed from 3,053 / 1,575 to 3,020 / 2,894 credits. Four-player teams retain one inland and one coastal start each. In a separate series of 12 four-player mirrors the southern and northern teams went from 3 / 9 to 7 / 5 after the coastal changes and a shorter approach to the southwestern seam. The [skirmish suite](../tests/skirmish_tests.cpp) checks these openings and the former editor layout.

On Knife Pass the southern refinery plot is clear and the land approaches to C measure 263 m and 262 m. The [vision suite](../tests/vision_tests.cpp) checks all five radar sectors on each full-size map. The new position of A on Flooded District puts the far edge of the central sector about 231 m from C. All four outer sectors on every full-size map extend beyond 240 m.

All 81 macOS Release tests passed after updating the radar fixture. A replay of one standard mirror per map against the rebuilt simulation matched the winner and ending tick in all 14 cases. The packaged arm64 app presented Fern Basin in Metal and OpenGL on Apple M5. This run did not include Windows.

## Starting positions on macOS · protocol 17

The previous Industrial Wasteland layout put drills A and D within 347 m and 460 m by land of the southern start. The corresponding northern routes were 709 m and 904 m. The [updated map](../assets/maps/industrial.tcmap) gives each bank one nearby drill. The three inland approach lengths now differ by at most 19 m. The [skirmish test](../tests/skirmish_tests.cpp) measures actual paths between the two starting tanks and a point 13 m from each mast, checks the rear ore hauls and exercises the previous coordinates as an authored map. Buildings, starting pads, unit rules and ore grades are unchanged.

Each Industrial layout played the same 84 Hard AI duels, 42 with each assignment of player numbers to pads. The 24 mirrors use matching factions and tactics. The other 60 include all three faction matchups and exchange starts. The scores below count wins by physical start. Both sets finished within 45 minutes.

| Industrial Wasteland | Previous south / north | Updated south / north |
|---|---:|---:|
| Mirror games | 21 / 3 | 10 / 14 |
| Different factions | 52 / 8 | 34 / 26 |
| All games | 73 / 11 | 44 / 40 |

Moving the three drills alone produced 15 southern wins and 9 northern wins in the 24 mirrors. Moving the northern rear seam into line with the unloading bay gave the final 10 / 14 result. Across the 84 games, the southern income lead at four minutes fell from 1,629 to 689 credits on average. These deterministic samples still show an early economic advantage.

### Default duel starts across all stock maps

The comparison uses 54 games per map. The 24 mirrors cover all three factions and all four tactics with both assignments of player numbers. The 30 different-faction games use the usual player numbering, each faction pair with five tactic combinations and both assignments of the opposing forces. The Industrial row is a subset of the 84 games above. The other 11 full-size maps reuse the previous 30 different-faction results per map with unchanged rules. All mirrors and both compact schedules were run for this check. Cells show southern wins / northern wins / unfinished games after 45 minutes.

| Map | Mirrors | Different factions | Total |
|---|---:|---:|---:|
| Pier 07 | 20 / 4 / 0 | 21 / 9 / 0 | 41 / 13 / 0 |
| Red Canyon | 15 / 9 / 0 | 21 / 9 / 0 | 36 / 18 / 0 |
| Polar Station | 15 / 9 / 0 | 15 / 15 / 0 | 30 / 24 / 0 |
| Jungle Ruins | 12 / 12 / 0 | 16 / 14 / 0 | 28 / 26 / 0 |
| Wind Cape | 12 / 12 / 0 | 15 / 14 / 1 | 27 / 26 / 1 |
| Sahara | 10 / 14 / 0 | 12 / 18 / 0 | 22 / 32 / 0 |
| Industrial Wasteland | 10 / 14 / 0 | 18 / 12 / 0 | 28 / 26 / 0 |
| Autumn Frontier | 9 / 15 / 0 | 12 / 18 / 0 | 21 / 33 / 0 |
| Flooded District | 15 / 9 / 0 | 18 / 12 / 0 | 33 / 21 / 0 |
| Concrete Jungle | 12 / 12 / 0 | 9 / 21 / 0 | 21 / 33 / 0 |
| Breadbasket | 18 / 6 / 0 | 17 / 13 / 0 | 35 / 19 / 0 |
| Archipelago | 20 / 4 / 0 | 23 / 7 / 0 | 43 / 11 / 0 |
| Knife Pass | 7 / 17 / 0 | 11 / 19 / 0 | 18 / 36 / 0 |
| Fern Basin | 22 / 2 / 0 | 27 / 3 / 0 | 49 / 5 / 0 |

Fern Basin needs separate attention. In all 24 mirrors the southern AI completed a shipyard and the northern AI never did. The two-minute mean income was 3,053 versus 1,575 credits. Only Industrial Wasteland was changed. This measures the default two starts, not arbitrary pad combinations, team play or human performance.

The Release checks covered all 81 macOS suites including the rerun of battle after moving the test turret to the clear side of B. The packaged app presented the industrial map through Metal and OpenGL on Apple M5. Windows and physical LAN play were not tested.

## Faction balance on macOS · protocol 16

The macOS arm64 Release simulation played 360 Hard AI duels per ruleset, comparing `18024fe` with the updated [faction rules](factions.md). Both seats used autoplay, normal starting credits, daylight, dynamic weather and All Bases victory on full-size maps. Each matchup switched starts, keeping tactics with factions. The 288 same-tactic games covered all 12 maps, three faction pairs and four tactics. The other 72 games rotated the 12 ordered pairs of different tactics across the maps for each faction matchup.

Each cell gives wins / losses / unfinished games and the win rate among decided games. Each faction played 240 games. At 60 simulation ticks per second the first cutoff was 90,000 ticks. Unfinished games were replayed up to 162,000 ticks, reusing identical scenarios with unchanged rules between builds. The extended columns replace earlier timeouts and do not add games.

| Faction | Previous, 25 min | Updated, 25 min | Previous, 45 min | Updated, 45 min |
|---|---:|---:|---:|---:|
| Standard | 162 / 48 / 30 (77.1%) | 98 / 98 / 44 (50.0%) | 180 / 59 / 1 (75.3%) | 129 / 110 / 1 (54.0%) |
| Union | 126 / 77 / 37 (62.1%) | 85 / 108 / 47 (44.0%) | 145 / 94 / 1 (60.7%) | 114 / 126 / 0 (47.5%) |
| Caravan | 30 / 193 / 17 (13.5%) | 109 / 86 / 45 (55.9%) | 33 / 205 / 2 (13.9%) | 116 / 123 / 1 (48.5%) |

Caravan tuning used 48 of its 240 matches. The Union Rush opening was also evaluated on its 60 matches. Across the updated 45-minute schedule, the first start won 208 games and the second won 151. The first start won 29 of 30 games on Industrial Wasteland and 11 of 12 additional mirror games with the same faction and tactic on both sides. Those extra games are excluded from the table. The protocol 17 section above revisits that result. Deterministic AI results do not establish parity for human players, team games, compact arenas or other difficulties.

The macOS Release build passed all 81 checks including [strategy](../tests/strategy_tests.cpp), the [catalog](catalog.html), Metal, OpenGL and local multiplayer. The packaged app also presented frames through both renderers on Apple M5. This run did not cover Windows, Vulkan or a physical LAN.

## Faction arsenals and bilingual catalog

The Windows x64 Release build passed all 39 CPU suites via `tests.bat` in 172.49 seconds. The final change to the deployed radar and missile labels only touched the HUD and translations. The automated coverage includes the following scenarios.

* [Combat](../tests/battle_tests.cpp) and [coastal defense](../tests/special_tests.cpp) check that homing missiles track contacts, deal damage after flight and return fire at maximum range. The AI battle test plays through all twelve full-size sectors. A [Wind Cape regression](../tests/navigation_tests.cpp) checks hull clearance at an obstacle boundary during sideways movement.
* [Strategy](../tests/strategy_tests.cpp) exercises direct orders, separate leg and naval module restrictions, saved designs, production from four factories, faction bunkers, laser fire, weapon intervals, Atlas rearming and Surveyor sight.
* [Saves](../tests/archive_tests.cpp) return surplus infantry from older bunkers to open ground and refund incompatible production jobs. [Map loading](../tests/map_tests.cpp) and the [editor](../tests/editor_tests.cpp) check older building coordinates and faction equipment on reassigned starting pads.
* [Network orders](../tests/net_orders_tests.cpp) cover fortifications and Grenadier production. Three process tests passed using protocol 15 on Windows loopback. They ran a duel, four clients with four computer players and eight clients. Physical LAN and mixed-platform sessions were outside the run.
* All 14 shader modules passed `spirv-val --target-env vulkan1.3`. Vulkan presentation, Workshop, production, field editor, fleet and lobby checks passed on a GeForce RTX 4060 Laptop GPU with the Khronos validation layer and synchronization checks enabled.
* The [catalog](catalog.html) contains 75 field entries and 33 individual Workshop parts across 13 tables. Chrome decoded 108 images offline. Checks included Russian search, faction filters, price sorting, expanded images and widths from 320 to 3440 pixels. All entries remain available without JavaScript.

The [arsenal comparison](../preview/Arsenals.png) uses in-engine models from the illustrated catalog. The position and time of the three base defense scenes are staged for comparison. The Windows build was verified locally. macOS was not built in this run.

## Earlier illustrated catalog checks

The Windows x64 Release build passed all 39 CPU suites in 134.61 seconds. Four targeted Vulkan checks (presentation, Workshop, production sidebar and lobby) passed with validation enabled in 22.91 seconds. The 1920 × 1080 Workshop capture matched the reference image byte for byte after sharing the portrait rasterizer with the [catalog](catalog.html).

Chrome decoded all 371 embedded images in 11 tables. Offline checks covered the 63 field entries, 308 Workshop designs, faction filtering, search, price sorting, image inspection and layouts from 320 to 3440 pixels wide. All rows remained available with JavaScript disabled. The catalog check rejected separate copies with a changed HQ price, an obsolete artwork revision or an invalid JPEG prefix. macOS generation was not tested in this run.

## Faction equipment

On Windows x64, all 38 Release suites passed via `tests.bat` with six CTest workers in 150.78 seconds. All 39 extended checks passed in 334.10 seconds. After the final coverage circle and end-of-battle changes, Vulkan presentation, Workshop, production sidebar and lobby captures passed again in 17.51 seconds on the GeForce RTX 4060 Laptop GPU with Khronos validation and synchronization checks enabled. No validation errors or synchronization hazards were reported. All 14 shader modules passed `spirv-val --target-env vulkan1.3`.

* [Strategy](../tests/strategy_tests.cpp) exercises separate drive and roof unlocks, production after power is restored, allied fire correction, armor with and without a forge, repairs and a single payment for two cranes near one wreck. [Model tests](../tests/model_tests.cpp) check 288 distinct assemblies at both detail levels for all eight player colors, including intermediate and deployed poses where applicable. The [gallery](factions.md) shows the buildings and vehicles.
* [Network orders](../tests/net_orders_tests.cpp) compare buildings, charges and mixed queues for all three factions on the two simulations. The first run used an obstructed test plot. The test now locates a legal plot before issuing an order. The extended process tests exercised protocol 14 in a duel, co-op, a four-client room with four bots and an eight-client room on Windows loopback. Physical LAN, cross-platform matches and a macOS build were outside this run.
* The translation suite checked 588 keys across seven languages, including UTF-8 and font coverage. The archive suite restored faction wrecks, service effects and the reserved empty structure code.
* A separate simulation rotated three Hard, Balanced commanders through the starting positions on Pier 07. Each of the three runs lasted ten minutes of game time. All nine commanders completed their faction facility. Across the three runs the AI produced seven Kestrels, two Ramparts and eight Wayfarers. Each special ability was observed at least once. These short runs establish that the AI can use the equipment. They do not measure win rates.

## Audit R6

The Windows x64 Release build passed **77/77 checks** across two runs. `tests.bat` ran 38 CPU suites in 195.77 seconds with six workers. A second configuration ran 39 presentation, graphics and network checks in 292.62 seconds. The skirmish suite passed again with a new scenario where only the Shipyard and Power plant survive. Both Hard and Very Hard paid for a Submarine. The [R6 report](audit-r6.md) includes the four resolutions, controlled tank duels and a separate visibility benchmark.

* [Network play](operations.md#protocol-and-tests) used match protocol 13 and discovery format 3. Two game processes tested a duel with pause, chat and reconnection, then a 2v2 match with two AI slots. Three clients tested a host leaving. The headless tests ran four clients with four bots and eight clients with no bots. The host dropped its socket at tick 181. The surviving peers confirmed seat 1 as successor, verified control and orders after migration and agreed on a scripted result at tick 302. These tests used loopback on a single Windows computer. They do not measure physical LAN, VPN or cross-platform behavior.
* The [map editor](map-editor.md) has both an [overview](../preview/Editor.png) and a [field view](../preview/FieldEditor.png). The editor and archive suites exercise brush input, default and custom starts, invalid placements, saved objects, restored map titles and replay exit.
* All 14 SPIR-V modules passed `spirv-val --target-env vulkan1.3`. With Khronos validation and synchronization checks enabled on the NVIDIA GeForce RTX 4060 Laptop GPU, the Vulkan resize test and three captures (field editor, production sidebar and network lobby) passed in 19.85 seconds. The logs showed no Vulkan validation errors or synchronization hazards.
* The translation suite checked 568 keys in seven languages, including whitespace, numeric values and font coverage. Mouse shortcuts and the terms for repair depots and repair pads have additional checks. This is automated coverage and spot inspection of rendered screens. A native-speaker review of every string remains open.

## HQ recovery and aircraft prices

The Windows x64 Release build passed all 38 suites in 358.10 seconds with six CTest workers. Both computer commanders played to a result on each of the twelve full-size landscapes. The skirmish suite also passed a separate rerun with the additional check for a second payment after the first crawler is destroyed.

The [skirmish suite](../tests/skirmish_tests.cpp) leaves the computer with a Factory and 1,450 credits on each difficulty. It checks that construction is locked until a paid crawler leaves the Factory, drives to an open site and deploys. The damaged vehicle carries its health into the new HQ and the remaining 400 credits pay for a Refinery. Other cases cover saving drill income, reusing a prepaid crawler without discarding earlier work, losing the Factory after launch, an interrupted wall extension, an unfinished second HQ, allied ownership and Engineer capture.

A separate simulation let a Hard opponent build a Factory on each of the 14 stock maps, destroyed its HQ and set its balance to 3,000 credits. Recovery took 36–40 seconds of game time with no duplicate crawlers. On Pier 07, destroying the first crawler at launch forced a second order. The new HQ deployed after 68 seconds in total.

The [production suite](../tests/production_tests.cpp) checks prices, construction times, insufficient funds, exact payments, cancellation and Helipad sale refunds for four stock aircraft and six Workshop configurations. It also checks the free Carrier. Match protocol 12 introduced those rules. See the [current protocol](operations.md#protocol-and-tests).

## Terrain and deployment

The Windows x64 Release build passed **75/75 checks**. `tests.bat` ran all 38 CPU suites in 242.52 seconds. The 37 additional graphics, presentation and multiplayer tests passed in 223.71 seconds, including the eight-process network game. All 14 shader modules passed `spirv-val --target-env vulkan1.3`. With Khronos validation and synchronization checks enabled, `vk_present`, `lobby_view`, `setup`, `capture_flooded` and `capture_breadbasket` passed again on a GeForce RTX 4060 Laptop GPU with ray tracing. The logs contained no validation diagnostics. The 223 entries in the portable Windows ZIP matched the staged files, including all [fourteen maps](../assets/maps). A fresh extraction ran the Autumn Frontier setup screen with snow selected and an Archipelago match with dynamic weather.

The [navigation suite](../tests/navigation_tests.cpp) checks that ships can reach the inlets from the starting port, including the side canals of Flooded District and the three sounds of Archipelago. Separate checks covered all 336 ordered two-player start pairs on the six new maps. Every pair had a land route and both neutral workshops. In twelve deployments with two or eight players, ground troops could reach all 11,520 ore cells, 60 drill approaches and 24 workshop approaches.

The [weather suite](../tests/weather_tests.cpp) samples ten simulated minutes per landscape and checks all four forecasts. Save and replay tests cover forecast persistence. Network tests check that a guest receives the host's night and snow settings and that LAN discovery reports rain. To compare the same rainy frame across Vulkan, OpenGL, Direct3D 11, Direct3D 12, Lite and WARP, we used `--arena flooded --demo --ticks 1320 --weather rain --turn 0 --focus 219 392 --width 1280 --height 720`.

The [skirmish suite](../tests/skirmish_tests.cpp) exercises all 56 ordered pairs of duel starts on an eight-pad layout and every pair on both small layouts. The [editor suite](../tests/editor_tests.cpp) selects numbered markers, swaps occupied starts, moves a player to a vacant pad, changes color independently and checks the actual HQ positions. It also checks the camera and mobility boundaries on [Knife Pass](../preview/KnifePass.png) and [Fern Basin](../preview/FernBasin.png).

The [pause controls](operations.md#shared-pause-and-chat) have six slots on both clients. An automated two-window check exercised a guest pause, chat, the host's blocked resume and the guest's successful resume. That earlier run used match protocol **10** and discovery format **3** over loopback on a single Windows PC. Physical LANs, VPN routing, macOS and mixed-platform sessions were outside this run.

## Network play and map selection

The Windows x64 Release build passed **69/69 checks**. `tests.bat` ran 38 CPU suites in 72.65 seconds. The graphics build ran 31 more checks in 77.28 seconds, including an eight-process network game. The [portable package](../tools/package.ps1) contained 215 files. Every entry matched its staged copy. The six map files and the new menu recording matched their sources.

Two separate game windows exchanged chat messages during a [shared pause](../preview/SharedPause.png). The guest paused the game. The host could leave but could not resume the battle. The guest resumed it. The [network tests](../tests/network8_tests.cpp) also cover a change of host while another player holds the pause. These checks used match protocol **8** over loopback on one Windows PC. A physical LAN, VPN routing, macOS and mixed-platform matches were outside this run.

The [map selector](../preview/Setup.png) and [LAN browser](../preview/LanJoin.png) show previews generated from map data. Solo speed checks count simulation ticks at 1×, 2× and 4×. All 14 shader modules passed `spirv-val --target-env vulkan1.3`. With Khronos validation and synchronization checks enabled, `vk_present`, `lobby_view` and `setup` passed again on a GeForce RTX 4060 Laptop GPU with ray tracing active. The logs contained no validation diagnostics.

## Audit R5

[Network fixes and coverage](audit-r5.md) · [Room setup and recovery](operations.md#network-play) · [Source index](engineering.md#project-map)

The Windows x64 Release build passed **69/69 checks** across two runs. `tests.bat` ran all 38 CPU suites in 98.54 seconds with three workers. The graphics build ran all 31 additional tests in 90.09 seconds with two workers. In the eight-process match, all eight clients confirmed the opening orders at tick 181. After the host closed its sockets, the seven survivors agreed on the successor, seven new orders and the same winner at tick 302.

All 14 SPIR-V modules passed `spirv-val --target-env vulkan1.3`. Both `vk_present` and `lobby_view` passed again with the Khronos validation layer and synchronization checks enabled on a GeForce RTX 4060 Laptop GPU. Ray tracing was active in both runs. The logs contained no validation diagnostics.

The network tests keep old sockets open to reproduce two one-sided connection failures. They verify that the host accepts an early reconnect, resends a missed handover decision and charges an outstanding purchase once. A three-client startup test drops one guest before roster confirmation and checks the settings retained on the two other screens. Recovery controls are checked with one guest missing and again with every guest missing.

The Windows tests run on one PC. The mixed-address election test uses real loopback sockets and marks one seat as a LAN participant. It checks the choice of host twice, including the return to local hosting after the LAN participant leaves. Physical LAN and VPN routing, macOS and cross-platform play were outside this run.

## Audit R4

[Findings and regression coverage](audit-r4.md) · [Current network protocol](operations.md#protocol-and-tests) · [Save and replay checks](archive.md)

The Windows x64 Release build passed **69/69 tests** in 147.15 seconds with three CTest workers. This included 38 CPU suites and 31 additional tests. All eight processes in the host-loss test confirmed the first 181 ticks. After the host closed its sockets, seven clients agreed on the new host, executed new orders and reported the same winner at tick 302.

All 14 SPIR-V modules passed Vulkan 1.3 validation. With the Khronos validation layer and synchronization checks enabled, `vk_present` and `lobby_view` passed again on a GeForce RTX 4060 Laptop GPU with ray tracing active. No validation diagnostics appeared. All 216 portable ZIP entries matched their staged files.

The network tests use separate clients on one Windows machine. A guest places a wall and extends it while another seat builds. The test checks the final cells on both clients and verifies a single charge. A second scenario follows the selected bunker through a change in building ID, evacuates a rifleman, switches stance twice and cancels a purchase with an exact budget. Other cases check incompatible joins, direct custom-map hosting, recovery keys and the synchronized state of cargo, shelters, works, mines and bridges.

The archive suite decodes checksummed states with out-of-order building and unit IDs and mismatched occupants in residential buildings and bunkers. It checks that rejection preserves the live battle. LAN tests use synthetic interface lists and real loopback sockets. Physical multi-adapter networks, VPN routing, macOS and mixed-platform matches were outside this Windows run.

## Automatic host migration

The Windows x64 Release build passed **69/69 tests** with three CTest workers in 305.46 seconds. The run included 38 CPU suites and 31 additional Windows checks. The seven-language suite checked 524 keys. All 14 shader modules passed SPIR-V validation for Vulkan 1.3. Vulkan presentation and the network panel passed again with the Khronos validation layer and synchronization validation enabled.

* In [eight independent headless processes](../tests/room_process.cpp), all eight commanders issued orders. At tick 181 the host closed its sockets without sending a departure message. The other seven continued with seat 02 as host, verified AI control of seat 01 and issued fresh orders. After scripted destruction of seven headquarters they all identified the same winner at tick 302.
* [In-process tests](../tests/network8_tests.cpp) covered five consecutive host changes, an interleaved roster, reconnection to a promoted host, active AI construction by the former host's army and automatic local continuation for the final guest. When the old host broadcast a purchase to only part of the room, both the lagging-successor and lagging-guest cases charged the purchase once and preserved the next queued order.
* [Three hidden DX11 clients](../tests/duel_process.ps1) ran a match on Pier 07. The host exited through the pause menu. Both survivors checked colors, controllers and new tank orders. The same test passed from the extracted portable ZIP. All 216 archive entries matched the staged files. [New host](../preview/NewHost.png) · [Other player](../preview/HostChange.png)

These probes used loopback on a single Windows computer. Physical LANs, private VPNs, macOS and mixed-platform play remain unverified. That run used match protocol 6. See the [current match protocol](operations.md#protocol-and-tests). Host migration still requires direct TCP connectivity between the remaining players. See [host migration](operations.md#automatic-host-migration).

## Eight-player network matches

Windows x64 Release passed **68/68 tests** in 139.50 seconds with three CTest workers. This configuration includes 38 CPU suites, 29 presentation and graphics checks and one additional network test. All 14 shader modules passed SPIR-V validation for Vulkan 1.3. Vulkan presentation and the network panel passed again with the Khronos validation layer and synchronization validation enabled. The translation suite checked 521 keys across seven languages.

* [Eight separate processes](../tests/room_process.cpp) joined the same match with AI disabled. Each headless client verified its own seat and the stance orders of all eight armies. After scripted destruction of seven headquarters, every process reported the same winner at tick 182. The test checks result synchronization without waiting for a full eight-player battle.
* [Eight in-process clients](../tests/network8_tests.cpp) checked simultaneous purchases, movement, rejection of orders for an ally, two disconnected guests rejoining, AI takeover after a departure and offline play from the last slot. Mixed rosters covered both early-start choices and a cancelled reservation ahead of a connected player.
* Two DX11 instances launched from the extracted Windows ZIP. One advertised a four-seat room, the other selected the listing and joined the host's team. Filling the two remaining slots with AI produced a 2v2 match. The probe checked window minimization, reconnection, orders, credits and the guest leaving. All 216 archive entries matched their staged files.
* The network panel was inspected at 1920 × 1080 in English and 960 × 540 in Russian. [Room setup and controls](operations.md#network-play)

All network connections in these checks used loopback on a single Windows computer. Physical LAN discovery, routed play, macOS and mixed-platform sessions remain unverified. Protocol 5 requires all players to use the new build.

## Network play and co-op

The Windows x64 Release build passed **66/66 tests** in 143.25 seconds with three workers. The run covered 37 CPU suites and 29 graphics checks. All 14 shader modules passed SPIR-V validation for Vulkan 1.3. The Vulkan presentation and network screen checks passed with the Khronos validation layer and synchronization validation enabled. No diagnostics were reported. All 216 portable ZIP entries matched their staged files.

* Two separate DX11 processes completed a direct duel probe and a co-op probe. In the latter the guest queried a temporary UDP port, selected the listing and joined the host and two computers over TCP. Both scenarios exercised a minimized client, connection loss, recovery, a factory purchase, credit checks and offline handover. The co-op probe passed again from the extracted ZIP.
* Simulation tests covered a 2v2 with distinct AI settings, a three-way free-for-all and an eight-seat battle. An eliminated commander could watch surviving allies without exposing rival positions. After an alliance was eliminated, it could observe the remaining battle.
* A pre-change eight-player save loaded and re-encoded with the same 16,753 bytes. Additional tests checked guest saves after a handover with three, five, six, seven and eight seats. The restored simulations matched the originals after 300 further ticks. Guest handover saves require the updated build.
* All 504 interface keys passed the seven-language check. The network panel was reviewed in Russian at 960 × 540 and in English at 1920 × 1080.

Network probes used loopback on a single Windows computer. Discovery over a physical LAN, routed play, macOS and mixed-platform sessions remain unverified. Protocol 4 requires the same build at both ends.

## Direct duel recovery

The Windows x64 Release build passed **61/61 tests** in 98.75 seconds with three workers. The run covered 34 CPU suites and 27 graphics checks. All 14 SPIR-V modules passed Vulkan 1.3 validation. With Khronos validation and synchronization checks enabled, Vulkan RT presented and resized successfully on the RTX 4060 Laptop GPU. No validation diagnostics were reported.

* In the complete two-client simulation, the guest won on tick 12,126. Both clients agreed on the result, with four host and seven guest casualties. Separate tests cut the link on both sides during orders and checked that a tank arrived and was charged for exactly once.
* Two hidden DX11 processes connected over loopback. The guest advanced from tick 55 to 145 while minimized. The host interrupted the connection at tick 185. Both clients verified the factory, credits and four tank orders at tick 245. The guest left through the menu and the host continued against the computer from tick 294.
* All 216 ZIP entries matched the staged files. Two copies launched from the extracted ZIP repeated the process check successfully.
* An additional run kept the host disconnected through the entire countdown. The guest stayed on tick 2,106 for 25 seconds, handed the other army to the computer, advanced 110 ticks and saved with F7. Loading with F8 restored the same serialized battle state.

All network tests used a single Windows computer. A separate physical network, macOS input, mixed-platform play and public internet latency remain unverified.

## Operations, city fighting and network play

The Windows x64 Release build passed **59/59 tests** in 123.54 seconds with three workers. The 33 CPU suites include seven new suites. The 26 graphics checks cover presentation and captures. All 14 SPIR-V modules passed Vulkan 1.3 validation. The 216 files in the portable ZIP matched the staged runtime and launcher notes. The unpacked game started the second operation on an RTX 4060 Laptop GPU with Vulkan ray tracing, resized and exited normally. All 173 WAV masters have matching script entries and Ogg assets. The first 162 match the original TCR1 samples byte for byte.

The two-client test runs over loopback on a single Windows computer. It negotiates a night battle, checks each commander’s seat and colors, issues orders on both sides, powers a Factory, produces a tank and detects a forced mismatch. This setup does not verify physical network routing or matches between different operating systems. The macOS hardware checks below predate this update.

## Command post, defenses and selection

The Windows x64 Release build passed **52/52 tests** in 87.89 seconds with three workers. All 14 shader modules passed SPIR-V validation. The Vulkan presentation check also passed with the Khronos validation layer and synchronization checks enabled.

The mixer checks every one of the 162 German clips. Tests cover grouped wall reports, mixed construction, a grid recovery overtaking an outdated warning, a factory hit, a simultaneous completion and building loss, match results, autopilot silence and clearing pending messages. The original 135 recordings are byte-identical to the preceding bank. The 40 packaged files were compared with the build and launcher sources.

The power test covers target release, suspended reloads and recovery for all four powered guns. The input suite tests mixed support columns, separate Harvester groups, both mouse buttons, blocked deployment, dragging, modified clicks and saved group cleanup. Vulkan captures show the [outage](../preview/PowerLoss.png) and the [Bunker truck cursor](../preview/BunkerDeploy.png) at 1920 × 1080. The shortage banner and a simultaneous notice were also checked in Russian at 960 × 540. Physical audio hardware and macOS were not tested.

## Map editor, industrial districts and audio

The Windows x64 Release build passed **52/52 tests** in 111.48 seconds using three CTest workers. These include 26 CPU suites and 26 graphics checks. All 14 SPIR-V modules passed Vulkan 1.3 validation. The packaged executable passed its Vulkan presentation test with Khronos validation and synchronization checks enabled.

The [map editor](map-editor.md) test compares the six shipped maps to their simulation templates. It places objectives, changes ore quality, starts with a ruined building and a restored crossing, saves and reloads a user map, launches it and checks restart behavior. The editor was inspected at 960 × 540 in Russian and 1920 × 1080 in English. A byte comparison of the 40-file portable archive checked all runtime assets, including six TCMAP files and nine PCM banks and tracks.

A mixer harness exercised both full playlists, including the transitions between the main menu and the battlefield. The German bank retains all 135 cues. Only the 23 machine recordings changed. Physical playback devices and a native macOS build were not tested in this pass.

## German unit voices on Windows

The Windows x64 Release build with [German unit voices](radio.md) passed **25/25 CPU suites** in 112.43 seconds and **25/25 graphics checks** in 116.58 seconds. All 14 SPIR-V modules passed Vulkan 1.3 validation. The Vulkan presentation test passed with Khronos validation and synchronization checks enabled.

The audio tests exercised all 135 clips in the mixer. The clip order matches the script, and the Release build, graphics build and portable archive contain identical audio data. The voice volume control was checked at 960×540 and 3440×1440. These checks do not cover physical playback devices or a native macOS build.

## Windows checks after the third audit

On 29 December 2026 the Windows x64 Release build passed **25/25 CPU suites** with `tests.bat` in 213.29 seconds and **25/25 graphics checks** in 101.33 seconds. All six AI duels ended with a winner in 527.5 to 1,255.2 simulated seconds. All 14 SPIR-V modules passed `spirv-val` for Vulkan 1.3. The Vulkan presentation test also passed with Khronos validation and synchronization checks enabled. The macOS results below predate these gameplay fixes.

The final targeted run of `strategy`, `city` and `input` passed after additional checks for reserved seats, mixed infantry orders and capacity on all six maps. Of 308 residential lots, 29 hold four soldiers, 76 hold five, 110 hold six, 74 hold seven and 19 hold eight.

## Windows hardware checks

The updated [renderer](engineering.md#lighting-and-water) and [traffic rules](simulation.md#routes-and-combat) retain the 0.13.1 version number. On 28 December 2026 a clean Windows x64 Release build used MSVC 19.52.37032, the Windows SDK shader compilers and Vulkan SDK 1.4.350. The compiler reported no warnings. The [build instructions](engineering.md#build-and-test) cover the default CPU suite and optional graphics tests.

| Check | Result |
|---|---|
| Release with `tests.bat` and three CTest workers | **25/25** CPU suites passed in 111.98 seconds. All six AI duels ended with a winner in 583.7 to 1,246.3 simulated seconds. |
| Additional tests with `TC_GPU_TESTS=ON` | **25/25** passed in 109.95 seconds. Eight tests presented and resized a window. All 17 PNG captures matched the Windows build from before the local variable renames byte for byte. |
| Vulkan | All 14 SPIR-V modules passed `spirv-val --target-env vulkan1.3`. Khronos validation with synchronization checks reported no errors. |

The [packaging script](../tools/package.ps1) produced a 26-file ZIP. Every extracted file matched its staging copy by SHA-256. Separate launches from the extracted package presented frames, resized the window and exited cleanly.

| Device or test | Observed first frame at 1600 × 900 output |
|---|---|
| GeForce RTX 4060 Laptop GPU | Automatic selected Vulkan 1.3 RT. Explicit Vulkan raster, DX12 RT and DX12 raster also presented at native size. |
| Radeon 610M | Automatic with the integrated adapter selected used hardware DX11 at native size. DX11 Lite used a 1440 × 810 scene. |
| Simulated hardware failure | Safe mode retried with WARP at 1152 × 648. |

These short runs check startup and rendering. They do not measure performance over a full match.

## macOS hardware checks

### Faction arsenals, map editor and protocol 15

The Apple M5 Release build passed **81/81 tests** on macOS 27.2.1 with Metal API validation enabled. The 39 CPU suites cover the current simulation, faction equipment, editor, saves, replay, network protocol and catalog. The graphical configuration adds 26 shared captures, 11 Mac graphics checks and five [multi-process checks](../tests/mac_process.py).

All five process checks passed on one Mac using loopback. In the eight-client and four-client rooms, the remaining peers accepted orders after losing the host and agreed on the scripted result at tick 302. The duel checked pause ownership, chat and reconnection. In cooperative play a Metal host and an OpenGL guest used discovery and recovered from a forced connection break. The guest continued simulating with its window hidden for 90 ticks. In a separate three-client game both survivors confirmed the new host. Physical LAN and mixed Windows/macOS play remain unverified.

Only the simulated startup failure triggered automatic OpenGL fallback. The Pier 07 raster comparison at 960 × 540 and tick 120 averaged 0.00634 per RGB channel on a 0–255 scale. The extracted, locally signed app passed signature verification and window resizing on both renderers. Tests loaded all 14 map templates, music, radio and effects directly from its resources.

The Russian field editor was captured at 960 × 540 on Archipelago with eight seats. The camera hint fits its background. Metal raster and OpenGL differed by 0.0071 per RGB channel on average on a 0–255 scale.

### Earlier graphics and timing checks

A native Release build on Apple M5 passed **25/25 CPU suites** and **28/28 graphics checks** with Metal API validation enabled. The tests include all 17 Windows capture scenarios, Metal RT off, Balanced and Full, OpenGL 4.1, resizing and simulated Metal startup failure. At 960 × 540 on Pier 07, tick 120, Metal raster and OpenGL differed by 0.0062 per RGB channel on average on a 0–255 scale.

For timing, each run used `--metal --rt on --windowed --benchmark 600` with 4× MSAA and validation disabled. The table uses Metal presentation timestamps after warm-up. All three runs recorded 594 intervals each with none over 20 ms.

| Scene | Output | World | Ray lighting | Display FPS | p99 |
|---|---|---|---|---:|---:|
| `--demo --arena pier --ticks 460 --width 960 --height 540` | 1920 × 1080 | 1491 × 839 | 980 × 551 | 60.00 | 16.67 ms |
| `--demo --arena jungle --teams 11112222 --ticks 3300 --width 960 --height 540` | 1920 × 1080 | 1491 × 839 | 980 × 551 | 60.00 | 16.67 ms |
| `--menu --ticks 2700 --width 1440 --height 900` | 2880 × 1800 | 1414 × 884 | 930 × 581 | 60.00 | 16.67 ms |

The window dimensions are in points. These are short measurements on one machine. Frame times can change over a long match. The [effects replay](effects.md#repeat-the-checks) also rendered 1,800 offscreen frames with Metal RT and validation enabled. In the second engagement the ground and sprite buffers held their capacities at 16,384 records and 24,576 vertices. The sampled process footprint varied between 1,252 and 1,435 MiB during that pass.

## Earlier software checks

The initial tests of these changes ran on Linux without a GPU. The Windows executable was built with MinGW and started in Wine on software drivers. The measurements below apply to that environment.

* **CPU suites.** The Windows build passed **25/25** suites in Wine. A native GCC build passed the 24 portable ones with optimization, and again with the address and undefined behavior sanitizers. Both builds ended the six AI duels of the battle suite with the same winners after 584 to 1,246 simulated seconds. The limit for a duel is now 1,500 seconds, as bases with open lanes last longer.
* **Backends.** One 1600 × 900 frame of Pier 07 was drawn by every backend. On a scale of 0 to 255, the mean absolute difference from Vulkan raster was 0.01 for OpenGL, 0.65 for DX11 and 0.61 for DX12. Direct3D has no planar reflections, which accounts for most of that. The reduced pipeline differed by 4.3 in DX11 Lite and by 5.1 on WARP. With ray tracing, DX12 and Vulkan differed by 0.12.
* **Resizing.** Each backend drew a frame, switched through three other sizes and drew the first frame again. Both images were identical on every backend, with rays and in both Lite modes.
* **Validation.** The Khronos layer with synchronization validation reported nothing for the renderer, with rays on and off, offscreen and in a window that was resized. It listed no leaked objects at exit.
* **Metal.** SPIRV-Cross translated all shaders and the binding indices matched the host code. The Objective-C++ source was only type-checked against stub headers.
* **Screenshots.** Every picture linked from the README and the guides was taken again at the same size. Staged scenes set up units and buildings in code and then ran the regular simulation. Open fonts stand in for Bahnschrift and Segoe UI.

## Current Windows test coverage

| Test group | Tests | Coverage |
|---|---:|---|
| Battle | 1 | Construction health for 16 base buildings and four defenses, production of 96 shared combat designs, modular ships and aircraft, bomber returns, loss and restoration of technology, 60 infantry orders across two batches, construction near controlled and contested drills, power, repairs, mining, long-distance attacks and headquarters victories. Both AI players deployed boats on every map. All four defenses fired at normal and reduced power. Tests cover damage, tracking, blocked shots, range limits, target priorities, fitted anti-air weapons, rejection of airborne targets by ineligible weapons and mixed-group attack orders. |
| Traffic | 1 | Five Harvesters at one Refinery, factory exits, shared destinations, opposing columns, uphill Bastion shots, hidden submarines in a launch lane, HP on HQ deployment and depot capture after elimination. |
| Frontier | 1 | Atomic seven-segment walls, site rejection, breached lanes, replacing the main Headquarters, Medic pursuit and mine timing. |
| Rally points | 1 | Independent launches, late changes, interrupted travel, different chassis, land and sea validation, air travel, included and paid Harvesters, map and world input, manual flag removal and automatic retirement of a Refinery flag. |
| New orders | 1 | Production cards, wall anchoring, order cancellation, mines, remote deployment and control groups at 960 × 540, 1920 × 1080 and 3440 × 1440. |
| Veterancy | 1 | Actual hostile damage, proportional credit, weapons, wall armor, refits and delayed hits after boarding. |
| Weather | 1 | Ten simulated minutes per sector, wind, wet ground, tracks, fog and pause. |
| Deployment | 1 | Twelve full-size landscapes at each player count from two through eight. Dry yards, routes, working berths, resource cells and opening deliveries with all eight commanders present. |
| Skirmish | 1 | Separate queues and economies, allied targeting and shell immunity, shared capture, elimination on the last building, simultaneous losses with garrisons and nested passengers, ally survival, takeover by autopilot, disabled producers, paid repair, refunds and computer HQ recovery. |
| Strategy | 1 | Faction technologies, artillery designation, anchoring, recovery and salvage, individual AI settings, distinct build and attack patterns, lost mining capacity, Factory construction, occupied and reserved houses, garrison evacuation, mixed queues, refunds, refits and control of field depots. |
| City | 1 | Destructible cover, projectile clearance, visible facades under jamming, crowded emergency exits, rubble, interrupted Engineer work and routes before and after repair on all twelve full-size landscapes. |
| Vision | 1 | Allied sight, immediate drill coverage, hostile jamming across a captured sector, terrain fade, interference from buildings, vehicles and ships, brownouts, reacquisition, hidden orders, remembered ore, sparse margins, rich cargo and partial payments. |
| Logistics | 1 | New Refinery deliveries for both sides on twelve full-size landscapes, blocked bays, AI recovery, passable mineral cells, the full delivery cycle, a three-truck queue over four minutes on each map, a one-cell traffic lane, all eight Harvester designs, field repair rates, interrupted and successful capture, service consumption, flame damage and wreck identity. |
| Production | 1 | Simultaneous launches on six order types, idle-line transfers, aircraft prices and refunds, Technology center footprint and power gating, Silo fill levels. |
| Rescue | 1 | Six-vehicle queues on each map, one bay at a time, interrupted service, replacement allowance, additional purchases, multiple pads, holding, destroyed pads and emergency landing. |
| Special | 1 | Hidden targets, sonar sharing, coastal defenses, three troop transports, blocked landings, passengers lost with their transport, siege timing, minimum range and computer control. |
| Effects | 1 | Dust vertex and history bounds, retirement of wrecks and casualties, tread transfer, impacts and reset. |
| Navigation | 1 | Both starting ports on every map, off-map orders, valid and invalid yards, ship orientation, blocked exits, fleet routing, island detours, shore attacks and hovercraft crossings. |
| Camera | 1 | 261,360 camera rays across twelve full-size landscapes, four rotations and five viewport sizes. Tests check perspective, ground picking, clipping and the fixed 208 m vertical span. |
| Input | 1 | Single and multiple Harvesters across four chassis, reversed and mixed boxes, support units, Shift, control groups, Carrier selection filtering, submarine targeting, boarding and unloading, deployment, single-use Repair, mixed orders, targeted cancellation, refits, depot targeting, Engineer work, bunker repairs, minimap movement past garrisons and explicit demolition. Completion notices distinguish a refit, opening a road and capturing a repair depot. Double-click matching, numbered groups, group portraits, platform plans, dragging, selection, orders, staging, Radar, simultaneous takeovers, the F3 panel without a renderer, hiding the HUD, ground-dependent tracks and footprints, trail lifetime, shoreline placement and minimap orders. Saved language, LF and CRLF profiles, unique copies at the UTF-8 name limit and orders surviving blueprint edits. |
| Map editor | 1 | All 14 layouts, fixed depots and crossings, default ore layer, field brushes, owners, undo and redo, map versions 1–3, validation, save, reload, deployment and restart. |
| Translations | 1 | 613 keys in seven languages, glyph atlas, purchase portraits, tooltip names, coastline agreement, rotating map coordinates, the clipped camera footprint and structure and unit icons. |
| Models | 1 | Structure and bunker previews, eight player colors, oriented docks, defense muzzle alignment and recoil, 288 ground combat designs and deployment poses, visible damage thresholds and paint preservation, progressive cargo and three cargo grades, crane motion, Warden rotors and flying debris, Gunboat pose, normal transforms, zero-progress wrecks and 2,474 draw ranges in a 128-unit scene. |
| Menu | 1 | Main menu, Workshop, controls, 13 Windows settings, all seven graphics presets, saved ray tracing preference, mouse speed default of 150% and limits of 50% and 300%, profile round trips, seven AI rows, pausing and resuming, launcher icon and wrench hotspot at three client sizes. |
| Audio | 1 | All 29 effect cues, machinery recordings, facade returns, both playlists, 173 German voice clips, role mapping, command and status timing, bank validation, hard panning, independent volume controls, loop boundaries, music fades, priority, muting and timing of retries without requiring an audio device. |
| Weapon recordings | 1 | Edited field recordings, cue selection and WAV overrides. |
| Field orders | 1 | Routes, patrols, pursuit limits, formations and automatic service. |
| Operations | 1 | Faction abilities, campaign timing, handover between missions and end-of-battle scores. |
| Archives | 1 | Checkpoint round trips, interrupted recording, replay controls, damaged data and the return to live play. |
| Direct play | 4 | TCP transport, command encoding, malformed messages, ownership, synchronization through repeated outages, AI takeover, a complete two-client battle and divergence detection. |
| Network setup and co-op | 4 | LAN discovery and expiry, seat configuration, both early-start options, concurrent orders, recovery, player colors, shared sensors, AI activity, observer vision, elimination and alliance victory. |
| Headless rooms | 2 | Eight clients or four clients with four bots verify unique seats, an abrupt host loss, the new host, AI ownership and post-migration orders before scripted HQ destruction. |
| Host migration in three windows | 1 | A menu exit, automatic election in two surviving DX11 processes, preserved seat colors and new orders for both players. |
| Two-process presentation | 2 | Direct duel and 2v2 co-op via loopback discovery. Hidden DX11 windows, minimized guest, forced connection loss, order and credit reconciliation, guest departure and AI handover. |
| Catalog | 1 | [Standalone HTML](catalog.html) with the full roster, map objectives and individual Workshop components in English and Russian. Checks statistics, requirements, image slots and the artwork source revision. |
| Compatibility | 1 | Adapter classification, all seven preset mappings, ray tracing and fullscreen defaults, fallback order, renderer isolation, edge scrolling and software pointer geometry at 960 × 540, 1920 × 1080 and 3440 × 1369. Twelve 90-second exhibition battles. |
| Presentation | 8 | Hidden windows with audio muted and resize requested halfway through. Automatic selection (60 frames), DX11, OpenGL, DX12 and Vulkan (30 each), DX11 Lite (24), WARP (12) and Safe mode with simulated hardware failure (8). |
| Interface and fleet | 9 | English title and field editor, Russian settings and map overview, Ukrainian Workshop, Russian production sidebar, French Shipyard placement, a Gunboat leaving Pier 07 and terrain in Jungle Ruins. |
| Match setup | 5 | Network panel, eight-player setup, 3440 × 1369 team match, one against three, and eight-player free-for-all. |
| Arenas | 12 | One offscreen capture per full-size landscape after 610 simulated ticks, using automatic renderer selection. |

## Original Windows release 0.13.1

The following results predate the linear-light renderer and the traffic suite.

Release passed **24/24** CPU tests in 128.71 seconds with `tests.bat`. The expanded configuration passed the same 24 CPU tests in 58.21 seconds with three parallel workers and **25/25** additional presentation and capture tests in 157.41 seconds. All eight shader modules passed `spirv-val` for Vulkan 1.3. Presentation checks enabled Khronos validation and synchronization validation. The unpacked ZIP matched all 20 packaged files. It presented a frame and exited cleanly on Vulkan RT, DX11 Lite and the forced WARP fallback. See [weather checks](weather.md) and [renderer compatibility](GPU_COMPATIBILITY.md).

## Rally points and selection in 0.13.1

The additional navigation check placed 72 flags using the minimap across all six maps, four camera rotations and three movement classes. A Line tank, Gunboat and Warden reached their respective destinations on each map. The rally input tests cover 960 × 540, 1920 × 1080 and 3440 × 1440. The selection suite runs at 960 × 540, 1600 × 900 and 2560 × 1080. A separate 3440 × 1440 run in Russian selected three Harvesters alone and six armed units in a larger mixed rectangle.

The [Factory order](../preview/Rally.png) and [arrival](../preview/RallyArrival.png) show the same flag with successive orders on Pier 07. The [Harvester selection](../preview/Harvesters.png) shows the result of a drag around three different chassis, which a script had placed. All captures use the fixed gameplay camera.

## Screenshots in 0.13.0

The [Pier start](../preview/Opening.png) is a fresh match. [Snow](../preview/WindSnow.png), [thaw](../preview/WindThaw.png) and [dry roads](../preview/WindDry.png) show the same camera on Wind Cape at 4,920, 9,120 and 14,040 simulation ticks with autopilot. [Veteran](../preview/Veteran.png), [wall placement](../preview/Wall.png) and [crawler deployment](../preview/Crawler.png) use staged positions and experience for visibility. The actual J command produced the [second Headquarters](../preview/ForwardHQ.png). All were rendered in-engine at the fixed 3440 × 1440 gameplay scale.

## Skirmish results

The 0.13.0 Release simulation passed the battle, skirmish, strategy, vision, logistics and navigation suites. The battle suite kept its original time limits. It checks all 13 base buildings at twice their 0.10.0 health, all four defenses at their original health, the 20% initial health of each site and full health on undamaged completion.

The actual opening uses exactly one HQ, two Line tanks and three Riflemen. All 42 sector and roster combinations passed. AI commanders pay to construct their opening buildings. Tests that need an operating production yard use the isolated [developed fixture](../tests/developed.hpp). The logistics test built a new Refinery for each side. Each released a light wheeled Harvester from its own marked bay on the completion tick, without a second charge or a production order. Both trucks selected ore automatically. Separate cases covered an occupied exit, disabled power, a sale, lethal damage, capture, repeated power cycling and an AI rebuilding after losing its Refinery.

Every unattended base fell to the northern AI. All six autopilot duels ended with a headquarters decision and both sides deployed boats on every map. Times are simulated seconds. Income comes from the first 30 seconds of the separate developed-yard fixture. The two battle columns use actual fresh starts.

| Sector | First income, south / north | Unattended defense | AI duel | AI winner |
|---|---:|---:|---:|---|
| Pier 07 | 660 / 660 | 244.1 | 229.8 | North |
| Red Canyon | 660 / 600 | 151.6 | 638.6 | South |
| Polar Station | 660 / 660 | 283.7 | 258.4 | North |
| Jungle Ruins | 660 / 660 | 237.8 | 486.6 | South |
| Wind Cape | 660 / 660 | 206.5 | 219.9 | South |
| Sahara | 660 / 660 | 193.8 | 384.0 | South |

In 0.11.0, [twelve additional AI duels](tactics.md#twelve-automated-duels) varied tactics and difficulty. All ended in headquarters victories between 109.6 and 1,038.7 seconds. A player captured a depot in ten matches and received repairs in seven. These deterministic cases test reachability and match completion. Balance assessment requires a wider sample.

## OpenGL anti-aliasing

An independent 0.11.0 development test on an NVIDIA GeForce RTX 4060 Laptop GPU compared the same 3440 × 1440 Pier 07 frame at tick 650 with the Units tab open. Vulkan with `--rt off` supplied the raster reference. Mean absolute error is the average difference across all red, green and blue channel values on a 0–255 scale. Smaller values indicate closer agreement with that reference.

| OpenGL configuration | Mean absolute error | Root mean square error |
|---|---:|---:|
| Single sample, `--opengl --lite` | 0.9508 | 5.7156 |
| 2× MSAA, test build limited to 2× | 0.6216 | 3.8811 |
| 4× MSAA, normal selection | 0.1166 | 0.8686 |

All three configurations also passed 30 hidden-window demo frames, including a resize from 1600 × 900 to 1008 × 601. The single-sample PNG matched the earlier OpenGL output byte for byte. The 2× run restricted the sample counts offered to the selector and used native hardware sampling. The comparison covers one scene and one GPU. CTest checks presentation and capture separately.

## Visual inspection

The [main menu](../preview/Title.png) shows two columns meeting behind the controls. The [Settings screen](../preview/Settings.png) shows the display and graphics controls. The [drill](../preview/Drill.png) and [vehicle damage](../preview/Damage.png) scenes were staged in the engine at the fixed game height. The Polar Station squad captured the coastal drill with two ships in support. The Pier 07 column started with assigned damage and movement orders.

The 0.12.0 [base](../preview/Frontier.png), [Carrier](../preview/Recovery.png), [submarine](../preview/Fleet.png) and [infantry](../preview/Infantry.png) pictures use staged unit positions on Pier 07. The [Red Canyon battle](../preview/Aftermath.png) and [Wind Cape battle](../preview/WindBattle.png) use autopilot. All use the new 208 m projection at 3440 × 1440.

Compare the Jungle Ruins 4v4 coastal base at tick 5750 on [Vulkan RT](../preview/VulkanRT.png), [DX12 RT](../preview/DX12RT.png), [Vulkan](../preview/Vulkan.png), [OpenGL](../preview/OpenGL.png), [DX12](../preview/DX12.png), [DX11](../preview/DX11.png), [DX11 Lite](../preview/DX11Lite.png) and [WARP](../preview/WARP.png). The world keeps the same framing and the sidebar stays at output resolution as scene detail changes.

Offscreen screenshots exclude the native pointer. The menu and compatibility suites check the embedded icon, wrench hotspot, startup after a windowed session, explicit windowed launch, saved mouse speed, scaled relative motion, edge clamping and center pixel coordinates on displays with negative origins. Hidden-window tests do not acquire a real mouse.

For a focused test, launch normally after using windowed mode. Check that the game covers the display and stays above other application windows. Move the in-game pointer to every corner and drag a selection toward a second monitor. Verify that clicks stay in the game. Switch applications with Alt+Tab or Command+Tab, use the system pointer, then return. Repeat after minimizing and restoring. Check that the system pointer is free again after switching to windowed mode and on exit.

## Earlier verification in 0.10.0

The 0.10.0 Windows Release build passed 15 CPU tests. The graphics configuration repeated those tests and added eight presentation tests and 17 image captures. All 40 passed in 244.52 seconds. The CTest log contained no Vulkan validation IDs.

### Menu battle, repeated in 0.11.0

The [compatibility test](../tests/compatibility_tests.cpp) sampled each exhibition at 10 Hz. Both sides stayed active throughout, replacements arrived on both sides and no winner was declared. The combined unit count stayed at or below 54. On all six maps every sampled combat effect other than a spawn or wreck ended within 86 m of the camera focus. The activity column counts the time samples containing at least one such effect.

| Sector | Reinforcements, blue / red | Central action over 90 s |
|---|---:|---:|
| Pier 07 | 95 / 88 | 90.0 s |
| Red Canyon | 94 / 97 | 90.0 s |
| Polar Station | 91 / 91 | 90.0 s |
| Jungle Ruins | 108 / 103 | 89.9 s |
| Wind Cape | 95 / 87 | 90.0 s |
| Sahara | 94 / 100 | 90.0 s |

### Skirmishes before the health change

The 0.10.0 build produced the following results using the same two match types and the same 30-second income check.

| Sector | First income, south / north | Unattended defense | AI duel | AI winner |
|---|---:|---:|---:|---|
| Pier 07 | 660 / 660 | 149.0 | 151.8 | North |
| Red Canyon | 660 / 600 | 148.1 | 203.1 | South |
| Polar Station | 660 / 660 | 138.7 | 412.5 | North |
| Jungle Ruins | 660 / 660 | 141.8 | 162.8 | North |
| Wind Cape | 660 / 660 | 147.5 | 195.4 | South |
| Sahara | 660 / 660 | 150.5 | 172.2 | South |

### Direct3D 11 checks in 0.10.0

During development, a test build that isolated the Direct3D 11 backend also passed all 15 CPU tests. Its [six Radeon 610M measurements](dx11.md#historical-mesh-validation) document the mesh upload changes. To repeat the captures, run the Windows executable with `--dx11`.

## Earlier visual and audio checks in 0.9.0

The previous review covered [eight-player setup](../preview/Setup.png), [mixed queues](../preview/Queue.png) and [refit selection](../preview/Refit.png). The [city guide](city.md) shows a staged engagement, an interrupted road and a crew in action. Positions for city scenes were set up programmatically. Demolition, capture, repair and crossing construction used the game simulation.

Manual inspection also covered fixed-height 1920 × 1080 frames of [the city](../preview/Wind.png), [sandstone spires and fog](../preview/Canyon.png), [a rich seam](../preview/Mining.png) and [control groups](../preview/Groups.png). A scripted base expansion used additional credits to inspect the Reactor, Technology center, Jammer and production tabs in the same scene. A separate Harvester run followed a truck to a rich cell.

The [ship](../preview/Naval.png), [bomber](../preview/Air.png) and [mobile jammer](../preview/Signal.png) views use the interactive Workshop. Russian labels and layout were also checked at 960 × 540. The game has no battlefield zoom. Match footage must retain the in-game scale.

An offline 15-second stereo test mixed the menu loop and the gameplay cues at default gain, including deployment, harvesting, treads, a rotor pass, weapon fire, a warning, structural collapse and welding. Measured peak level was −6.6 dBFS. The mix and the title loop junction were auditioned. The device-free checks do not cover the player's speakers or live device removal.

## Audit follow-up

The numbers below refer to the sections of the December source review. The changes are part of 0.7.0.

| Finding | Change |
|---|---|
| 1.1–1.2 · Resource lifetime | Scoped cleanup covers temporary Vulkan uploads, partial shader loads, command-line storage, windows and COM initialization. F12 reports capture failures and allows a later retry. |
| 1.3 · Audio | An event-driven WASAPI worker owns the output stream. A failed endpoint releases its resources. The next cue after the retry interval can open the current default device. |
| 1.4 · Device selection and captures | Windowed selection checks swapchain support, surface format and transfer usage before ranking candidates. Empty uploads and draws skip invalid bindings. PNG export verifies the WIC pixel format. |
| 2.1 · Power | AI construction accounts for both supply and demand under construction. |
| 2.2–2.3 · Weapons | Obstructions shorten shell flight and the visible arc together. Blast distance includes height. Side weapons use the installed loadout, wall distance and Radar bonus. |
| 2.4–2.6 · Motion | Separation retains a legal half-step. A rejected move no longer cancels fire. Shore checks include the starting position. |
| 3.1–3.2 · Effects and diagnostics | Particle seeds stay stable after the match clock freezes. The F3 panel tolerates a client without a renderer. |
| 3.3–3.4 · Blueprints | Profile loading accepts CRLF lines. Copy suffixes fit within 96 bytes, preserve UTF-8 boundaries and avoid duplicate names. |
| 3.5–3.6 · Orders and HUD | Capture notifications follow actual ownership changes. Rejected attacks leave staging and order feedback alone. Hiding the HUD cancels targeting. Unit readouts include Radar. The camera has no adjustable span. |
| 4.1–4.3 · Geometry | CPU mesh baking and GPU vertex stages transform normals correctly for nonuniform and mirrored scales. Buildings and drills outside the visible region are culled with padding. Zero progress stays zero during destruction. |
| 5 · Maintenance | Removed unused lighting and material declarations, geometry metadata, camera controls and translation entries. Lamp positions now drive local illumination. |

### Historical manual checks in 0.7.0

- A renderer harness exercised a missing fragment shader, empty geometry, an unwritable PNG path and a successful subsequent capture. A separate hidden-window check retried F12 after output errors. Both former camera switches, `--span` and `--overview`, failed argument validation.
- A silent stream exercised WASAPI at 44.1 and 48 kHz. A simulated stream failure was followed by a successful reopen. Physical Bluetooth or USB removal was not tested.
