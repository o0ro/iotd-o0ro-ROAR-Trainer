# Changelog – ROAR Trainer (roar.dll)

All notable changes. Newest first. Version numbers before 0.45 were plain build numbers (v1–v44).

## 0.82 – 2026-12-25
- Less work per frame: all 256 keys were asked from Windows in every frame, now only while the trainer key is being changed. Not tested in the game yet.

## 0.81 – 2026-12-25
- New tab MODES (`[Overlay] TabOrder=3`, the saved tab is converted once). Everything in it is locked in network games. Not tested in the game yet.
- Transform: turns the dragon into one of the units of the SPAWN list, with the same functions the mission script uses. The shape has twice its health, but at least twice the health of the dragon. BACK TO THE DRAGON returns to the old dragon (level, spells and health unchanged). The trainer changes back by itself at half health (the game's own script limit SetMinHPLimit keeps the shape from dying), before saving, before a journey and when a network game starts. If a mission transforms the player at the same time, the stored dragon is put back into the store. `[Modes] Shape`.
- JetMan: switches to the hidden developer figure of the game (console command JetMan) next to the dragon: run, look with the mouse, shoot, jet pack, three weapons. The dragon waits and takes no damage. BACK TO THE DRAGON ends it, FETCH THE DRAGON also moves the dragon to JetMan.
- Wave mode: monsters appear in a ring around the dragon, the next wave comes after the last one is dead. The waves get larger, the monsters stronger (types by XP value, higher level every 8 waves), every 5th wave has a leader. First wave, number of enemies, pause, distance and healing after a wave can be set; units that get lost come back into the ring. The best wave is saved. Ends with the button, when the dragon dies and when the area changes. `[Waves] StartWave, Amount, Pause, Distance, HealAfterWave, Best`.
- Hold to fire does nothing while JetMan is active.

## 0.80 – 2026-12-25
- Network game guard: while a network game runs (host or client), functions that would only change the world on one PC are locked: travel to another area, town (level, energy, soul factor), time of day, game speed, spawn, copy target, build lair, target level. The menu shows a note; settings stay saved and apply again in single player. Cheats for the own dragon, damage, kill, freeze and convert keep working. `[Network] Guard=0` in `roar.ini` switches the guard off.

## 0.79 – 2026-12-02
- Removed the quality-of-life functions; they are now in the separate mod ScaleUp (scaleup.dll): no altitude limit, auto target settings, tab DIFFICULTY (presets, damage to player, enemy values, XP reward, invasions, new lairs despite town, lair speed), tab KEYS (keymapper, repair controls), buff display, current mission text, statistics. The DirectInput hooks and the own overlay drawing are gone.
- Kept: all cheats, reserve frames switch (tab SPELLS), lair build (now in tab SPAWN), profiles and the trainer key (tab EXTRA).
- Tabs: DRAGON, COMBAT, TARGET, BUFFS, WORLD, SPAWN, SPELLS, EXTRA (saved tab is converted once, `[Overlay] TabOrder=2`).
- Damage hook 0x43CA9D and soul hook 0x41619C are chainable: if ScaleUp hooked them first, the trainer calls ScaleUp instead of the game, so both mods run together.

## 0.78 – 2026-12-02
- EmberSight single mode (`[Overlay] Mode=0` in `embersight.ini`): Page Up opens and closes the ROAR TRAINER window again. In hub mode nothing changes.

## 0.77 – 2026-12-01
- No longer reads EmberSight state for the game speed: EmberSight pauses the game itself while it is open; the trainer speed setting applies again afterwards.

## 0.76 – 2026-12-01
- The menu is a window of the EmberSight hub (Insert opens EmberSight, button ROAR TRAINER); Page Up no longer opens it while EmberSight is loaded. While EmberSight pauses the game the trainer's game speed setting is not applied.

## 0.75 – 2026-12-01
- The menu runs on EmberSight (`embersight.dll`, shared overlay of all mods): EmberSight draws frame, header (DBG, DE/EN, ZOOM), tabs, footer and cursor and owns the overlay mouse; drawn at native resolution. Position, language and zoom in `embersight-mod\embersight.ini` (shared with all mods); `[Overlay] X/Y/Percent/Language` and `[Trainer] MouseSpeed` in roar.ini are no longer used.
- The trainer no longer creates its own mouse device; the game mouse is blocked by EmberSight while the menu is open. Keymapper keyboard hooks unchanged.
- Without EmberSight (Mod Patcher: EmberSight off) there is no menu; cheats from roar.ini and the buff display keep working.

## 0.74 – 2026-12-01
- DIFFICULTY: new section LAIRS: switch NEW LAIRS DESPITE TOWN (a living town normally stops new lairs in its whole area), pick a lair type and BUILD HERE (next to the dragon), slider LAIR SPEED x1–x10 (build time, production time and respawn delay of all lair types). INI: `[Difficulty] LairsIgnoreTown`, `LairSpeed`.

## 0.73 – 2026-11-30
- DIFFICULTY: new section INVASION for the current area: buttons start a small/medium/big invasion (monsters come from the lairs of a neighbouring area); shows when the next invasion of each size is due and about how many monsters it brings.

## 0.72 – 2026-11-30
- Menu is wider (72 characters) so all 10 tabs fit with gaps; tab DIFFICULTY moved next to SPAWN (saved tab is converted once, `[Overlay] TabOrder=1`).

## 0.71 – 2026-11-30
- New tab DIFFICULTY (global): presets EASY/NORMAL/HARD/NIGHTMARE and sliders 25–1000 % for damage to the player, enemy hit points, attack speed, move speed, regeneration and XP for kills. Applies to all enemies (not own side, no civilians), also newly spawned ones; values changed by buffs are kept. INI: `[Difficulty]`.

## 0.70 – 2026-11-30
- TARGET: new button -1 LEVEL (undoes one level: max HP, regeneration, XP). New button COPY TARGET spawns copies of the targeted unit with the same type and exactly the same XP/level (count and distance from the SPAWN tab).
- SPAWN: new slider LEVEL 1–4: spawned units start at that level. INI: `[Spawn] Level`.

## 0.69 – 2026-11-30
- TARGET: current target shows its level; new buttons +1 LEVEL (STAR) and MAX LEVEL level up the targeted enemy the game's way (more max HP, full heal, more XP when killed). Monsters go up to level 4 (3 stars).

## 0.68 – 2026-11-30
- SPAWN: Silemakh is marked as the end boss of Skarborr in the unit list.

## 0.67 – 2026-11-30
- COMBAT: new switch AUTO FIRE (HOLD KEY) under SPELL RAPIDFIRE: while Space/Tab (aimed fire) or the left mouse button is held, the selected spell is cast again as soon as your dragon is ready. INI: `[Cheats] RapidfireHold`.

## 0.66 – 2026-11-30
- COMBAT: new switch SPELL RAPIDFIRE: the selected spell stays selected after casting, so you can cast it again right away (also charges spells instantly). Own dragon only. INI: `[Cheats] SpellRapidfire`.

## 0.65 – 2026-11-30
- WORLD: game speed 0 % freezes the game like the built-in pause (new slider step after OFF; `-` and `--` go down to 0 %). INI: `[World] GameSpeedPercent=-1`.

## 0.64 – 2026-11-30
- COMBAT: spell range and splash radius go up to x100 (new steps x7.5, x10, x20, x50, x100).

## 0.63 – 2026-11-30
- DRAGON: new slider CLIMB SPEED x1–x10 (`[Cheats] ClimbSpeed`, also stored in profiles). Raises climb/descent acceleration and the maximum vertical speed of your own dragon only.
- Menu is wider (64 instead of 58 characters); tab buttons are taller, sized by their label and have more space between them.

## 0.62 – 2026-11-30
- DRAGON: new switch NO ALTITUDE LIMIT (`[Cheats] NoHeightLimit`, also stored in profiles). Raises the maximum flight height above ground to 5000; switching it off restores the original limit.

## 0.61 – 2026-11-30
- WORLD: time-of-day speed slider goes up to x1000 (new steps x200, x500, x1000).

## 0.60 – 2026-11-30
- Key names are shown in English when the menu language is English (e.g. `PAGE UP` instead of the Windows name `Bild-nach-oben`), so long names no longer overflow the menu.

## 0.59 – 2026-11-30
- roar.ini uses English section and key names (e.g. `[World] DaySpeed`, `[Combat] Damage`, `[Profile1]`). Existing German entries from older versions are taken over automatically on the first start and then removed.
- All source code comments are in English.

## 0.58 – 2026-11-27
- WORLD: time-of-day speed slider (STOP, x0.5, x1, x2, x3, x5, x10, x20, x50, x100) replaces the FREEZE switch. Jumps of 1 hour or more (e.g. "set time") are not scaled.
- INI: `[World] DaySpeed` (index). An old freeze setting is taken over as STOP.

## 0.57 – 2026-11-27
- WORLD: game speed adjustable in 1 % steps (1–1000 %), buttons `--` `-` `+` `++` (±10 / ±1); the slider snaps to preset steps.
- INI: `[World] GameSpeedPercent` (the old index value is converted).

## 0.56 – 2026-11-27
- WORLD: game speed OFF / 10–1000 %. Overrides the game's own +/- speed keys while not OFF. The value is also stored in savegames.

## 0.55 – 2026-11-27
- Free camera moved to the graphics mod (dragon_gfx) and removed from the trainer.

## 0.54 – 2026-11-27
- Free camera: left/right fixed, mouse look via the camera angles, movement in view direction.

## 0.53 – 2026-11-27
- EXTRA: free camera (own key, default Page Down): WASD/QE/mouse, Shift ×4, mouse wheel = speed; game input blocked while active.

## 0.52 – 2026-11-26
- DRAGON: flight speed up to ×20 (×1 / 1.5 / 2 / 3 / 5 / 7.5 / 10 / 15 / 20).

## 0.51 – 2026-11-26
- New tab EXTRA: profiles 1–4 (save/load cheat combinations, renamable) and statistics (kills, souls, soul energy, play time; session and total).
- WORLD: travel to another area, time of day (set / freeze).
- DRAGON: flight speed factor.

## 0.50 – 2026-11-26
- Debug page (header button DBG): detail log and DirectSound timing, both off by default.

## 0.49 – 2026-11-26
- Town: DOWNGRADE button (level −1, buildings are synchronised, energy set to the start of the new level).

## 0.46 – 0.48 – 2026-11-26
- KEYS: the key that opens the trainer can be changed (ESC cancels); footer shows the current key.
- WORLD: section renamed to "Detection buffs (monsters, lairs, mission)" with ALWAYS ON / CAST NOW.
- Remaining German-only text translated.

## 0.45 – 2026-11-26
- Menu reorganised into 8 tabs: DRAGON, COMBAT, TARGET, BUFFS, WORLD, SPAWN, SPELLS, KEYS.

## v40 – v44 – 2026-11-26
- Kill / freeze enemies in a radius around the player; convert target the game's own way (fixes a crash in v40).
- Buff display: one line per effect, known spell combinations merged, columns when the list gets long.
- WORLD: current quest text and target area(s), shown green when you are there.
- Performance: memory checks are cached, mission scan only every 2 s (fixes ~100 ms stutter every second).

## v31 – v39 – 2026-11-26
- Mission targets with teleport: from the game's DetectMission markers and active script events (all areas).
- Several fixes for mission target detection (dead/alive check) and a crash when playing as Hunter.
- "Reveal map" button (DetectMission / DetectLairs / DetectMonsters).

## v29 – v30 – 2026-11-25 / 26
- New tab COMBAT: damage ×, one-hit, range and area ×, kill / freeze / convert target; buffs: freeze, duration ×, debuff immunity, dispel, cast buff.
- Fix: range/area multipliers now apply to the spell objects.

## v24 – v28 – 2026-11-25
- Buff display (name and remaining time of active effects).
- Reserve frames for spell slots.
- English language (DE/EN switch).

## v20 – v23 – 2026-11-25
- Menu with tabs and zoom.
- Spawn enemies (unit type, count, distance; ring around the dragon).
- Auto target adjustable (mode, range, near radius, angle, minimum distance).
- DirectSound timing measurement (diagnostics for the graphics mod).

## v17 – v19 – 2026-11-24
- Town upgrade and town energy button; soul energy factor.
- Spell / attack speed (works like the Rage spell).

## v1 – v16 – 2026-11-23 / 24
- First version: roar.dll is loaded instead of DSOUND.dll and draws an in-game overlay (Page Up).
- Godmode, infinite firepower, full charge, XP and skill points, crystals.
- Saved positions (memory only), instant spells, max. stamina, never hungry, view direction, spell list add/remove.
- Keymapper for spells and weapons 1–3 (DirectInput action mapping), "repair controls" for broken saved key maps.
