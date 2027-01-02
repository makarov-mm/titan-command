# Field recordings and effect replacements

The game loads one-shot sounds from `assets/effects` beside the executable or `Contents/Resources/assets/effects` inside a Mac app. Stage overrides before signing a Mac app. Both editions include the [Ogg Vorbis decoder](engineering.md#ogg-vorbis-decoder). Restart the game to hear changes. The shipped combat clips contain edited field recordings. All other cues can use the same override mechanism.

## Crucible and Tempest

The Crucible uses the heavy gun report on launch and **Slag** on land impact. A low rumble and short pops follow the initial burst. **Discharge** pairs the Tempest spark with a rapidly decaying electrical buzz. Both use the battle volume and positional mixer.

## Resonator

The mixer synthesizes a rising exciter, a low impulse and three damped beats. The effect represents audible vibration in the mount and hull. It follows the weapon effects volume and shares the normal spatial pan, distance attenuation and wall return.

## Replace an effect

Export one channel at 24,000 Hz as signed 16-bit PCM WAV or Ogg Vorbis. Use a duration from 0.01 to 8 seconds. Keep the case of the cue name. For example, add `assets/effects/Gun.wav` for the light gun. A valid WAV takes precedence over the same Ogg file. Removing the WAV restores the supplied recording. Missing or invalid files fall back to the original procedural voice and any available machinery layers.

| Bus | File stems |
|---|---|
| Weapons and impacts | Gun, Laser, Shell, Flame, Explosion, Rocket, Heavy, Collapse, Flyby, Sonic, Discharge, Slag |
| Vehicles and work | Engine, Treads, Hydraulic, Suspension, Weld, Rotor, Ore |
| Environment | Surf, Wind, Hangar, Rain |
| Interface and reports | Select, Order, Invalid, Queue, Ready, Captured, Victory, Defeat, Debit, Warning, Deploy |

Flyby follows the visible part of a nearby projectile's flight. Its trigger uses the same flight time as the rendered shot. A cannon round travels for 56% of the effect, a direct rocket for 66% and a guided missile or ballistic shell for the full duration. The sweep starts at 24% of that flight and skips paths shorter than 120 ms. Its 340 ms pitch sweep moves between two camera-relative stereo positions. Flybys contribute to the existing music intensity meter. Explosion, Heavy and Collapse include a brief 73 to 45 Hz pressure pulse with both recorded and synthesized effects.

The engine decodes each valid replacement once at startup. The existing controls still govern gain, voice priority, rate limits and spatial position. A replacement plays once at its own length. Weapons retain their pitch variation and facade reflections. No file I/O or decoding occurs on the mixer thread.

## Recording credits

The original recordings on Freesound are dedicated to the public domain under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). The excerpts were taken from the authors' public high-quality previews, converted to mono, trimmed, filtered, retimed and layered for the game. Existing vehicle sources are credited in [engineering](engineering.md#audio).

| Recording | Material used |
|---|---|
| [gun shot.aif by trip2000](https://freesound.org/people/trip2000/sounds/52357/) | The first rifle shot in a forest provides the dry attack for Gun, Shell, Heavy and Explosion. |
| [Kalashnikov 1 (indoor) by mahecic](https://freesound.org/people/mahecic/sounds/812210/) | A close stairwell shot adds a sharp initial report to Gun and a lower follow-up to Heavy and Explosion. |
| [Cannon fire.WAV by t-man95](https://freesound.org/people/t-man95/sounds/553240/) | Short cannon transients at 76.07, 140.39 and 197.56 seconds provide the attack for Heavy, Shell and Explosion respectively. |
| [Big dynamite explosion in an open mine (Chile) by felix.blume](https://freesound.org/people/felix.blume/sounds/475780/) | The opening part of the blast supplies the low rolling component on Shell, Heavy and Explosion. |
