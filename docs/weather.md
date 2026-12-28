# Weather and ground conditions

[Player guide](field-guide.md) · [Battlefield effects](effects.md) · [Rendering](engineering.md)

## Reading the weather

Wind carries patches of shade and sunlight across the map. Watch for airborne leaves and scraps, drifting smoke and dust. As the cloud cover thickens, the light cools and shadows soften. A gap in the clouds can light up one district while the next block stays in shade.

| Sector | First front | After the front |
|---|---|---|
| Wind Cape | Snow builds up on the ground and rooftops. Road markings stay faintly visible. | Sunlight returns, the snow melts and mud spreads across soft ground. Puddles shrink as the surface dries. |
| Polar Station | New snow deepens the existing cover. | A thaw exposes wet roads and patches of ground. Some snow remains between storms. |
| Pier 07 and Jungle Ruins | Rain darkens the ground and raises small ripples in puddles. | Roads glisten for a while after the rain stops. Saturated soil gradually drains. |
| Red Canyon | The rain is lighter. | The ground dries earlier than in Jungle Ruins. |
| Sahara | Gusts blow through alternating cloud and sun. | The dry weather continues. |

Use roads to move wheeled vehicles through a wet district. Rain and meltwater turn patches of soil to mud, where wheels lose more speed than tracks. Paved roads retain their normal traction even when covered in puddles. Water routes and shorelines stay in place. Select one ground unit and hover over its portrait in the bottom strip to check the surface and speed multiplier.

Snow records individual boots and walker feet, wheel marks and parallel tread impressions. A fresh print in deep snow lasts up to 24 seconds. Thawing shortens that interval toward the usual nine seconds. A new snowfall cannot bring back an expired track. Fog of war hides tracks and airborne debris outside friendly vision.

## Timing and verification

The [weather clock](../src/weather.cpp) uses the same 60 simulation ticks per second as movement. All players experience the same front. Pausing freezes it, and replaying the same map at a given tick reproduces the conditions. The first minute keeps the starting traction. In the colder sectors, snowfall starts around 38 seconds, reaches full strength by 61 seconds and ends at 100 seconds. Thaw starts at 102 seconds. The surface dries by 226 seconds. Fronts repeat every 251–287 seconds depending on the map. Wind continues to vary across cycles.

After a Release build, run these PowerShell commands from the repository root to compare three stages on Wind Cape at the gameplay camera height.

```powershell
.\run.bat --arena wind --demo --ticks 4920 --clean --width 1440 --height 810 --capture SnowWind.png
.\run.bat --arena wind --demo --ticks 9120 --clean --width 1440 --height 810 --capture ThawWind.png
.\run.bat --arena wind --demo --ticks 14040 --clean --width 1440 --height 810 --capture DryWind.png
```

The [weather test](../tests/weather_tests.cpp) samples ten minutes per sector and checks front transitions, wind displacement, surface changes, footprints, tread marks, pause behavior and visibility. The [particle pass](../src/weather_fx.cpp) reconstructs visible parcels from their positions in the moving air. Each frame draws at most 2,800 snowflakes or raindrops and 80 scraps, using at most 17,760 sprite vertices. They are tested against the scene, so rain falls behind a roof. No particle history carries over to the next frame. Footprints share the [ground contact budget](effects.md#storage-and-lifetime).
