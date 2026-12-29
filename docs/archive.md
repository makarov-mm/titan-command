# Battle saves and replays

Earlier saves retain deployed units and their original Workshop designs. When loading a bunker with more than five occupants, the last arrivals return to nearby open ground without taking damage. Queued equipment that has become exclusive to another faction is refunded. A temporary loss of a required building still pauses the order until that building returns.

These controls work in local matches. On a keyboard that assigns media or desktop functions to the top row, use the function modifier as needed.

| Key | Action |
|---|---|
| F7 | Save the current battle to a new file. |
| F8 | Load the newest save from the title screen, battlefield, pause or result screen. This replaces the active match. Save it first if you intend to resume it. |
| Shift + F8 | Step through older saves in descending filename order. |
| F9 | Start recording from the current tick. Press F9 again to finish and write the replay. A match result also finishes the recording. |
| F11 | Open the latest replay. During playback this returns to the previous match or title screen. |
| Shift + F11 | Open the previous replay. Leave playback before selecting another file. |
| Space | Pause or resume playback. |
| 1, 2, 4 | Choose normal, double or quadruple speed during playback. |
| Q, E | Rotate the replay camera. Use the minimap or middle mouse button to look around. |
| Esc | Leave playback, including a replay that has reached its last frame. |

A recording begins only when requested. Finish it before quitting the program. The replay indicator shows the playback state and speed. Troop orders and purchases are disabled during review. Local saves and recordings are unavailable during network play. After an offline handover each remaining player can save locally. Guest saves include the original deployment order so AI scouts head for the correct starting sites after loading.

## Files

Each save and replay uses a timestamped name. A new file is written with a temporary suffix and renamed after a successful close. Earlier files remain available.

| Platform | Profile folder |
|---|---|
| Windows | `%LOCALAPPDATA%\TitanCommand` |
| macOS | `~/Library/Application Support/TitanCommand` |

Look inside `saves` for `.tcsave` files and `replays` for `.tcreplay` files. Copy a file to the corresponding folder to transfer it to another installation of the same version. The original custom map file is unnecessary. Use the same game build to avoid differences in simulation rules and terrain templates.

## What is preserved

Saves include faction facilities, vehicle parts and deployment progress. In TCS1 through TCS4 effect records, code 20 still means that an effect has no building. Codes 21 through 23 refer to the Signal station, Walker forge and Reclamation yard. Use a current build to load a match containing these additions.

A checkpoint includes the authored map layer, skirmish and mission rules, night state, weather, players, AI schedules, alliances, doctrines, scores, objectives, resources, fog memory, damage, queues, unit paths and orders. Passengers, garrisons, repair reservations, carriers, mines and projectiles are included. The local view records the map focus, rotation, production tab, formation, selection and numbered groups.

The saved game reconstructs navigation and transient caches from the restored state. Camera drags, unfinished cursor operations, cosmetic tire tracks and the audio playback position are temporary. Settings and saved workshop designs continue to use the current profile.

Replays record the initial state, local input boundaries and periodic checkpoints at most two simulated seconds apart. The game runs its ordinary simulation between checkpoints and reapplies recorded state at each boundary. Playback keeps the original player's fog of war. The starting camera comes from the recording and remains under the viewer's control. The original match is restored when the viewer leaves playback.

The binary codec uses explicit widths, bounded counts, lossless compression and checksums. TCS1 and TCS2 snapshots load with dynamic weather. With that forecast, standard deployments on large maps still write TCS1. Compact maps and non-default deployments use TCS2 to store the battlefield size and the complete pad assignment, including unoccupied starts. A fixed forecast uses TCS3, which also records the weather mode. A map with authored buildings or troops uses TCS4. Its embedded map includes each object's pad, type and position so a restart can reconstruct the opening even without the source file. On a load or replay exit the map selector looks for an exact match in the library, preferring the original path when available. A missing custom map stays local even if its name matches a stock sector. The game restores the current conditions and resumes the local weather cycle from the saved simulation tick. Replays use the same snapshot codec. Changes in terrain and navigation may cause recordings from older builds to diverge. Guest snapshots after an offline handover add an optional byte for the guest's original seat (1 through 7) at the end of the state. The earlier two-player flag still decodes as seat 1. Builds predating guest layouts cannot load these snapshots. Every checkpoint is decoded before replacing the active state. The loader requires strictly increasing IDs within the building list and within the active unit list. This preserves the ordering used for lookups. Passengers and garrison crews keep their boarding order. Each shelter must have a valid owner, and every occupant must be infantry belonging to that owner. The same checks apply to replay checkpoints. A simulation snapshot is limited to 32 MiB. Replay recording is buffered in memory and limited to 256 MiB per file. For long battles, stop and restart recording to save separate sections.
