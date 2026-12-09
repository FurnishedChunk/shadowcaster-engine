# Shadow Caster Engine

A from-scratch, native Windows engine for playing the DOS game *Shadow Caster*.

- **No game data is included.** You need your own copy of the DOS version. Point the engine at its data folder with `--data`.
- The engine is written from scratch. It does not use code from the original game's executable or from other engines or ports.

## Status

Early development. The engine can currently:

- load levels, including walls, floors, ceilings, and the sky
- walk around in first person, with doors, objects, and items
- show the in-game HUD (3D view, inventory, status)

Not implemented yet: enemies, combat, transformation, game scripts, stairs and level transitions, save/load, and the main menu.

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
- `--walk <level>`: start walking in the given level, for example `ruinsa`
- `--map <file>`: load a level from a map file instead of the game data

## Tests

The test programs are in `tests/`. Each one is a standalone program that links against the engine sources it uses. See the top of each test file for the list.

## License

Not decided yet. Until a license is chosen, please do not copy, reuse, or redistribute this code.

*Shadow Caster and related names are trademarks of their respective owners. This project is not affiliated with or endorsed by them.*
