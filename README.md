# ROAR Trainer – The I of the Dragon

In-game trainer for **The I of the Dragon** (`roar.dll`): god mode, combat and spell cheats, auto target, buff control, travel and teleport, time of day and game speed, enemy spawner, key mapper and profiles. Press **Page Up** in game to open the trainer (key can be changed).

## Requirements
- **The I of the Dragon – English Steam version.** Other versions are not supported.
- **[o0ro Modpatcher](https://github.com/o0ro/iotd-o0ro-Modpatcher) – required for installation.** It patches the game EXE so the mod is loaded.
- Works together with the [Dragon GFX](https://github.com/o0ro/iotd-o0ro-Dragon-GFX) graphics mod.

## Installation
1. Extract the release ZIP (`roar.dll`) into the game folder.
2. Run the **o0ro Modpatcher** and enable **Roar Trainer** (it makes the game load `roar.dll` instead of `DSOUND.dll`).
3. Start the game and press **Page Up**. On the first start the trainer creates the folder `roar_trainer-mod` with `roar.ini` (settings) and `roar.log`.

The Modpatcher makes a backup of `TheIOfTheDragon.exe` before every change.

## Usage
- **Page Up** opens and closes the trainer (changeable in the KEYS tab).
- Drag the header to move the window. Header buttons: **DE / EN** (language), **ZOOM − / +** (size), **DBG** (debug page).
- All switches and sliders are saved in `roar.ini` and restored on the next start.
- Most functions need an active dragon (a loaded level).

## Functions

### DRAGON
| Function | Description |
|---|---|
| Status | Level, XP, stamina, food, reserve and charge of your dragon |
| God mode | Infinite HP |
| Max. stamina | Stamina never drops |
| Never hungry | Food stays full |
| No altitude limit | Fly higher than the game allows |
| Flight speed | ×1 – ×20 |
| Climb speed | ×1 – ×10 (climb / descent acceleration and max. vertical speed) |
| Experience | Give XP (adjustable amount) |
| Skill points | Give skill points (adjustable amount) |
| Crystals | Add red, green or blue crystals, +1 or fill up |
| Spell slot | Add a spell slot (up to the maximum of 12) |

### COMBAT
| Function | Description |
|---|---|
| Infinite fire power | Breath attack never runs out |
| Always full charge | Charge stays at maximum |
| Spells charge instantly | No charge time for spells |
| Spell / attack speed | Faster casting and attacks (rage) |
| One hit kill | Your own attacks kill with one hit |
| Damage | Damage multiplier |
| Spell range | ×1 – ×100 |
| Splash radius | ×1 – ×100 |

### TARGET
| Function | Description |
|---|---|
| Auto target | Picks the target with the game's target key. Modes: standard (view direction), nearest first, farthest first, strongest (most HP), weakest (least HP) |
| Range, near radius, view angle, min. distance | Fine-tune which enemies the auto target picks (or leave at game default) |
| Current target | Name, HP and distance; **kill**, **freeze** or **convert** it |
| Area | Kill or freeze all enemies in a radius around the dragon (civilians are spared) |

### BUFFS
| Function | Description |
|---|---|
| Freeze own buffs | Buffs do not run out |
| Debuff immunity | Negative effects are blocked |
| Buff duration | Multiplier for the duration of your buffs |
| Dispel debuffs | Removes all negative effects now |
| Cast buff | Cast any buff on your dragon |
| Buff display | Shows the remaining time of your buffs in game; position and size adjustable |

### WORLD
| Function | Description |
|---|---|
| Positions | 3 save / load slots for your position (current level only) |
| Travel | Travel to another area without flying there |
| Current mission | Mission text and target area |
| Mission targets | Number of targets, teleport to the nearest one |
| Detection buffs | Reveal monsters, lairs and mission targets – always on or cast now |
| Time of day | Show current time and day, set a time, day speed STOP / ×0.5 – ×1000 |
| Game speed | 0 % (frozen, like pause) – 1000 % in 1 % steps |
| Town | Level and energy of the town in this level: fill energy, upgrade, downgrade, give energy, soul energy multiplier on delivery |

### SPAWN
| Function | Description |
|---|---|
| Select unit | List of all units, with pages |
| Count, distance | How many and how far from the dragon |
| Spawn | Units appear in a ring around the dragon |

### SPELLS
| Function | Description |
|---|---|
| Spell lists | Give (+) or remove (−) spells: red, blue, black, enemy and other spells (the last two are experimental) |
| Reserve frames | Prevents extra empty spell frames in the reserve |

### KEYS
| Function | Description |
|---|---|
| Trainer key | Change the key that opens the trainer (default **Page Up**) |
| Key mapper | Remap spell and weapon keys; a key that is already in use gets swapped. Reset single keys or all |
| Repair controls | Restores the game's default key bindings |

### EXTRA
| Function | Description |
|---|---|
| Profiles 1–4 | Save and load combinations of switches and sliders. Names can be set in `roar.ini` (`[Profile1..4] Name=`) |
| Statistics | Kills by the dragon, souls delivered, soul energy and play time – per session and total; reset button |

### Debug page (DBG)
Detailed log in `roar.log` (targets, combat, effects, keys, spawn, spells) and DirectSound timing. Off by default; version, hooks and errors are always logged.

## Files
| File | Purpose |
|---|---|
| `roar.dll` | The trainer (game folder) |
| `roar_trainer-mod/roar.ini` | Settings (created by the trainer) |
| `roar_trainer-mod/roar.log` | Log |

### Settings (roar.ini)
Sections: `[Trainer]` (Key = virtual key code to open the menu, 33 = Page Up), `[Overlay]`, `[Cheats]`, `[Combat]`, `[AutoTarget]`, `[Buffs]`, `[Spells]`, `[World]`, `[Spawn]`, `[Keys]`, `[Profile1..4]`, `[Statistics]`, `[Debug]`. Everything can be changed in the in-game menu; INI files from versions before 0.59 (German names) are converted automatically.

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
