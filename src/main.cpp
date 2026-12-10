
#include <SDL.h>
#include <SDL_main.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include "assets.h"
#include "doors.h"
#include "thrown.h"
#include "controls.h"
#include "crashlog.h"
#include "hud.h"
#include "menu.h"
#include "sky.h"
#include "items.h"
#include "player.h"
#include "lib_archive.h"
#include "raycaster.h"
#include "lights.h"
#include "resource_pack.h"
#include "sprites.h"
#include "tilemap.h"

namespace fs = std::filesystem;

namespace {

constexpr const char* kShadowLibName = "SHADOW.LIB";

constexpr int kWalkWidth = 640;
constexpr int kWalkHeight = 400;

struct Options {
    std::string dataDir;
    bool listOnly = false;
    bool listLevels = false;
    std::string hexdumpFile;
    std::string dumpMap;
    std::string showMap;
    std::string walkLevel;
    std::string shotLevel;
    std::string shotOut;
    bool hasStart = false;
    int startX = 0;
    int startY = 0;
    std::string wallName;
};

void printUsage() {
    std::fprintf(stderr,
        "Usage:\n"
        "  scengine --data <folder>                         window without a map\n"
        "  scengine --data <folder> --list                  list files\n"
        "  scengine --data <folder> --hexdump <file>      show the first 256 bytes\n"
        "  scengine --data <folder> --dump-map <name>         print the map as text (e.g. ruinsa)\n"
        "  scengine --data <folder> --map <name>              show the map in a window\n"
        "  scengine --data <folder> --walk <name>             walk in first person (arrow keys, ESC to quit)\n"
        "  scengine --data <folder> --shot <name> <out.ppm>  write one first-person frame\n"
        "  add --start x,y to set the start position in cell coordinates (e.g. --start 0,0)\n"
        "  add --wall <name> to --walk / --shot to put a picture on the walls (e.g. --wall wanim_slimerock)\n");
}

bool parseArgs(int argc, char** argv, Options& opt) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--data") == 0 && i + 1 < argc) {
            opt.dataDir = argv[++i];
        } else if (std::strcmp(argv[i], "--list") == 0) {
            opt.listOnly = true;
        } else if (std::strcmp(argv[i], "--levels") == 0) {
            opt.listLevels = true;
        } else if (std::strcmp(argv[i], "--hexdump") == 0 && i + 1 < argc) {
            opt.hexdumpFile = argv[++i];
        } else if (std::strcmp(argv[i], "--dump-map") == 0 && i + 1 < argc) {
            opt.dumpMap = argv[++i];
        } else if (std::strcmp(argv[i], "--map") == 0 && i + 1 < argc) {
            opt.showMap = argv[++i];
        } else if (std::strcmp(argv[i], "--walk") == 0 && i + 1 < argc) {
            opt.walkLevel = argv[++i];
        } else if (std::strcmp(argv[i], "--shot") == 0 && i + 2 < argc) {
            opt.shotLevel = argv[++i];
            opt.shotOut = argv[++i];
        } else if (std::strcmp(argv[i], "--wall") == 0 && i + 1 < argc) {
            opt.wallName = argv[++i];
        } else if (std::strcmp(argv[i], "--start") == 0 && i + 1 < argc) {
            if (std::sscanf(argv[++i], "%d,%d", &opt.startX, &opt.startY) != 2) {
                std::fprintf(stderr, "--start must be given as x,y (e.g. 6,2)\n");
                return false;
            }
            opt.hasStart = true;
        } else {
            std::fprintf(stderr, "unknown argument: %s\n", argv[i]);
            return false;
        }
    }
    return !opt.dataDir.empty();
}

void showErrorBox(const std::string& text) {
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    std::wstring wide(n > 0 ? static_cast<size_t>(n) : 0, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide.data(), n);
    MessageBoxW(nullptr, wide.c_str(), L"Shadow Caster Engine", MB_OK | MB_ICONERROR);
#else
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Shadow Caster Engine", text.c_str(), nullptr);
#endif
}

#ifdef SCENGINE_DEBUG_SKIP_DATA_CHECK

constexpr bool kPicturesOptional = true;
#else
constexpr bool kPicturesOptional = false;
#endif
constexpr std::uintmax_t kCdShadowLibSize = 595026;
constexpr int kCdShadowLibCount = 162;

bool checkDataFolder(const std::string& dir, std::string& message) {
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) {
        message = "Data folder not found.\n" + dir;
        return false;
    }
#ifdef SCENGINE_DEBUG_SKIP_DATA_CHECK

    std::printf("debug build: data file checks skipped\n");
    return true;
