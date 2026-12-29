# Unit radio

Titan Command has 162 original German lines, including 135 unit responses and 27 command post reports. All seven interface languages use the same recordings. In **Settings → Unit voices (DE)**, use 0% to silence speech independently of weapons, alarms and music. The default is 85%. Press **M** to mute the entire game.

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

The grid reports a shortage once and announces recovery when supply meets demand again. Incoming fire on a base building can trigger a voice alarm every 22 seconds. The command post also warns of full storage and insufficient credits, reports a lost drill or a change of control at an allied repair depot, and calls the match result. Repeated purchase failures have a ten-second cooldown. Full-storage reminders require another transition to full and at least 35 seconds since the last call.

## Recordings

The script and characters are original. OpenAI Sound generated the German performances. The shipped clips have been trimmed, leveled, filtered and given short fades. The Machine now mixes more of the original voice with a quieter low pulse vocoder and a separate consonant band. This softens the metallic tone while keeping the words clear. The 27 new recordings follow the original unit lines in the bank. The game reads the finished samples locally without a speech service or a system voice installation.

During playback, a little filtered hiss and a brief squelch mark the start and end of transmissions. The channel stays silent between replies. Music and effects dip under each line, then return to their previous levels.

The [bank](../assets/radio-de.pcm) starts with the four bytes `TCR1`, followed by the sample rate (24000), clip count and one sample count per clip. All counts are little-endian unsigned 32-bit integers. The payload is consecutive mono signed 16-bit little-endian PCM. The clip order follows [Line](../src/radio_lines.hpp). Keep that order when replacing recordings or preparing another language. A missing or malformed bank leaves the rest of the audio available.

The table below gives the shipped dialogue in bank order. The keys are internal and never appear on screen.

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
