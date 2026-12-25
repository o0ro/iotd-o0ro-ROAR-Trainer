# ROAR Trainer – The I of the Dragon

In-game trainer for **The I of the Dragon** (`roar.dll`): god mode, combat and spell cheats, target control, buff control, travel and teleport, time of day and game speed, enemy spawner, lair build and profiles. Press **Page Up** in game to open the trainer (key can be changed).

> **Since v0.79 the quality-of-life functions are a separate mod: [ScaleUp](https://github.com/o0ro/iotd-o0ro-ScaleUp)** – difficulty (enemy strength, invasions, lairs despite town, lair speed), auto target settings, key mapper, buff display, no altitude limit, mission text and statistics. Trainer and ScaleUp run together.

![ROAR Trainer](screenshots/banner.jpg)

## Contents
- [Requirements](#requirements) · [Installation](#installation) · [Usage](#usage)
- [Functions](#functions)
  - [DRAGON](#dragon) – god mode, stamina, food, flight / climb speed, XP, skill points, crystals, spell slots
  - [COMBAT](#combat) – fire power, charge, spell rapidfire, auto fire, damage, range, splash
  - [TARGET](#target) – kill / freeze / convert, target level, copy target, area · [Target in game](#target-in-game)
  - [BUFFS](#buffs) – freeze buffs, debuff immunity, duration, cast buff
  - [WORLD](#world) – positions, travel, mission targets, detection, time of day, game speed, town
  - [SPAWN](#spawn) – units, count, distance, level, lair build · [Unit list](#unit-list)
  - [SPELLS](#spells) – give / remove spells, reserve frames · [Spell list](#spell-list)
  - [EXTRA](#extra) – trainer key, profiles
  - [MODES](#modes) – transform, JetMan, wave mode
  - [Debug page](#debug-page-dbg) · [Network games](#network-games)
- [Files](#files) · [Settings](#settings-roarini) · [How it is loaded](#how-it-is-loaded)
- [Build](#build) · [Changelog](#changelog) · [License](#license)

## Requirements
- **The I of the Dragon – English Steam version.** Other versions are not supported.
- **[o0ro Modpatcher](https://github.com/o0ro/iotd-o0ro-Modpatcher) – required for installation.** It patches the game EXE so the mod is loaded.
- **EmberSight** (comes with the Modpatcher) draws the menu. Without it the cheats from `roar.ini` keep working, but there is no menu.
- Works together with the [Dragon GFX](https://github.com/o0ro/iotd-o0ro-Dragon-GFX) graphics mod and [ScaleUp](https://github.com/o0ro/iotd-o0ro-ScaleUp) (quality of life).

## Installation
1. Extract the release ZIP (`roar.dll`) into the game folder.
2. Run the **o0ro Modpatcher** and enable **Roar Trainer** (it makes the game load `roar.dll` instead of `DSOUND.dll`; EmberSight is enabled with it).
3. Start the game and press **Page Up**. On the first start the trainer creates the folder `roar_trainer-mod` with `roar.ini` (settings) and `roar.log`.

The Modpatcher makes a backup of `TheIOfTheDragon.exe` before every change.

## Usage
- **Page Up** opens and closes the trainer (changeable in the EXTRA tab).
- Drag the header to move the window. Header buttons: **DE / EN** (language), **ZOOM − / +** (size), **DBG** (debug page). Language, zoom and window position are shared with the other mods and saved in `embersight-mod/embersight.ini`.
- All switches and sliders are saved in `roar.ini` and restored on the next start.
- Most functions need an active dragon (a loaded level).

## Functions

> The menu screenshots were taken before v0.79. Since then the trainer has 9 tabs (DRAGON, COMBAT, TARGET, BUFFS, WORLD, SPAWN, SPELLS, EXTRA, MODES since v0.81); the removed rows are in [ScaleUp](https://github.com/o0ro/iotd-o0ro-ScaleUp).

### DRAGON
| Function | Description |
|---|---|
| Status | Level, XP, stamina, food, reserve and charge of your dragon |
| God mode | Infinite HP |
| Max. stamina | Stamina never drops |
| Never hungry | Food stays full |
| Flight speed | ×1 – ×20 |
| Climb speed | ×1 – ×10 (climb / descent acceleration and max. vertical speed) |
| Experience | Give XP (adjustable amount) |
| Skill points | Give skill points (adjustable amount) |
| Crystals | Add red, green or blue crystals, +1 or fill up |
| Spell slot | Add a spell slot (up to the maximum of 12) |

<p align="center"><img src="screenshots/iotd_trainer_menu_tab_dragon.png" width="500" alt="DRAGON tab"></p>


### COMBAT
| Function | Description |
|---|---|
| Infinite fire power | Breath attack never runs out |
| Always full charge | Charge stays at maximum |
| Spells charge instantly | No charge time for spells |
| Spell rapidfire | The selected spell stays selected after casting, so you can cast it again right away (own dragon only) |
| Auto fire (hold key) | While Space / Tab (aimed fire) or the left mouse button is held, the selected spell is cast again as soon as your dragon is ready |
| Spell / attack speed | Faster casting and attacks (rage) |
| One hit kill | Your own attacks kill with one hit |
| Damage | Damage multiplier |
| Spell range | ×1 – ×100 |
| Splash radius | ×1 – ×100 |

<p align="center"><img src="screenshots/iotd_trainer_menu_tab_combat.png" width="500" alt="COMBAT tab"></p>


### TARGET
| Function | Description |
|---|---|
| Current target | Name, HP, level and distance; **kill**, **freeze** or **convert** it |
| Target level | **+1 level**, **max level** (monsters up to level 4 = 3 stars) or **−1 level** – the game's way: max HP, regeneration and XP when killed |
| Copy target | Spawns copies of the targeted unit with the same type and level (count and distance from the SPAWN tab) |
| Area | Kill or freeze all enemies in a radius around the dragon (civilians are spared) |

<p align="center"><img src="screenshots/iotd_trainer_menu_tab_target.png" width="500" alt="TARGET tab"></p>

#### Target in game
| Target levelled up (stars above the unit) | Target frozen |
|---|---|
| ![](screenshots/iotd_trainer_menu_tab_target_levelup.jpg) | ![](screenshots/iotd_trainer_menu_tab_target_freeze.jpg) |


### BUFFS
| Function | Description |
|---|---|
| Freeze own buffs | Buffs do not run out |
| Debuff immunity | Negative effects are blocked |
| Buff duration | Multiplier for the duration of your buffs |
| Dispel debuffs | Removes all negative effects now |
| Cast buff | Cast any buff on your dragon |

<p align="center"><img src="screenshots/iotd_trainer_menu_tab_buff-01-display.png" width="700" alt="BUFFS tab (before v0.79, with the buff display that is now in ScaleUp)"></p>


### WORLD
| Function | Description |
|---|---|
| Positions | 3 save / load slots for your position (current level only) |
| Travel | Travel to another area without flying there |
| Mission targets | Number of targets, teleport to the nearest one |
| Detection buffs | Reveal monsters, lairs and mission targets – always on or cast now |
| Time of day | Show current time and day, set a time, day speed STOP / ×0.5 – ×1000 |
| Game speed | 0 % (frozen, like pause) – 1000 % in 1 % steps |
| Town | Level and energy of the town in this level: fill energy, upgrade, downgrade, give energy, soul energy multiplier on delivery |

<p align="center"><img src="screenshots/iotd_trainer_menu_tab_world.png" width="500" alt="WORLD tab"></p>


### SPAWN
| Function | Description |
|---|---|
| Select unit | List of all units, with pages |
| Count, distance | How many and how far from the dragon |
| Level | Spawned units start at level 1 – 4 |
| Spawn | Units appear in a ring around the dragon |
| Lair build | Builds a lair of the chosen type in front of the dragon |

<p align="center"><img src="screenshots/iotd_trainer_menu_tab_spawn-01.png" width="500" alt="SPAWN tab"></p>

<details>
<summary>Unit list: pages 2 and 3</summary>

| | |
|---|---|
| ![](screenshots/iotd_trainer_menu_tab_spawn-02.png) | ![](screenshots/iotd_trainer_menu_tab_spawn-03.png) |

</details>


#### Unit list
All units that can be spawned:

<details>
<summary>All units (42)</summary>

| Unit | Type |
|---|---|
| Earther | Monster |
| EartherSum | Monster |
| BigEarther | Monster |
| Bug | Monster |
| BugGreen | Monster |
| BigBug | Monster |
| Twoheader | Monster |
| TwoheaderBig | Monster |
| Zerborg | Monster |
| Pluchido | Monster |
| Chikus | Monster |
| Chikusum | Monster |
| SmallSnatcher | Monster |
| Snatcher | Monster |
| Amfibrahiy | Monster |
| BioHelekopter | Monster |
| Ganglin | Monster |
| SinisterWing | Monster |
| Creeper | Monster |
| Meduza | Monster |
| Stardrud | Monster |
| Silemakh (Skarborr, final boss) | Monster |
| Trixxter | Monster |
| Yackurd | Monster |
| Guarno | Monster |
| Elefantom | Monster |
| Zombi | Monster |
| Shaman | Monster |
| Rider | Monster |
| CrossBow | Monster |
| Swordsman | Monster |
| Flail | Monster |
| Dual | Monster |
| EvilKing | Monster |
| Bullito | Civilian |
| Tineelopes | Civilian |
| Snail | Civilian |
| WildRoadRunner | Civilian |
| Knight | Human |
| BigKnight | Human |
| Archer | Human |
| Malorik | Human |

</details>

### SPELLS
| Function | Description |
|---|---|
| Spell lists | Give (+) or remove (−) spells: red, blue, black, enemy and other spells (the last two are experimental) |
| Reserve frames | Prevents extra empty spell frames in the reserve |

<p align="center"><img src="screenshots/iotd_trainer_menu_tab_spells-red-01.png" width="500" alt="SPELLS tab, red dragon"></p>

<details>
<summary>All spell lists: red · blue · black · enemy · other</summary>

| | |
|---|---|
| ![](screenshots/iotd_trainer_menu_tab_spells-red-01.png) | ![](screenshots/iotd_trainer_menu_tab_spells-red-02.png) |
| ![](screenshots/iotd_trainer_menu_tab_spells-red-03.png) | ![](screenshots/iotd_trainer_menu_tab_spells-blue-01.png) |
| ![](screenshots/iotd_trainer_menu_tab_spells-blue-02.png) | ![](screenshots/iotd_trainer_menu_tab_spells-blue-03.png) |
| ![](screenshots/iotd_trainer_menu_tab_spells-blue-04.png) | ![](screenshots/iotd_trainer_menu_tab_spells-black-01.png) |
| ![](screenshots/iotd_trainer_menu_tab_spells-black-02.png) | ![](screenshots/iotd_trainer_menu_tab_spells-black-03.png) |
| ![](screenshots/iotd_trainer_menu_tab_spells-enemy-01.png) | ![](screenshots/iotd_trainer_menu_tab_spells-enemy-02.png) |
| ![](screenshots/iotd_trainer_menu_tab_spells-other-01.png) |  |

</details>


#### Spell list
All spells per list with the required level (– = no level):

<details>
<summary>Red dragon (61)</summary>

| Spell | Level |
|---|---|
| Fear | 1 |
| MinorCure | 1 |
| Raise geysers | 1 |
| Freeze | 2 |
| Ridge | 2 |
| Dispel | 3 |
| Raise Zombie | 3 |
| PowerArrow | 4 |
| Pyro Blast | 4 |
| Crater | 5 |
| Loss of Aim | 5 |
| Fog Cloud | 6 |
| Invisibility | 6 |
| Summon Giant Insect | 6 |
| Blind | 8 |
| Hound | 8 |
| PoisonTrail | 8 |
| Spirits of wind | 9 |
| Wasteland | 9 |
| Create Fire | 10 |
| Cure | 10 |
| FireStoneTumbaUmba | 10 |
| Summon Sinisterwing | 10 |
| InstantReturn | 11 |
| Raise Dead | 11 |
| Convert | 12 |
| FireStar | 12 |
| Slow | 12 |
| StoneStrike | 13 |
| Force of Regeneration | 14 |
| Canyon | 15 |
| Raise Several Zombies | 15 |
| FireBall | 16 |
| Mirror | 17 |
| Meteor | 18 |
| Teleport | 18 |
| BigCrater | 19 |
| Aim | 20 |
| MajorCure | 20 |
| Summon Swarm | 20 |
| Knock | 21 |
| MassFreeze | 22 |
| Slow Death | 22 |
| Volcano | 22 |
| BigFireBall | 24 |
| Summon Dark Star | 25 |
| FireRain | 26 |
| PoisonNova | 27 |
| AdvancedInvisibility | 28 |
| FireSpectre | 28 |
| MagicStone | 29 |
| Rage | 30 |
| Rise | 30 |
| AdvancedConvert | 32 |
| Invade | 33 |
| Column | 34 |
| Super Mirror | 34 |
| SummonEarthElemental | 35 |
| Heaven Rage | 38 |
| FireBlast | – |
| FireBreath | – |

</details>

<details>
<summary>Blue dragon (73)</summary>

| Spell | Level |
|---|---|
| EnergeticMissile | 1 |
| Fear | 1 |
| MinorCure | 1 |
| Freeze | 2 |
| Dispel | 3 |
| Raise Zombie | 3 |
| Aid | 4 |
| PowerArrow | 4 |
| Pyro Blast | 4 |
| Crater | 5 |
| Loss of Aim | 5 |
| Fog Cloud | 6 |
| Invisibility | 6 |
| Summon Giant Insect | 6 |
| Lump of ice | 7 |
| Blind | 8 |
| Hound | 8 |
| PoisonTrail | 8 |
| Spirits of wind | 9 |
| Wasteland | 9 |
| AddBlackSkin | 10 |
| Create Fire | 10 |
| Cure | 10 |
| DemolitionSphere | 10 |
| FireStoneTumbaUmba | 10 |
| Summon Sinisterwing | 10 |
| InstantReturn | 11 |
| Raise Dead | 11 |
| Convert | 12 |
| FireStar | 12 |
| Slow | 12 |
| StoneStrike | 13 |
| Force of Regeneration | 14 |
| LightingBreath | 14 |
| Canyon | 15 |
| ExtendedInvisibility | 15 |
| Raise Several Zombies | 15 |
| FireBall | 16 |
| Strength of Wing | 16 |
| Hast | 17 |
| Mirror | 17 |
| Meteor | 18 |
| QuickStar | 18 |
| Teleport | 18 |
| BigCrater | 19 |
| HeavenDefense | 19 |
| Aim | 20 |
| MajorCure | 20 |
| Summon Swarm | 20 |
| Blink | 21 |
| Knock | 21 |
| MassFreeze | 22 |
| Slow Death | 22 |
| Volcano | 22 |
| BigFireBall | 24 |
| WarSphere | 24 |
| LightningStorm | 25 |
| Summon Dark Star | 25 |
| FireRain | 26 |
| PoisonNova | 27 |
| AdvancedInvisibility | 28 |
| FireSpectre | 28 |
| MagicStone | 29 |
| Rage | 30 |
| Rise | 30 |
| ExtendedBlink | 31 |
| AdvancedConvert | 32 |
| Invade | 33 |
| Super Mirror | 34 |
| SummonEarthElemental | 35 |
| Infuriate | 37 |
| UltimateWarSphere | 37 |
| BlueDragonBreath | – |

</details>

<details>
<summary>Black dragon (64)</summary>

| Spell | Level |
|---|---|
| Fear | 1 |
| MinorCure | 1 |
| Freeze | 2 |
| Ravine | 2 |
| Dispel | 3 |
| Raise Zombie | 3 |
| Aid | 4 |
| PowerArrow | 4 |
| Pyro Blast | 4 |
| Crater | 5 |
| Loss of Aim | 5 |
| Fog Cloud | 6 |
| Invisibility | 6 |
| Summon Giant Insect | 6 |
| EarthSkin | 7 |
| Blind | 8 |
| Hound | 8 |
| PoisonTrail | 8 |
| Spirits of wind | 9 |
| Wasteland | 9 |
| AddBlackSkin | 10 |
| Create Fire | 10 |
| Cure | 10 |
| FireStoneTumbaUmba | 10 |
| Summon Sinisterwing | 10 |
| InstantReturn | 11 |
| Raise Dead | 11 |
| Convert | 12 |
| FireStar | 12 |
| Slow | 12 |
| StoneStrike | 13 |
| Force of Regeneration | 14 |
| Canyon | 15 |
| Raise Several Zombies | 15 |
| FireBall | 16 |
| Hast | 17 |
| Mirror | 17 |
| Meteor | 18 |
| Teleport | 18 |
| BigCrater | 19 |
| Aim | 20 |
| MajorCure | 20 |
| Summon Swarm | 20 |
| Knock | 21 |
| MassFreeze | 22 |
| Slow Death | 22 |
| Volcano | 22 |
| BigFireBall | 24 |
| Summon Dark Star | 25 |
| FireRain | 26 |
| PoisonNova | 27 |
| AdvancedInvisibility | 28 |
| FireSpectre | 28 |
| DeathSkin | 29 |
| MagicStone | 29 |
| Rage | 30 |
| Rise | 30 |
| AdvancedConvert | 32 |
| Invade | 33 |
| Summon Bright Star | 33 |
| Super Mirror | 34 |
| SummonEarthElemental | 35 |
| Infuriate | 37 |
| BlackDragonBlast | – |

</details>

<details>
<summary>Enemy only (experimental) (35)</summary>

| Spell | Level |
|---|---|
| Stamp | 0 |
| BigBullet | 1 |
| Bullet | 1 |
| FireMissile | 1 |
| HealthHuman | 1 |
| RedDragonFireMissile | 1 |
| RepairBuild | 1 |
| ZealotFireMissile | 1 |
| ShortFreeze | 2 |
| Pyro Blast Tumba | 4 |
| Pyro Blast TwoHeader | 4 |
| CreeperAttack | 6 |
| FireStone | 6 |
| InvisibilityHunter | 6 |
| DetectLairs | 7 |
| DetectMission | 7 |
| LightingBreath1 | 14 |
| LightingBreathGuarno | 14 |
| LightingBreathTower | 14 |
| LightingBreathWar | 14 |
| LightingBreathWarBig | 14 |
| DetectMonsters | 17 |
| SilemakhCure | 20 |
| DeathPoison | 22 |
| StarZomby_Magic | 24 |
| WarSphereTwoheader | 24 |
| ArrowHunter | – |
| ElefFireBrith | – |
| KnightPower | – |
| PowerSlash | – |
| Shaman_Slow | – |
| SilemakhPower | – |
| Slash | – |
| SwarmAttak | – |
| ZealotHarvest | – |

</details>

<details>
<summary>Other / unused (experimental) (23)</summary>

| Spell | Level |
|---|---|
| FireMissileOld | 1 |
| RedDragonAdvancedFireMissile | 1 |
| RedDragonSuperFireMissile | 1 |
| Fire Sphere | 3 |
| Fire Shield | 6 |
| Blind Fog | 7 |
| TeleportEnemy | 10 |
| LongStar | 15 |
| LongStarBlack | 15 |
| LongStarRed | 15 |
| EarthWave | 16 |
| Immune to Disaster | 16 |
| MassConvert | 24 |
| AdvancedFireBlast | – |
| BlackDragonBlastAcid | – |
| BlackDragonBlastSuperAcid | – |
| BlackDragonBreath | – |
| BlackDragonBreathAcid | – |
| BlackDragonBreathSuperAcid | – |
| Fire Sphere Explosion | – |
| FreezeBlast | – |
| IceBlast | – |
| SuperFireBlast | – |

</details>

### EXTRA
| Function | Description |
|---|---|
| Trainer key | Change the key that opens the trainer (default **Page Up**) |
| Profiles 1–4 | Save and load combinations of switches and sliders. Names can be set in `roar.ini` (`[Profile1..4] Name=`) |

<p align="center"><img src="screenshots/iotd_trainer_menu_tab_extra.png" width="500" alt="EXTRA tab"></p>

### MODES
Everything in this tab is locked in network games.

| Function | Description |
|---|---|
| Transform | Turns the dragon into one of the units of the SPAWN list, with the same functions the mission scripts use. The shape has twice its health, at least twice the health of the dragon. **BACK TO THE DRAGON** returns to the old dragon (level, spells and health unchanged). The trainer changes back by itself at half health, before saving, before a journey and when a network game starts |
| JetMan | Switches to the hidden developer figure of the game next to the dragon: run, look with the mouse, shoot, jet pack, three weapons. The dragon waits and takes no damage. **FETCH THE DRAGON** moves the dragon to JetMan |
| Wave mode | Monsters appear in a ring around the dragon; the next wave comes when the last one is dead. Waves get larger and stronger (higher level every 8 waves), every 5th wave has a leader. First wave, number of enemies, pause, distance and healing after a wave can be set. The best wave is saved. Ends with the button, when the dragon dies or the area changes |

| JetMan next to the waiting dragon | JetMan |
|---|---|
| ![](screenshots/iotd_trainer_jetman-01.jpg) | ![](screenshots/iotd_trainer_jetman-02.jpg) |

### Network games
While a network game runs ([NetWing](https://github.com/o0ro/iotd-o0ro-NetWing), host or client), functions that would only change the world on one PC are locked: travel, town, time of day, game speed, spawn, copy target, build lair, target level and the MODES tab. The menu shows a note; settings stay saved and apply again in single player. Cheats for the own dragon, damage, kill, freeze and convert keep working. `[Network] Guard=0` in `roar.ini` switches the guard off.


### Debug page (DBG)
Detailed log in `roar.log` (targets, combat, effects, keys, spawn, spells) and DirectSound timing. Off by default; version, hooks and errors are always logged.

<p align="center"><img src="screenshots/iotd_trainer_menu_tab_debug.png" width="500" alt="Debug page"></p>


## Files
| File | Purpose |
|---|---|
| `roar.dll` | The trainer (game folder) |
| `roar_trainer-mod/roar.ini` | Settings (created by the trainer) |
| `roar_trainer-mod/roar.log` | Log |

### Settings (roar.ini)
Sections: `[Trainer]` (Key = virtual key code to open the menu, 33 = Page Up), `[Overlay]` (last tab), `[Cheats]`, `[Combat]`, `[Spells]`, `[World]`, `[Spawn]`, `[Modes]`, `[Waves]`, `[Network]`, `[Profile1..4]`, `[Debug]`. Since v0.79 the sections `[Keys]`, `[AutoTarget]`, `[Buffs]`, `[Difficulty]` and `[Statistics]` are no longer used (ScaleUp has its own `scaleup.ini`). Everything can be changed in the in-game menu; INI files from versions before 0.59 (German names) are converted automatically.

### How it is loaded
`DSOUND.dll` is not removed. `roar.dll` works as a proxy and loads the real one itself, so the game sound works as before:

```
Original:  TheIOfTheDragon.exe -> DSOUND.dll
Modded:    TheIOfTheDragon.exe -> roar.dll -> dsound.dll
```

The real `dsound.dll` comes from the Windows system folder, or from the game folder if a `dsound.dll` is placed there.

## Build

Requires LLVM (clang + lld) and a Bash shell (e.g. Git Bash):

```sh
cd src
MSYS_NO_PATHCONV=1 PATH="$PATH:/c/Program Files/LLVM/bin" sh build.sh
```

Output: `src/out/roar.dll` → copy it into the game folder.

## Changelog

See [CHANGELOG.md](CHANGELOG.md).

## License

© 2026 [**o0ro**](https://github.com/o0ro) – [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)

- You may share and modify this work **with credit to [o0ro](https://github.com/o0ro)** and a link to this repository.
- **No commercial use.**
- Modified versions must use the same license.

"The I of the Dragon" and all game files belong to their respective owners. This repository contains no original game files.
