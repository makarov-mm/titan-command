# Battlefield effects

[Player guide](field-guide.md) · [Weather](weather.md) · [Verification](verification.md) · [Rendering](engineering.md)

## Reading the battlefield

A Crucible shell trails hot droplets on its simulated arc. On land the impact spreads into a 12 m patch with glowing seams, crust, airborne droplets and smoke drifting with the wind. Its light fades as the field cools. Water receives only the initial blast.

A Tempest discharge forks between the electrodes and the point of contact. The flash lasts 0.32 seconds. Smaller arcs wrap around the target until movement resumes. The simulation tick drives both the flicker and the remaining duration. A stunned aircraft has no arcs to the ground. A hidden shooter is clipped from the visible part of the discharge.

A Resonator charges for 0.14 seconds. Three expanding rings travel down the firing axis with a moving light on the leading crest. The leading edge alone applies damage at 130 m/s. The two echoes make direction and speed visible. Dust spreads outward on dry ground and spray appears on water. A brief flash and sparks mark each successful impact. Cyan numbers show effective HP lost, including the reduction for overkill. The pulse fades from enemy view outside sight.

A moving crawler leaves two broken ruts. A walker marks the point where each shoe lands, including the rear legs of the Strider. Infantry leave alternating boot prints. The [contact sampler](../src/client.cpp) records these positions six simulation ticks apart. The [particle renderer](../src/effects.cpp) uses the newest contacts as emission sites. Dust lifts away in the wind for up to 1.7 seconds. It thins on pavement and damp ground, takes on the local soil color and becomes pale powder in snow. No dust appears on water.

The Line tank, Minelayer and Crawler draw the tracks separately from the sprung hull. Recoil and suspension move the hull and its attachments while the tracks follow the ground. The terrain samples include height changes made in the map editor. The graphics test samples its own contacts from scratch on each pass, independent of how long the main menu has been open.

Human soldiers fall onto their packs. A dark bloodstain appears on impact and spreads over the first 0.55 seconds. Passing a tracked vehicle over the body stains the nearer tread. The stain on the tread diminishes over about ten metres of travel. Engineers consumed by successful building work leave no casualty.

When a machine breaks up, its pieces follow ballistic paths, bounce and settle on the local terrain. The original loadout determines the visible parts. Each infantry bot leaves a torso, weapon and four leg segments near a small scorch mark. The orientation of each part determines its resting height. Bots leave no blood. Wreckage is cosmetic and never blocks a route or offers cover.

A damaging laser volley casts up to four local lights along the visible path. The targeting indicator has no lights. Rocket trails expand and drift with the wind. Rising smoke curls over the fireball as fragments disperse. Scorch marks follow the moving parts of damaged vehicles and fade as repairs restore health. Heavy building sections lose support in stages before settling on the local terrain.

Wake slopes and impact rings disturb water normals and reflections in both raster and ray lighting. A storm can produce a brief local lightning discharge over visible terrain. Balanced keeps up to 16 drifting fog or dust banks alongside the smaller track dust budget.

Impact rings use shoreline distance and height above the water plane. Hits on a vessel can disturb the surface. Airbursts at least 12 metres above it leave no ring. A guided missile creates its impact only on arrival, even if its target moves during flight.

Explosions, fires, muzzle flashes and welding light up nearby walls, hulls and ground. A blast starts with a flash of a few frames, throws sparks and fragments and turns into a smoke column that drifts with the wind. Cannon and rocket hits raise a cloud of dirt. Wrecks keep burning for a few seconds. Smoke and fire disappear behind buildings in front of them.

Shells, rockets, cannon strikes and wrecks leave persistent craters. A crater has a broken rim, a shaded bowl and its own surface normal. Pavement damage and old foundations are drawn in world coordinates through the terrain material. The terrain mesh, pathfinding surface and aiming rules stay unchanged. A collapsed city block uses the last observed damage stage. Ordinary scars and tracks are drawn within current vision.

## Moving scenery

