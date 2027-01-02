# Weather and ground conditions

[Player guide](field-guide.md) · [Battlefield effects](effects.md) · [Rendering](engineering.md)

## Reading the weather

Wind gets louder during gusts. Near a shore, the surf rises with it. The rain layer adds small splashes over a continuous wash. The **Ambience** volume controls all three.

Choose the forecast before starting a skirmish. **Dynamic weather** follows the local climate and is the default. **Clear skies** keeps precipitation off and the ground dry. **Rain** starts on wet ground and **Snow** starts with a settled layer. These two forecasts vary in strength without switching to another kind of weather. All four settings work on every map, including the two compact battlefields. The host chooses one forecast for everyone in a network battle. Click the forecast next to **Daylight** in **F2** to change it. From the command line, use `--weather dynamic`, `--weather clear`, `--weather rain` or `--weather snow`. Combine any of these with `--night`.

Wind carries patches of shade and sunlight across the map. Watch for airborne leaves and scraps, drifting smoke and dust. As the cloud cover thickens, the light cools and shadows soften. Three layers drift at slightly different speeds. Their combined thickness determines how much sunlight reaches the ground, roofs and water. As a front breaks up, shafts of sunlight can appear in low banks of mist. They fade at night and as the air dries. The lightweight Direct3D path skips the shafts.

On Concrete Jungle, watch the streets two minutes into a Dynamic match. The centre of a road dries first. Water lingers in wheel tracks, gutters and low patches around repairs. Dark patches brighten and reflections fade as the water recedes. These local differences have no effect on traction.

Rain can bring branching ground strikes and diffuse flashes within the clouds. Their light falls on terrain, water, roofs and vehicles. Lightning is cosmetic and deals no damage. Dry gusts can raise short-lived sand columns in Red Canyon, the desert and Giza. Trees shed leaves from their crowns and cherry trees release petals.

Wind turbines turn with the breeze on Wind Cape, Breadbasket and Archipelago. The rotors, dust and electrical discharges follow match time and freeze when paused. Balanced graphics use fewer precipitation particles and fewer segments per lightning channel.

| Sector in Dynamic mode | First front | After the front |
|---|---|---|
| Wind Cape | Snow builds up on the ground and rooftops. Road markings stay faintly visible. | Sunlight returns, the snow melts and mud spreads across soft ground. Puddles shrink as the surface dries. |
| Polar Station | New snow deepens the existing cover. | A thaw exposes wet roads and patches of ground. Some snow remains between storms. |
| Pier 07 and Jungle Ruins | Rain darkens the ground and raises small ripples in puddles. | Roads glisten for a while after the rain stops. Saturated soil gradually drains. |
| Red Canyon and Knife Pass | The rain is lighter. | The ground dries earlier than in Jungle Ruins. |
| Fern Basin | Rain falls through low tropical mist. | Wet soil drains on the Jungle Ruins schedule. |
| Sahara | Gusts lift dust off the dunes. | The dry weather continues. |
| Industrial Wasteland | Broad cloud banks bring early rain across the factory yards. | The pavement dries under a partly cloudy sky. |
| Autumn Frontier | Gusts carry ochre and rust-colored leaves through low mist. | A second shower briefly slows drainage. |
| Flooded District | Rain starts early in the canals. | A second band of rain keeps the banks muddy longer. |
| Concrete Jungle | A heavy shower hits the streets. | The urban surface drains relatively quickly. |
| Breadbasket | Dry gusts lift dust and chaff before a late shower. | The fields dry quickly and stay clear longer. |
| Archipelago | Coastal spray accompanies a short squall. | A second squall arrives as the first puddles drain. |
| Blossom Pass | A spring shower crosses the temple lake. | Petals drift over the roads as the hillside dries. |
| Giza Plateau | Dry wind lifts sand from the dunes. | The river valley stays dry in dynamic weather. |
| Timberland | Rain wets the tracks by the sawmills. | A second shower slows drainage. |
| Icebreaker | Snow sweeps across the sound. | The snow thins during the thaw. |
| Pripyat | Showers sweep past the canal. | A second band passes over the apartments. |

Use roads to move wheeled vehicles through a wet district. Rain and meltwater turn patches of soil to mud, where wheels lose more speed than tracks. Paved roads retain their normal traction even when covered in puddles. Water routes and shorelines stay in place. Select one ground unit and hover over its portrait in the bottom strip to check the surface and speed multiplier.

Snow records individual boots and walker feet, wheel marks and parallel tread impressions. A fresh print in deep snow lasts up to 24 seconds. Thawing shortens that interval toward the usual nine seconds. A new snowfall cannot bring back an expired track. Fog of war hides tracks and airborne debris outside friendly vision.

## Wind across the landscape

Watch the line of trees along a ridge. Gusts reach neighbouring crowns in sequence. Tall branches lean farther than the lower ones, and snow-laden spruce trees move less. The same wind bends reeds and grass. In Pripyat it rocks the yellow baskets as the abandoned fairground wheel slowly turns.

In Blossom Pass the upper branches shed petals that spin and drift downwind. On Autumn Frontier the wind carries copper and ochre leaves. In the factory yards it lifts scraps of paper and, when the ground is dry, low clouds of dust. Chaff rises over Breadbasket, sand skims the ground at Giza, and loose snow stays low over Icebreaker.

## Timing and verification

The [weather clock](../src/weather.cpp) uses the same 60 simulation ticks per second as movement. Pausing freezes it, and replaying the same map and forecast at a given tick reproduces the conditions. Dynamic mode preserves starting traction through the first minute. In the colder sectors, snowfall starts around 38 seconds, reaches full strength by 61 seconds and ends at 100 seconds. Thaw starts at 102 seconds. The surface dries by 226 seconds. In sectors with a second shower, rain returns between 158 and 199 seconds. Fronts repeat every 241–307 seconds depending on the map. Wind continues to vary across cycles.

After a Release build, run these PowerShell commands from the repository root to compare three stages on Wind Cape at the gameplay camera height.

```powershell
.\run.bat --arena wind --demo --ticks 4920 --clean --width 1440 --height 810 --capture SnowWind.png
.\run.bat --arena wind --demo --ticks 9120 --clean --width 1440 --height 810 --capture ThawWind.png
.\run.bat --arena wind --demo --ticks 14040 --clean --width 1440 --height 810 --capture DryWind.png
```

The [weather test](../tests/weather_tests.cpp) samples ten minutes per sector and checks all four forecasts, wind displacement, surface changes, footprints, tread marks, falling petals, pause behavior and visibility. The [particle pass](../src/weather_fx.cpp) reconstructs visible parcels from their positions in moving air. The full preset samples up to 2,130 snowflakes or raindrops, 240 impact rings, 48 mist or dust parcels and 160 airborne scraps, leaves and petals. Balanced limits precipitation to 780 particles and tree leaves to 24. Up to four dust columns can form in the full preset and two in Balanced. Up to 88 petals originate directly on cherry branches and count towards the airborne debris limit. A weather light shares the existing lamp budget with combat effects. A roof hides particles behind it. No particle history carries over to the next frame. Footprints share the [ground contact budget](effects.md#storage-and-lifetime).
