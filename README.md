# Shadow Caster Engine (rewrite)

A from-scratch, native Windows engine for the DOS game *Shadow Caster*. This branch is a rewrite, started fresh from a written specification of the game's data formats and behavior.

*Shadow Caster* (1993) is a first-person role-playing game developed by Raven Software and published by Origin Systems. See [Wikipedia: ShadowCaster](https://en.wikipedia.org/wiki/ShadowCaster) for details. This is an unofficial fan project and has no connection to the original developers or publisher.

- **No game data is included.** You need your own copy of the DOS CD-ROM version. Point the engine at its data folder with `--data`. The folder must contain `SHADOW.LIB`, `CD_CASTR.DAT` and `HD_CASTR.DAT`.
- The code is written from scratch and does not copy code from the original game or from other engines.
- Since this engine is attempting to reproduce the original code without using it directly, there may be some slight differences.

## Status

Early development, and **not a playable game**. This is a walking and rendering test only.

Working:

- loading levels from `SHADOW.LIB` (all 23 maps)
- walls, floors, ceilings, sloped surfaces and the sky
- light levels and animated walls and floors
- walking, turning and strafing in first person
- switching between maps, and a noclip mode for looking around

Not implemented yet:

- doors, objects, items, enemies and combat
- HUD, menus, scripts, stairs and level transitions
- sound and music
- save and load

Wall collision is a temporary placeholder and does not follow the original game.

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
scengine.exe --data <folder with SHADOW.LIB> [--map ruinsa] [--start x,y[,dir]] [--view WxH] [--scale n]
```

- `--data <folder>`: your DOS game folder (required)
- `--map <name>`: level to load (default `ruinsa`)
- `--start x,y[,dir]`: start cell and facing, for example `--start 1,6,0`. Needed for maps that have no default arrival cell
- `--view WxH`: size of the 3D view
- `--scale n`: window scale
- `--shot out.ppm`: render one frame to a file and exit

## Keys

| Key | Action |
|---|---|
| Arrows, numpad 8 / 2 | forward / back |
| Arrows, numpad 4 / 6 | turn left / right |
| Numpad 1 / 3 | strafe left / right |
| Numpad 7 / 9 | forward and turn left / right |
| N | toggle noclip |
| `[` / `]` | previous / next map |
| Esc | quit |

## License

Not decided yet. Until a license is chosen, please do not copy, reuse, or redistribute this code.

*Shadow Caster and related names are trademarks of their respective owners. This project is not affiliated with or endorsed by them.*