#else
    for (const char* name : {kShadowLibName, "CD_CASTR.DAT", "HD_CASTR.DAT"}) {
        if (!fs::is_regular_file(fs::path(dir) / name, ec)) {
            message = std::string("File not found: ") + name +
                      "\n\nPlease check the data folder.\n" + dir;
            return false;
        }
    }

    const fs::path libPath = fs::path(dir) / kShadowLibName;
    const std::uintmax_t size = fs::file_size(libPath, ec);
    int count = -1;
    std::ifstream lib(libPath, std::ios::binary);
    if (lib && size >= 2) {
        lib.seekg(-2, std::ios::end);
        unsigned char b[2] = {0, 0};
        lib.read(reinterpret_cast<char*>(b), 2);
        count = static_cast<int16_t>(static_cast<uint16_t>(b[0] | (b[1] << 8)));
    }
    if (size != kCdShadowLibSize || count != kCdShadowLibCount) {
        message = "SHADOW.LIB is not the CD version.\n\nFloppy and PC98 versions are not supported.\nPlease specify the CD version data folder.";
        return false;
    }
    return true;
#endif
}

int listDataFiles(const std::string& dir) {
    std::vector<fs::directory_entry> files;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (entry.is_regular_file(ec)) files.push_back(entry);
    }
    std::sort(files.begin(), files.end(),
              [](const fs::directory_entry& a, const fs::directory_entry& b) {
                  return a.path().filename().string() < b.path().filename().string();
              });
    std::uintmax_t total = 0;
    for (const auto& f : files) {
        std::uintmax_t size = f.file_size(ec);
        total += size;
        std::printf("%12ju  %s\n", static_cast<uintmax_t>(size),
                    f.path().filename().string().c_str());
    }
    std::printf("---\n%zu files, total %ju bytes\n", files.size(), total);
    return 0;
}

int hexdumpFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        std::fprintf(stderr, "cannot open file: %s\n", path.c_str());
        return 1;
    }
    unsigned char buf[256];
    in.read(reinterpret_cast<char*>(buf), sizeof(buf));
    std::streamsize n = in.gcount();
    for (std::streamsize off = 0; off < n; off += 16) {
        std::printf("%06llx  ", static_cast<unsigned long long>(off));
        for (std::streamsize i = 0; i < 16; ++i) {
            if (off + i < n) std::printf("%02x ", buf[off + i]);
            else std::printf("   ");
        }
        std::printf(" ");
        for (std::streamsize i = 0; i < 16 && off + i < n; ++i) {
            unsigned char c = buf[off + i];
            std::putchar((c >= 0x20 && c < 0x7f) ? c : '.');
        }
        std::putchar('\n');
    }
    return 0;
}

bool loadLevelMap(const std::string& dataDir, const std::string& levelName, TileMap& map, std::string* err) {
    LibArchive lib;
    std::string libPath = (fs::path(dataDir) / kShadowLibName).string();
    if (!lib.open(libPath, err)) return false;
    if (!loadTileMap(lib, levelName + ".map", map, err)) return false;
    map.indoor = !levelLight(levelName).outdoor;
    return true;
}

