# Rendering and development

## Project map

| Area | Entry points |
|---|---|
| Win32 window, launch options and fixed-step loop | [main.cpp](../src/main.cpp) |
| Commands, selection and frame composition | [client.cpp](../src/client.cpp) |
| Economy, combat and movement | [battle.hpp](../src/battle.hpp) and [battle.cpp](../src/battle.cpp) |
| Route search, mobility, shore geometry and surface mesh | [navigation.cpp](../src/navigation.cpp), [water.hpp](../titan/water.hpp) and [water.inc](../titan/arena/water.inc) |
| Orthographic projection and cursor ray | [camera.hpp](../src/camera.hpp) |
| Vulkan resources, draws and PNG readback | [renderer.cpp](../src/renderer.cpp) |
| Lighting, team rings, water and materials | [scene.frag](../shaders/scene.frag) |
| Building geometry, terrain placement, units and effects | [outpost.cpp](../src/outpost.cpp), [models.cpp](../src/models.cpp) and [effects.cpp](../src/effects.cpp) |
| Text, icons, sidebar, Workshop and hit boxes | [hud.cpp](../src/hud.cpp), [interface.cpp](../src/interface.cpp) and [layout_ui.hpp](../src/layout_ui.hpp) |
| Language catalog and local persistence | [i18n.cpp](../src/i18n.cpp) and [profile.cpp](../src/profile.cpp) |
| Stereo sound effects | [audio.cpp](../src/audio.cpp) |

## Rendering contract

Coordinates use metres, Y up, X east and Z south. Each camera orientation looks along a cube diagonal, giving all three axes equal projected length. Projection, panning, selection and the minimap footprint use the battlefield width left after the sidebar. Terrain picking traces the visible side of the height field and refines the first crossing. The ray advances through the triangle boundaries of the height field so steep banks cannot be skipped. The north-up minimap uses world XZ. The HUD atlas caches a water mask for each sector.

Changing sector regenerates the arena and the model library. One upload moves the vertex and index data to device-local buffers. The client discards the CPU mesh and keeps draw ranges. Each frame, the articulated rig sets part transforms from movement, turret angle, recoil and weapon configuration. The Workshop calls the same vehicle renderer with a studio camera. Vertex color holds square-root RGB plus a material index.

The client prefers a discrete Vulkan 1.3 adapter. It renders a 3072-square reverse-depth sun shadow map, shades the world and blends a screen-space overlay. Color and depth use four samples when supported. The resolved BGRA8 image goes to the swapchain or a CPU-readable buffer. WIC encodes screenshots. The offscreen path uses the same scene and HUD pipelines. One frame is in flight. Per-image completion semaphores prevent reuse during presentation.

### Variable army sizes

`Client::groundMarks` divides the battlefield into 16 × 16 tiles. Each tile records a range of ground marks for nearby cover, structures, contact shadows and selection rings. A mark crossing a tile boundary is present in every affected tile. The first 256 entries of the storage buffer contain the ranges. The fragment shader reads only the current tile's entries.

The renderer grows the storage and overlay buffers after waiting for the frame fence. It updates the storage descriptor after reallocation. Moving boats and hovercraft add oriented wake marks to the same tiles. The navigation surface is at Y = 0. The water mesh sits four centimetres higher to cover painted deck markings. A signed shore value in the mesh controls foam and the transition to deep water. The three drill positions remain in [common.glsl](../shaders/common.glsl). Unit and building counts are dynamic. Large armies still increase draw calls, targeting work and memory use.

## Profiles and translation

UI strings use English keys. Add the other six strings in the same row of the [language catalog](../src/i18n.cpp). Use `shortName` for compact production cards and keep the full name in tooltips. The HUD decodes UTF-8 against a generated GDI atlas. The [translation suite](../tests/translation_tests.cpp) checks coverage, glyphs, malformed sequences and icon bounds.

The UTF-8 profile contains a version line, a locale code and one design per line. A design records five integer part indices followed by a quoted name. The reader skips invalid records. The writer creates a sibling temporary file and uses `MoveFileExW` to replace the saved file. The interactive client reads the Windows Local AppData profile. Automated captures and smoke tests skip the player's profile for repeatability.

## Build and test

For the default Release build run `tests.bat`. To include the graphics checks, open an x64 Developer PowerShell with CMake 3.25+, Ninja and the Vulkan SDK available.

```powershell
cmake -S . -B build/gpu -G Ninja -DCMAKE_BUILD_TYPE=Release -DTC_GPU_TESTS=ON
cmake --build build/gpu --parallel 8
ctest --test-dir build/gpu --output-on-failure --timeout 100
```

Six CPU test targets cover the simulation, navigation, camera, inputs, translations and models. The graphics option adds a hidden Win32 presentation test with a resize, four interface and fleet captures and six arena captures. Inspect the PNGs in the build directory for visual regressions. CTest checks process completion. It does not compare pixels against reference images.

For synchronization validation, install the Vulkan SDK validation layer and set `VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation` and `VK_LAYER_VALIDATE_SYNC=1` for the process. Inspect layer output separately. Startup errors go to `TitanCommand-error.log` beside the executable.

## Reproduce the gameplay images

Run from the root of a Release source build. The default resolution is 1600 × 900.

```powershell
.\run.bat --capture Pier07.png
.\run.bat --workshop --capture Workshop.png
.\run.bat --shipyard --focus 64 88 --span 175 --capture Placement.png
.\run.bat --demo --ticks 2290 --focus 74 9 --turn 1 --span 192 --clean --capture Clash.png
.\run.bat --arena jungle --demo --ticks 2275 --focus 71 38 --turn 1 --span 152 --clean --capture Jungle.png
.\run.bat --arena desert --demo --ticks 2290 --focus -75 19 --turn 3 --span 147 --clean --capture Sahara.png
```

The harbor close-up is a separate staged skirmish using actual production and movement orders. Build a Shipyard on Pier 07 at X = 64, Z = 88. Produce the Skipper design at the Factory and a Gunboat at the new port. Send both into the southern basin, then hide the HUD with F5 to capture wakes.

| Argument | Behavior |
|---|---|
| `--arena pier` | Select a [sector code](../README.md#battlefields). |
| `--demo` / `--ticks N` | Enable both AI players or simulate N ticks before the first frame. |
| `--focus X Z` / `--shipyard` | Center on a world position or start in Shipyard placement mode. |
| `--turn N` / `--span N` | Set a camera quarter-turn from 0 to 3 or horizontal span from 38 to 380 m. |
| `--width W --height H` | Set dimensions from 960 × 540 to 4096 × 2160. |
| `--lang CODE` | Use `en`, `de`, `fr`, `es`, `it`, `ru` or `uk`. |
| `--workshop`, `--maps`, `--help` | Start in the vehicle designer, sector selector or field manual. |
| `--units`, `--designs`, `--defense` | Select a sidebar tab. The default is Base. |
| `--clean` / `--capture FILE.png` | Hide the HUD or write a single offscreen frame. |
| `--smoke 60` | Present 60 muted frames in a hidden window and resize at frame 30. |

## Limitations

The desktop client uses Win32, GDI, WIC and WinMM. The simulation and model builders are independent of these APIs. Lighting uses one directional shadow map and procedural surfaces. Ray tracing and dynamic weather from Titan Rivals are outside this renderer. Combat effects are projected into the overlay and can appear in front of cover. Movement and direct-fire checks use the 3D terrain and obstacles.