[Gusts](weather.md#wind-across-the-landscape) carry airborne litter through patches of light and shade. Trees, grass and the fairground wheel use the simulation clock, so they stop when a battle pauses. The [vegetation and fairground renderer](engineering.md#animated-vegetation-and-fairground) animates the existing scenery without changing cover, visibility or passable ground.

## Storage and lifetime

| Data | Limit | Reclamation |
|---|---:|---|
| Ground contacts | 4,096 per battle or title scene | Oldest first after 9 seconds on bare ground, up to 24 seconds in snow, or on overflow |
| Contact origins | One per tracked actor | Expire after one second without an update, including skipped menu ticks |
| Dust | 900 quads at full detail or 96 in Balanced | Reconstructed from contacts on every frame |
| All effect sprites | 12,000 quads per frame | Reconstructed from the simulation state on every frame |
| Point lights | 16 per frame, six in the reduced pipeline | The strongest sources in view |
| Resting poses | 128 per battle | Oldest first on overflow. Mechanical and structural debris fades out by 5.4 seconds. Human bodies and blood pools fade out by 6.2 seconds |
| Craters and building foundations | 1,536 per battle | Merge nearby hits and replace old entries on overflow. Reset on a new match |
| City foundations | One per collapsed site | Derived from the existing city state |

The [aftermath simulation](../src/aftermath.cpp) hands the final pose from a short effect to a separate bounded collection without replaying damage or sound. The hit and the resting pose share one age. [Model drawing](../src/models.cpp) reuses the original indexed meshes and fades coverage over the final 1.55 seconds. Faded pieces stop casting shadows halfway through that transition. Active projectiles still follow their full lifetimes, regardless of the budget for resting poses.

The terrain materials of every backend read the same tiled [mark records](../shaders/marks.glsl). All sprites share a per-frame instance stream. No individual effect owns a texture, mesh or graphics device resource. Shared buffers can retain the high-water allocation after a busy frame.

All renderers upload one 64-byte record per quad, down from six 32-byte vertices on Windows. The [vertex shader](../shaders/particle.glsl) expands each record into a four-vertex triangle strip in blending order. It evaluates spark arcs and drifting exhaust using simulation time. Near a screen edge the CPU checks the current puff or streak and sends the visible part as a billboard or ribbon. An off-screen emitter cannot reserve the last slot for a future position. The CPU projection path remains available to headless tests.

## Repeat the checks

The [effects suite](../tests/effects_tests.cpp) runs as part of `tests.bat`. It checks the Harvester cursor, human blood pools, robot debris, tread transfer, stain depletion, structure footprints, expiry and match reset. The [model suite](../tests/model_tests.cpp) checks the six parts of each bot when they separate, settle and fade. The stress cases submit 20,480 impact events, 51,200 wrecks and 150 saturated dust frames. They check the caps and confirm that storage stops growing after warm-up.

For an additional offscreen Vulkan run, use PowerShell in the checkout after a Release build. The optional last argument writes the final frame.

```powershell
.\build\Release\effects_tests.exe --render .\build\Release\bin .\build\Release\effects.png
```

On macOS, build with `./build.sh Release` and run the same replay on Metal. To enable Metal API validation, prefix the command with `MTL_DEBUG_LAYER=1`.

```sh
./build/macOS/Release/effects_tests --render build/macOS/Release/bin build/macOS/Release/effects.png
```

Both commands replay the same 90-second title battle twice with one graphics device, sampling every 15 seconds. The client advances six simulation ticks per rendered frame. Both runs report mark and sprite capacities in records. macOS reports the process footprint in MiB on unified memory. Windows reports private process commit and DXGI local usage in MiB. A GPU counter of −1 means the driver did not expose a reading. The offscreen camera uses the gameplay height at 1280 × 720. The frame count measures coverage rather than throughput.

### Development run, 0.12.0

In this version the effects still shared the overlay buffer with the HUD.

A Release run on the NVIDIA GeForce RTX 4060 Laptop GPU with Vulkan 1.3 RT drew 1,800 offscreen frames. DXGI reported 348.4 MiB at all 12 sampling points. The overlay grew once during the first engagement. The second engagement reused the existing storage and showed no continued growth in any sampled counter.

| Pass | Time | Private commit (MiB) | Ground capacity | Overlay capacity | Track origins | Scars | Resting poses |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1 | 15 s | 689.9 | 17,058 | 39,226 | 47 | 27 | 9 |
| 1 | 45 s | 605.5 | 17,058 | 58,839 | 47 | 61 | 7 |
| 1 | 90 s | 607.5 | 17,058 | 58,839 | 46 | 90 | 4 |
| 2 | 15 s | 606.1 | 17,058 | 58,839 | 47 | 27 | 9 |
| 2 | 45 s | 606.1 | 17,058 | 58,839 | 47 | 61 | 7 |
| 2 | 90 s | 606.1 | 17,058 | 58,839 | 46 | 90 | 4 |

### Release run with Vulkan validation

A second run used the packaged build's Release libraries with the Vulkan validation layer and synchronization checks enabled. Across 1,800 frames, the 12 samples again reported 348.4 MiB of local GPU memory. The second pass ranged from 650.1 to 650.2 MiB of private process commit. The mark and overlay capacities stayed at 17,058 and 58,839 records throughout that pass. No Vulkan validation messages appeared in the test output.

The sampling covers this scene, device and driver. Very long matches, different graphics drivers and larger simultaneous armies can have different high-water allocations.
