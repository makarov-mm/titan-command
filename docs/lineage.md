# Where Titan Command comes from

## Code and assets from Titan Rivals

Titan Command builds a local snapshot of **Titan Rivals** as the `titan` library. The source tree is self-contained. Building the game requires no checkout of a sibling project.

- The [mech code](../titan/mech/) builds the armor, legs, tracks, weapons and articulated rig, and animates each chassis. [Module definitions](../titan/modules.hpp) describe the mounts. The RTS keeps four preset loadouts and adds a [Workshop](../src/models.cpp) with independent hull, drive and weapon choices. Wheeled and hover chassis share the articulated gun mounts with the walkers.
- [Arena builders](../titan/arena/) and [cover layouts](../titan/layout.hpp) supply Pier 07, Red Canyon, Polar Station, Jungle Ruins, Wind Cape and Sahara. The [arena preview sheet](../assets/arenas.bmp) comes from the same project. The playable scenery is generated in C++. Titan Command repositions cover, mineral fields and drills to accommodate a connected waterway in every sector. [Coast definitions](../titan/water.hpp) and the [water mesh](../titan/arena/water.inc) are local additions.
- [Core](../titan/core/) supplies the math and random number utilities. [World](../titan/world/) supplies mesh construction, material definitions and shared world and daylight types.

The local [terrain code](../titan/arena/terrain.hpp) grades the ground beneath the starting bases and their deployment areas and tapers the hills into the water. [Audio](../src/audio.cpp) adapts the WinMM buffer lifecycle and the combination of filtered noise and chassis resonance used for Titan Rivals weapons. It adds stereo command feedback and limits repeated shots from simultaneous volleys.

## Design references

The following projects served as references. Their code and assets were not imported directly.

- **Makarov Physics 2** separates the Boids model from its display. Titan Command likewise runs movement and crowd separation in a testable simulation.
- **Rotor Rivals** generates motor and gate sounds independently of frame rate. The RTS uses a dedicated audio thread for short battle and interface cues.
- **Mayhem Rivals** uses signal lights and painted steel to mark structures at Spillway. Team lamps and contrasting panels identify the bases and drill sites.
- **Octane Rivals** builds harbor machinery from repeated geometric parts. The [outpost models](../src/outpost.cpp) use the same modeling approach for fans, pipes and service pods.
- **Skyborne Rivals** lets a wingman retain an assigned target. A focus order here gives selected units a target to pursue.
- **Stahlhölle** uses industrial landmarks to orient players in generated levels. Here the numbered headquarters and drill towers provide landmarks from above.

## New RTS systems

[Battle](../src/battle.cpp) advances at 60 Hz. It handles formation routes, combat, mining, construction, independent production queues and control of the three drills. The Win32 client adds an isometric camera, terrain picking, a localized sidebar and persistent blueprints. Its Vulkan 1.3 renderer uses dynamic rendering, shadow maps and 4× MSAA where supported.
