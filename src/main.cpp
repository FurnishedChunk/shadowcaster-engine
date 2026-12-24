
#include <SDL.h>
#include <SDL_main.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "anim.h"
#include "castr.h"
#include "level.h"
#include "lib_archive.h"
#include "player.h"
#include "collide.h"
#include "book_text.h"
#include "console.h"
#include "debug_menu.h"
#include "door.h"
#include "game_random.h"
#include "hud.h"
#include "monsters.h"
#include "objects.h"
#include "morph_picture.h"
#include "movie.h"
#include "items.h"
#include "level_state.h"
#include "script_motion.h"
#include "scripts.h"
#include "stats.h"
#include "swing.h"
#include "sprites.h"
#include "events.h"
#include "floor_events.h"
#include "render.h"

namespace {

struct MapInfo { const char* name; int number; int ax, ay, adir; };

const MapInfo kMaps[] = {
    {"ruinsa", 1, 1, 6, 0}, {"ruinadrn", 2, 12, 8, 64},
    {"ruinawat", 3, -1, -1, 0}, {"ruinsb", 4, 29, 18, 128},
    {"ruinbwat", 5, -1, -1, 0}, {"ruinbtem", 6, 15, 24, 64},
    {"temple", 7, 16, 29, 64}, {"castwine", 11, 25, 8, 64},
    {"castthrn", 12, 30, 5, 194}, {"castmoon", 13, 2, 3, 0},
    {"undrmine", 14, 27, 30, 0}, {"underspi", 15, 1, 4, 0},
    {"wateraci", 16, 28, 30, 64}, {"watercan", 17, 2, 13, 192},
    {"waterdra", 18, 28, 2, 0}, {"waterobe", 19, -1, -1, 0},
    {"lavamud", 20, 6, 30, 64}, {"lavamine", 21, 2, 1, 194},
    {"vestetst", 22, 15, 23, 192}, {"vestebld", 23, -1, -1, 0},
    {"vest2tst", 24, 16, 4, 128}, {"vestemaz", 25, 14, 18, 128},
    {"vestefin", 26, 16, 7, 192},
};
constexpr int kMapCount = sizeof(kMaps) / sizeof(kMaps[0]);

void showError(const std::string& text) {
    std::fprintf(stderr, "%s\n", text.c_str());
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    std::wstring w(n > 0 ? static_cast<size_t>(n) : 0, L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, w.data(), n);
    MessageBoxW(nullptr, w.c_str(), L"Shadow Caster Engine", MB_OK | MB_ICONERROR);
#else
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Shadow Caster Engine", text.c_str(), nullptr);
#endif
}

struct Options {
    std::string dataDir;
    std::string map = "ruinsa";
    bool hasStart = false;
    int startX = 1, startY = 6, startDir = 0;
    int viewW = 208, viewH = 140;
    bool viewGiven = false;
    int scale = 4;
    std::string shot;
    std::string movie;
};

void usage() {
    std::printf(
        "usage: scengine [--data <folder>] [--map <name>] [--start x,y[,dir]] [--view WxH] [--scale n]\n"
        "  keys: arrows / numpad 1-9 to walk, right click or O = use a door, N = noclip,\n"
        "        Tab = big view, F3-F6 = select hand / skill, [ ] = previous / next map,\n"
        "        F11 = debug options, F12 = console, Esc = quit\n"
        "  --view WxH shows only the 3D view (no status screen; for development)\n"
        "  --movie name plays one movie (e.g. zardaz) and quits (for development)\n");
}

bool parseArgs(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : nullptr; };
        if (!std::strcmp(a, "--data")) { const char* v = next(); if (!v) return false; o.dataDir = v; }
        else if (!std::strcmp(a, "--map")) { const char* v = next(); if (!v) return false; o.map = v; }
        else if (!std::strcmp(a, "--start")) {
            const char* v = next();
            if (!v) return false;
            int d = 0;
            const int n = std::sscanf(v, "%d,%d,%d", &o.startX, &o.startY, &d);
            if (n < 2) return false;
            o.startDir = n == 3 ? d : 0;
            o.hasStart = true;
        } else if (!std::strcmp(a, "--view")) {
            const char* v = next();
            if (!v || std::sscanf(v, "%dx%d", &o.viewW, &o.viewH) != 2) return false;
            o.viewGiven = true;
        } else if (!std::strcmp(a, "--scale")) { const char* v = next(); if (!v) return false; o.scale = std::atoi(v); }
        else if (!std::strcmp(a, "--shot")) { const char* v = next(); if (!v) return false; o.shot = v; }
        else if (!std::strcmp(a, "--movie")) { const char* v = next(); if (!v) return false; o.movie = v; }
        else { std::fprintf(stderr, "unknown argument: %s\n", a); return false; }
    }
    return true;
}

std::string joinPath(const std::string& dir, const char* name) {
    if (dir.empty()) return name;
    const char last = dir.back();
    return (last == '/' || last == '\\') ? dir + name : dir + "/" + name;
}

std::string dataDirBesideExe() {
    std::string dir;
    if (char* base = SDL_GetBasePath()) {
        dir = base;
        SDL_free(base);
    }
    std::FILE* f = std::fopen(joinPath(dir, "SHADOW.LIB").c_str(), "rb");
    if (!f) return "";
    std::fclose(f);
    return dir.empty() ? "." : dir;
}

void setKey(Player& p, SDL_Scancode sc, bool down) {
    switch (sc) {

        case SDL_SCANCODE_UP: case SDL_SCANCODE_KP_8: case SDL_SCANCODE_8: p.fwd = down; break;
        case SDL_SCANCODE_KP_5: case SDL_SCANCODE_5: p.fwd = down; break;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_KP_2: case SDL_SCANCODE_2: p.back = down; break;
        case SDL_SCANCODE_LEFT: case SDL_SCANCODE_KP_4: case SDL_SCANCODE_4: p.turnL = down; break;
        case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_KP_6: case SDL_SCANCODE_6: p.turnR = down; break;
        case SDL_SCANCODE_HOME: case SDL_SCANCODE_KP_7: case SDL_SCANCODE_7: p.fwd = down; p.turnL = down; break;
        case SDL_SCANCODE_PAGEUP: case SDL_SCANCODE_KP_9: case SDL_SCANCODE_9: p.fwd = down; p.turnR = down; break;
        case SDL_SCANCODE_END: case SDL_SCANCODE_KP_1: case SDL_SCANCODE_1: p.strafeL = down; break;
        case SDL_SCANCODE_PAGEDOWN: case SDL_SCANCODE_KP_3: case SDL_SCANCODE_3: p.strafeR = down; break;
        default: break;
    }
}

}

