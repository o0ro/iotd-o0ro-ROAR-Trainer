# ROAR Trainer – The I of the Dragon

In-game trainer for **The I of the Dragon** (`roar.dll`). Press **Page Up** to open the menu (key can be changed).

## Features
- **Dragon:** god mode, max stamina, never hungry, flight speed ×1–×20, give XP / skill points, crystals
- **Combat:** unlimited firepower, spells instantly charged, damage ×, one-hit kills, range / area ×
- **Target:** auto-aim, kill / freeze / convert target, area actions around the dragon
- **Buffs:** freeze buffs, duration ×, debuff immunity, buff display
- **World:** save positions, travel, mission targets + teleport, time of day, game speed, city energy
- **Spawn enemies**, spell lists, key mapper, profiles, statistics
- English / German

## Requirements
- **The I of the Dragon – English Steam version.** Other versions are not supported.
- **[o0ro Modpatcher](https://github.com/o0ro/The-I-of-the-Dragon---o0ro-Modpatcher) – required for installation.** It patches the game EXE so the mod is loaded.

## Installation
1. Extract the release ZIP (`roar.dll`) into the game folder.
2. Run the **o0ro Modpatcher** and enable **Roar Trainer** (it makes the game load `roar.dll` instead of `DSOUND.dll`).
3. On the first start the trainer creates the folder `roar_trainer-mod` with `roar.ini` (settings) and `roar.log`.

The Modpatcher makes a backup of `TheIOfTheDragon.exe` before every change.

### How it is loaded
`DSOUND.dll` is not removed. `roar.dll` works as a proxy and loads the real one itself, so the game sound works as before:

```
Original:  TheIOfTheDragon.exe -> DSOUND.dll
Modded:    TheIOfTheDragon.exe -> roar.dll -> dsound.dll
```

The real `dsound.dll` comes from the Windows system folder, or from the game folder if a `dsound.dll` is placed there.

## Settings (roar.ini)

Sections: `[Trainer]` (Key = virtual key code to open the menu, 33 = Page Up), `[Overlay]`, `[Cheats]`, `[Combat]`, `[AutoTarget]`, `[Buffs]`, `[Spells]`, `[World]`, `[Spawn]`, `[Keys]`, `[Profile1..4]`, `[Statistics]`, `[Debug]`. Everything can be changed in the in-game menu; INI files from versions before 0.59 (German names) are converted automatically.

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
