# Shadow Caster Engine

A from-scratch, native Windows engine for playing the DOS game *Shadow Caster*.

*Shadow Caster* (1993) is a first-person role-playing game developed by Raven Software and published by Origin Systems. See [Wikipedia: ShadowCaster](https://en.wikipedia.org/wiki/ShadowCaster) for details. This is an unofficial fan project and has no connection to the original developers or publisher.

- **No game data is included.** You need your own copy of the DOS version. Point the engine at its data folder with `--data`.
- The engine is written from scratch. It does not use code from the original game's executable or from other engines or ports.

## Supported versions

- **DOS CD-ROM version only.** The floppy version and the PC-98 version are not supported.

## Status

Early development. This is **not yet a playable game**: there are no enemies, no combat, and no game progression. The engine can currently:

- load levels, including walls, floors, ceilings, and the sky
- walk around in first person, with doors, objects, and items
- show the in-game HUD (3D view, inventory, status) in the two screen layouts
- show the options screen (F1). "New game" restarts the first level, and "Back" returns to the game

Not implemented yet:

- enemies and combat
- game scripts, stairs, and level transitions
- save and load (the "resume" button is greyed out)
- transformation during normal play (only debug keys are available)
- sound and music
- the other options: save, sound, music, quit, and brightness are greyed out

## Download (Windows build)

A ready-to-run Windows build is produced by GitHub Actions:

1. Open the [build workflow](https://github.com/FurnishedChunk/shadowcaster-engine/actions/workflows/build.yml).
2. Click the latest successful run.
3. Under **Artifacts**, download `scengine-windows`. It contains `scengine.exe` and `SDL2.dll`.

You need to be signed in to GitHub to download artifacts. The game data is not included, so you still need `--data`.

## Requirements

- CMake 3.16 or newer
- A C++17 compiler
- SDL2 (development package)

## Build

Linux:

```
cmake -S . -B build
cmake --build build
```

Windows (with vcpkg):

```
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

## Run

```
./build/scengine --data /path/to/your/SHADOWCD --walk ruinsa
```

- `--data <folder>`: the folder with your DOS game files (required)
- `--walk <level>`: start walking in the given level, for example `ruinsa`. A path to a `.map` file also works (it has no doors or items)
- `--map <level or file>`: show the top-down view of a level instead of walking

In the game, press F1 to open the options screen.

## Tests

The test programs are in `tests/`. Each one is a standalone program that links against the engine sources it uses. See the top of each test file for the list.

## License

Not decided yet. Until a license is chosen, please do not copy, reuse, or redistribute this code.

*Shadow Caster and related names are trademarks of their respective owners. This project is not affiliated with or endorsed by them.*
