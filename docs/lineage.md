# Where Titan Command comes from

## Code and assets from Titan Rivals

Titan Command builds a local snapshot of **Titan Rivals** as the `titan` library. The source tree is self-contained. Building the game requires no checkout of a sibling project.

- The [mech code](../titan/mech/) builds the armor, legs, tracks, weapons and articulated rig, and animates each chassis. [Module definitions](../titan/modules.hpp) describe the mounts. The RTS keeps four preset loadouts and adds a [Workshop](../src/models.cpp) with independent hull, drive and weapon choices. Wheeled and hover chassis share the articulated gun mounts with the walkers.
- [Arena builders](../titan/arena/) and [sector plans](../titan/arena/sector.hpp) supply Pier 07, Red Canyon, Polar Station, Jungle Ruins, Wind Cape, Sahara and [six additional landscapes](../titan/arena/biomes.inc) from Industrial Wasteland to Archipelago. The map selector samples each landscape's playable terrain. The playable scenery is generated in C++. Titan Command distributes 144 obstacles, 24 mineral fields, five drills and two to eight starting bases across each 1,200 m square. Each map has a connected waterway. [Coast definitions](../titan/water.hpp) and the [water mesh](../titan/arena/water.inc) are local additions.
- [Core](../titan/core/) supplies the math and random number utilities. [World](../titan/world/) supplies mesh construction, material definitions and the geometry shared by world and shadow rendering.

The local [terrain code](../titan/arena/terrain.hpp) grades the ground beneath the starting bases and their deployment areas and tapers the hills into the water. The [Gunboat](../src/gunboat.hpp) uses a separate hull, stabilized turret and recoiling barrels. Both the renderer and the battle simulation use these transforms to place the muzzle as the vessel rolls.

The [stereo mixer](../src/mixer.hpp) retains the filtered noise and chassis resonance of Titan Rivals weapons. Titan Command limits simultaneous volleys and gives command, capture and match result cues priority when all 24 voices are busy. [Audio output](../src/audio.cpp) uses shared-mode WASAPI. The Windows audio engine converts the 48 kHz stereo mix to the active device format. If the device disappears, the worker discards stale sounds and can open the default output again on a new cue after a one-second delay.

## Design references

The following projects served as references. Their code and assets were not imported directly.

- **Makarov Physics 2** separates the Boids model from its display. Titan Command likewise runs movement and crowd separation in a testable simulation.
- **Rotor Rivals** generates motor and gate sounds independently of frame rate. The RTS uses a dedicated audio thread for short battle and interface cues.
- **Mayhem Rivals** uses signal lights and painted steel to mark structures at Spillway. Team lamps and contrasting panels identify the bases and drill sites.
- **Octane Rivals** builds harbor machinery from repeated geometric parts. The [outpost models](../src/outpost.cpp) use the same modeling approach for fans, pipes and service pods.
- **Skyborne Rivals** lets a wingman retain an assigned target. A focus order here gives selected units a target to pursue.
- **Stahlhölle** uses industrial landmarks to orient players in generated levels. Here the numbered headquarters and drill towers provide landmarks from above.

## New RTS systems

[Battle](../src/battle.cpp) advances at 60 Hz. It handles formation routes, combat, mining, construction, independent production queues and control of the five drills. The Win32 client adds a fixed-height isometric view with mild perspective, terrain picking, a localized sidebar and persistent blueprints. Its Vulkan 1.3 renderer uses dynamic rendering, shadow maps and 4× MSAA where supported.