int dumpMap(const std::string& dataDir, const std::string& levelName) {
    TileMap map;
    std::string err;
    if (!loadLevelMap(dataDir, levelName, map, &err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    for (int y = 0; y < TileMap::kHeight; ++y) {
        for (int x = 0; x < TileMap::kWidth; ++x) {
            uint16_t v = map.at(x, y);
            char c;
            if (v == 1) c = '.';
            else if (v == 99) c = '#';
            else if (v == 100) c = ':';
            else c = "0123456789abcdef"[v & 0xf];
            std::putchar(c);
        }
        std::putchar('\n');
    }
    return 0;
}

std::vector<uint8_t> readLightTable(const std::string& dataDir, const std::string& levelName) {
    std::vector<uint8_t> table;
    std::string err;
    if (!loadLightTable(dataDir, levelLight(levelName).lightKind, table, &err)) {
        std::fprintf(stderr, "light table: %s\n", err.c_str());
        table.clear();
    }
    return table;
}

SkyStyle makeSkyStyle(const std::string& levelName, const SkyPics* sky, int dir) {
    const LevelLight ll = levelLight(levelName);
    SkyStyle s;
    s.outdoor = ll.outdoor;
    s.lightKind = ll.lightKind;
    s.fill = fillForLight(ll.lightKind);
    s.pics = sky;
    s.dir = dir;
    return s;
}

struct Assets {
    Palette pal;
    WallSet walls;
    FlatSet flats;
    WallTexture overrideTex;
    std::map<uint32_t, WallTexture> doorArts;
    bool ok = false;
};

bool loadAssets(const std::string& dataDir, const TileMap& map, const std::string& overrideName,
                const std::vector<Door>& doors, Assets& a, std::string* err) {
#ifdef SCENGINE_DEBUG_SKIP_DATA_CHECK

    std::error_code pec;
    if (!fs::is_regular_file(fs::path(dataDir) / "HD_CASTR.DAT", pec) ||
        !fs::is_regular_file(fs::path(dataDir) / "CD_CASTR.DAT", pec)) {
        std::printf("debug build: picture files missing, running without textures\n");
        return true;
    }
#endif
    ResourcePack hd, cd;
    if (!hd.open((fs::path(dataDir) / "HD_CASTR.DAT").string(), err)) return false;
    if (!cd.open((fs::path(dataDir) / "CD_CASTR.DAT").string(), err)) return false;
    if (!loadPalette(hd, a.pal, err)) return false;

    std::set<uint16_t> values;
    for (uint16_t v : map.wallE) if (v != 0) values.insert(v);
    for (uint16_t v : map.wallG) if (v != 0) values.insert(v);
    for (uint16_t v : values) {
        WallTexture t;
        if (!loadWallTexture(cd, std::to_string(v), t, err)) return false;
        a.walls.byValue[v] = std::move(t);
    }
    std::set<uint16_t> floorValues;
    for (uint16_t v : map.cells) if (v != 0 && v != 1) floorValues.insert(v);
    for (uint16_t v : map.ceilingValue) if (v != 0) floorValues.insert(v);
    for (uint16_t v : floorValues) {
        std::vector<uint8_t> px;
        if (!loadFlatTexture(cd, v, px, err)) return false;
        a.flats.byValue[v] = std::move(px);
    }
    std::set<uint32_t> pictures;
    for (const auto& d : doors) pictures.insert(d.picture);
    for (uint32_t p : pictures) {
        WallTexture t;
        if (!loadDoorTexture(cd, p, t, err)) return false;
        a.doorArts[p] = std::move(t);
    }
    if (!overrideName.empty()) {
        if (!loadWallTexture(cd, overrideName, a.overrideTex, err)) return false;
        a.walls.override = &a.overrideTex;
    }
    a.ok = true;
    return true;
}

bool loadLevelDoors(const std::string& dataDir, const std::string& levelName, std::vector<Door>& doors, std::string* err) {
    LibArchive lib;
    std::string libPath = (fs::path(dataDir) / kShadowLibName).string();
    if (!lib.open(libPath, err)) return false;
    return loadDoors(lib, levelName + ".dor", doors, err);
}

Player makeStart(const TileMap& map, const Options& opt) {
    Player p = fixedStartPlayer();
    if (opt.hasStart) {
        p.x = opt.startX + 0.5;
        p.y = opt.startY + 0.5;
    }
    if (map.solid(static_cast<int>(p.x), static_cast<int>(p.y)))
        std::printf("warning: start cell (%d,%d) is solid; the spec does not say where to start here\n",
                    static_cast<int>(p.x), static_cast<int>(p.y));
    return p;
}

std::vector<std::string> listLevelNames(const std::string& dataDir) {
    std::vector<std::string> names;
    LibArchive lib;
    std::string err;
    if (!lib.open((fs::path(dataDir) / kShadowLibName).string(), &err)) return names;
    for (const auto& e : lib.entries()) {
        const std::string& n = e.name;
        if (n.size() > 4 && n.compare(n.size() - 4, 4, ".map") == 0) names.push_back(n.substr(0, n.size() - 4));
    }
    std::sort(names.begin(), names.end());
    return names;
}

SDL_Color cellColor(uint16_t v) {
    if (v == 1) return SDL_Color{60, 60, 60, 255};
    if (v == 99) return SDL_Color{150, 90, 40, 255};
    if (v == 100) return SDL_Color{120, 70, 30, 255};
    return SDL_Color{90, 140, 200, 255};
}

int showTopView(const std::string& dataDir, const std::string& levelName, const Options& opt) {
    TileMap map;
    std::string err;

    const bool isFile = std::filesystem::is_regular_file(levelName);
    const bool loaded = isFile ? loadTileMapFile(levelName, map, &err) : loadLevelMap(dataDir, levelName, map, &err);
    if (!loaded) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    const int cell = 16;
    const Player start = makeStart(map, opt);
    SDL_Window* window = SDL_CreateWindow(
        ("Shadow Caster Engine (dev) - " + levelName).c_str(),
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        TileMap::kWidth * cell, TileMap::kHeight * cell, SDL_WINDOW_SHOWN);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED) : nullptr;
    if (!renderer) {
        std::fprintf(stderr, "window creation failed: %s\n", SDL_GetError());
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    bool running = true;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE) running = false;
        }
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        for (int y = 0; y < TileMap::kHeight; ++y) {
            for (int x = 0; x < TileMap::kWidth; ++x) {
                SDL_Color c = cellColor(map.at(x, y));
                SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
                SDL_Rect r{x * cell, y * cell, cell, cell};
                SDL_RenderFillRect(renderer, &r);
            }
        }

        SDL_Rect mark{static_cast<int>(start.x * cell) - 4, static_cast<int>(start.y * cell) - 4, 8, 8};
        SDL_SetRenderDrawColor(renderer, 255, 40, 40, 255);
        SDL_RenderFillRect(renderer, &mark);
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderDrawLine(renderer, static_cast<int>(start.x * cell), static_cast<int>(start.y * cell),
                           static_cast<int>((start.x + std::cos(start.angle) * 1.5) * cell),
                           static_cast<int>((start.y + std::sin(start.angle) * 1.5) * cell));
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

int walkLevel(const std::string& dataDir, const std::string& levelName, const Options& opt) {
    const std::vector<std::string> levels = listLevelNames(dataDir);
    size_t levelIndex = 0;
    for (size_t i = 0; i < levels.size(); ++i) if (levels[i] == levelName) levelIndex = i;

    TileMap map;
    Player player;
    std::vector<Door> doors;
    std::vector<LevelItem> levelItems;
    std::vector<ItemType> itemTypes;
    SpriteSet itemFloor;
    std::map<int, std::vector<uint8_t>> itemIcons;
    PlayerState ps;
    std::vector<uint8_t> lightTable;
    std::string lightFor;
    Assets assets;
    std::vector<MapObject> objects;
    SpriteSet sprites;
    std::vector<double> wallDepth;
    std::string current;

    LibArchive itemLib;
    std::string itemErr;
    if (!itemLib.open((fs::path(dataDir) / kShadowLibName).string(), &itemErr) ||
        !loadItemTypes(itemLib, itemTypes, &itemErr)) {
        std::fprintf(stderr, "%s\n", itemErr.c_str());
        return 1;
    }
    startPlayer(ps);

    auto headroom = [&](int n) {
        const int cx = static_cast<int>(std::floor(player.x));
        const int cy = static_cast<int>(std::floor(player.y));
        return map.ceilingAt(cx, cy) > map.floorAt(cx, cy) + formBoxHeight(n);
    };

    auto syncEye = [&]() { player.eyeOffset = formBoxHeight(ps.formIndex); };
    if (!loadItemPictures(dataDir, itemTypes, itemFloor, itemIcons, &itemErr)) {
        std::fprintf(stderr, "%s\n", itemErr.c_str());
        if (!kPicturesOptional) return 1;
    }
    SkyPics sky;
    if (!loadSkyPics(dataDir, sky, &itemErr)) {
        std::fprintf(stderr, "%s\n", itemErr.c_str());
        if (!kPicturesOptional) return 1;
    }
    HudAssets hudAssets;
    if (!loadHudAssets(dataDir, hudAssets, &itemErr)) {
        std::fprintf(stderr, "%s\n", itemErr.c_str());
        if (!kPicturesOptional) return 1;
    }

    auto loadLevel = [&](const std::string& name, const Options& useOpt) -> bool {
        std::string err;

        const bool fromFile = fs::is_regular_file(name);
        TileMap m;
        if (!(fromFile ? loadTileMapFile(name, m, &err) : loadLevelMap(dataDir, name, m, &err))) {
            std::fprintf(stderr, "%s\n", err.c_str());
            return false;
        }
        std::vector<Door> d;
        if (!fromFile && !loadLevelDoors(dataDir, name, d, &err)) {
            std::fprintf(stderr, "%s\n", err.c_str());
            return false;
        }
        std::vector<LevelItem> li;
        if (!loadLevelItems(itemLib, name, li, &err)) {
            std::fprintf(stderr, "%s\n", err.c_str());
            return false;
        }
        Assets a;
        if (!loadAssets(dataDir, m, useOpt.wallName, d, a, &err)) {
            std::fprintf(stderr, "%s\n", err.c_str());
            return false;
        }
        std::vector<MapObject> o;
        SpriteSet sp;
        if (!loadLevelSprites(dataDir, name, o, sp, &err)) {
            std::fprintf(stderr, "%s\n", err.c_str());
            if (!kPicturesOptional) return false;
        }
        for (const auto& kv : itemFloor.byPic) sp.byPic[kv.first] = kv.second;
        map = std::move(m);
        doors = std::move(d);
        levelItems = std::move(li);
        assets = std::move(a);
        objects = std::move(o);
        sprites = std::move(sp);
        player = makeStart(map, useOpt);
        current = fromFile ? fs::path(name).filename().string() : name;
        std::printf("map: %s\n", current.c_str());
        return true;
    };
    if (!loadLevel(levelName, opt)) return 1;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window* window = SDL_CreateWindow(
        ("Shadow Caster Engine (dev) - " + current).c_str(),
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        kWalkWidth, kWalkHeight, SDL_WINDOW_SHOWN);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED) : nullptr;
    SDL_Texture* texture = renderer ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                                        SDL_TEXTUREACCESS_STREAMING, kScreenW, kScreenH)
                                    : nullptr;
    if (!texture) {
        std::fprintf(stderr, "window creation failed: %s\n", SDL_GetError());
        if (renderer) SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    std::vector<uint32_t> view(kScreenW * kScreenH);
    std::vector<uint32_t> canvas(kScreenW * kScreenH);
    HudState hs;
    Uint32 last = SDL_GetTicks();
    double doorClock = 0.0;
    struct { double speed = 0.0; int turnRate = 0; } motion;
    bool running = true;
    bool noclip = false;
    OptionsMenu opts;
    std::vector<PickPixel> pickBuf;
    std::vector<int> drawTag;
    ViewRect pickRect;

    const auto clickAt = [&](bool right, int cx, int cy) {
        const World world{&player, &doors, &levelItems, &itemTypes};
        const PartHit hit = hitPart(hs, cx, cy);
        std::string msg;
        if (!right) {
            msg = leftClick(ps, hs, hit, world);
        } else {
            ViewPick vp;
            bool haveView = false;
            if (hit.part == Part::View3D && pickRect.w > 0) {
                const int px = cx - pickRect.x, py = cy - pickRect.y;
                if (px >= 0 && py >= 0 && px < pickRect.w && py < pickRect.h) {
                    const size_t idx = static_cast<size_t>(py) * pickRect.w + px;
                    if (idx < pickBuf.size()) {
                        vp.pix = pickBuf[idx];
                        vp.cell = viewCell(pickRect.w, pickRect.h, px, py);
                        if (vp.pix.kind == kPickObject && vp.pix.id >= 0 && vp.pix.id < static_cast<int>(drawTag.size())) {
                            vp.tag = drawTag[vp.pix.id];
                        }
                        haveView = true;
                    }
                }
            }
            msg = rightClick(ps, hs, hit, haveView ? &vp : nullptr, world);
        }
        if (!msg.empty()) hudSetMessage(hs, msg);
    };

    auto startNewGame = [&]() {
        for (size_t i = 0; i < levels.size(); ++i) if (levels[i] == "ruinsa") levelIndex = i;
        Options fresh = opt;
        fresh.hasStart = false;
        if (loadLevel(levels[levelIndex], fresh)) {
            SDL_SetWindowTitle(window, ("Shadow Caster Engine (dev) - " + current).c_str());
        }
        startPlayer(ps);
        hs = HudState{};
        motion = {};
        doorClock = 0.0;
        std::printf("new game\n");
    };
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            if (opts.open) {

                OptionsAction act = OptionsAction::None;
                if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                    act = optionsClick(opts, ev.button.x / 2, ev.button.y / 2);
                }
                if (ev.type == SDL_KEYDOWN && ev.key.repeat == 0) {
                    const SDL_Keycode k = ev.key.keysym.sym;
                    if (k == SDLK_ESCAPE || k == SDLK_r) act = optionsKey(opts, OptionsKey::Back);
                    else if (k == SDLK_y) act = optionsKey(opts, OptionsKey::Yes);
                    else if (k == SDLK_n) act = optionsKey(opts, OptionsKey::No);
                    else if (k == SDLK_RETURN || k == SDLK_SPACE) {
                        int mx = 0, my = 0;
                        SDL_GetMouseState(&mx, &my);
                        act = optionsClick(opts, mx / 2, my / 2);
                    }
                }
                if (act == OptionsAction::NewGame) startNewGame();
                continue;
            }
            if (ev.type == SDL_KEYDOWN && ev.key.repeat == 0 && ev.key.keysym.sym == SDLK_F1) openOptions(opts);
            if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE) running = false;
            if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_TAB && ev.key.repeat == 0) {
                hudToggleForm(hs);
            }
            if (ev.type == SDL_MOUSEBUTTONDOWN && (ev.button.button == SDL_BUTTON_LEFT || ev.button.button == SDL_BUTTON_RIGHT)) {

                clickAt(ev.button.button == SDL_BUTTON_RIGHT, ev.button.x / 2, ev.button.y / 2);
            }
            if (ev.type == SDL_KEYDOWN && ev.key.repeat == 0 &&
                (ev.key.keysym.sym == SDLK_RETURN || ev.key.keysym.sym == SDLK_SPACE || ev.key.keysym.sym == SDLK_o)) {

                int mx = 0, my = 0;
                SDL_GetMouseState(&mx, &my);
                clickAt(ev.key.keysym.sym != SDLK_RETURN, mx / 2, my / 2);
            }
            if (ev.type == SDL_KEYDOWN && (ev.key.keysym.sym == SDLK_F3 || ev.key.keysym.sym == SDLK_F4)) {

                const int hand = ev.key.keysym.sym == SDLK_F3 ? 1 : 2;
                ps.selectedHand = ps.selectedHand == hand ? 0 : hand;
                std::printf("selected hand: %s\n", ps.selectedHand == 0 ? "none" : (ps.selectedHand == 1 ? "hand 1" : "hand 2"));
            }
            if (ev.type == SDL_KEYDOWN && ev.key.repeat == 0 &&
                ((ev.key.keysym.sym >= SDLK_F5 && ev.key.keysym.sym <= SDLK_F10) || ev.key.keysym.sym == SDLK_F11 ||
                 ev.key.keysym.sym == SDLK_F12)) {

                std::string msg;
                if (ev.key.keysym.sym == SDLK_F12) {
                    ps.power = ps.maxPower;
                    msg = "debug: power restored";
                } else {
                    const int want = ev.key.keysym.sym == SDLK_F11 ? 0 : static_cast<int>(ev.key.keysym.sym - SDLK_F5) + 1;
                    if (want > 0) grantForm(ps, want);
                    const bool same = want == ps.formIndex;
                    if (ps.formIndex != 0) msg = startMorph(ps, 0, true);
                    if (want > 0 && !same && ps.formIndex == 0 && msg.empty()) msg = startMorph(ps, want, headroom(want));
                    if (msg.empty()) msg = ps.formIndex == 0 ? "You return to human form." : "You morph into form " + std::to_string(ps.formIndex) + ".";
                    if (ps.formIndex == 0 || hs.form == 1) ps.selectedHand = 0;
                    syncEye();
                }
                hudSetMessage(hs, msg);
                std::printf("%s | %s\n", msg.c_str(), describePlayer(ps).c_str());
            }
            if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_i) {

                std::printf("%s\n", describePlayer(ps).c_str());
                for (int h = 0; h < 2; ++h) {
                    const Slot& s = ps.hands[h];
                    std::printf("  hand %d: %s\n", h + 1, s.empty() ? "empty" : "(item present)");
                }
            }
            if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_n) {
                noclip = !noclip;
                std::printf("noclip: %s\n", noclip ? "ON" : "OFF");
            }
            if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_l) {

                std::printf("map %s: position (%.2f, %.2f) facing %.2f (cell (%d, %d))\n", current.c_str(),
                            player.x, player.y, player.angle, static_cast<int>(std::floor(player.x)),
                            static_cast<int>(std::floor(player.y)));
            }
            if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_p) {
                std::printf("%s\n", describeCenterHit(map, player).c_str());
            }
            if (ev.type == SDL_KEYDOWN && (ev.key.keysym.sym == SDLK_LEFTBRACKET || ev.key.keysym.sym == SDLK_RIGHTBRACKET)
                && !levels.empty()) {

                const bool next = ev.key.keysym.sym == SDLK_RIGHTBRACKET;
                const size_t n = levels.size();
                levelIndex = next ? (levelIndex + 1) % n : (levelIndex + n - 1) % n;
                Options nextOpt = opt;
                nextOpt.hasStart = false;
                if (loadLevel(levels[levelIndex], nextOpt)) {
                    SDL_SetWindowTitle(window, ("Shadow Caster Engine (dev) - " + current).c_str());
                }
            }
        }

        Uint32 now = SDL_GetTicks();
        double dt = std::min(0.1, (now - last) / 1000.0);
        last = now;

        const Uint8* keys = SDL_GetKeyboardState(nullptr);

        const bool turnLeft = keys[SDL_SCANCODE_LEFT];
        const bool turnRight = keys[SDL_SCANCODE_RIGHT];
        const bool forwardKey = keys[SDL_SCANCODE_UP];
        const bool backKey = keys[SDL_SCANCODE_DOWN];

        if (opts.open) doorClock = 0.0;
        else doorClock += dt;
        while (doorClock >= 1.0 / 70.0) {

            if (turnLeft || turnRight) {
                motion.turnRate = motion.turnRate == 0 ? 64 : std::min(motion.turnRate + 15, 383);
            } else {
                motion.turnRate = 0;
            }
            if (turnLeft)  player.angle -= motion.turnRate * (2.0 * 3.14159265358979323846 / 65536.0);
            if (turnRight) player.angle += motion.turnRate * (2.0 * 3.14159265358979323846 / 65536.0);

            double moveDir = player.angle;
            if (backKey) {
                motion.speed = 1.0;
                moveDir = player.angle + 3.14159265358979323846;
            } else if (forwardKey) {
                motion.speed = std::min(motion.speed + 1.0 / 32.0, 3.0);
            } else if (motion.speed > 0.0) {
                motion.speed = std::max(0.0, motion.speed - 2.0 / 32.0);
            }
            const double step = motion.speed / 64.0;
            if (step > 0.0) {

                const double nx = player.x + std::cos(moveDir) * step;
                const double ny = player.y + std::sin(moveDir) * step;
                const bool okX = noclip || canOccupy(map, nx, player.y, kPlayerHalf, &doors);
                const bool okY = noclip || canOccupy(map, player.x, ny, kPlayerHalf, &doors);
                if (okX) player.x = nx;
                if (okY) player.y = ny;
                if (!okX && !okY) motion.speed = 0.0;
            }
            stepDoors(doors);

            if (ps.thrown.pending) {
                const Slot thrown = ps.thrown.item;
                const int thrownHand = ps.thrown.hand;
                startThrow(ps.thrown, thrown, thrownHand, player.x, player.y, player.angle, map, player.eyeOffset);
            }
            if (stepThrow(ps.thrown, map, doors)) returnThrown(ps);
            for (const auto& msg : tickPlayer(ps, headroom)) { hudSetMessage(hs, msg); std::printf("%s\n", msg.c_str()); }
            syncEye();
            {
                char ctx[256];
                std::snprintf(ctx, sizeof(ctx), "map %s pos (%.2f, %.2f) angle %.2f form %d hp %d power %d noclip %d",
                              current.c_str(), player.x, player.y, player.angle, ps.formIndex, ps.form.hp, ps.power, noclip ? 1 : 0);
                setCrashContext(ctx);
            }
            hudTick(hs);
            doorClock -= 1.0 / 70.0;
        }

        if (opts.open) {

            if (assets.ok) {
                std::vector<ScreenRect> greyed;
                for (const OptionButtonInfo& b : optionButtons()) if (!b.enabled) greyed.push_back(b.rect);
                composeOptions(canvas.data(), assets.pal, hudAssets, greyed, opts.confirming);
            } else {
                std::fill(canvas.begin(), canvas.end(), 0u);
            }
            SDL_UpdateTexture(texture, nullptr, canvas.data(), kScreenW * sizeof(uint32_t));
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, texture, nullptr, nullptr);
            SDL_RenderPresent(renderer);
            SDL_Delay(8);
            continue;
        }
        int viewW = kViewW, viewH = kViewH;
        hudViewSize(hs, viewW, viewH);
        pickRect = viewRect(hs);
        SkyStyle style = makeSkyStyle(current, &sky, viewDirection(player.angle));
        if (lightFor != current) { lightTable = readLightTable(dataDir, current); lightFor = current; }
        renderFrame(map, player, view.data(), viewW, viewH,
                    assets.ok ? &assets.pal : nullptr, assets.ok ? &assets.walls : nullptr, &doors,
                    assets.ok ? &assets.flats : nullptr, &assets.doorArts,
                    &style, &wallDepth, &pickBuf, lightTable.empty() ? nullptr : &lightTable, kLightRangeStart,
                    noclip);
        if (assets.ok) {

            std::vector<MapObject> drawList = objects;
            drawTag.clear();
            for (size_t i = 0; i < objects.size(); ++i) drawTag.push_back(-static_cast<int>(i) - 1);
            for (size_t k = 0; k < levelItems.size(); ++k) {
                const LevelItem& li = levelItems[k];
                const ItemType* t = findItemType(itemTypes, li.typeId);
                if (!t || t->floorPic <= 0) continue;
                MapObject m;
                m.pic = kHdItemKeyBase + static_cast<uint32_t>(t->floorPic);
                m.heightMode = 0;
                m.cellX = li.cellX;
                m.cellY = li.cellY;
                m.x = li.cellX * 64.0 + li.offsetX;
                m.y = li.cellY * 64.0 + li.offsetY;
                drawList.push_back(m);
                drawTag.push_back(static_cast<int>(k));
            }
            drawSprites(view.data(), viewW, viewH, &assets.pal, map, player, drawList, sprites, wallDepth, &pickBuf);
            composeFrame(canvas.data(), assets.pal, hudAssets, ps, viewDirection(player.angle), hs,
                         view.data(), viewW, viewH, itemIcons);
        } else {
            std::fill(canvas.begin(), canvas.end(), 0u);
        }
        SDL_UpdateTexture(texture, nullptr, canvas.data(), kScreenW * sizeof(uint32_t));
        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);
        SDL_Delay(8);
    }

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

