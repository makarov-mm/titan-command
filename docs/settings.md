# Settings and controls

Open **Settings** from the main menu or the pause screen. Use the arrows beside a value, or move between rows with **Up** and **Down** and adjust with **Left** and **Right**. Changes save immediately. **Back** returns to the screen you came from.

## Visibility and performance

| Setting | Default | What changes |
| --- | --- | --- |
| Min. RT scale | 60% | Set the minimum width and height of the adaptive 3D scene, from 40% to 100% in steps of ten. Applies immediately in Vulkan RT, DX12 RT and adaptive Metal. The HUD stays at display resolution. Higher values preserve small details and can cost frames. |
| Interface scale | 100% | Choose 80%, 90%, 100% or 110%. The camera height stays fixed. Dense menus and small windows limit enlargement to keep controls on screen. |
| Color assist | Off | Your units are blue, allies are light cyan and enemies are amber. The same colors appear on the radar and in the battle HUD. Original player colors remain in match setup. |
| Show FPS | Off | Display the graphics device and current frame rate. **F3** toggles the readout during a match. |
| Frame limit | Unlimited | Cap rendering at 30, 45, 60, 90, 120, 144, 165 or 240 FPS. The simulation keeps its normal speed. The monitor and driver may impose a lower limit. |
| Shadows | On | Toggle shadows cast by buildings, units and terrain. Cloud cover and ambient shading remain visible. |
| Scene reflections | On | Show reflected scenery on water and wet surfaces where the renderer supports it. Turning this off keeps the sky tint and highlights. |
| Particle detail | Full detail | Reduced limits local lights and removes airborne precipitation. With reflections on, it keeps a small budget for dust and fog. Combat effects and weather changes on the ground remain visible. |

Try **Reduced** particle detail first if busy battles slow down. On a laptop, try a frame limit of 60 or 30 to reduce power use. These settings take effect during play and only affect your own view.

**Graphics on restart**, **Ray tracing** and the macOS **MSAA** switch take effect the next time you launch the game. Automatic graphics selection tries Vulkan on Windows and Metal on macOS. Ray tracing needs a compatible device and backend. For a lower graphics workload on Windows, try DX11 Lite.

**Display mode** applies to the current session. A normal launch starts in fullscreen. Use `--windowed` to launch in a window.

### Graphics test

Open **Settings** from the main menu and select **Graphics test** or press **P**. Keep the game in focus at the resolution you plan to use. The test replays a rainy exhibition battle for each preset. It temporarily removes the game's frame cap. Display synchronization can still limit the result.

| Preset | Shadows | Scene reflections | Particle detail |
| --- | --- | --- | --- |
| Full detail | On | On | Full detail |
| Balanced | On | On | Reduced |
| Performance | Off | Off | Reduced |

On Vulkan, DX12 and Metal, adaptive rendering holds the scene resolution constant throughout the three passes. Scaling resumes after the test. The test starts over if ray tracing drops out during a pass. The results show average FPS and **P90** in milliseconds. Nine out of ten measured frame intervals were at or below that time. A lower P90 means fewer long waits between frames. The test favors the most detailed preset that stays close to 60 FPS or your lower frame limit. When all three miss the target, it prioritizes shorter frame times.

Choose **Apply** to save the recommendation or **Cancel** to keep your settings. After applying, choose **Undo** to restore the previous values or **Back** to keep the new ones. **Esc** cancels the test or undoes a change on the confirmation screen. The test leaves the renderer, ray tracing, resolution and frame limit unchanged.

## Input and battle keys

**Edge scrolling** starts enabled. Turn it off to keep the camera still when the pointer touches an edge. Keyboard panning still works. **Camera speed** ranges from 50% to 180%. **Mouse speed** ranges from 50% to 300% and defaults to 150% for the captured pointer.

Choose **Battle keys** or press **Tab** in Settings. Click an action and press a letter. With the keyboard, use the arrows to highlight an action and **Enter** to start editing it. If the letter is in use, press **Enter** to swap the two actions, choose another letter, or press **Esc** to cancel. **Tab** switches back to Settings.

The labels refer to physical US QWERTY positions on both Windows and macOS. Switching the typing language leaves those positions unchanged. The 3D map editor always uses the physical WASD and Q/E positions for the camera, independent of combat bindings. Chat, names and menus keep their own controls. **M** is reserved for mute. Arrow keys, number groups, function keys and **Ctrl+A** remain available independently.

| Starting keys | Actions, in order |
| --- | --- |
| W, A, S, D | Pan up, left, down, right |
| Q, E | Rotate left, right |
| H, F | Go to headquarters, center selection |
| G, T, B, P | Select army, attack-move, stop, patrol to cursor |
| K, L | Cycle stance, cycle formation |
| U, R | Unload or evacuate, use the selected unit's deployment mode |
| J, N | Deploy headquarters or field bunker, lay a mine |
| Z, X, C, V | Order Brawler, Flanker, Marksman, Artillery |

The in-game **Controls** panel shows the current bindings. **Restore defaults** on the Battle keys page resets only those keys. On the main Settings page it resets preferences including the bindings. It keeps the selected language and saved designs.

## Sound and language

Choose the interface language under **Language**. German unit speech uses its own **Unit voices (DE)** slider. **Radio subtitles** starts enabled and shows translated captions for important radio messages during play. Use **Master volume** to adjust the entire mix, or change **Battle sounds**, **Interface sounds**, **Ambience** and **Music** independently.

Mission music responds to nearby gunfire and explosions. Sustained fighting raises the intensity and a lull gradually brings back quieter music. Lowering **Battle sounds** leaves that response intact.

## Profile location

Preferences and saved designs share a local file. Back it up before moving to another computer.

- Windows — `%LOCALAPPDATA%\TitanCommand\blueprints.txt`
- macOS — `~/Library/Application Support/TitanCommand/blueprints.txt`

Older profiles load with defaults for any missing settings. The game keeps [a recovery copy](archive.md#profile-recovery) beside the profile. Copy the full profile folder when moving between computers.