int main(int argc, char** argv) {
    Options opt;
    if (!parseArgs(argc, argv, opt)) {
        usage();
        showError("Invalid command line option.\n\nRun scengine from a command prompt to see the list of options.");
        return 1;
    }
    if (opt.dataDir.empty()) opt.dataDir = dataDirBesideExe();
    if (opt.dataDir.empty()) {
        usage();
        showError("Shadow Caster game data was not found.\n\n"
                  "Put scengine.exe and SDL2.dll in your DOS Shadow Caster (CD version) folder,\n"
                  "or use --data <folder> to specify that folder.");
        return 1;
    }

    const MapInfo* info = nullptr;
    for (const auto& m : kMaps)
        if (lowerAZ(opt.map) == m.name) info = &m;
    if (!info) {
        showError("Unknown map: " + opt.map);
        return 1;
    }
    if (info->ax < 0 && !opt.hasStart) {
        showError(std::string("Please give a start cell with --start x,y for ") + info->name +
                  ".\n(No script moves the player into this map; it is entered by going down or up.)");
        return 1;
    }

    std::string err;
    LibArchive lib;
    Catalogs cat;
    if (!lib.open(joinPath(opt.dataDir, "SHADOW.LIB"), &err) ||
        !cat.open(joinPath(opt.dataDir, "HD_CASTR.DAT"), joinPath(opt.dataDir, "CD_CASTR.DAT"), &err)) {
        showError(err + "\n\nPlease check the data folder.");
        return 1;
    }

    Items items;
    PlayerStats stats;
    if (!items.loadTypes(joinPath(opt.dataDir, "itemtype.nfo"), &err)) {
        showError(err + "\n\nPlease check the data folder.");
        return 1;
    }
    items.setItemStart(cat.find("itemstart"));
    Renderer renderer;
    if (!renderer.init(cat, opt.viewW, opt.viewH, &err)) {
        showError(err);
        return 1;
    }

    const bool useHud = !opt.viewGiven;
    Hud hud;
    if (useHud && !hud.init(cat, &err)) {
        showError(err);
        return 1;
    }
    Animations anim;
    anim.init(cat, renderer.startwalls, renderer.endwalls, renderer.startflats, renderer.endflats);

    Level level;
    Player player;
    EventTable events;

    Scripts scripts;

    LevelStates states;
    std::vector<std::string> mapNames(27);
    for (const MapInfo& mi : kMaps)
        if (mi.number >= 0 && mi.number < 27) mapNames[mi.number] = mi.name;
    {
        std::string dir;
        if (char* base = SDL_GetBasePath()) {
            dir = base;
            SDL_free(base);
        }
        dir += "save/";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        states.setFolder(dir);
        states.resetAll(mapNames);
    }

    struct ScriptGlobals {
        int32_t v60 = 0, v61 = 0;
        int32_t v62 = 0;
        int32_t v65 = 0;
        int32_t v66 = 0;
        int32_t v81 = 0;
        int32_t v82 = 0;
        int32_t v85 = 0;
        int32_t v88 = 0;
        int32_t v90 = 0;
    } sg;
    Collision collision;
    Doors doors;
    Sprites sprites;
    Objects objects;
    objects.setEvents(&events);
    Monsters monsters;
    player.col = &collision;
    renderer.setDoors(&doors);
    renderer.setSprites(&sprites);
    FloorEvents floorEvents;
    floorEvents.player = &player;
    floorEvents.level = &level;
    floorEvents.events = &events;
    floorEvents.stats = &stats;
    floorEvents.items = &items;
    floorEvents.monsters = &monsters;
    player.onStep = [](void* ctx) { static_cast<FloorEvents*>(ctx)->onEnterCell(); };
    player.onWater = [](void* ctx) { static_cast<FloorEvents*>(ctx)->createWater(); };
    player.onShock = [](void* ctx) { static_cast<FloorEvents*>(ctx)->createShock(); };
    player.onStepCtx = &floorEvents;

    struct HandlerEntry {
        int id;
        EventHandler fn;
    };
    const int wallFire = cat.find("wall_fire1") - renderer.startwalls;
    ScriptMotion motion(events, level, objects, sprites, collision);
    PictureMorph morphPicture(cat, events, objects, sprites, collision);
    const HandlerEntry kHandlers[] = {
        {2, Scripts::counterHandlerFn()}, {6, Doors::openHandler()},       {7, Doors::closeHandler()},
        {8, Hud::timedHandler()},         {19, PlayerStats::healthHandler()}, {22, PlayerStats::powerHandler()},
        {0, pushHandler()},
        {45, manaHandler()},              {47, mudHandler()},              {48, acidHandler()},
        {49, lavaHandler()},              {50, waterHandler()},            {53, shockHandler()},
        {1, ScriptMotion::slideHandler()}, {3, ScriptMotion::floorHandler()},
        {4, ScriptMotion::ceilingHandler()}, {5, ScriptMotion::wallHandler()},
        {42, PictureMorph::handler()},    {43, Objects::obeliskHandler()},  {51, PlayerStats::lightHandler()},
        {52, Scripts::scriptHandler()},
    };
    auto handlerId = [&](EventHandler fn) -> int {
        for (const HandlerEntry& h : kHandlers)
            if (h.fn == fn) return h.id;
        return -1;
    };

    auto saveLevelState = [&](const std::string& name) {
        ChunkFile cf;
        {
            ChunkFile::Writer w;
            for (const auto* a : {&level.A, &level.FL, &level.E, &level.G, &level.C})
                for (uint16_t v : *a) w.u16(v);
            for (const auto* a : {&level.B, &level.D, &level.F, &level.H}) w.bytes(a->data(), a->size());
            cf.put("LAYR", 1, w);
        }
        {
            std::vector<int32_t> v5, v6;
            scripts.saveLevel(v5, v6);
            ChunkFile::Writer w;
            w.u16(static_cast<uint16_t>(v5.size()));
            for (int32_t v : v5) w.i32(v);
            w.u16(static_cast<uint16_t>(v6.size()));
            for (int32_t v : v6) w.i32(v);
            cf.put("SVAR", 1, w);
        }
        {
            ChunkFile::Writer w;
            w.i32(renderer.lightType());
            w.i32(renderer.viewDist());
            w.i32(renderer.viewTarget());
            w.u8(renderer.outdoor() ? 0 : 1);
            cf.put("LITE", 1, w);
        }
        {
            ChunkFile::Writer w;
            const auto st = doors.saveState();
            w.u16(static_cast<uint16_t>(st.size()));
            for (const auto& d : st) {
                w.u8(d.state);
                w.f64(d.width);
            }
            cf.put("DOOR", 1, w);
        }
        {
            ChunkFile::Writer w;
            const auto st = objects.saveState();
            w.u16(static_cast<uint16_t>(st.size()));
            for (const auto& o : st) {
                w.u8(o.used ? 1 : 0);
                w.i32(o.pic);
                w.i32(o.X);
                w.i32(o.Y);
                w.i32(o.Z);
                w.u8(o.dirs);
                w.u8(o.flags);
            }
            cf.put("OBJS", 2, w);
        }
        {
            ChunkFile::Writer w;
            monsters.save(w);
            cf.put("MONS", 1, w);
        }
        {
            ChunkFile::Writer w;
            monsters.saveExtra(w);
            cf.put("MONX", 1, w);
        }
        {
            ChunkFile::Writer w;
            const auto st = collision.wallRecords();
            w.u16(static_cast<uint16_t>(st.size()));
            for (const auto& k : st) {
                w.u16(k.cell);
                w.u16(k.flags);
            }
            cf.put("WALL", 1, w);
        }
        {
            ChunkFile::Writer w;
            w.i32(events.used());
            int n = 0;
            for (int i = 0; i < EventTable::kMax; ++i)
                if (events.at(i).kind != 0) ++n;
            w.u16(static_cast<uint16_t>(n));
            for (int i = 0; i < EventTable::kMax; ++i) {
                const Event& e = events.at(i);
                if (e.kind == 0) continue;
                const int id = handlerId(e.handler);
                if (id < 0) {
                    showError("SaveEvent: Event function not found in table.");
                    std::exit(1);
                }
                w.u16(static_cast<uint16_t>(i));
                w.u16(static_cast<uint16_t>(id));
                for (int32_t v : {e.kind, e.count, e.v09, e.v0D, e.v11, e.v15}) w.i32(v);
                for (int32_t v : e.args) w.i32(v);
            }
            cf.put("EVNT", 2, w);
        }
        std::string e2;
        if (!cf.write(states.pathFor(name), &e2)) std::fprintf(stderr, "%s\n", e2.c_str());
    };

    ChunkFile restoring;
    auto restoreLevelEarly = [&](const std::string& name) -> bool {
        std::string e2;
        if (!restoring.read(states.pathFor(name), &e2)) {
            showError("LoadLevel: Error reading " + name + ".\n" + e2);
            return false;
        }
        ChunkFile::Reader r;
        if (restoring.get("LAYR", r)) {
            for (auto* a : {&level.A, &level.FL, &level.E, &level.G, &level.C})
                for (uint16_t& v : *a) v = r.u16();
            for (auto* a : {&level.B, &level.D, &level.F, &level.H}) r.bytes(a->data(), a->size());
        }
        if (restoring.get("MONS", r)) monsters.restore(r);
        if (restoring.get("MONX", r)) monsters.restoreExtra(r);
        if (restoring.get("DOOR", r)) {
            std::vector<Doors::Saved> st(r.u16());
            for (auto& d : st) {
                d.state = r.u8();
                d.width = r.f64();
            }
            doors.restoreState(st);
        }
        uint16_t objVersion = 0;
        if (restoring.get("OBJS", r, &objVersion) && objVersion == 2) {
            objects.createMorphObject(level);
            std::vector<Objects::Saved> st(r.u16());
            for (auto& o : st) {
                o.used = r.u8() != 0;
                o.pic = r.i32();
                o.X = r.i32();
                o.Y = r.i32();
                o.Z = r.i32();
                o.dirs = r.u8();
                o.flags = r.u8();
            }
            objects.restoreState(st);
        }
        return true;
    };

    auto restoreLevelLate = [&]() {
        ChunkFile::Reader r;
        if (restoring.get("SVAR", r)) {
            std::vector<int32_t> v5(r.u16());
            for (int32_t& v : v5) v = r.i32();
            std::vector<int32_t> v6(r.u16());
            for (int32_t& v : v6) v = r.i32();
            scripts.restoreLevel(v5, v6);
        }
        if (restoring.get("LITE", r)) {
            renderer.setLightType(r.i32());
            const int vd = r.i32();
            renderer.setViewTarget(r.i32());
            renderer.setViewDist(vd);
            renderer.setOutdoor(r.u8() == 0);
        }
        uint16_t evVersion = 1;
        if (restoring.get("EVNT", r, &evVersion)) {
            events.clearAll();
            hud.eventsCleared();
            const int used = r.i32();
            const int n = r.u16();
            for (int k = 0; k < n && r.ok; ++k) {
                const int i = r.u16();
                const int id = r.u16();
                Event tmp;
                tmp.kind = r.i32();
                tmp.count = r.i32();
                tmp.v09 = r.i32();
                tmp.v0D = r.i32();
                tmp.v11 = r.i32();
                tmp.v15 = r.i32();
                if (evVersion >= 2)
                    for (int32_t& v : tmp.args) v = r.i32();
                if (i < 0 || i >= EventTable::kMax) continue;
                for (const HandlerEntry& h : kHandlers)
                    if (h.id == id) tmp.handler = h.fn;
                Event& e = events.at(i);
                e = tmp;
                switch (id) {
                    case 2:
                    case 52: e.owner = &scripts; break;
                    case 6:
                    case 7: e.owner = doors.eventOwner(events); break;
                    case 8: hud.adoptTimedEvent(&e, events); break;
                    case 19:
                    case 22:
                    case 51: e.owner = &stats; break;
                    case 1:
                    case 3:
                    case 4:
                    case 5: e.owner = &motion; break;
                    case 42: e.owner = &morphPicture; break;
                    case 43: e.owner = objects.eventOwner(); break;
                    default: break;
                }
            }
            events.setUsed(used);
        }
    };

    auto loadMap = [&](const MapInfo& m) -> bool {
        const bool firstVisit = !states.visitedMap(m.number);
        Level next;
        if (!next.load(lib, m.name, &err)) {
            showError(err);
            return false;
        }
        events.clearAll();
        hud.eventsCleared();
        scripts.clearCounters();
        scripts.clearLevelVars();

        if (!scripts.load(lib, m.name, events, firstVisit, &err)) {
            showError(err);
            return false;
        }
        level = next;

        if (!doors.load(lib, cat, m.name, renderer.startwalls, level, &err)) {
            showError(err);
            return false;
        }

        items.leaveMap(sprites);
        sprites.clear();
        items.rebuildHeld(cat, sprites);
        monsters.load(lib, cat, m.name, level, sprites);
        objects.load(lib, cat, m.name, level, sprites, &err);

        if (!firstVisit && !restoreLevelEarly(m.name)) return false;

        objects.createMorphObject(level);
        morphPicture.prepare();
        monsters.applyHidden();

        std::vector<Collision::WallRecord> walls;
        bool haveWalls = false;
        ChunkFile::Reader wr;
        if (!firstVisit && restoring.get("WALL", wr)) {
            haveWalls = true;
            walls.resize(wr.u16());
            for (auto& w : walls) {
                w.cell = wr.u16();
                w.flags = wr.u16();
            }
        }
        collision.build(level, &doors, &objects, &monsters, haveWalls ? &walls : nullptr);

        items.enterMap(m.number, firstVisit, m.name, lib, cat, sprites, collision, level);

        level.setFloorVars(cat, renderer.startflats);
        if (!firstVisit) restoreLevelLate();
        floorEvents.syncMarks();
        info = &m;
        return true;
    };

    auto enterMap = [&](const MapInfo& m, int sx, int sy, int sdir) -> bool {
        renderer.setViewTarget(1);
        renderer.setViewTarget(255);
        if (!loadMap(m)) return false;
        player.placeAtCell(level, sx, sy, sdir);

        items.var79 = 0;
        sg.v60 = static_cast<int32_t>(player.x >> 22);
        sg.v61 = static_cast<int32_t>(player.y >> 22);
        sg.v62 = m.number;
        sg.v85 = static_cast<int32_t>(player.z >> 16);
        player.enterMap(m.number);
        player.perFrame(level);
        return true;
    };
    if (!enterMap(*info, opt.hasStart ? opt.startX : info->ax, opt.hasStart ? opt.startY : info->ay,
                  opt.hasStart ? opt.startDir : info->adir))
        return 1;

    auto gotoMap = [&](const MapInfo& m, int x, int y, int dir) {
        if (info) {
            items.leaveMap(sprites);
            saveLevelState(info->name);
            if (info->number >= 0 && info->number < 27) states.visited[info->number] = 1;
        }
        return enterMap(m, x, y, dir);
    };
    auto cycleMap = [&](int delta) {
        int i = static_cast<int>(info - kMaps);
        for (int k = 0; k < kMapCount; ++k) {
            i = (i + delta + kMapCount) % kMapCount;
            if (kMaps[i].ax >= 0) {
                gotoMap(kMaps[i], kMaps[i].ax, kMaps[i].ay, kMaps[i].adir);
                return;
            }
        }
    };

    int32_t z687CC = 0;
    auto makeView = [&]() {
        View v;

        v.x = ((player.x + player.shakeX) >> 16) + 0.5;
        v.y = ((player.y + player.shakeY) >> 16) + 0.5;
        v.z = ((player.z + player.eye + player.shakeZ) >> 16) + 0.5;
        v.angle = (player.angle >> 8) & 255;
        return v;
    };

    if (!opt.shot.empty()) {
        anim.writeTables();
        renderer.render(level, anim, makeView());
        FILE* f = std::fopen(opt.shot.c_str(), "wb");
        if (!f) return 1;
        std::fprintf(f, "P6\n%d %d\n255\n", renderer.width(), renderer.height());
        for (uint8_t c : renderer.pixels()) std::fwrite(renderer.palette() + c * 3, 1, 3, f);
        std::fclose(f);
        return 0;
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        showError(std::string("SDL_Init failed: ") + SDL_GetError());
        return 1;
    }

    const int SW = useHud ? Hud::kW : renderer.width(), SH = useHud ? Hud::kH : renderer.height();
    GameRandom rng;

    int selectedHand = 0;

    stats.attach(useHud ? &hud : nullptr, &items, &events, &sprites, &selectedHand);
    stats.setRenderer(&renderer);
    stats.newGame(rng);

    renderer.setViewTarget(255);
    renderer.setViewDist(0);
    if (useHud) hud.start();

    SDL_Window* win = SDL_CreateWindow("Shadow Caster Engine (dev)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       SW * opt.scale, static_cast<int>(SH * opt.scale * 1.2), SDL_WINDOW_RESIZABLE);
    SDL_Renderer* sdl = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC) : nullptr;
    SDL_Texture* tex = sdl ? SDL_CreateTexture(sdl, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING, SW, SH) : nullptr;
    if (!tex) {
        showError(std::string("SDL error: ") + SDL_GetError());
        return 1;
    }
    std::vector<uint8_t> rgb(static_cast<size_t>(SW) * SH * 3);

    const double tickMs = 1000.0 / 70.0;
    double acc = 0;
    Uint64 last = SDL_GetPerformanceCounter();
    View view = makeView();
    bool running = true;
    DebugMenu menu;
    menu.add("NOCLIP (N)", &player.noclip);
    menu.add("DRAW CLIPPED BOTTOM ROW", &renderer.drawClippedBottomRow);
    menu.add("STOP CELL LIST LOOPS", &collision.guardLoops);
    menu.add("EAT IGNORES SELECTED HAND", &stats.eatIgnoresHand);
    Console console;
    bool god = false;

    const char* shownMessage = nullptr;
    Uint64 messageUntil = 0;

    int shownX = useHud ? hud.viewX() : 0, shownY = useHud ? hud.viewY() : 0;
    int shownW = renderer.width(), shownH = renderer.height();

    auto toScreen = [&](int wx, int wy, int& sx, int& sy) {
        int ww = 1, wh = 1;
        SDL_GetWindowSize(win, &ww, &wh);
        sx = wx * SW / std::max(1, ww);
        sy = wy * SH / std::max(1, wh);
    };

    const int& form = stats.form;

    auto tryPickUp = [&](int owner) {
        const auto r = items.pickUp(owner, static_cast<int>(player.x >> 22), static_cast<int>(player.y >> 22), sprites,
                                    collision);
        if (!useHud) return;
        hud.message(r.reached ? "Trying to reach..." : "Item too far.", 1, events);
        if (r.took) {
            hud.setCursorPic(items.handPic(owner));
            hud.message(items.typeOf(owner)->name, 1, events);
        }
    };

    auto release = [&](const Renderer::Pick& pk, int region, int sx, int sy) {
        const int c = items.cursor();
        if (c < 0) return;

        const bool placing = region >= 7 && pk.kind != 1;
        const int seedX = pk.x >> 6, seedY = pk.y >> 6;
        const ItemType* ct = items.typeOf(c);
        bool planted = false;
        if (ct && lowerAZ(ct->name) == "float seed" && Level::inMap(seedX, seedY) &&
            level.floorType(seedX, seedY) == 8) {
            const int growth = cat.find("plantGrowth");
            if (growth >= 0) {
                level.A[seedY * 32 + seedX] = static_cast<uint16_t>(growth - renderer.startflats);
                planted = true;
            }
        }

        if (placing || !planted) events.run(&floorEvents);
        if (planted) {

        } else if (placing) {

            items.drop(c, pk.x, pk.y, sprites, collision, level);
        } else {

            int vl = 0, vt = 0, vr = renderer.width(), vb = renderer.height();
            if (useHud) vl = hud.viewLeft(), vt = hud.viewTop(), vr = hud.viewRight(), vb = hud.viewBottom();
            Items::Thrower t{player.x, player.y, player.z, player.eye, player.angle};
            items.throwItem(c, t, sx - vl, sy - vt, vr - vl, vb - vt, sprites, collision, level);
        }
        items.cursorRef() = -1;
        items.cursorNumber = 0;
        if (useHud) hud.resetCursorPic(region);
    };

    Swing swing;
    std::function<void(int)> slay;
    swing.init(cat);
    auto rightClick = [&](int sx, int sy, int hand, bool fromKeyO = false) {
        const int col = sx - shownX, row = sy - shownY;
        if (!fromKeyO && (col <= 0 || col >= shownW || row <= 0 || row >= shownH)) return;
        const int region = useHud ? hud.region(sx, sy) : 0;
        const Renderer::Pick pk = renderer.pick(col, row);

        auto wallValue = [&]() -> int32_t {

            switch (pk.edge) {
                case 0: return static_cast<int16_t>(level.e(pk.wallX, pk.wallY));
                case 1: return static_cast<int16_t>(level.g(pk.wallX + 1, pk.wallY));
                case 2: return static_cast<int16_t>(level.e(pk.wallX, pk.wallY + 1));
                default: return static_cast<int16_t>(level.g(pk.wallX, pk.wallY));
            }
        };
        if (pk.kind == 1 && !fromKeyO) sg.v65 = wallValue();
        const char* msg = nullptr;
        auto showMsg = [&]() {
            if (!msg) return;
            if (useHud) hud.message(msg, 1, events);
            else player.message = msg;
        };

        if (pk.kind == 4 && doors.use(pk.door, player, collision, events, &msg)) return showMsg();

        const int owner = pk.kind == 5 ? sprites.at(pk.frame).owner : -1;
        const bool isItem = owner >= 0 && items.typeOf(owner) && items.pickable(owner);
        if (items.cursor() < 0 && isItem) return tryPickUp(owner);

        if (hand == 1 || hand == 2) {

            int vl = 0, vt = 0, vr = shownW;
            if (useHud) vl = hud.viewLeft(), vt = hud.viewTop(), vr = hud.viewRight();
            if (items.hand(stats.form, hand - 1) < 0) {

                if (player.state != 8 || stats.form == 4) swing.start(1, sx - vl < (vr - vl) >> 1, sx);
                return;
            }
            stats.useHand(sx - vl, sy - vt, hand);
            return;
        }
        if (hand != 0) return;
        const int pcx = static_cast<int>(player.x >> 22), pcy = static_cast<int>(player.y >> 22);
        switch (pk.kind) {
            case 1: {
                const int dx = pk.wallX - pcx, dy = pk.wallY - pcy;
                if (dx * dx + dy * dy < 2) sg.v65 = wallValue();
                else release(pk, region, sx, sy);
                break;
            }
            case 2:
                sg.v82 = level.a(pk.wallX, pk.wallY);
                release(pk, region, sx, sy);
                break;
            case 4:
                if (items.cursor() >= 0) {
                    const Door& d = doors.list()[pk.door];
                    const int dx = d.cx - pcx, dy = d.cy - pcy;
                    if (dx * dx + dy * dy > 1) release(pk, region, sx, sy);
                } else {
                    doors.use(pk.door, player, collision, events, &msg);
                    showMsg();
                }
                break;
            case 5:
                if (isItem) {
                    tryPickUp(owner);
                } else if (owner < 0) {

                    for (const Object& o : objects.list()) {
                        if (o.sprite != pk.frame) continue;
                        const int dx = o.cx - pcx, dy = o.cy - pcy;
                        if (dx * dx + dy * dy < 5) items.var79 = static_cast<int16_t>(o.number);
                        break;
                    }
                }
                break;
            default:
                break;
        }
    };
    std::vector<uint8_t> shown;

    auto makeHudPlayer = [&]() {
        HudPlayer hp;
        hp.form = stats.form;
        hp.health = stats.f[stats.form].health;
        hp.maxHealth = stats.f[stats.form].maxHealth;
        hp.power = stats.power;
        hp.maxPower = stats.maxPower;
        hp.value20 = stats.f[stats.form].v20;
        for (int n = 0; n < 7; ++n) hp.canMorph[n] = stats.canMorph[n];
        hp.angle8 = (player.angle >> 8) & 255;
        hp.eyeZ = player.z + player.shakeZ + player.eye;
        const int ci = ((player.x >> 22) + (player.y >> 22) * 32) & 1023;
        hp.cellB = level.B[ci];
        hp.cellD = level.D[ci];
        hp.selectedHand = selectedHand;
        return hp;
    };

    std::array<uint8_t, 768> dac{};
    std::array<uint8_t, 768> basePal{};
    {
        const std::vector<uint8_t>* p = cat.get(cat.find("palette"));
        if (p)
            for (int i = 0; i < 768 && i < static_cast<int>(p->size()); ++i) basePal[i] = (*p)[i];
        dac = basePal;
    }
    struct Fader {
        int mode = 0;
        int n = 1;
        int cur = 0;
        std::array<uint8_t, 768> target{};
    } fader;
    auto fadeIn = [&](int n, const uint8_t* tgt) {
        std::copy(tgt, tgt + 768, fader.target.begin());
        fader.mode = 1, fader.n = n, fader.cur = 0;
    };
    auto fadeOut = [&](int n) {
        fader.target = dac;
        fader.mode = 2, fader.n = n, fader.cur = n;
    };

    int pendingTicks = 0;
    uint32_t clockCount = 0;
    auto interrupt = [&]() {

        if (fader.mode == 1 || fader.mode == 2) {
            std::array<uint8_t, 768> t{};
            for (int i = 0; i < 768; ++i) t[i] = static_cast<uint8_t>(fader.target[i] * fader.cur / fader.n);
            if (fader.mode == 1) {
                if (++fader.cur > fader.n) fader.mode = 0;
            } else {
                if (--fader.cur <= 0) fader.mode = 0;
            }
            dac = t;
        }

        renderer.stepViewDist();
        ++pendingTicks;
        ++clockCount;
    };

    auto pumpInterrupts = [&]() {
        const Uint64 now = SDL_GetPerformanceCounter();
        acc += (now - last) * 1000.0 / SDL_GetPerformanceFrequency();
        last = now;
        if (acc > 5000) acc = 5000;
        while (acc >= tickMs) {
            acc -= tickMs;
            interrupt();
        }
    };

    std::vector<uint8_t> front(static_cast<size_t>(SW) * SH, 0);
    auto present = [&](const std::vector<uint8_t>& px, bool cursorToo) {
        front = px;
        if (useHud && cursorToo) {
            int mx = 0, my = 0, sx = 0, sy = 0;
            SDL_GetMouseState(&mx, &my);
            toScreen(mx, my, sx, sy);
            if (!menu.isOpen() && !console.isOpen()) hud.drawCursor(front, sx, sy);
        }
        for (size_t i = 0; i < front.size() && i * 3 + 2 < rgb.size(); ++i) {
            const uint8_t* c = &dac[front[i] * 3];
            rgb[i * 3 + 0] = static_cast<uint8_t>(c[0] * 255 / 63);
            rgb[i * 3 + 1] = static_cast<uint8_t>(c[1] * 255 / 63);
            rgb[i * 3 + 2] = static_cast<uint8_t>(c[2] * 255 / 63);
        }
        console.draw(rgb, SW, SH);
        menu.draw(rgb, SW, SH);
        SDL_UpdateTexture(tex, nullptr, rgb.data(), SW * 3);
        SDL_RenderClear(sdl);
        SDL_RenderCopy(sdl, tex, nullptr, nullptr);
        SDL_RenderPresent(sdl);
    };

    auto drainInput = [&]() {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_QUIT) running = false;
    };

    auto playMovieFile = [&](const std::string& name, bool ending) {
        std::vector<uint8_t> data;
        std::string upper = name, lower = name;
        for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (!readWholeFile(joinPath(opt.dataDir, (upper + ".DAT").c_str()), data) &&
            !readWholeFile(joinPath(opt.dataDir, (lower + ".dat").c_str()), data)) {
            std::fprintf(stderr, "movie %s.dat not found\n", lower.c_str());
            console.print("movie " + lower + ".dat not found");
            return;
        }
        MovieHost host;
        host.now = [&]() { pumpInterrupts(); return clockCount; };
        host.show = [&](const uint8_t* scr, const uint8_t* pal) {
            std::copy(pal, pal + 768, dac.begin());
            present(std::vector<uint8_t>(scr, scr + SW * SH), false);
        };
        host.skipPressed = [&](bool endingOnly) {
            SDL_Event e;
            bool hit = false;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) {
                    running = false;
                    hit = true;
                } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                    const SDL_Keycode k = e.key.keysym.sym;
                    if (k == SDLK_ESCAPE) hit = true;
                    else if (!endingOnly && (k == SDLK_SPACE || k == SDLK_RETURN || k == SDLK_KP_ENTER)) hit = true;
                } else if (e.type == SDL_MOUSEBUTTONDOWN && !endingOnly) {
                    hit = true;
                }
            }
            return hit;
        };
        host.idle = [&]() {
            pumpInterrupts();
            SDL_Delay(1);
        };
        Movie movie;
        std::string merr;
        const std::array<uint8_t, 768> startPal = dac;
        if (!movie.play(data, host, startPal.data(), &merr, ending)) std::fprintf(stderr, "%s\n", merr.c_str());
    };
    auto waitWhile = [&](const std::function<bool()>& cond, const std::function<void()>& draw) {
        while (running) {
            pumpInterrupts();
            if (!cond()) break;
            if (draw) draw();
            else present(front, false);
            drainInput();
            SDL_Delay(1);
        }
    };

    BookTexts bookTexts;
    const bool haveBook = loadBookTexts(opt.dataDir, bookTexts);
    if (useHud) {
        hud.setItems(&items);
        hud.setOnTextClosed([&]() { sg.v88 = 1; });

        hud.setOnEat([&](int x, int y) { stats.eat(x - hud.viewLeft(), y - hud.viewTop(), selectedHand); });
        SDL_ShowCursor(SDL_DISABLE);
    }

    auto newGame = [&]() {

        selectedHand = 0;

        stats.newGame(rng);
        swing.reset();
        player.setForm(0);
        if (useHud) hud.setDead(false);

        states.resetAll(mapNames);
        items.reset();
        scripts.clearVars();
        scripts.clearCounters();

        stats.lastUse = 0;
        sg.v65 = sg.v82 = sg.v88 = sg.v66 = 0;
        doors.var84 = 0;
        floorEvents.shock = 0;

        const MapInfo* start = nullptr;
        for (const MapInfo& m : kMaps)
            if (m.number == 1) start = &m;
        if (start) enterMap(*start, 1, 6, 0);

        events.run(&floorEvents);
        renderer.setViewTarget(255);
        renderer.setViewDist(0);
        player.setState2();
    };

    auto openOptions = [&]() {
        if (!useHud) return;
        player.fwd = player.back = player.strafeL = player.strafeR = player.turnL = player.turnR = false;
        int sum = 0;
        for (int n = 0; n < 7; ++n) sum += stats.f[n].v20;
        hud.openOptions(
            [&]() -> const std::vector<uint8_t>& {
                renderer.resize(0xA0, 0x6C);
                anim.writeTables();
                renderer.render(level, anim, makeView());
                return renderer.pixels();
            },
            sum);
    };

    auto saveCurrentMap = [&](int cur) {
        states.forgetOldAreas(cur, mapNames);
        items.leaveMap(sprites);
        if (info) saveLevelState(info->name);
        if (cur >= 0 && cur < 27) states.visited[cur] = 1;
    };
    auto findMap = [&](int number) -> const MapInfo* {
        for (const MapInfo& mi : kMaps)
            if (mi.number == number) return &mi;
        return nullptr;
    };
    bool loadingLeft = false;
    auto scriptEnter = [&](int cx, int cy, int dir, int dest) {

        items.var79 = 0;
        player.speed = 0;
        player.fwd = player.back = player.strafeL = player.strafeR = player.turnL = player.turnR = false;
        player.jump = 0;
        player.airborne = false;

        renderer.setViewTarget(1);
        if (useHud) hud.message("", 2, events);
        const View waitView = makeView();
        waitWhile([&]() { return renderer.viewDist() > 1; },
                  [&]() {
                      anim.writeTables();
                      renderer.render(level, anim, waitView);
                      if (useHud) {
                          hud.blit3D(renderer.pixels(), renderer.width(), renderer.height());
                          present(hud.screen(), true);
                      } else {
                          present(renderer.pixels(), true);
                      }
                  });

        const int cur = sg.v62;
        const bool loading = useHud && (dest != 0 || cur == 1);
        const bool keep = (dest == 0 && cur == 1) || (dest == 7 && (cur == 6 || cur == 13 || cur == 15 || cur == 18));
        if (loading) {
            fadeOut(35);
            const int sp = cat.find("shadowpage");
            if (sp >= 0) hud.drawPicAt(sp, 0, 0);
            waitWhile([&]() { return fader.mode != 0; }, nullptr);
            present(hud.screen(), false);
            const std::vector<uint8_t>* palData = sp >= 0 ? cat.get(sp + 1) : nullptr;
            if (palData && palData->size() >= 768) {
                fadeIn(35, palData->data());
                waitWhile([&]() { return fader.mode != 0; }, nullptr);
            }
        }

        player.x = (cx * 64 + 32) << 16;
        player.y = (cy * 64 + 32) << 16;
        if (dir < 256) player.angle = dir * 256;
        sg.v60 = cx;
        sg.v61 = cy;
        renderer.setViewTarget(255);

        if (dest != 0) {
            saveCurrentMap(cur);
            const MapInfo* to = findMap(dest);
            if (!to || !loadMap(*to)) {
                running = false;
                return;
            }
            sg.v62 = dest;

            stats.enterByScript();
            if (useHud) {
                const HudPlayer hp = makeHudPlayer();
                if (hud.page() == 2) {
                    hud.drawGroupNow(hud.panel() == 1 ? 11 : 10, hp);
                } else if (hud.page() == 1) {
                    hud.drawGroupNow(3, hp);
                    hud.drawGroupNow(2, hp);
                }
            }
        }

        if (!(player.state == 0x40 && sg.v62 == 25)) player.z = level.floorHeight(player.x, player.y);

        sg.v85 = static_cast<int32_t>(player.z >> 16);
        if (useHud) hud.markGroup(3);

        player.enterMap(sg.v62);
        drainInput();

        auto leaveLoading = [&]() {
            loadingLeft = false;
            fadeOut(35);
            waitWhile([&]() { return fader.mode != 0; }, nullptr);
            hud.redrawPageAfterLoading();
            front.assign(front.size(), 0);
            fadeIn(35, basePal.data());
        };
        if (loading && !keep) {
            leaveLoading();
        } else {
            loadingLeft = loading;
            events.run(&floorEvents);

            if (loadingLeft) leaveLoading();
        }
    };

    auto enterGameScreen = [&](int s, bool wasMode13) {
        loadingLeft = false;

        items.var79 = 0;
        player.lastStepDir = 0;

        if (wasMode13) {
            fadeOut(35);
            waitWhile([&]() { return fader.mode != 0; }, nullptr);
        }

        stats.cat674CD = 0;

        renderer.setLightType(0);

        front.assign(front.size(), 0);

        fadeIn(70, basePal.data());

        if (useHud) hud.enterSteps(s, [&]() { present(hud.screen(), true); });
    };

    auto playInterlude = [&](int n) {

        if (n == 6 && useHud) {
            fadeOut(35);
            const int sp = cat.find("shadowpage");
            if (sp >= 0) hud.drawPicAt(sp, 0, 0);
            waitWhile([&]() { return fader.mode != 0; }, nullptr);
            present(hud.screen(), false);
            const std::vector<uint8_t>* palData = sp >= 0 ? cat.get(sp + 1) : nullptr;
            if (palData && palData->size() >= 768) fadeIn(35, palData->data());
        }

        waitWhile([&]() { return fader.mode != 0; }, nullptr);

        static const char* kNames[7] = {nullptr, "zardaz", "wolf", "boarlord", "lobster", "ssair", "golem"};
        if (n >= 1 && n <= 6 && running) playMovieFile(kNames[n], false);

        drainInput();
        player.fwd = player.back = player.strafeL = player.strafeR = player.turnL = player.turnR = false;
        enterGameScreen(useHud ? hud.step() : 7, true);
    };

    auto drawPlainStep = [&]() {
        pumpInterrupts();
        SDL_PumpEvents();
        View v;
        v.x = (player.x >> 16) + 0.5;
        v.y = (player.y >> 16) + 0.5;
        v.z = (player.z >> 16) + 0.5;
        v.angle = (player.angle >> 8) & 255;
        renderer.render(level, anim, v);
        if (useHud) {
            hud.blit3D(renderer.pixels(), renderer.width(), renderer.height());
            present(hud.screen(), true);
        } else {
            present(renderer.pixels(), true);
        }
    };
    auto moveToMap = [&](int dest) -> bool {
        const int cur = sg.v62;
        saveCurrentMap(cur);
        const MapInfo* to = findMap(dest);
        if (!to) {
            showError("Map number " + std::to_string(dest) + " is not in this game.");
            running = false;
            return false;
        }
        if (!loadMap(*to)) {
            running = false;
            return false;
        }
        sg.v62 = dest;

        player.x = (((player.x >> 22) * 64) + 32) << 16;
        player.y = (((player.y >> 22) * 64) + 32) << 16;
        return true;
    };

    auto moveDown = [&]() {
        player.speed = 0;
        if (useHud) hud.message("", 2, events);

        const int32_t fl = level.floorHeight(player.x, player.y);
        while (running && (player.z >> 16) > (fl >> 16)) {
            drawPlainStep();
            player.z -= 0x10000;
        }
        floorEvents.removeWaterEvents();
        const int32_t eyeBefore = player.eye;
        if (!moveToMap(sg.v62 + 1)) return;
        player.z = level.floorHeight(player.x, player.y) + eyeBefore;
        player.setState40();
        player.state = 0x40;
        renderer.setOutdoor(false);
        player.inWater = 1;

        renderer.setViewTarget(255);
        floorEvents.water = 0;
    };

    auto moveUp = [&]() {
        if (sg.v90 & (2 << stats.form)) {
            if (useHud) hud.message("You may not surface in this form.", 1, events);
            return;
        }

        const int c = level.c(player.x >> 22, player.y >> 22);
        bool ok = c == 13;
        for (const char* nm : {"fanim_water", "fanim_bile", "fanim_newblood", "fanim_blood"}) {
            const int idx = cat.find(nm);
            if (idx < 0) continue;
            const int k = idx - renderer.startflats;
            if (c >= k && c <= k + 2) ok = true;
        }
        if (!ok) return;
        if (useHud) hud.message("", 2, events);
        player.speed = 0;

        const int32_t ce = level.ceilingHeight(player.x, player.y);
        while (running && (player.z >> 16) < (ce >> 16) - 4) {
            drawPlainStep();
            player.z += 0x10000;
        }
        floorEvents.removeWaterEvents();
        if (!moveToMap(sg.v62 - 1)) return;
        player.z = level.floorHeight(player.x, player.y);
        player.setStateSurface();
        player.inWater = 0;

        floorEvents.water = 0;
    };

    auto canDive = [&]() {
        const int cx = player.x >> 22, cy = player.y >> 22;
        if (level.floorType(cx, cy) != 3) return false;
        return sg.v62 != 2 || level.b(cx, cy) == 0xAC;
    };

    auto heightKey = [&](int v) {
        const int st = player.state;
        if (st != 0x40 && st != 8 && st != 0x10 && st != 0x80) return;
        const int32_t fl = level.floorHeight(player.x, player.y);
        const int32_t ce = level.ceilingHeight(player.x, player.y);
        int32_t unit = ce - fl;
        if (hud.page() == 1) unit /= 11;
        else if (hud.page() == 2) unit /= 13;
        if (v == 1) {
            if (player.z + unit < ce - 0xC6C00 - player.eye && st != 8) {
                if (player.step(level, 0, 0, unit)) sg.v85 += unit;
            } else if (st == 0x40) {
                moveUp();
            }
        } else {
            if (player.z - unit > fl + static_cast<int16_t>(player.boxH)) {
                if (player.step(level, 0, 0, -unit)) sg.v85 -= unit;
            } else if (player.state == 8 && canDive()) {
                moveDown();
            }
        }

        z687CC = player.z + player.shakeZ + player.eye;
        if (useHud) hud.drawGemNow(makeHudPlayer());
    };

    auto heightBand = [&](int my) {
        static const uint8_t kBand1[11] = {13, 25, 37, 49, 61, 73, 85, 97, 108, 119, 130};
        static const uint8_t kBand2[13] = {29, 41, 53, 65, 77, 89, 101, 113, 125, 137, 149, 161, 173};
        const bool p2 = hud.page() == 2;
        const uint8_t* tbl = p2 ? kBand2 : kBand1;
        const int st = player.state;
        if (st == 8 && my >= (p2 ? 0xBA : 0x8E) && canDive()) {
            moveDown();
        } else if (st == 0x40 && my <= tbl[0]) {
            moveUp();
        } else if (st == 0x40 || st == 0x10 || st == 0x80) {

            int b = -1;
            for (int i = 0; i <= 10; ++i)
                if (tbl[i] < my) b = i;
            const int32_t fl = level.floorHeight(player.x, player.y);
            const int32_t ce = level.ceilingHeight(player.x, player.y);
            const int n = p2 ? 13 : 11;
            const int32_t unit = (ce - fl) / n;
            int32_t d = fl + (n - b) * unit - z687CC;
            if (d > 0) {
                if (z687CC + d > ce - 0xC6C00) d = ce - 0xC6C00 - z687CC;
            } else if (player.z + d < fl) {
                d = fl - player.z;
            }
            player.step(level, 0, p2 ? 0 : player.speed, d);
        }
        z687CC = player.z + player.shakeZ + player.eye;
        if (useHud) hud.drawGemNow(makeHudPlayer());
    };

    scripts.readVar = [&](int n) -> int32_t {
        switch (n) {
            case 60: return sg.v60;
            case 61: return sg.v61;
            case 62: return sg.v62;
            case 63:
            case 71: return items.cursorNumber;
            case 65: return sg.v65;
            case 66: return sg.v66;
            case 67: return renderer.outdoor() ? 0 : 1;
            case 68: return stats.f[0].health;
            case 69: return stats.power;
            case 70: return player.state;
            case 72: return stats.form;
            case 78: return stats.cat674CD;
            case 79: return items.var79;
            case 80: return items.var80;
            case 81: return sg.v81;
            case 82: return sg.v82;
            case 83: return stats.lastUse;
            case 84: return doors.var84;
            case 85: return sg.v85;
            case 86: return renderer.pickWallX();
            case 87: return renderer.pickWallY();
            case 88: return sg.v88;
            case 89: return player.lastStepDir;
            case 90: return sg.v90;
            default: return 0;
        }
    };
    scripts.writeVar = [&](int n, int32_t v) {
        switch (n) {
            case 60: sg.v60 = v; break;
            case 61: sg.v61 = v; break;
            case 62: sg.v62 = v; break;
            case 63:
            case 71: items.cursorNumber = v; break;
            case 65: sg.v65 = v; break;
            case 66: sg.v66 = v; break;
            case 67: renderer.setOutdoor(v == 0); break;
            case 68: stats.f[0].health = v; break;
            case 69: stats.power = v; break;
            case 70: player.state = v; break;
            case 72:
                stats.form = v;
                if (v >= 0 && v <= 6) player.form = v;
                break;
            case 78: stats.cat674CD = v; break;
            case 79: items.var79 = v; break;
            case 80: items.var80 = v; break;
            case 81: sg.v81 = v; break;
            case 82: sg.v82 = v; break;
            case 83: stats.lastUse = v; break;
            case 84: doors.var84 = v; break;
            case 85: sg.v85 = v; break;
            case 88: sg.v88 = v; break;
            case 89: player.lastStepDir = v; break;
            case 90: sg.v90 = v; break;
            default: break;
        }
    };

    {
        static bool warnedCmd[64] = {};
        scripts.command = [&](int cmd, const std::vector<int32_t>& a, Event&) -> bool {
            auto arg = [&](size_t i) -> int32_t { return i < a.size() ? a[i] : 0; };
            switch (cmd) {
                case 10:
                    scriptEnter(arg(0), arg(1), arg(2), arg(3));
                    return true;
                case 11:
                    renderer.setLightType(arg(0));
                    return true;
                case 12: {
                    const int d = doors.findByEditor(arg(0) & 0xFF);
                    doors.setLocked(d, false);
                    const char* msg = nullptr;
                    doors.startOpen(d, events, &msg);
                    return true;
                }
                case 13: {
                    const int d = doors.findByEditor(arg(0) & 0xFF);
                    doors.startClose(d, events);
                    return true;
                }
                case 17:
                    renderer.setViewTarget(arg(0));
                    return true;
                case 19:
                    stats.allowMorph(arg(0));
                    return true;
                case 7: {
                    const int idx = objects.findByEditor(arg(0) & 0xFF);
                    if (idx < static_cast<int>(objects.list().size())) {
                        const Object& o = objects.list()[idx];
                        if (o.sprite >= 0) {
                            const SpriteFrame& f = sprites.at(o.sprite);
                            collision.removeObject(idx, f.X >> 22, f.Y >> 22);
                        } else {
                            collision.removeObject(idx, -1, -1);
                        }
                        objects.remove(idx);
                    }
                    return true;
                }
                case 4: {
                    const int edge = arg(0);
                    if (edge != 0 && edge != 1) {
                        showError("ERROR (REMOVE WALL) - Invalid Wall: Type=" + std::to_string(edge) + ", x=" +
                                  std::to_string(arg(1)) + ", y=" + std::to_string(arg(2)));
                        running = false;
                        return true;
                    }
                    collision.removeWall(level, edge, arg(1), arg(2));
                    return true;
                }
                case 9:
                    if (!level.setTile(arg(0), arg(1), arg(2), arg(3))) {
                        showError("Invalid Tile Type.");
                        running = false;
                    }
                    return true;
                case 14: {
                    const int flags = (arg(3) & 0xFF) | 0x80;
                    if (!collision.addWall(level, renderer.startwalls, arg(0), arg(1), arg(2), flags)) {
                        showError("Not North/West wall (" + std::to_string(flags) + ")");
                        running = false;
                    }
                    return true;
                }
                case 16:
                    if (arg(0) == 0) {
                        items.cursorRef() = -1;
                        items.cursorNumber = 0;
                        if (useHud) hud.resetCursorPic(std::max(0, hud.lastRegion()));
                    } else {
                        items.cursorRef() = items.findByEditor(arg(0) & 0xFF);
                        if (useHud) hud.setCursorPic(items.handPic(items.cursor()));
                    }
                    return true;
                case 33:
                    for (int x = 0; x < 32; ++x)
                        for (int y = 0; y < 32; ++y)
                            if (level.a(x, y) == arg(0)) level.setTile(x, y, 1, arg(1));
                    return true;
                case 35: {
                    const int it = items.findByEditor(arg(0) & 0xFF);
                    collision.unlinkItem(it, arg(1), arg(2));
                    items.drop(it, arg(1) * 64 + arg(3), arg(2) * 64 + arg(4), sprites, collision, level);
                    return true;
                }
                case 38: {
                    const int it = items.findByEditor(arg(0) & 0xFF);
                    if (items.at(it).sprite >= 0) sprites.at(items.at(it).sprite).owner = -1;
                    return true;
                }
                case 8:
                    motion.placeObject(objects.findByEditor(arg(0) & 0xFF), arg(1), arg(2), arg(3));
                    return true;
                case 20:
                    motion.startSlide(a);
                    return true;
                case 23:
                    motion.startFloor(a);
                    return true;
                case 24:
                    motion.startCeiling(a);
                    return true;
                case 28:
                    collision.startBurn(arg(0), arg(1), arg(2));
                    return true;
                case 25:
                    motion.startWallBottom(a);
                    return true;
                case 26:
                    slay(arg(0));
                    return true;
                case 40:
                    stats.addExp(arg(0), hud.difficulty());
                    return true;
                case 31:
                    if (arg(0) != 0 || arg(2) != 0) {
                        console.print("script command 31 with a monster is not implemented yet");
                        return true;
                    }
                    morphPicture.start(objects.findByEditor(arg(1) & 0xFF), objects.findByEditor(arg(3) & 0xFF), arg(5),
                                       arg(4));
                    return true;
                case 36: {
                    const int n = arg(0) - kFirstBookText;
                    if (!useHud || !haveBook || n < 0 || n >= kBookTexts) {

                        if (!haveBook && n == 0) console.print("credits text not found in the game folder. page skipped");
                        sg.v88 = 1;
                        return true;
                    }
                    sg.v88 = 0;
                    hud.openText(bookTexts[n]);
                    return true;
                }
                case 41:
                    playInterlude(arg(0));
                    return true;
                case 34:
                    objects.startObelisk(objects.findByEditor(arg(0) & 0xFF), events);
                    return true;
                case 27: {
                    const int d = doors.findByEditor(arg(1) & 0xFF);
                    doors.setLocked(d, arg(0) != 0);
                    return true;
                }
                default:
                    if (cmd >= 0 && cmd < 64 && !warnedCmd[cmd]) {
                        warnedCmd[cmd] = true;
                        std::fprintf(stderr, "script command %d is not implemented yet\n", cmd);
                        console.print("script command " + std::to_string(cmd) + " is not implemented yet");
                    }
                    return false;
            }
        };
    }

    static const int kFormHeight8[7] = {10, 10, 6, 32, 9, 38, 12};
    static const char* kFormName[7] = {nullptr, "cat", "pixie", "eye", "swimmer", "dragon", "golem"};

    auto waitTicks = [&](int n) {
        pumpInterrupts();
        const uint32_t start = clockCount;
        while (running && static_cast<int32_t>(clockCount - start) < n) {
            SDL_PumpEvents();
            SDL_Delay(1);
            pumpInterrupts();
        }
    };

    auto headBlocked = [&](int b) {
        const int h = player.state == 8 ? kFormHeight8[b] : Player::kFormBox[b][2];
        return level.d(player.x >> 22, player.y >> 22) <= (player.z >> 16) + h;
    };

    auto applyMoveState = [&](int n) {
        player.prevFloorType = 0;
        const int ft = level.floorType(player.x >> 22, player.y >> 22);
        if (n == 0) {
            if (player.state != 0x40) {
                if (ft == 3 || ft == 7 || ft == 8 || ft == 10) player.setState8();
                else if (ft == 1 || ft == 2 || ft == 4 || ft == 5 || ft == 9 || ft == 11) player.setState2();
            }
            player.perFrame(level);
        } else if (n == 3) {
            if (player.state != 0x40) player.setState80();
        } else if (n == 5) {
            if (player.state != 0x40) player.setState10();
        } else {
            if (player.state != 8 && player.state != 0x40) {
                if (ft == 3) player.setState8();
                else player.setState2();
            }
        }
    };

    auto setForm = [&](int n) {
        if (!stats.setForm(n, rng)) return false;
        player.setForm(n);
        return true;
    };

    auto morphFrame = [&](int pic, int minTicks) {
        pumpInterrupts();
        const uint32_t start = clockCount;
        if (useHud) {
            if (hud.page() == 1) {
                hud.drawPicAt(cat.find("morphmain"), 225, 0);
                hud.drawPicMasked(pic, 225, 0);
            } else {
                hud.drawPicAt(pic, 265, 1);
            }
            present(hud.screen(), false);
        }
        pumpInterrupts();
        const int took = static_cast<int>(clockCount - start);
        waitTicks(minTicks + took);
    };
    auto stopMoving = [&](bool back) {
        player.fwd = false;
        if (back) player.back = false;
        player.speed = 0;
        player.turnL = player.turnR = false;
    };

    auto morphIn = [&](int n) {
        const bool ok = setForm(n);
        if (ok) {
            stopMoving(true);

            if (!useHud || hud.page() == 1) {
                const int pre = cat.find("premorph");
                for (int k = 0; k < 3 && running; ++k) morphFrame(pre + k, 3);
                const int s = cat.find(std::string("start") + kFormName[n]);
                const int e = cat.find(std::string("end") + kFormName[n]);
                for (int p = s; s >= 0 && p <= e && running; ++p) morphFrame(p, 2);

                selectedHand = 0;
            } else {
                const int fm = cat.find(std::string(kFormName[n]) + "facemorph");
                for (int k = 0; k < 30 && fm >= 0 && running; ++k) morphFrame(fm + k, 2);
            }
            waitTicks(60);
            stats.morphing = false;
            applyMoveState(n);
        }

        if (useHud) {
            if (hud.page() == 1) {
                hud.setGroupEnabled(3, true);
                hud.setGroupEnabled(2, true);
                hud.markGroup(3);
                hud.markGroup(2);
            } else {
                hud.setGroupEnabled(11, false);
                hud.setGroupEnabled(10, true);
                hud.unmarkGroup(11);
                hud.markGroup(10);
            }
        }
        drainInput();
    };

    auto morphOut = [&](int f) {
        stopMoving(false);
        if (!useHud || hud.page() == 1) {
            const int s = cat.find(std::string("start") + kFormName[f]);
            const int e = cat.find(std::string("end") + kFormName[f]);
            for (int p = e; s >= 0 && p >= s && running; --p) morphFrame(p, 2);
            const int pre = cat.find("premorph");
            for (int k = 2; k >= 0 && running; --k) morphFrame(pre + k, 4);

        } else {
            const int fm = cat.find(std::string(kFormName[f]) + "facemorph");
            for (int k = 29; k >= 0 && fm >= 0 && running; --k) {
                morphFrame(fm + k, 2);
                waitTicks(3);
            }
        }
        waitTicks(60);
        selectedHand = 0;
        setForm(0);
        stats.morphing = false;
        applyMoveState(0);
        if (useHud) {
            if (hud.page() == 1) {
                hud.setGroupEnabled(3, true);
                hud.setGroupEnabled(2, true);
                hud.markGroup(3);
                hud.markGroup(2);
            } else if (hud.panel() == 1) {
                hud.setGroupEnabled(10, false);
                hud.setGroupEnabled(11, true);
                hud.markGroup(11);
                hud.unmarkGroup(10);
            } else if (hud.panel() == 2) {
                hud.setGroupEnabled(11, false);
                hud.setGroupEnabled(10, true);
                hud.markGroup(10);
                hud.unmarkGroup(11);
            }
        }
        drainInput();

    };

    auto startMorph = [&](int n) {

        swing.reset();
        stats.morphing = true;
        auto stopGroups = [&]() {
            if (!useHud) return;
            if (hud.page() == 1) {
                hud.setGroupEnabled(3, false);
                hud.setGroupEnabled(2, false);
            } else {
                hud.setGroupEnabled(10, false);
                hud.setGroupEnabled(11, false);
            }
        };
        if (stats.form == 0) {

            if (n >= 0 && n < 7 && stats.canMorph[n]) {
                stopGroups();
                morphIn(n);
            }
        } else {
            stopGroups();
            morphOut(stats.form);
        }

    };

    auto morphButton = [&](int b) {
        if (stats.morphing) return;

        const Box box = makeBox(player.x, player.y, player.z, Player::kFormBox[b][0], Player::kFormBox[b][1], Player::kFormBox[b][2]);
        const bool blocked = collision.hits(level, player.x, player.y, box) || headBlocked(b);

        if (blocked && (stats.form == 0 || b == 1)) {
            if (useHud) hud.message("Not Enough room to morph.", 1, events);
            return;
        }
        const int f = stats.form;
        if (f == 0) {
            if (stats.canMorph[b]) startMorph(b);
        } else if (f == 1 || f == 4 || f == 5 || f == 6) {
            if (b == 1) startMorph(0);
        } else {
            if (b == 1) {
                startMorph(0);
            } else {

                selectedHand = selectedHand == b + 4 ? 0 : b + 4;
                if (useHud) {
                    if (hud.page() == 1) {
                        hud.markGroup(3);
                        hud.markGroup(2);
                    } else {
                        hud.markGroup(13);
                        hud.markGroup(hud.panel() == 1 ? 11 : 10);
                    }
                }

            }
        }
    };

    slay = [&](int i) {
        if (i < 0 || i >= Monsters::kMax) return;
        const Monster& mon = monsters.list()[i];
        if (!Monsters::alive(mon)) return;
        for (const Monster::Drop& d : mon.drops)
            if (d.kind != 0)
                items.spawn(d.kind, d.count, mon.X, mon.Y, level.floorHeight(mon.X, mon.Y), sprites, collision);
        sg.v66 = i;
        const int exp = mon.exp;
        monsters.kill(i);
        stats.addExp(exp, hud.difficulty());

    };

    auto swingTick = [&]() {
        if (!swing.active()) return;
        Swing::World w;
        w.form = stats.form;
        w.extra = stats.f[stats.form].strength - stats.f[stats.form].baseStrength;
        w.x = player.x, w.y = player.y, w.z = player.z;
        w.angle = (player.angle >> 8) & 255;
        w.boxW = player.boxW, w.boxD = player.boxD, w.boxH = player.boxH;
        int mx = 0, my = 0, sx = 0;
        SDL_GetMouseState(&mx, &my);
        toScreen(mx, my, sx, w.mouseY);
        w.right = shownW, w.bottom = shownH;
        if (useHud) w.left = hud.viewLeft(), w.top = hud.viewTop(), w.right = hud.viewRight(), w.bottom = hud.viewBottom();
        w.level = &level;
        w.col = &collision;
        w.rng = &rng;
        w.onMonster = [&](int i, int power) {
            if (monsters.hurt(i, 0, power)) slay(i);
        };
        w.onWall = [&](int32_t value) { sg.v65 = value; };
        swing.tick(w);
    };

    auto die = [&]() {
        if (stats.dead) return;

        stats.cat674CD = 0;
        player.inWater = 0;

        if (useHud) hud.barsTick(makeHudPlayer());

        if (stats.form != 0) startMorph(0);

        swing.hide();
        stats.dead = true;
        if (useHud) {
            hud.setDead(true);
            hud.drawDirtyGroups(makeHudPlayer());

            const int pic = cat.find("deadhuman");
            const int s = renderer.viewDist() / 9;
            int w = renderer.viewDist() - s;
            for (int i = 0; i < 10 && running; ++i) {

                if (pic >= 0) hud.drawPicAt(pic + i, hud.faceX(), hud.faceY());
                present(hud.screen(), true);

                if (w < 0) w = 0;
                renderer.buildLightTable(w);

                View v;
                v.x = (player.x >> 16) + 0.5;
                v.y = (player.y >> 16) + 0.5;
                v.z = ((player.z + player.eye) >> 16) + 0.5;
                v.angle = (player.angle >> 8) & 255;
                renderer.render(level, anim, v);

                hud.blit3D(renderer.pixels(), renderer.width(), renderer.height());
                present(hud.screen(), true);

                const int start = pendingTicks;
                while (running && pendingTicks - start < 5) {
                    pumpInterrupts();
                    SDL_PumpEvents();
                    SDL_Delay(1);
                }

                w -= s;
            }
        }

        openOptions();
    };
    floorEvents.die = die;
    stats.onRanOutOfPower = [&]() {

        if (!headBlocked(0)) startMorph(0);
        else die();
    };
    if (useHud) {
        hud.setOnNewGame(newGame);
        hud.setOnQuit([&]() { running = false; });
        hud.setOnOpenOptions(openOptions);
        hud.setOnUp(moveUp);
        hud.setOnBand(heightBand);
        hud.setOnMorph(morphButton);
        floorEvents.page = [&]() { return hud.page(); };
        floorEvents.drawBars = [&]() { hud.barsTick(makeHudPlayer()); };
        floorEvents.message = [&](const char* m) { hud.message(m, 1, events); };
    }

    static const char* kFormWord[7] = {"human", "cat", "pixie", "eye", "swimmer", "dragon", "golem"};
    console.print("type help for the list of commands");
    auto redrawHud = [&]() {
        if (!useHud) return;
        if (hud.page() == 1) {
            hud.markGroup(3);
            hud.markGroup(2);
        } else if (hud.page() == 2) {
            hud.markGroup(13);
            hud.markGroup(hud.panel() == 1 ? 11 : 10);
        }
    };
    console.onCommand = [&](const std::vector<std::string>& w) {
        auto say = [&](const std::string& t) { console.print(t); };
        auto toInt = [](const std::string& t, int& v) {
            char* end = nullptr;
            const long n = std::strtol(t.c_str(), &end, 10);
            if (t.empty() || !end || *end != 0 || n < -1000000000L || n > 1000000000L) return false;
            v = static_cast<int>(n);
            return true;
        };
        auto num = [&](size_t i, int& v) { return i < w.size() && toInt(w[i], v); };
        auto str = [](int v) { return std::to_string(v); };
        const std::string& c = w[0];

        auto standable = [&](const Level& lv, int x, int y) {
            return Level::inMap(x, y) && lv.a(x, y) != 1 && lv.d(x, y) - lv.b(x, y) > Player::kFormBox[0][2];
        };

        if (c == "help") {

            static const char* kHelp[][4] = {
                {"forms", "unlock forms", "forms", "unlock every form"},
                {"morph", "change form", "morph 0-6",
                 "change form. 0 human, 1 cat, 2 pixie, 3 eye, 4 swimmer, 5 dragon, 6 golem. names work too"},
                {"health", "set health", "health n", "set the health of this form. raises the maximum if needed"},
                {"power", "set power", "power n", "set power. raises the maximum if needed"},
                {"god", "full health", "god", "health stays full (on/off)"},
                {"kill", "die", "kill", "die"},
                {"map", "go to a map", "map name [x y [dir]]", "go to a map. example: map ruinsb 10 10"},
                {"maps", "list maps", "maps", "list the maps"},
                {"tp", "move in map", "tp x y [dir]",
                 "move inside this map. dir is 0-255: 0 east, 64 north, 128 west, 192 south"},
                {"noclip", "ignore walls", "noclip", "walk through walls (on/off)"},
                {"monsters", "hide monsters", "monsters [on / off]", "list the monsters here, or take them away while you explore"},
                {"pos", "show position", "pos", "show the position, state and floor"},
                {"items", "list items", "items [word]", "list the item types. example: items wand"},
                {"give", "get an item", "give number / give name", "get an item. example: give 45"},
                {"clearitems", "empty slots", "clearitems", "remove the items in the slots and hands of this form"},
                {"var", "script value", "var n [value]", "show or set a script variable"},
                {"clear", "clear text", "clear", "clear this text"},
            };
            const std::string M(1, Console::kMark);
            if (w.size() > 1) {
                for (const auto& h : kHelp)
                    if (w[1] == h[0]) {
                        console.printMarked(M + h[2] + M);
                        return say(h[3]);
                    }
                return say("unknown command: " + w[1]);
            }

            constexpr int kN = sizeof(kHelp) / sizeof(kHelp[0]), kRows = (kN + 1) / 2;
            for (int row = 0; row < kRows; ++row) {
                std::string line;
                for (int k = row; k < kN; k += kRows) {
                    const std::string name = kHelp[k][0], text = kHelp[k][1];
                    line += M + name + M + std::string(11 - name.size(), ' ') + text;
                    if (k + kRows < kN) line += std::string(16 - text.size(), ' ');
                }
                console.printMarked(line);
            }
            console.printMarked("details: " + M + "help tp" + M + "  scroll: pgup / pgdn  " + M + "ctrl+v" + M + ": paste");
            return;
        }
        if (c == "clear") return console.clear();
        if (c == "maps") {
            std::string line;
            for (const MapInfo& m : kMaps) {
                const std::string t = str(m.number) + " " + m.name + (m.ax < 0 ? "*" : "");
                if (line.size() + t.size() + 2 > 52) say(line), line.clear();
                line += (line.empty() ? "" : "  ") + t;
            }
            if (!line.empty()) say(line);
            say("* = needs x y, for example: map ruinbwat 10 10");
            return;
        }
        if (c == "items") {
            const std::string want = w.size() > 1 ? w[1] : "";
            int n = 0;
            for (const ItemType& t : items.types()) {
                if (t.id == 0 || t.name.empty()) continue;
                if (!want.empty() && lowerAZ(t.name).find(want) == std::string::npos) continue;
                say(str(t.id) + " " + t.name);
                ++n;
            }
            say(str(n) + " types. item slots used: " + str(items.count()) + " / " + str(Items::kMax) +
                (n > 7 ? "  (page up: scroll)" : ""));
            return;
        }
        if (c == "pos") {
            const int x = player.x >> 22, y = player.y >> 22;
            char b[96];
            say(std::string("map ") + info->name + " (" + str(info->number) + ")  cell " + str(x) + "," + str(y) + "  dir " +
                str((player.angle >> 8) & 255));
            std::snprintf(b, sizeof b, "x %.2f  y %.2f  z %.2f  eye %.2f", player.x / 65536.0, player.y / 65536.0,
                          player.z / 65536.0, player.eye / 65536.0);
            say(b);
            std::snprintf(b, sizeof b, "form %d %s  state %d  speed %.3f / %.3f", stats.form, kFormWord[stats.form],
                          player.state, player.speed / 65536.0, player.fwdMax / 65536.0);
            say(b);
            say("health " + str(stats.f[stats.form].health) + " / " + str(stats.f[stats.form].maxHealth) + "  power " +
                str(stats.power) + " / " + str(stats.maxPower));
            say("floor type " + str(level.floorType(x, y)) + "  floor picture " + str(level.a(x, y)));
            return;
        }
        if (c == "var") {
            int n = 0, v = 0;
            if (!num(1, n) || !((n >= 0 && n <= 58) || (n >= 60 && n <= 90 && n != 64))) return say("var 0-58 or 60-90");
            if (w.size() > 2) {
                if (!num(2, v)) return say("the value must be a number");

                if (n == 60 || n == 61 || n == 62 || n == 70 || n == 72 || n == 86 || n == 87)
                    return say("this variable is read only here. use map, tp or morph");
                scripts.set(n, v);
            }
            say("var " + str(n) + " = " + str(scripts.get(n)));
            return;
        }
        if (c == "god") {
            god = !god;
            return say(god ? "god on" : "god off");
        }
        if (c == "noclip") {
            player.noclip = !player.noclip;
            return say(player.noclip ? "noclip on" : "noclip off");
        }

        if (c == "monsters" || c == "nomonsters") {
            const std::string want = c == "nomonsters" ? "off" : w.size() > 1 ? w[1] : "";
            if (want == "on" || want == "off") {
                const Box b = makeBox(player.x, player.y, player.z, player.boxW, player.boxD, player.boxH);
                if (!monsters.setHidden(want == "off", collision, b)) return say("a monster stands here. move away first");
            } else if (!want.empty()) {
                return say("monsters on / monsters off");
            }
            int total = 0;
            for (const Monster& m : monsters.list()) total += Monsters::alive(m) ? 1 : 0;
            say(std::string("monsters ") + (monsters.hidden() ? "off" : "on") + ", " + str(total) + " in this map");
            std::string line;
            for (int k = 0; k < Monsters::kMaxTypes; ++k) {
                int n = 0;
                for (const Monster& m : monsters.list())
                    if (Monsters::alive(m) && m.type == k) ++n;
                if (n == 0) continue;
                const std::string t = str(n) + " " + monsters.type(k).name;
                if (line.size() + t.size() + 2 > 52) say(line), line.clear();
                line += (line.empty() ? "" : "  ") + t;
            }
            if (!line.empty()) say(line);
            return;
        }

        static const char* kPlayOnly[] = {"forms", "morph", "power", "health", "map", "tp", "give", "clearitems", "kill"};
        bool known = false;
        for (const char* k : kPlayOnly) known = known || c == k;
        if (!known) return say("unknown command: " + c + "  (type help)");
        if (stats.dead) return say("you are dead. start a new game first");
        if (useHud && !(hud.gameRunning() && hud.viewShown())) return say("close the page first");

        if (c == "forms") {
            for (int n = 1; n < 7; ++n) stats.allowMorph(n);
            redrawHud();
            return say("all forms unlocked");
        }
        if (c == "power" || c == "health") {
            int n = 0;
            const bool hp = c == "health";
            if (!num(1, n) || n < (hp ? 1 : 0) || n > 9999) return say(hp ? "health 1-9999" : "power 0-9999");
            int& cur = hp ? stats.f[stats.form].health : stats.power;
            int& top = hp ? stats.f[stats.form].maxHealth : stats.maxPower;
            const bool raised = n > top;
            if (raised) top = n;
            cur = n;
            if (hp) stats.syncPercent();
            redrawHud();
            return say(c + " " + str(cur) + " / " + str(top) + (raised ? "  (maximum raised)" : ""));
        }
        if (c == "kill") {
            god = false;
            console.close();
            stats.f[stats.form].health = 0;
            return;
        }
        if (c == "morph") {
            int n = -1;
            if (!num(1, n) && w.size() > 1)
                for (int k = 0; k < 7; ++k)
                    if (w[1] == kFormWord[k]) n = k;
            if (n < 0 || n > 6) return say("morph 0-6 (human cat pixie eye swimmer dragon golem)");
            if (n == stats.form) return say(std::string("you are already ") + kFormWord[n]);

            const Box box = makeBox(player.x, player.y, player.z, Player::kFormBox[n][0], Player::kFormBox[n][1],
                                    Player::kFormBox[n][2]);
            if (collision.hits(level, player.x, player.y, box) || headBlocked(n)) return say("not enough room to morph");
            console.close();
            if (stats.form != 0) startMorph(0);
            if (n != 0 && running) {
                stats.allowMorph(n);
                startMorph(n);
            }
            return say(stats.form == n ? std::string("form ") + kFormWord[n] : "not enough power to morph");
        }
        if (c == "tp") {
            int x = 0, y = 0, d = (player.angle >> 8) & 255;
            if (!num(1, x) || !num(2, y) || (w.size() > 3 && !num(3, d)) || d < 0 || d > 255)
                return say("tp x y [dir 0-255]");
            if (!standable(level, x, y)) return say("that cell is solid or outside the map");
            player.placeAtCell(level, x, y, d);
            player.speed = 0;
            player.prevFloorType = 0;
            return say("moved to " + str(x) + "," + str(y));
        }
        if (c == "map") {
            const MapInfo* m = nullptr;
            int n = 0;
            const bool isNum = num(1, n);
            for (const MapInfo& k : kMaps)
                if (w.size() > 1 && (isNum ? k.number == n : w[1] == k.name)) m = &k;
            if (!m) return say("unknown map. type maps for the list");
            int x = m->ax, y = m->ay, d = m->adir < 0 ? 0 : m->adir;
            if (w.size() > 2 && (!num(2, x) || !num(3, y) || (w.size() > 4 && !num(4, d)) || d < 0 || d > 255))
                return say("map name [x y [dir 0-255]]");
            if (x < 0) return say(std::string("this map needs a cell: map ") + m->name + " x y");
            Level probe;
            std::string e2;
            if (!probe.load(lib, m->name, &e2)) return say(e2);
            if (!standable(probe, x, y)) return say("that cell is solid or outside the map");
            player.speed = 0;
            gotoMap(*m, x, y, d);
            return say(std::string("entered ") + m->name + " at " + str(x) + "," + str(y));
        }
        if (c == "clearitems") {
            const int n = items.clearHeld(stats.form);
            redrawHud();
            return say(str(n) + " items removed");
        }
        if (c == "give") {
            if (w.size() < 2) return say("give number or name (type items for the list)");
            std::string want;
            for (size_t i = 1; i < w.size(); ++i) want += (i > 1 ? " " : "") + w[i];
            int id = 0;
            const bool isNum = toInt(want, id);
            const auto& ts = items.types();
            int t = -1, hits = 0;
            std::string names;
            for (size_t i = 0; i < ts.size(); ++i) {
                if (ts[i].id == 0 || ts[i].name.empty()) continue;
                const std::string name = lowerAZ(ts[i].name);
                if (isNum ? ts[i].id == id : name == want) {
                    t = static_cast<int>(i), hits = 1;
                    break;
                }
                if (!isNum && name.find(want) != std::string::npos) {
                    t = static_cast<int>(i);
                    ++hits;
                    names += (names.empty() ? "" : ", ") + str(ts[i].id) + " " + name;
                }
            }
            if (hits == 0) return say("no such item. type items for the list");
            if (hits > 1) return say("which one? " + names);
            const int it = items.create(t, sprites);
            if (it < 0) return say("no free item slot (" + str(items.count()) + " / " + str(Items::kMax) + ")");
            for (int i = 0; i < 8; ++i)
                if (items.slot(stats.form, i) < 0) {
                    items.slot(stats.form, i) = it;
                    redrawHud();
                    return say("got " + ts[t].name);
                }
            items.drop(it, player.x >> 16, player.y >> 16, sprites, collision, level);
            return say("slots are full. " + ts[t].name + " is on the floor at your feet");
        }
    };
    auto consoleKey = [&](SDL_Scancode sc, SDL_Keycode sym, Uint16 mod) {

        if (((mod & KMOD_CTRL) && sym == SDLK_v) || ((mod & KMOD_SHIFT) && sc == SDL_SCANCODE_INSERT)) {
            if (char* t = SDL_GetClipboardText()) {
                const std::string text = t;
                SDL_free(t);
                console.paste(text);
            }
            return;
        }
        if ((mod & KMOD_CTRL) && sym >= 0x20 && sym <= 0x7E) return;
        switch (sc) {
            case SDL_SCANCODE_ESCAPE: return console.close();
            case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return console.enter();
            case SDL_SCANCODE_BACKSPACE: return console.backspace();
            case SDL_SCANCODE_UP: return console.historyUp();
            case SDL_SCANCODE_DOWN: return console.historyDown();
            case SDL_SCANCODE_PAGEUP: return console.page(1, SH);
            case SDL_SCANCODE_PAGEDOWN: return console.page(-1, SH);
            case SDL_SCANCODE_KP_0: return console.type('0');
            case SDL_SCANCODE_KP_MINUS: return console.type('-');
            default: break;
        }
        if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_9)
            return console.type(static_cast<char>('1' + (sc - SDL_SCANCODE_KP_1)));

        if (sym >= 0x20 && sym <= 0x7E) console.type(static_cast<char>(sym));
    };

    auto processInput = [&]() {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_KEYDOWN || ev.type == SDL_KEYUP) {
                const bool down = ev.type == SDL_KEYDOWN;
                const SDL_Scancode sc = ev.key.keysym.scancode;
                const Uint16 mod = ev.key.keysym.mod;

                if (down && !ev.key.repeat && sc == SDL_SCANCODE_F11) {
                    console.close();
                    menu.toggleOpen();
                    player.fwd = player.back = player.strafeL = player.strafeR = player.turnL = player.turnR = false;
                    continue;
                }

                if (down && !ev.key.repeat && sc == SDL_SCANCODE_F12 && !(useHud && hud.confirmOpen())) {
                    menu.close();
                    if (console.isOpen()) console.close();
                    else console.open();
                    player.fwd = player.back = player.strafeL = player.strafeR = player.turnL = player.turnR = false;
                    continue;
                }
                if (console.isOpen()) {
                    if (down) consoleKey(sc, ev.key.keysym.sym, mod);
                    continue;
                }
                if (menu.isOpen()) {
                    if (down && sc == SDL_SCANCODE_ESCAPE) menu.close();
                    if (down && sc == SDL_SCANCODE_UP) menu.up();
                    if (down && sc == SDL_SCANCODE_DOWN) menu.down();
                    if (down && (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_LEFT || sc == SDL_SCANCODE_RIGHT ||
                                 sc == SDL_SCANCODE_SPACE))
                        menu.flip();
                    continue;
                }

                if (useHud && hud.confirmOpen()) {
                    if (down) hud.confirmKey(static_cast<int>(ev.key.keysym.sym));
                    continue;
                }

                if (useHud && hud.page() == 5) {
                    if (down) {
                        int ch = static_cast<int>(ev.key.keysym.sym);
                        if (sc == SDL_SCANCODE_ESCAPE) ch = 27;
                        hud.optionsKey(ch, (mod & KMOD_SHIFT) != 0, (mod & KMOD_CTRL) != 0, (mod & KMOD_ALT) != 0);
                    }
                    continue;
                }

                if (useHud && hud.textShown()) {
                    setKey(player, sc, down);
                    if (down && !ev.key.repeat &&
                        (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER || sc == SDL_SCANCODE_SPACE)) {
                        int mx = 0, my = 0, sx = 0, sy = 0;
                        SDL_GetMouseState(&mx, &my);
                        toScreen(mx, my, sx, sy);
                        hud.click(sx, sy, sc == SDL_SCANCODE_SPACE ? 2 : 1, selectedHand, events);
                    }
                    if (down && ((sc == SDL_SCANCODE_Q && (mod & KMOD_CTRL)) || (sc == SDL_SCANCODE_X && (mod & KMOD_ALT))))
                        hud.askQuit();
                    continue;
                }

                if (down && sc == SDL_SCANCODE_ESCAPE) running = false;

                if (down && sc == SDL_SCANCODE_Q && (mod & KMOD_CTRL)) {
                    if (useHud) hud.askQuit();
                    else running = false;
                    continue;
                }
                if (down && sc == SDL_SCANCODE_X && (mod & KMOD_ALT)) {
                    if (useHud) hud.askQuit();
                    else running = false;
                    continue;
                }
                if (down && !ev.key.repeat && sc == SDL_SCANCODE_N) player.noclip = !player.noclip;
                if (down && !ev.key.repeat && ev.key.keysym.sym == SDLK_RIGHTBRACKET) cycleMap(1);
                if (down && !ev.key.repeat && ev.key.keysym.sym == SDLK_LEFTBRACKET) cycleMap(-1);
                setKey(player, sc, down);

                if (down && !ev.key.repeat && sc == SDL_SCANCODE_O) {
                    int mx = 0, my = 0, sx = 0, sy = 0;
                    SDL_GetMouseState(&mx, &my);
                    toScreen(mx, my, sx, sy);

                    const int dx = sx - shownX, dy = sy - shownY;
                    const int rEdge = useHud ? hud.viewRight() : shownW, bEdge = useHud ? hud.viewBottom() : shownH;
                    if (!useHud || (dx != 0 && dx < rEdge && dy != 0 && dy < bEdge)) rightClick(sx, sy, 0, true);
                    else hud.keyO(sx, sy, form, events);
                }

                if (down && useHud) {
                    if (sc == SDL_SCANCODE_F1) openOptions();
                    if (sc == SDL_SCANCODE_TAB) hud.toggleForm();
                    if (sc == SDL_SCANCODE_F3) hud.selectHand(1, selectedHand);
                    if (sc == SDL_SCANCODE_F4) hud.selectHand(2, selectedHand);
                    if (sc == SDL_SCANCODE_F5) hud.selectHand(3, selectedHand);
                    if (sc == SDL_SCANCODE_F6) hud.selectHand(4, selectedHand);

                    const SDL_Keycode k = ev.key.keysym.sym;
                    const bool shift = (mod & KMOD_SHIFT) != 0;
                    if (k == SDLK_EQUALS || k == SDLK_PLUS || k == SDLK_KP_PLUS) heightKey(1);
                    if ((k == SDLK_MINUS && !shift) || k == SDLK_KP_MINUS) heightKey(2);
                }
            }
            if (ev.type == SDL_MOUSEBUTTONDOWN && !menu.isOpen() && !console.isOpen() &&
                (ev.button.button == SDL_BUTTON_LEFT || ev.button.button == SDL_BUTTON_RIGHT)) {
                const int b = ev.button.button == SDL_BUTTON_LEFT ? 1 : 2;
                int sx = 0, sy = 0;
                toScreen(ev.button.x, ev.button.y, sx, sy);
                if (useHud) {

                    if (hud.click(sx, sy, b, selectedHand, events) && b == 2) rightClick(sx, sy, selectedHand);
                } else if (b == 2) {
                    rightClick(sx, sy, selectedHand);
                }
            }
        }
    };
    if (!opt.movie.empty()) {
        playMovieFile(opt.movie, opt.movie == "end" || opt.movie == "END");
        running = false;
    }

    if (running) enterGameScreen(useHud ? hud.step() : 7, false);
    std::vector<uint8_t> scene;
    while (running) {
        processInput();

        pumpInterrupts();
        int ticksNow = pendingTicks;
        pendingTicks = 0;
        if (ticksNow > 100) ticksNow = 1;
        const bool timePassed = ticksNow > 0;
        for (; ticksNow > 0 && running; --ticksNow) {

            if (useHud && hud.confirmOpen()) continue;

            if (console.isOpen()) {
                processInput();
                continue;
            }

            if ((!useHud || hud.gameRunning()) && !stats.dead) {

                player.stateStep(level);

                collision.burnTick(level, wallFire);

                MonsterTarget target;
                target.x = player.x;
                target.y = player.y;
                target.z = player.z;
                target.angle16 = player.angle;
                target.box = makeBox(player.x, player.y, player.z, player.boxW, player.boxD, player.boxH);
                target.scared = stats.flag674CC != 0;
                target.dead = [&]() { return stats.dead; };
                target.strike = [&](const MonsterType::Attack& a, int dir) {
                    const int before = stats.f[stats.form].health;
                    if (!stats.monsterHit(a.v0, a.v2, a.v6, static_cast<int16_t>(a.vA), rng)) return;
                    if (god) stats.f[stats.form].health = before;
                    if (stats.f[stats.form].health <= 0) die();
                    stats.syncPercent();
                    floorEvents.createPush(dir);
                    if (useHud) hud.markGroup(1);
                };
                monsters.tick(target, collision, level, rng);
                if (!stats.dead) {

                    items.tick(sprites, collision, level);

                    player.moveStep(level);
                    if (player.message && useHud) {

                        hud.message(player.message, 1, events);
                        player.message = nullptr;
                    }

                    if (useHud) hud.faceTick(stats.form, rng);
                    swingTick();
                    stats.tick();

                    events.run(&floorEvents);
                    if (god) {
                        stats.f[stats.form].health = stats.f[stats.form].maxHealth;
                        stats.syncPercent();
                    }
                }
            }

            anim.tick();
            processInput();
        }

        if (running && stats.f[stats.form].health <= 0) die();

        player.lastStepDir = 0;

        const bool show3d = !useHud || (hud.viewShown() && !hud.confirmOpen());
        if (show3d) {
        player.perFrame(level);

        sg.v60 = static_cast<int32_t>(player.x >> 22);
        sg.v61 = static_cast<int32_t>(player.y >> 22);
        sg.v85 = static_cast<int32_t>(player.z >> 16);
        anim.writeTables();

        bool keepZ = false;
        z687CC = player.z + player.shakeZ + player.eye;
        if (!renderer.outdoor()) {
            const int32_t ceilZ = level.ceilingHeight(player.x, player.y);
            if (player.z + player.shakeZ + player.eye >= ceilZ - 0xC6C00) {
                player.z = ceilZ - 0xC6C00 - player.eye;
                keepZ = true;
            }
        }

        if (useHud && (renderer.width() != hud.renderW() || renderer.height() != hud.renderH()))
            renderer.resize(hud.renderW(), hud.renderH());
        const View nv = makeView();
        const double oldZ = view.z;
        view = nv;
        if (keepZ) view.z = oldZ;
        renderer.render(level, anim, view);
        shownX = useHud ? hud.viewX() : 0;
        shownY = useHud ? hud.viewY() : 0;
        shownW = renderer.width();
        shownH = renderer.height();
        }

        scene = renderer.pixels();
        if (show3d) swing.draw(scene, renderer.width(), renderer.height(), timePassed);
        if (useHud) {
            HudPlayer hp = makeHudPlayer();
            if (!hud.confirmOpen()) hud.frame(hp, scene, renderer.width(), renderer.height());
        }
        if (useHud) {
            int mx = 0, my = 0, sx = 0, sy = 0;
            SDL_GetMouseState(&mx, &my);
            toScreen(mx, my, sx, sy);
            hud.chooseCursor(hud.region(sx, sy), selectedHand);
        }

        present(useHud ? hud.screen() : scene, true);

        if (player.message) {
            shownMessage = player.message;
            messageUntil = SDL_GetTicks64() + 4000;
            player.message = nullptr;
        }
        if (shownMessage && SDL_GetTicks64() >= messageUntil) shownMessage = nullptr;
        char title[192];
        std::snprintf(title, sizeof title, "Shadow Caster Engine (dev) - %s  cell (%d,%d)  dir %d%s%s%s", info->name,
                      player.x >> 22, player.y >> 22, (player.angle >> 8) & 255, player.noclip ? "  [noclip]" : "",
                      shownMessage ? "  " : "", shownMessage ? shownMessage : "");
        SDL_SetWindowTitle(win, title);
    }
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(sdl);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
