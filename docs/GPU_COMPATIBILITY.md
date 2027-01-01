# GPU compatibility · Titan Command 0.15.0

[Player guide](../README.md) · [DX11 internals](dx11.md) · [DX12 internals](dx12.md) · [Test record](verification.md)

## 1. Purpose

One Windows executable supports a range of devices, from integrated adapters to hardware with ray queries. A fresh profile requests Vulkan 1.3 and ray tracing on performance hardware. Each renderer can draw the scene without tracing rays. Automatic uses Direct3D 11 first on low-memory and integrated hardware.

Automatic mode can start hardware Direct3D 11 or the Windows software driver even if the Vulkan runtime or its shader files are missing. See the [Windows hardware checks](verification.md#windows-hardware-checks) for the current renderer. The benchmarks in section 11 used the older 0.11.0 renderer.

## 2. Why DX11 starts independently of Vulkan

The following three log excerpts are from the supplied **Astra** report for a **Ninkear YBOOK15 with AMD Radeon Vega 3 Graphics**. They document the reason for the design decision. Measurements for **Titan Command** begin in section 11.

**Astra, original Vulkan build.** Disabling RT automatically still left a startup failure.

```text
ASTRA | COSTA SOL MSVC 195237032
RT unavailable, switching to raster: DEVICE LACKS RAY QUERY EXTENSIONS
Scene: 1349630 vertices, 1018627 triangles, 504 batches
```

**Astra, Vulkan Raster Lite.** Geometry uploaded successfully after the switch to a smaller raster pipeline. The run stopped before presenting its first frame. The root cause was never isolated. Swapchain, resource and driver issues remained hypotheses.

```text
GPU: AMD Radeon(TM) Vega 3 Graphics | initializing RT
RT unavailable, switching to raster: DEVICE LACKS RAY QUERY EXTENSIONS
GPU: AMD Radeon(TM) Vega 3 Graphics | initializing RASTER LITE
Scene: 1349630 vertices, 1018627 triangles, 504 batches
Mesh buffers: direct host upload
Scene upload complete
```

**Astra, independent D3D11 build.** The owner confirmed hardware presentation and game events at least 36 seconds into the simulation. The recovery message describes a normal opponent event. The 100.781 MiB figure is Astra's estimate. Its Vega 3 frame rate was never measured.

```text
DX11 standalone build / Vulkan not linked
DX11: creating hardware device
DX11: AMD Radeon(TM) Vega 3 Graphics | creating windowed swapchain
DX11: creating targets and embedded shaders
DX11: building track, meshes and water
Scene: 1349630 vertices, 1018627 triangles, 504 batches
DX11: uploaded scene, creating sun shadow
AMD Radeon(TM) Vega 3 Graphics | 1280x720 | active DX11 | scene 1280x720 | shadows 1024 | samples 1 | estimated MiB 100.781
First frame presented: DX11
Recovery +3 s for car 2 at 36.216667 s, 1076.195923 m
```

Titan Command applies this lesson in one executable. DXGI selects hardware DX11 on affected GPUs before any Vulkan call. The same binary also serves players using Vulkan, DX12 or OpenGL. The terrain, models and resource requirements of this RTS are different.

## 3. Architecture

The Windows host creates a client and rendering device at startup. `Client` owns the match, camera, fixed-step simulation, audio, control state and HUD. Its separate `Exhibition` instance runs the main-menu battle without mutating a paused game. The battlefield camera covers 184 m vertically at the focus plane.

`Renderer` forwards a `DeviceRequest`, shared atlas, indexed `MeshData` and per-frame `Frame` to a backend. All paths use the same baked arena, articulated parts, visibility grid, object transforms, culling, ground marks, effects, movement, collision and controls. They also share the [shader code](engineering.md#shared-shader-code) for materials, light and screen passes. The 3D scene is drawn first. The overlay, text and hit areas retain the full output dimensions even when the scene is smaller. F12 reads back the composed frame into a WIC PNG. Automated captures use offscreen targets. Presentation tests use real swapchains or WGL drawables.

* **Vulkan** uses dynamic rendering, reversed depth, a multisampled RGBA16F scene, sun shadows and a separate planar water pass.
* **OpenGL** creates a WGL core context and compiles embedded GLSL. It remaps Vulkan clip depth, handles the vertical orientation and runs the same shadow, reflection, scene, screen and HUD passes.
* **D3D12** records explicit command lists and resource transitions and fences two frame slots. On UMA it uploads the mesh directly. On discrete hardware it stages chunks into local storage.
* **D3D11** uses an immediate context, feature level 11_0, packed position and shading streams of 12 bytes each, an index buffer and an 80-byte instance stream shared across geometry passes. It releases the previous mesh at map change. Adapters below 4 GiB, Lite and WARP use a reduced pipeline that finishes display colors in one pass. The compatibility path avoids a full extra reflection pass. **WARP** uses the D3D11 shader and geometry contract on the CPU, with a smaller scene, a filtered 512² sun map and up to 2× MSAA.

### Adaptive resolution

Interactive Vulkan and DX12 use a [shared controller](../src/adaptive.hpp) when hardware ray queries and GPU timestamps are available. Both trace inline, so the 3D scene and its lighting share one resolution. The native display target and UI stay at the requested size. Raster paths, Lite, WARP and offscreen `--capture` keep their existing budgets. During ray-traced play both APIs prefer 2× MSAA for the world and retain up to 4× for the HUD.

The initial world budget is 1.25 million pixels. At 1920 × 1080 that gives 1491 × 839. Seven nominal steps cover 518,400 to 2,800,000 pixels. Clamp each dimension between the chosen minimum scale and the display size. At 60% a 3440 × 1440 output therefore starts at 2064 × 864. At 100% only shadow quality can change on these Windows paths. Metal also has a separate adjustable lighting pass. The lower three steps use 1536² shadows instead of 3072². At least three GPU samples above 15.4 ms must account for at least one sixth of samples in the current window to lower the budget. A triggering sample over 25 ms drops two steps. Isolated hitches are filtered out. Raising it requires 83 of 90 samples below 10.8 ms. The timer excludes the CPU frame limiter and measures rendering work, so a CPU bottleneck can still keep the game below 60 FPS.

Vulkan reads a query pair after the submission fence. DX12 reads a pair per frame slot. A quality change leaves the display swapchain intact. The graphics test temporarily locks the budget. A device recovery, a change of lighting path or a window resize invalidates previous results.

### Hardware ray queries

Vulkan checks the device extensions for ray queries, acceleration structures and deferred host operations, their feature bits, buffer addresses and a suitable queue. DX12 checks DXR Tier 1.1 and Shader Model 6.5. The shader records ray hits directly in the fragment or pixel stage. Ordinary geometry, the shadow map and UI still use rasterization. Missing features skip ray setup on the selected API. A failure during optional Vulkan initialization triggers a fresh attempt without RT. DX12 can discard its optional pipeline and keep its standard shader.

A BLAS describes one indexed mesh range. The scene caches these structures and builds a top-level structure (TLAS) with the current transforms of visible shadow casters, including articulated legs and turrets. Instance data preserves team colors. Vulkan uses a fence for the frame's mapped uploads and scratch space. DX12 manages two frame slots and orders construction and reads with GPU barriers. Losing optional acceleration resources can switch the renderer to raster lighting.

Vulkan and DX12 sample four short rays for local sky occlusion and use a sun ray for contact shadows. Both trace a single reflection bounce on selected water, wet ground and metal surfaces. Only submitted geometry can appear in the ray hits. Both retain an environment fallback. See [DXR details](dx12.md#inline-ray-tracing).

### Device loss during play

On resize each renderer replaces size-dependent targets after synchronizing its outstanding work. Vulkan skips a frame when the swapchain is out of date. A resize alone does not trigger a device change.

After the first successful frame, a DXGI device removal or reset, Vulkan device or surface loss, or a reported OpenGL context loss can trigger recovery. The window and `Client` stay alive. The game rebuilds the HUD atlas and the current scene, including edited terrain, then redraws without advancing the simulation again. This preserves the match, camera, orders and network session. Rebuilding can cause a pause. The saved graphics settings stay unchanged.

The first retry uses the current renderer. If that fails, the game tries the same API with Lite and ray tracing off, skipping duplicate configurations. Automatic and saved preferences can continue to DX11 Lite and finally WARP. Safe stays on the DX11 and WARP path. A command-line switch for one API keeps recovery on that API. WARP gets one retry. A further loss within 120 successful frames uses the next available configuration. After 120 successful frames the retry budget resets around the working configuration. Exhausting it ends the session and logs the error.

Use `TitanCommand.exe --safe --smoke 8 --simulate-device-loss 3` to inject one loss after three successful frames. Check `TitanCommand.log` for `Graphics device lost`, a new scene upload and `Graphics recovered` after the replacement presents. The test exercises the recovery path without resetting the physical GPU. Use `--simulate-gpu-failure` for startup fallback instead.

## 4. Startup selection

The host reads the requested mode and, on ordinary interactive launches, the saved preference. It enumerates DXGI adapters before any optional graphics API call, skips software adapters for hardware selection and prefers a performance adapter, then the largest dedicated-memory value within that group. A forced DXGI index narrows the search. Vulkan matches the adapter LUID. Windows selects the WGL adapter. WARP and WGL reject explicit hardware indices.

The conservative heuristic covers absent adapter information, under 2048 MiB dedicated memory, Vega 3, 610M, generic Radeon integrated graphics and Intel integrated names. A name match can override a large reported memory reservation. The heuristic guides startup only.

```mermaid
flowchart TD
    Start[Read options and enumerate DXGI] --> Forced{Explicit single backend?}
    Forced -->|Yes| Exact[Try only that API]
    Forced -->|No| Previous{Auto after unfinished DX11 startup?}
    Previous -->|Yes| W[DX11 WARP]
    Previous -->|No| Light{Safe, Lite, weak GPU or interrupted advanced API?}
    Light -->|Yes| D[Hardware DX11]
    Light -->|No| V[Vulkan 1.3 with optional ray queries]
    V -->|Before-frame error| D
    D -->|Before-frame error| W
    V -->|First frame| Play[Clear startup marker and play]
    D -->|First frame| Play
    W -->|First frame| Play
    Exact -->|First frame| Play
    W -->|Error| Log[Report error and save log]
    Exact -->|Error| Log
```

This diagram covers command-line overrides and Automatic. A renderer saved from Settings is retried on the next launch. Saved Vulkan, DX12 and OpenGL can also recover through hardware DX11 and WARP on startup failure. The two DX11 preferences select Safe with the requested quality. Explicit command-line API switches isolate that API. The ray setting is independent of the renderer preference and persists even while a raster-only API is selected.

Universal delay-loads the three optional system DLLs. A missing runtime or a thrown startup error, including first-draw failure, can enter the next automatic attempt. Forced API switches deliberately isolate a backend for diagnosis. DX12 and OpenGL are opt-in. Safe starts directly with DX11 and retains the WARP fallback.

An interactive launch writes the current API to `%LOCALAPPDATA%\TitanCommand\graphics.pending`. A successful first frame or a handled exit clears it. An interrupted Vulkan, OpenGL or DX12 launch steers the next automatic attempt to DX11. An interrupted DX11 attempt steers Auto to WARP. Offscreen tests leave this marker alone. An unresponsive driver may require closing the process first.

## 5. Graphics modes

The limits below refer to the 3D scene. Modes with up to 4× MSAA run the full pipeline with linear light, bloom and sky visibility. The others use the reduced one. The HUD, pointer coordinates and output use the display resolution. A reduced pixel budget preserves the aspect ratio, so ultrawide output may exceed the reference width. The shadow column gives the square map's side in texels. MSAA depends on supported sample counts.

| Mode | Requirement | Rays | Scene at 3440 × 1440 | MSAA up to | Shadow | Water |
|---|---|---|---:|---:|---:|---|
| Vulkan 1.3 | Dynamic rendering, sampled D32, BGRA8 presentation | Optional ray queries | 3440 × 1440 | 4× | 3072 | Planar reflection, optional traced hits |
| OpenGL | WGL and desktop GL 4.3 core | Off | 3440 × 1440 | 4× | 3072 | Planar reflection |
| DX12 | D3D12, FL 11_0 | Optional DXR | 3440 × 1440 | 4× | 3072 | Sky, highlights and optional traced hits |
| DX11 | D3D11 FL 11_0, SM5, ≥4 GiB dedicated | Off | 3440 × 1440 | 4× | 3072 | Sky, crests and shore foam |
| DX11 on integrated hardware | Same API, lower dedicated memory | Off | 2226 × 932 | 1× | 1024 | Same water shaders |
| DX11 Lite or DX12 Lite | Respective hardware API | Off | 1669 × 699 | 1× | 1024 | Raster water |
| DX11 WARP | Windows software driver | Off | 1335 × 559 | 2× | 512 | Simplified filtering |

The reduced pipeline ends with a reconstruction pass and edge filtering. The [DX11 guide](dx11.md) explains the hardware and CPU filters. Integrated DX11 budgets 1920 × 1080 pixels, Direct3D Lite budgets 1440 × 810 and WARP budgets 1152 × 648. The command-line OpenGL Lite preset disables MSAA and keeps native scene dimensions. Direct3D shader bytecode and OpenGL sources ship in the EXE. The universal package stores Vulkan shaders in `assets/shaders` and the Ogg Vorbis decoder in `assets/lib`.

## 6. Source map

Paths are relative to the repository root. Several files were already part of the working tree when compatibility work started.

| File | Responsibility |
|---|---|
| [src/main.cpp](../src/main.cpp) | `arguments`, `wWinMain`, `run`, Win32 messages, fallback loop, fullscreen, frame timing and command-line tests. |
| [src/graphics.hpp](../src/graphics.hpp), [src/graphics.cpp](../src/graphics.cpp) | `compatibilityGpu`, `sequence`, `candidates`, device dispatch, first-frame tracking, flushed logs, shared PNG writer. |
| [src/recovery.hpp](../src/recovery.hpp) | Live renderer recreation, scene reloading, retry budget and simulated device loss. |
| [src/backend.hpp](../src/backend.hpp), [src/renderer.hpp](../src/renderer.hpp) | Device requests, backend factories, API and frame interfaces. |
| [src/renderer.cpp](../src/renderer.cpp) | `makeVulkan`, adapter matching, render passes, optional ray query feature checks and startup diagnostics. |
| [src/vulkan_rays.inc](../src/vulkan_rays.inc), [shaders/rays.glsl](../shaders/rays.glsl) | Vulkan acceleration structure builds, synchronization, scene queries and hit shading. |
| [src/dxr12.inl](../src/dxr12.inl), [shaders/dxr.hlsli](../shaders/dxr.hlsli) | D3D12 acceleration structures, buffer lifetimes and inline DXR queries. |
| [src/opengl.cpp](../src/opengl.cpp) | `makeGL`, context, GL entry points, shader compilation, drawable, readback and resize. |
| [src/d3d11.cpp](../src/d3d11.cpp), [src/d3d12.cpp](../src/d3d12.cpp) | `makeD3D11`, `makeD3D12`, native pipelines, uploads, resource budgets and presentation. |
| [src/dxshaders.hpp](../src/dxshaders.hpp), [cmake/dxshader.cmake](../cmake/dxshader.cmake), [cmake/glshader.cmake](../cmake/glshader.cmake) | Bytecode wrappers and shader generation rules. |
| [shaders/shade.glsl](../shaders/shade.glsl) and the other `.glsl` files | Materials, terrain, water, marks, fog, light, effects and screen passes of every backend. |
| [shaders/command.hlsl](../shaders/command.hlsl), [screen.hlsl](../shaders/screen.hlsl), [dialect.hlsli](../shaders/dialect.hlsli) | Direct3D entry points, aliases for the shared code, FXAA and upscaling. |
| [shaders/scene.vert](../shaders/scene.vert), [scene.frag](../shaders/scene.frag), [sprite.frag](../shaders/sprite.frag), [finish.frag](../shaders/finish.frag), [hud.frag](../shaders/hud.frag) | Entry points for Vulkan, GL and Metal. |
| [src/pointer.hpp](../src/pointer.hpp) | `PointerLock`, raw motion, clipping, focus cleanup, software cursors and edge panning. |
| [src/exhibition.cpp](../src/exhibition.cpp), [exhibition.hpp](../src/exhibition.hpp), [front.cpp](../src/front.cpp) | Reinforcement controller, separate menu battle, title and graphics preference. |
| [src/client.cpp](../src/client.cpp), [client.hpp](../src/client.hpp), [effects.cpp](../src/effects.cpp) | Frame composition, terrain-sensitive tracks, wear, smoke, sparks and menu state. |
| [src/profile.hpp](../src/profile.hpp), [profile.cpp](../src/profile.cpp), [i18n.cpp](../src/i18n.cpp) | Fullscreen defaults, persisted graphics preset, migration and seven languages. |
| [src/hud.cpp](../src/hud.cpp), [hud.hpp](../src/hud.hpp), [interface.cpp](../src/interface.cpp) | HUD atlas, diagnostic label, active adapter and scene dimensions. |
| [src/battle.hpp](../src/battle.hpp), [battle.cpp](../src/battle.cpp), [vision.cpp](../src/vision.cpp) | Damage threshold, eligibility per anti-air weapon, allied drill sectors and jammer priority. |
| [src/models.cpp](../src/models.cpp), [outpost.cpp](../src/outpost.cpp) | Antenna, moving dish, drill geometry and unit wear. |
| [assets/MakeIcon.ps1](../assets/MakeIcon.ps1), [titan.ico](../assets/titan.ico), [titan.rc](../assets/titan.rc) | Original robot face at multiple Windows icon sizes and version resources. |
| [CMakeLists.txt](../CMakeLists.txt), [build.bat](../build.bat), [launch](../launch), [tools/package.ps1](../tools/package.ps1) | Universal target, source-tree shortcuts, quick starts and release allowlist. |
| [tests/compatibility_tests.cpp](../tests/compatibility_tests.cpp), [menu_tests.cpp](../tests/menu_tests.cpp), [battle_tests.cpp](../tests/battle_tests.cpp), [vision_tests.cpp](../tests/vision_tests.cpp) | Adapter policy, cursor and edge rules, exhibition balance, settings, anti-air and sector regressions. |

## 7. Shader workflow

The Vulkan build runs `glslc --target-env=vulkan1.3 --target-spv=spv1.5 -O` for the vertex and fragment stages of the scene, reflection, effects and HUD, the shadow vertex shader and the four stages of the screen passes. A second compilation of `scene.frag` with `-DTC_RAYS=1` produces `scene.rt.frag.spv`. Both Windows editions ship all fourteen binaries under `assets/shaders`. CMake also expands GLSL includes for OpenGL, converts the bindings and version and adds the clip-depth conversion. The GL driver compiles those embedded 4.3 sources at context creation.

The Windows SDK's FXC compiles the entry points listed in [dxshader.cmake](../cmake/dxshader.cmake) with SM5 profiles, optimization, warnings as errors and stripped debug/reflection data. The scene and sprite pixel shaders are compiled twice, the second time with `TC_LITE` for the reduced pipeline. CMake converts the bytecode into C++ arrays in the build tree. DX11 and DX12 consume these same arrays without loading a compiler on the player's PC. If DXC is present, the build also embeds the DXR scene stages compiled for `vs_6_5` and `ps_6_5`. The DX12 backend can still build and run with raster lighting if DXC is absent.

Keep the layout of CPU constants, model transforms, packed colors, fog and mark buffers synchronized with [common.glsl](../shaders/common.glsl), which both shader languages include. After adding a shared file, append it to `shader_parts` in [glshader.cmake](../cmake/glshader.cmake) behind everything it uses. Check that the conversion still recognizes edited declarations. Run the GL program, since successful SPIR-V validation cannot verify runtime GL compilation.

## 8. Reproducible builds

Use x64 Windows, MSVC with C++20 and the Desktop development with C++ workload, Windows SDK including FXC and DXC for a complete DXR build, Visual Studio's CMake tools (CMake 3.25 or newer) and Ninja. The scripts use `vswhere` and `vcvars64`. Building from source also needs the Vulkan SDK, `VULKAN_SDK`, Vulkan headers, import library and `glslc`. The tested toolchain was Visual Studio Community 18, MSVC 195237032 and Vulkan SDK 1.4.350.0. The Release binary uses the static MSVC runtime.

Run from the checkout in PowerShell. One target includes all renderers.

```powershell
.\tests.bat
.\build\Release\bin\TitanCommand.exe --vulkan
.\build.bat Debug
.\build\Release\bin\TitanCommand.exe --safe
.\tools\package.ps1 -Output .\build\packages-0.15.0
```

`tests.bat` builds Release and runs the standard CPU checks. Use `build.bat Release` for a compile only. Release and Debug each have a `bin` folder under `build`. Choose a fresh directory for each packaging run. The full ZIP contains `TitanCommand.exe` and `assets/`. The latter contains maps, music, radio, effects, vehicle recordings, 14 SPIR-V modules and the Xiph.Org decoder with its license. Logs, captures and SDK tools stay out of the archive.

Use an x64 Visual Studio developer shell to check the Release imports and run the extended suite.

```bat
dumpbin /dependents build\Release\bin\TitanCommand.exe
dumpbin /dependents build\Release\bin\assets\lib\vorbisfile.dll
cmake -S . -B build\universal -G Ninja -DCMAKE_BUILD_TYPE=Release -DTC_GPU_TESTS=ON
cmake --build build\universal --parallel 8
for %s in (build\universal\bin\assets\shaders\*.spv) do "%VULKAN_SDK%\Bin\spirv-val.exe" --target-env vulkan1.3 "%s"
set VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
set VK_LAYER_VALIDATE_SYNC=1
ctest --test-dir build\universal --output-on-failure --timeout 180
```

Use double percent signs for the loop variable in a batch file. Run the extended suite on hardware with all APIs installed. A forced API test should fail if the required runtime is absent.

## 9. Player instructions

1. Download **TitanCommand-0.15.0-Universal-Win64.zip** for Windows x64. Integrated and dedicated GPUs use the same package.
2. Extract the complete folder into a writable location. Keep the entire `assets` folder beside `TitanCommand.exe`. Double-click the EXE. The game opens fullscreen by default.
3. Choose **Skirmish** or press **F2**, select a map and click **Deploy**. Press **Space** or issue a command to start. **F1** opens controls. **F3** displays the renderer and frame rate.
4. Choose **Settings → Graphics on restart** for Automatic, DX11, DX11 Lite, Vulkan, DX12, OpenGL or WARP. Choose **Ray tracing** independently. Both settings take effect after restart. To recover without opening Settings, open Command Prompt in the game folder and run `TitanCommand.exe --safe` or choose another option below.

| Arguments for TitanCommand.exe | Purpose |
|---|---|
| `--safe` | Bypass advanced APIs, keep the software fallback. |
| `--safe --lite` | Reduce scene and shadow resolution. |
| `--dx11` | Require hardware DX11. |
| `--warp` | Force Windows software rendering. |
| `--windowed` | Start in a window. |
| `--vulkan`, `--dx12`, `--opengl` | Isolate one API. |

`--adapter 1` selects DXGI index 1. Check the log for the actual indices on this PC. `--auto` overrides the saved API with Automatic. `--rt off` disables hardware rays. `--rt on` requests them on supported Vulkan and DX12 devices. Lite always disables them. F3 and the first-frame log report the active mode.

## 10. Diagnostics

Copy **TitanCommand.log before relaunching**. Each run truncates the previous log beside the EXE, falling back to `%LOCALAPPDATA%\TitanCommand` when needed. The first line has UTC time, Windows build, compiler and renderer list. Each line is flushed with elapsed milliseconds. Send the header, DXGI list, requested and active modes, last completed upload or creation step, any fallback, HRESULT, VkResult, shader or Win32 messages and whether a first frame appeared. A fatal exception also attempts to write `TitanCommand-error.log` beside the program.

Check the first-frame label even when the log contains an RT request. Selected lines from the 0.11.0 Jungle Ruins comparison runs follow.

```text
[3563 ms] Vulkan RT: checking ray query, acceleration structures and buffer addresses
[7281 ms] Vulkan RT: inline ray query pipeline ready
[11641 ms] Vulkan RT: 259 BLAS, 597 instances, 12 MiB scratch
[12672 ms] Ray tracing active
[12672 ms] First frame captured: Vulkan 1.3 RT | NVIDIA GeForce RTX 4060 Laptop GPU | 3440x1440

[4468 ms] DX12: DXR Tier 1.1 inline ray queries supported on NVIDIA GeForce RTX 4060 Laptop GPU
[7234 ms] DX12: RT ON (requested=true), scene samples 4
[11750 ms] DX12: DXR scene: 597 instances, 259 cached BLAS (259 new), 40.0 MiB in mesh cache
[12937 ms] First frame captured: DX12 RT | NVIDIA GeForce RTX 4060 Laptop GPU | 3440x1440

[0 ms] Requested: Auto adapter=1 lite=false RT=true
[32 ms] Conservative selection: integrated/unknown adapter, low memory or Lite request
[32 ms] Starting DX11 adapter=1 hardware request
[8032 ms] DX11: window 3440x1440 | scene 2226x932 | samples 1 | edge-aware upscale + FXAA | native HUD
[8938 ms] First frame captured: DX11 AMD Radeon(TM) 610M 2226x932
```

A separate copy with the optional ray shader omitted exercised the recovery path. The same Vulkan adapter presented the frame.

```text
[4812 ms] Vulkan initialization with RT requested failed: Missing shader: scene.rt.frag.spv. Retrying without RT
[7656 ms] First frame presented: Vulkan 1.3 raster | NVIDIA GeForce RTX 4060 Laptop GPU | 1600x900
[7844 ms] Clean exit
```

## 11. Historical results for 0.11.0 on 27 December 2026

### Physical GPUs and software benchmark

The test laptop reported Windows build 26300, an NVIDIA GeForce RTX 4060 Laptop GPU with 7956 MiB dedicated memory (driver 32.0.16.1664) and an AMD Radeon 610M with 483 MiB dedicated memory (32.0.11002.41). Windows selected the NVIDIA adapter for OpenGL. The table shows a single short run per configuration. Five warm-up frames precede the timing interval. Window visibility, driver scheduling, scene content, heat and power management affect these figures. They do not predict frame rates in a long match.

The following runs used the executable extracted from the universal ZIP. Add one of the flags in the first column to this command.

```powershell
.\TitanCommand.exe --arena pier --demo --ticks 600 --vehicles --width 3440 --height 1440 --benchmark 90
```

| RTX 4060 Laptop, native scene | FPS | ms/frame | Peak process working set (MiB) |
|---|---:|---:|---:|
| `--vulkan --rt on` | 77.47 | 12.91 | 639.0 |
| `--vulkan --rt off` | 158.57 | 6.31 | 561.2 |
| `--dx12 --rt on` | 117.46 | 8.51 | 412.2 |
| `--dx12 --rt off` | 119.91 | 8.34 | 417.0 |
| `--dx11` | 189.54 | 5.28 | 367.2 |
| `--opengl` | 92.92 | 10.76 | 733.4 |

In a separate [DX11 test](dx11.md) at the same output dimensions with the standard sidebar, the Radeon 610M averaged 28.73 FPS on DX11 and 44.10 FPS on Lite. WARP averaged 4.13 FPS over 30 measured frames. The software renderer keeps a visible scene and functional controls for diagnosis. Its frame rate at this output size is too low for normal play.

### Visual comparison in 0.11.0

The [README comparison](../README.md#compare-the-renderers) uses the same fixed camera and simulation tick on every backend. Add a renderer switch to each of the following commands. Use the first command for the coastal base and the second for the Workshop.

```powershell
.\TitanCommand.exe --arena jungle --teams 11112222 --demo --ticks 5750 --naval --width 3440 --height 1440 --capture Coast.png
.\TitanCommand.exe --workshop --width 3440 --height 1440 --capture Workshop.png
```

The 0.11.0 gallery has 11 pairs plus seven additional interface and map images. Verification checked all 29 PNG headers, the corresponding first-frame logs and the active RT status. The native output includes the entire sidebar. The Workshop uses its regular design view.

### Checks and fault isolation in 0.11.0

* Release passed 15/15 CPU tests in 120.10 seconds. With Vulkan validation and synchronization checks enabled, extended Release passed 40/40 in 272.15 seconds. The latter includes the CPU suites. All eight SPIR-V files passed validation. See [verification](verification.md) for gameplay and graphics coverage.
* The universal ZIP contained 20 files, including one executable and eight SPIR-V binaries. The release was extracted to a fresh folder with spaces and Cyrillic characters. Every file matched the staging hash. Automatic presented Vulkan RT on the 4060 and hardware DX11 with the Radeon selected. Simulating a Safe hardware failure reached WARP.
* Tests exercised RT on and off, a missing optional Vulkan shader, direct renderer selection, API recovery, menu persistence, the 150% mouse default and 314 keys in seven languages. See the [DX12 tests](dx12.md) for optional DXC and DXR cases.

## 12. Limitations and untested cases

* No physical Vega 3, Windows 10 machine, Intel integrated driver, AMD OpenGL selection or clean Windows installation without any Vulkan runtime was available. The dependency table, forced Safe run and missing-shader test provide separate evidence.
* Alt+Tab, real mouse clipping on multiple monitors, absolute pointing hardware, driver hangs, mid-match removal, memory exhaustion and long thermal throttling need manual testing. A previous-start marker helps on the next launch. It cannot make a stuck driver return.
* D3D11 Lite lowers pixel costs. It still draws the same geometry, and the game can exceed the old Astra memory figure on large maps. Software WARP is a diagnostic fallback. High DPI and very wide displays still allocate full-size output buffers.
* Ray queries require a supported GPU and driver. Both GPUs in this test system expose hardware rays. The missing-shader and software checks do not replace testing an older physical Vulkan or DX12 card without these features. Direct3D raster modes omit the extra planar reflection pass. NVIDIA and AMD devices can use different sample counts and filtering.

## 13. Maintenance checklist

1. Keep simulation and camera changes in shared code. Test navigation, AI, fog and shooting without a GPU before investigating visual differences.
2. Mirror new materials, terrain records, hit effects and HUD primitives in GLSL and HLSL. Verify matrix order, reversed depth, normal packing, team tints and vertex layout. Restore the DX11 UV stream if world materials begin using authored UVs.
3. Put new costly passes behind backend capabilities. Keep small scene bounds and a native HUD in Lite. Monitor upload and peak memory on UMA. Recheck all seventeen full-size arenas and an eight-player battle.
4. Build and validate the universal executable from a clean tree after changing graphics. Check GL compilation on a real driver, Vulkan validation, DX12 debug output, forced hardware, WARP and pre-frame failure recovery. Compare the same camera and tick.
5. Keep Vulkan, DX12 and OpenGL delay-loaded. Inspect imports with `dumpbin /dependents` and confirm DX11 starts before any Vulkan calls on integrated hardware. Test the single extracted ZIP from a different working directory. Recheck the archive allowlist when adding assets.
