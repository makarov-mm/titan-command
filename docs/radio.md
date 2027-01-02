# Unit radio

Titan Command has 186 German clips, including 154 unit responses, 27 command post reports and five faction calls. All seven interface languages use the same recordings. In **Settings → Unit voices (DE)**, use 0% to silence speech independently of weapons, alarms and music. The default is 85%. Press **M** to mute the entire game.

The Signal station, Walker forge and Reclamation yard use the shared German construction report when completed.

## Radio subtitles

**Settings → Radio subtitles** is on by default. It follows the interface language. The spoken lines remain German. A short, outlined caption appears above the selection strip for construction, power, storage, attacks on the base, lost drills, service site changes and selected field reports such as a vehicle pickup or an encircled crew. Routine selections and movement orders leave this space clear. A matching message already on screen serves as the caption.

The cue starts when the mixer reaches the report, including when a grid alert has to wait for another speaker. A new report can replace the caption. Otherwise it stays for at least 2.5 seconds and for the duration of a longer clip. Timing follows real time even when the simulation is accelerated.

With muted audio, voice volume at zero, a missing recording or an unavailable audio device, the text still works. While silent, urgent grid and base reports take priority. Completions that fall within one warning can share a single follow-up. Returning to the title screen or starting a new battle clears the previous reports.

## Who answers

| Character | Assignments | Example |
|---|---|---|
| Squad leader | Riflemen and Rocketeers | A Rocketeer identifies his launcher and calls for cover when ordered to fire. |
| Mechanic | Engineers, Repair trucks and Harvesters | An Engineer confirms the bridge order. A Harvester calls out a rich seam or a full load. |
| Commander | Tank crews, wheeled and tracked fighting vehicles, hovercraft and naval crews | A submarine confirms a torpedo attack. A Bastion crew calls out deployment and packing. |
| Machine | Gunner, Flame and Laser bots, Brawler, Marksman, Strider and custom combat walkers | A processed low male voice reports weapon status, acquisition, damage and maintenance. |
| Medic | Field treatment and movement with the squad | She reassures patients and calls for cover when wounded. |
| Pilot | Carrier, Dropship, Warden and bomber flights | She reports a sling pickup, a wait at the pad, delivery or a return for more bombs. |

Select a squad, order it across a street and direct its infantry into a building. Only one participant answers each command. A support job gets a response from the person doing the work. Rejected orders retain the usual interface feedback. Selecting one unit five times in quick succession can provoke an impatient reply. There is a 35-second cooldown on these remarks.

