
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>

#include "collide.h"
#include "game_random.h"
#include "level_state.h"
#include "sprites.h"

class LibArchive;
class Catalogs;
struct Level;

struct MonsterType {
    struct Attack {
        uint8_t v0 = 0;
        int32_t v2 = 0, v6 = 0;
        uint16_t vA = 0;
        std::array<int32_t, 15> pics{};
        std::array<uint8_t, 15> waits{};
    };
    struct Frames {
        std::array<int32_t, 15> pics{};
        std::array<uint8_t, 15> waits{};
    };
    int32_t id = 0;
    uint8_t dirs = 0;
    uint8_t w = 0, d = 0, h = 0;
    uint8_t moveFlags = 0;
    int32_t speed = 0;
    int32_t v11 = 0;
    int32_t v15 = 0;
    int32_t basePic = 0;
    int32_t v1D = 0, v21 = 0;
    std::array<uint8_t, 10> guard{};
    uint8_t v2F = 0;
    uint8_t attackCount = 0;
    int32_t v79 = 0;
    std::array<Attack, 6> attacks{};
    Frames walk;
    Frames mode1;
    Frames dying;
    Frames mode3;
    Frames mode11;
    Frames bob;
    std::string name;
};

struct Monster {
    bool used = false;
    uint8_t v0B = 0;
    uint8_t ai = 0;
    uint8_t v0D = 0;
    int32_t v0E = 0;
    std::array<int32_t, 20> wayX{}, wayY{};
    int32_t way = 0;
    int32_t vB6 = 0;
    uint8_t type = 0xFF;
    uint8_t mode = 0;
    uint8_t attack = 0;
    int16_t frame = 0;
    int32_t dir = 0;
    int32_t speed = 0;
    int32_t waitMul = 0;
    int32_t wait = 0;
    int32_t vD0 = 0, vD4 = 0, vD8 = 0;
    int32_t health = 0, maxHealth = 0;
    int32_t exp = 0;
    Box box;
    int w = 0, d = 0, h = 0;
    int32_t X = 0, Y = 0, Z = 0;
    int32_t v106 = 0;
    uint8_t v10A = 0, v10B = 0, v10C = 0;
    uint8_t group = 0;
    uint8_t v10E = 0;
    struct Drop {
        uint16_t kind = 0, count = 0;
    };
    std::array<Drop, 8> drops{};
    int32_t v12F = 0;
    int sprite = -1;
};

struct MonsterTarget {
    int32_t x = 0, y = 0, z = 0;
    int angle16 = 0;
    Box box;
    bool scared = false;

    std::function<void(const MonsterType::Attack& a, int dir)> strike;
    std::function<bool()> dead;
};

class Monsters {
public:
    static constexpr int kMax = 42, kMaxTypes = 9;

    void load(const LibArchive& lib, Catalogs& cat, const std::string& levelName, const Level& lv, Sprites& sprites);

    void save(ChunkFile::Writer& w) const;

    void restore(ChunkFile::Reader& r);

    void tick(const MonsterTarget& p, Collision& col, const Level& lv, GameRandom& rng);

    void leaveTrail(int cx, int cy) {
        if (cx >= 0 && cy >= 0 && cx < 32 && cy < 32) trail_[cx * 32 + cy] = 3000;
    }

    bool hurt(int i, int kinds, int power);

    void kill(int i);
    void saveExtra(ChunkFile::Writer& w) const;
    void restoreExtra(ChunkFile::Reader& r);

    std::array<Monster, kMax>& list() { return list_; }
    const std::array<Monster, kMax>& list() const { return list_; }
    const MonsterType& type(int k) const { return types_[k]; }
    static bool alive(const Monster& m) { return m.used && m.type != 0xFF; }

    bool hidden() const { return hidden_; }

    void applyHidden();

    bool setHidden(bool on, Collision& col, const Box& player);

private:
    void loadTypes(const LibArchive& lib, Catalogs& cat, const std::string& levelName);
    void loadMonsters(const LibArchive& lib, const std::string& levelName, const Level& lv);
    void hideFrame(int i);

    struct Ctx {
        const MonsterTarget& p;
        Collision& col;
        const Level& lv;
        GameRandom& rng;
    };
    void setMode(Monster& m, int mode);
    void think(Monster& m, const Ctx& c);
    void act(int i, const Ctx& c);
    void animate(int i, const Ctx& c);
    void show(Monster& m, int pic, int n);
    bool step(Monster& m, int dir, int32_t speed, int32_t up, const Ctx& c);
    void turnA(Monster& m, const Ctx& c);
    void chase(int i, const Ctx& c);
    void flee(int i, const Ctx& c);
    void circle(int i, const Ctx& c);
    void patrol(int i, const Ctx& c);
    void wander(int i, const Ctx& c);
    void cast(Monster& m, const Ctx& c);
    void removeDead(int i, bool hidePic, const Ctx& c);
    int32_t distance(const Monster& m, const Ctx& c) const;
    bool sees(const Monster& m, const Ctx& c) const;
    int trail(int x, int y) const {
        const int k = x * 32 + y;
        return k >= 0 && k < 1024 ? trail_[k] : 0;
    }

    std::array<uint16_t, 1024> trail_{};
    std::array<uint16_t, kMax> regen1_{}, regen2_{};

    std::array<uint8_t, 9> fleeDir_{96, 64, 32, 128, 0, 0, 160, 192, 224};
    int fleeGoal_ = 0;

    std::array<MonsterType, kMaxTypes> types_{};
    std::array<Monster, kMax> list_{};
    int typeCount_ = 0;
    Sprites* sprites_ = nullptr;
    bool hidden_ = false;
    std::array<SpriteFrame, kMax> kept_{};
};
