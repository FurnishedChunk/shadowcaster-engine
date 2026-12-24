# Shadow Caster Engine

A from-scratch, native Windows engine for the DOS game *Shadow Caster*. It is written from a specification of the game's data formats and behavior.

*Shadow Caster* (1993) is a first-person role-playing game developed by Raven Software and published by Origin Systems. See [Wikipedia: ShadowCaster](https://en.wikipedia.org/wiki/ShadowCaster) for details. This is an unofficial fan project and has no connection to the original developers or publisher.

- **No game data is included.** You need your own copy of the DOS CD-ROM version. See [Game data](#game-data).
- The code is written from scratch and does not copy code from the original game or from other engines.
- The goal is to reproduce the original behavior first, including most of its quirks. Clear bugs are fixed, and every fix is listed in [Original game bugs fixed](#original-game-bugs-fixed).

## Status

In development, and **not playable from start to finish yet**. You can explore the levels and fight with your bare hands, but weapons do not work yet, and there is no sound and no saved games.

Working:

- all 23 maps, with walls, floors, ceilings, slopes, sky, light levels and animated textures
- walking, turning and strafing, with collision against walls, doors and objects
- doors, map objects and obelisks
- the enemies of every map: they notice you, follow your trail, patrol, wander and attack up close
- fighting with bare hands in every form, defeating enemies, the items they drop, and experience
- the status screen (both layouts), messages and the options page
- picking up, dropping and throwing items, inventory slots, and health and power items
- morphing into all six forms, each with its own speed, eye height and health, including the two flying forms
- water and diving, lava, mud, acid, quicksand, shock floors and mana springs
- death and starting a new game
- moving between maps, with each map remembering its state while the game is running
- some of the level scripts, and the movies between chapters (without sound)

Not implemented yet:

- weapons, attack wands and the skills of each form, and enemy spells
- sound and music
- save and load
- the automap and the inventory list page
- the remaining script commands, so some puzzles and events do not work yet
- walking with the mouse
- the title, introduction and ending movies

## Original game bugs fixed

These are bugs in the original game that this engine fixes. The fixes are always on.

| Bug in the original game | In this engine |
|---|---|
| The game can freeze after a thrown item is picked up and put down again. If you stand near the edge of a map cell and throw to the side, the item stays registered in your cell. Putting it down in that cell and then walking freezes the game. | An item is only ever registered in one cell, so this freeze cannot happen. |
| If you die on lava and start a new game, lava stops working: it no longer hurts you or slows you down. Acid, mud and mana springs have the same problem, and so can water and quicksand. | Special floors work normally in every new game. |
| Leaving a map while one of these floors, or a shock floor, is affecting you stops that kind of floor from working on the next map. | Special floors keep working after you change maps. |
| Leaving a map while slowed down by mud or lava leaves you walking backward and strafing slowly. | Your speed is restored when you change maps. |
| Some teleporters expect a movie to start where you arrive. If you reach one of them again after its movie has played, the loading picture and its colors stay on the screen. | The normal screen and colors come back. |
| If you morph in the middle of a punch, your next punch as a human cannot hit anything. | Every punch can hit. |

Other quirks of the original are kept on purpose.

### Other differences

- After a movie between chapters, the game simply continues. The original restarts itself and reloads a save slot.
- Rising and diving in water is shown at your monitor's refresh rate, so the speed can differ from the original.

## Game data

Put `scengine.exe` and `SDL2.dll` in your DOS game folder and run `scengine.exe`. To keep the engine in a different folder, point it at the game folder with `--data` instead.

These files are required:

- `SHADOW.LIB`
- `CD_CASTR.DAT`
- `HD_CASTR.DAT`
- `itemtype.nfo`

The movie files (`ZARDAZ.DAT`, `WOLF.DAT` and so on) are optional. If one is missing, that movie is skipped.

`Raven.exe`, the original game program, is also optional. The engine never runs it. It only reads the text of the credits book from it. Without the file, the book is skipped.

The engine keeps the state of visited maps in a `save` folder next to `scengine.exe`. This is not a saved game: it is cleared every time the engine starts. The original game's files and saved games are not changed.

## Requirements

- CMake 3.16 or newer
- A C++17 compiler
- SDL2 (installed with vcpkg from `vcpkg.json`)

## Build

Windows (with vcpkg):

```
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build --config Release
```

A build is also produced by GitHub Actions. Open the latest successful run of the `build` workflow and download the `scengine-windows` artifact. It contains `scengine.exe` and `SDL2.dll`.

## Run

```
scengine.exe [--data <game folder>] [--map ruinsa] [--start x,y[,dir]] [--scale n]
```

- `--data <folder>`: your DOS game folder. Not needed if `scengine.exe` is in that folder
- `--map <name>`: level to load (default `ruinsa`)
- `--start x,y[,dir]`: start cell and facing, for example `--start 1,6,0`. Required for `ruinawat`, `ruinbwat`, `waterobe` and `vestebld`
- `--scale n`: window scale (default 4)

For development:

- `--view WxH`: show only the 3D view at this size, without the status screen
- `--shot out.ppm`: render one frame to a file and exit
- `--movie <name>`: play one movie and exit, for example `--movie zardaz`

## Controls

| Key | Action |
|---|---|
| Up / Down, 8 / 2 | forward / back |
| Left / Right, 4 / 6 | turn left / right |
| End / Page Down, 1 / 3 | strafe left / right |
| Home / Page Up, 7 / 9 | forward while turning left / right |
| `=` or `+` / `-` | move up / down when swimming or flying; surface / dive in water |
| O | same as a right click with no hand selected |
| Tab | switch between the two screen layouts |
| F1 | options page |
| F3 / F4 | select hand 1 / 2 |
| F5 / F6 | select skill 1 / 2 (the skills do nothing yet) |
| Ctrl+Q, Alt+X | quit, with confirmation |

The number keys work on both the main keyboard and the numeric keypad.

| Mouse | Action |
|---|---|
| Right click in the 3D view | open or close a door, pick up, drop or throw an item, or use the item in the selected hand |
| Left click on the status screen | press buttons, select hands, move items and morph |
| Right click on the face | eat or drink the item on the cursor |
| Left or right click on the strips beside the 3D view | change height when swimming or flying |

Development keys:

| Key | Action |
|---|---|
| N | toggle noclip |
| `[` / `]` | previous / next map |
| F11 | debug options |
| F12 | console. Type `help` for the commands, for example `give 45`, `morph dragon` or `map ruinsb 10 10` |
| Esc | close a menu, or quit without asking |

## License

Not decided yet. Until a license is chosen, please do not copy, reuse, or redistribute this code.

*Shadow Caster and related names are trademarks of their respective owners. This project is not affiliated with or endorsed by them.*