The radio belongs to the local player. The main menu exhibition, computer armies and autopilot cannot use it. Damage, production and mission reports have separate cooldowns. A busy channel drops routine updates so a delivery or damage warning does not arrive long after the event. [Playback and mixer behavior](engineering.md#audio)

## Command post

The crew names the building as it comes online. All four powered weapons share a gun report. A wall run gives a single response. Several different projects finishing together trigger a general completion call. Existing buildings, enemy construction and takeovers do not count as newly built sites.

The grid reports a shortage once and announces recovery when supply meets demand again. Incoming fire on a base building can trigger a voice alarm every 22 seconds. The command post also warns of full storage and insufficient credits, reports a lost drill or a change of control at an allied Garage, and calls the match result. Repeated purchase failures have a ten-second cooldown. Full-storage reminders require another transition to full and at least 35 seconds since the last call.

## Recordings

The script and characters are original. OpenAI Sound generated the German performances. The shipped clips have been trimmed, leveled, filtered and given short fades. The Machine now mixes more of the original voice with a quieter low pulse vocoder and a separate consonant band. This softens the metallic tone while keeping the words clear. The commander also reacts to a retreat, a confirmed kill or hostile units closing in from several directions. The Union mechanic and Caravan pilot identify their faction at deployment. The game reads the finished samples locally without a speech service or a system voice installation.

During playback, a little filtered hiss and a brief squelch mark the start and end of transmissions. The channel stays silent between replies. Music and effects dip under each line, then return to their previous levels.

Each [German line](../assets/radio/de) is a separate Ogg Vorbis file. Both editions include the [Xiph.Org decoder](engineering.md#ogg-vorbis-decoder). To replace a call, export a 24 kHz mono PCM16 WAV of up to ten seconds beside its Ogg file, with matching capitalization. In a Windows or unbundled development build, copy `CrewRing.wav` into `assets/radio/de` beside the executable and restart. For a signed Mac app, stage changes in the build tree before packaging. Remove the WAV to return to the shipped call. A missing line leaves its own slot silent. [Weapon effects](sound-effects.md) have a separate override folder.

The [source directory](../audio-source/radio/de) contains 174 WAV masters and a [script index](../audio-source/radio/de/script.json) covering all 186 calls. The edited `CrewEngine` master uses the original German performance with a shorter first vowel and a lower, falling pitch. The other 12 [vehicle crew](#vehicle-crew) recordings added in this set are available only as finished Ogg files. The tool preserves them byte for byte unless you supply a matching WAV master.

From the repository root, run `python tools/build_audio.py --only CrewRing` to encode one master. Run `python tools/build_audio.py` to rebuild the available voices, index and music. The tool checks the inputs and stages every encode before replacing any shipped clip. Only this optional editing step requires FFmpeg with libvorbis. Supply it on PATH or pass `--ffmpeg` and its path. Run CMake again to stage the changed Ogg files in a developer build.

The WAV masters include all 162 recordings imported from the original TCR1 bank. Use `--extract path/to/radio-de.pcm` to restore missing masters before encoding. The legacy bank header holds the sample rate, clip count and one sample count per clip in 32-bit little-endian words. The audio following it is mono signed 16-bit PCM. The tool uses the [game's line identifiers](../src/radio_lines.hpp) for bank order and looks up German text by key. The portable game ships individual files.

The tables below list the shipped dialogue in cue order. The keys are internal and never appear on screen.

### Squad leader

| Line | German |
|---|---|
| `InfHere` | Hier, Chef! |
| `InfOrders` | Was liegt an? |
| `InfReady` | Trupp bereit! |
| `InfBoots` | Stiefel an, Kaffee aus. |
| `InfRocket` | Raketen bereit! |
| `InfMore` | Ich hör Sie auch beim ersten Mal. |
| `InfMove` | Los geht’s! |
| `InfMarch` | Bin unterwegs. |
| `InfRun` | Na los, Beine in die Hand! |
| `InfOnIt` | Verstanden! |
| `InfStop` | Halt! |
| `InfAdvance` | Vorrücken! Augen auf! |
| `InfFire` | Feuer frei! |
| `InfAttack` | Den schnapp ich mir! |
| `InfAim` | Hab ihn im Visier. |
| `InfLaunch` | Deckung! Rakete raus! |
| `InfDoor` | Wir nehmen das Haus! |
| `InfBoard` | Alle einsteigen! |
| `InfOut` | Raus hier! |
| `InfHit` | Wir liegen unter Feuer! |
| `InfHelp` | Ich brauch ’nen Sani! |
| `InfWin` | Der Platz gehört uns! |

### Mechanic

| Line | German |
|---|---|
| `TechHere` | Pionier hier. |
| `TechOrder` | Wo klemmt’s? |
| `TechReady` | Werkzeug ist da. |
| `TechRig` | Sammler bereit. |
| `TechCrane` | Kranwagen hier. |
| `TechJoke` | Das ist kein Klingelknopf. |
| `TechMove` | Schon unterwegs. |
| `TechGo` | Mach ich. |
| `TechYes` | Alles klar! |
| `TechStop` | Ich warte hier. |
| `TechFix` | Das krieg ich hin. |
| `TechWeld` | Ich schweiß das wieder fest. |
| `TechCapture` | Ich hol uns das Gebäude. |
| `TechBridge` | Ich bau die Brücke wieder auf. |
| `TechDone` | Der Weg ist frei! |
| `TechTake` | Die Anlage gehört uns. |
| `TechOre` | Da glänzt doch was! |
| `TechDig` | Schaufel runter! |
| `TechRich` | Das Zeug ist richtig was wert! |
| `TechFull` | Randvoll! Ich fahr zurück. |
| `TechHelp` | Mein Sammler wird beschossen! |
| `TechHit` | Hilfe! Ich bin doch nur der Techniker! |
| `TechShelter` | Ich geh in Deckung. |
| `TechBoard` | Werkzeug kommt mit. |

### Commander

| Line | German |
|---|---|
| `CrewHere` | Kommandant hört. |
| `CrewYes` | Jawohl! |
| `CrewTank` | Panzer bereit. |
| `CrewTruck` | Motor läuft. |
| `CrewNav` | Brücke hört. |
| `CrewSub` | Auf Schleichfahrt. |
| `CrewGuns` | Geschütz bereit. |
| `CrewJoke` | Soll ich Ihnen die Hupe leihen? |
| `CrewMove` | Wir rollen. |
| `CrewForward` | Vorwärts! |
| `CrewGo` | Unterwegs. |
| `CrewSail` | Kurs liegt an. |
| `CrewStop` | Position halten! |
| `CrewFire` | Feuer! |
| `CrewTarget` | Ziel im Visier. |
| `CrewAttack` | Laden und feuern! |
| `CrewAdvance` | Vorrücken und sichern. |
| `CrewTorpedo` | Torpedos los! |
| `CrewMine` | Mine gelegt. |
| `CrewDeploy` | Stützen ausfahren! |
| `CrewPack` | Einpacken! Wir verlegen. |
| `CrewBase` | Hier entsteht unser Hauptquartier. |
| `CrewBunker` | Wir bauen den Bunker auf. |
| `CrewOut` | Absitzen! |
| `CrewFix` | Ab zur Werkstatt. |
| `CrewRefit` | Die neuen Waffen sind dran. |
| `CrewHit` | Wir haben einen Treffer! |
| `CrewLow` | Panzerung hält nicht mehr lange! |

### Machine

| Line | German |
|---|---|
| `BotOnline` | System online. |
| `BotAwait` | Erwarte Befehl. |
| `BotArmed` | Waffen bereit. |
| `BotScan` | Sensoren aktiv. |
| `BotHot` | Brenner heiß. |
| `BotLaser` | Laser geladen. |
| `BotAmmo` | Gurte eingelegt. |
| `BotJoke` | Taster funktioniert. Bestätigt. |
| `BotMove` | Route berechnet. |
| `BotGo` | In Bewegung. |
| `BotYes` | Bestätigt. |
| `BotStep` | Servos aktiv. |
| `BotStop` | Halte Position. |
| `BotAttack` | Ziel erfasst. |
| `BotFire` | Feuersequenz läuft. |
| `BotAdvance` | Vormarsch mit Feuerschutz. |
| `BotHouse` | Sichere Gebäude. |
| `BotBoard` | Steige ein. |
| `BotExit` | Einheit frei. |
| `BotDamage` | Panzerung kritisch! |
| `BotFix` | Wartung angefordert. |
| `BotRefit` | Wechsle Bewaffnung. |
| `BotReady` | Alle Systeme bereit. |

### Medic

| Line | German |
|---|---|
| `MedHere` | Sanitäterin hier. |
| `MedWhere` | Wer braucht mich? |
| `MedReady` | Verbände sind gepackt. |
| `MedJoke` | Den Finger kann ich auch schienen. |
| `MedMove` | Ich bin gleich da! |
| `MedRun` | Macht Platz! |
| `MedYes` | Verstanden. |
| `MedStop` | Ich bleib hier. |
| `MedAid` | Ruhig atmen. Ich bin da. |
| `MedBandage` | Stillhalten! Das wird kurz wehtun. |
| `MedCare` | Nicht einschlafen, hörst du? |
| `MedHouse` | Hier richt ich mich ein. |
| `MedBoard` | Ich fahr mit! |
| `MedOut` | Bin draußen. |
| `MedHit` | Ich brauche Deckung! |
| `MedLow` | Jetzt brauch ich selber Hilfe! |

### Pilot

| Line | German |
|---|---|
| `AirHere` | Flugstaffel hört. |
| `AirClear` | Startfreigabe erteilt. |
| `AirReady` | Wir sind in der Luft! |
| `AirPilot` | Triebwerke laufen. |
| `AirJoke` | Funkprobe bestanden. Mehrfach. |
| `AirFly` | Kurs gesetzt. |
| `AirGo` | Bin auf dem Weg. |
| `AirAck` | Verstanden. |
| `AirStop` | Halte Höhe. |
| `AirEngage` | Gehe zum Angriff über! |
| `AirAim` | Ziel im Blick. |
| `AirBomb` | Bomben raus! |
| `AirReload` | Zurück zum Nachladen. |
| `AirLanding` | Landezone frei. Aussteigen! |
| `AirHit` | Wir werden getroffen! |
| `AirSOS` | Hier Bergung. Wir kommen! |
| `AirRescue` | Bergungsflug gestartet. |
| `AirLift` | Hab ihn am Haken. |
| `AirReturn` | Last gesichert. Zur Werkstatt. |
| `AirDown` | Fahrzeug abgesetzt. |
| `AirWait` | Platz belegt. Ich warte. |
| `AirEmergency` | Abstand halten! |

### Construction crew

| Line | German |
|---|---|
| `BuildHQ` | Hauptquartier steht. |
| `BuildPower` | Kraftwerk am Netz. |
| `BuildRefinery` | Raffinerie fertig. |
| `BuildBarracks` | Kaserne steht. |
| `BuildFactory` | Fabrik einsatzbereit. |
| `BuildSilo` | Silo fertig. |
| `BuildRadar` | Radaranlage fertig. |
| `BuildPad` | Reparaturplatz bereit. |
| `BuildPort` | Werft fertig. |
| `BuildAir` | Flugfeld bereit. |
| `BuildTech` | Technologiezentrum fertig. |
| `BuildReactor` | Reaktor am Netz. |
| `BuildJammer` | Störsender aufgebaut. |
| `BuildGun` | Geschütz montiert. |
| `BuildWall` | Mauer steht. |
| `BuildBunker` | Bunker fertig. |
| `BuildMany` | Bauarbeiten abgeschlossen. |

### Command post reports

| Line | German |
|---|---|
| `GridLow` | Achtung, zu wenig Strom! |
| `GridUp` | Stromversorgung wiederhergestellt. |
| `BaseHit` | Unsere Basis wird angegriffen! |
| `StorageFull` | Lager voll. Wir brauchen Silos. |
| `DrillLost` | Bohrturm verloren. |
| `DepotTaken` | Werkstatt gesichert. |
| `DepotLost` | Werkstatt verloren. |
| `FundsLow` | Nicht genug Geld. |
| `MissionWin` | Sektor gesichert. Gute Arbeit! |
| `MissionLoss` | Rückzug! Wir haben den Sektor verloren. |

### Crew in combat

| Line | German |
|---|---|
| `CrewPullBack` | Raus hier! Wir ziehen uns zurück. |
| `CrewCover` | Gebt uns Deckung! Wir setzen zurück! |
| `CrewRing` | Verdammt, wir sind eingekesselt! |
| `CrewFlank` | Die kommen von allen Seiten! |
| `CrewKill` | Volltreffer! Der ist erledigt. |
| `CrewClear` | Weiter geht’s! |

### Faction dispatch

| Cue | Spoken German |
|---|---|
| `UnionRoll` | Hier ist die Gießerei. Schichtbeginn! |
| `UnionPower` | Generator läuft. Strom ist da. |
| `UnionForge` | Maschinen an! Wir bauen wieder. |
| `CaravanRoll` | Hier ist die Karawane. Wir sind unterwegs. |
| `CaravanBay` | Feldwerkstatt bereit. |

### Vehicle crew

At or below 25% health, a new hit can trigger an emergency exchange. A vehicle needs repairs above 45% before another exchange. Only tanks report a turret fire. Both speakers share one clip so routine orders cannot split their exchange. The original 173 entries keep their indices for legacy banks.

| Line | German |
|---|---|
| `CrewStandBy` | Besatzung bereit! |
| `CrewLocked` | Ziel erfasst! |
| `CrewOpenFire` | Feuer frei! |
| `CrewAdvanceNow` | Wir rücken vor. |
| `CrewHold` | Stellung halten! |
| `CrewEngine` | Motor läuft! |
| `CrewEnRoute` | Bin unterwegs. |
| `CrewCopy` | Schon dabei! |
| `CrewStopping` | Halte an. |
| `CrewPush` | Wir kommen durch! |
| `CrewPenetration` | Durchschlag! Alle da? — Ja! Wir fahren noch! |
| `CrewTurretFire` | Feuer im Turm! — Ich lösche! |
| `CrewEvade` | Fahrer, raus hier! — Wir kommen durch! |