int shotLevel(const std::string& dataDir, const std::string& levelName, const std::string& outPath, const Options& opt) {
    TileMap map;
    std::string err;
    if (!loadLevelMap(dataDir, levelName, map, &err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    Player player = makeStart(map, opt);
    std::vector<Door> doors;
    if (!loadLevelDoors(dataDir, levelName, doors, &err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    Assets assets;
    if (!loadAssets(dataDir, map, opt.wallName, doors, assets, &err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    std::vector<uint32_t> pixels(kWalkWidth * kWalkHeight);
    std::vector<MapObject> objects;
    SpriteSet sprites;
    if (!loadLevelSprites(dataDir, levelName, objects, sprites, &err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        if (!kPicturesOptional) return 1;
    }
    std::vector<double> wallDepth;
    SkyPics sky;
    std::string skyErr;
    loadSkyPics(dataDir, sky, &skyErr);
    SkyStyle style = makeSkyStyle(levelName, &sky, viewDirection(player.angle));
    const std::vector<uint8_t> lightTable = readLightTable(dataDir, levelName);
    renderFrame(map, player, pixels.data(), kWalkWidth, kWalkHeight,
                assets.ok ? &assets.pal : nullptr, assets.ok ? &assets.walls : nullptr, &doors,
                assets.ok ? &assets.flats : nullptr, &assets.doorArts,
                &style, &wallDepth, nullptr, lightTable.empty() ? nullptr : &lightTable, kLightRangeStart);
    if (assets.ok) drawSprites(pixels.data(), kWalkWidth, kWalkHeight, &assets.pal, map, player, objects, sprites, wallDepth);

    std::ofstream out(outPath, std::ios::binary);
    if (!out) {
        std::fprintf(stderr, "cannot write: %s\n", outPath.c_str());
        return 1;
    }
    out << "P6\n" << kWalkWidth << " " << kWalkHeight << "\n255\n";
    for (uint32_t p : pixels) {
        char rgb[3] = {static_cast<char>((p >> 16) & 0xff), static_cast<char>((p >> 8) & 0xff),
                       static_cast<char>(p & 0xff)};
        out.write(rgb, 3);
    }
    std::printf("written: %s (start position %.1f, %.1f)\n", outPath.c_str(), player.x, player.y);
    return 0;
}

}

int main(int argc, char** argv) {
    installCrashLog();
    Options opt;
    if (!parseArgs(argc, argv, opt)) {
        printUsage();
        if (opt.dataDir.empty()) {

            showErrorBox("No data folder specified.\n\nUse --data <folder> to specify the DOS Shadow Caster (CD version) folder.");
        }
        return 1;
    }
    std::string dataMessage;
    if (!checkDataFolder(opt.dataDir, dataMessage)) {
        std::fprintf(stderr, "%s\n", dataMessage.c_str());
        showErrorBox(dataMessage);
        return 1;
    }

    if (!opt.hexdumpFile.empty()) {
        std::string path = (fs::path(opt.dataDir) / opt.hexdumpFile).string();
        return hexdumpFile(path);
    }
    if (!opt.dumpMap.empty()) {
        return dumpMap(opt.dataDir, opt.dumpMap);
    }
    if (!opt.shotLevel.empty()) {
        return shotLevel(opt.dataDir, opt.shotLevel, opt.shotOut, opt);
    }
    if (!opt.walkLevel.empty()) {
        return walkLevel(opt.dataDir, opt.walkLevel, opt);
    }
    if (!opt.showMap.empty()) {
        return showTopView(opt.dataDir, opt.showMap, opt);
    }
    if (opt.listOnly) {
        return listDataFiles(opt.dataDir);
    }
    if (opt.listLevels) {
        const std::vector<std::string> levels = listLevelNames(opt.dataDir);
        if (levels.empty()) std::fprintf(stderr, "no .map entries found in %s\n", kShadowLibName);
        for (const auto& n : levels) std::printf("%s\n", n.c_str());
        return levels.empty() ? 1 : 0;
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window* window = SDL_CreateWindow("Shadow Caster Engine (dev)", SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED, 640, 400, SDL_WINDOW_SHOWN);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED) : nullptr;
    if (!renderer) {
        std::fprintf(stderr, "window creation failed: %s\n", SDL_GetError());
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    bool running = true;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE) running = false;
        }
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
