
#pragma once
#include <array>
#include <cstdint>
#include <vector>

struct Level;
class Doors;
class Objects;
class Monsters;

struct Box {
    int x0 = 0, x1 = 0, y0 = 0, y1 = 0, z0 = 0, z1 = 0;
};

Box makeBox(int32_t X, int32_t Y, int32_t Z, int w, int d, int h);

bool overlap(const Box& a, const Box& b);

struct Thing {
    int kind = 0;
    uint16_t flags = 0;
    int cx = 0, cy = 0;
    int value = 0;
    int ref = -1;
    int next = -1;
    int cell = -1;
};

class Collision {
public:
    Collision() { cells_.fill(-1); }
    static constexpr int kMaxWalls = 1000;

    struct WallRecord {
        uint16_t cell = 0, flags = 0;
    };
    void build(const Level& lv, const Doors* doors, const Objects* objects, const Monsters* monsters,
               const std::vector<WallRecord>* walls = nullptr);
    std::vector<WallRecord> wallRecords() const;

    void startBurn(int mask, int cx, int cy);

    void burnTick(Level& lv, int fire);

    bool hasOtherThings(int cx, int cy) const;

    bool hits(const Level& lv, int32_t centerX, int32_t centerY, const Box& box) const;

    int find(const Level& lv, int32_t centerX, int32_t centerY, const Box& box) const;
    const Thing& thing(int ti) const { return things_[ti]; }

    void strikeWall(int ti);

    bool hitsWithPlayer(const Level& lv, int32_t centerX, int32_t centerY, const Box& box, const Box& player,
                        int32_t px, int32_t py) const;

    bool clearLine(int d, const Box& monster, const Box& player) const;

    void linkItem(int item, int cx, int cy);
    void unlinkItem(int item, int cx, int cy);

    void removeWall(Level& lv, int edge, int cx, int cy);

    bool addWall(Level& lv, int startwalls, int cx, int cy, int value, int flags);

    void removeObject(int k, int cx, int cy);

    void linkObject(int k, int cx, int cy);
    void unlinkObject(int k, int cx, int cy);

    void linkMonster(int i, int cx, int cy);
    void unlinkMonster(int i, int cx, int cy);

    bool guardLoops = false;

private:
    Box thingBox(const Level& lv, const Thing& t) const;
    bool lineOpen(int x0, int y0, int x1, int y1) const;

    const Doors* doors_ = nullptr;
    const Objects* objects_ = nullptr;
    const Monsters* monsters_ = nullptr;
    std::vector<Thing> things_;

    std::array<int, 1024> cells_{};
    std::vector<int> objThing_;
    std::vector<int> monThing_;
    void push(int ti, int cx, int cy);
    void pull(int ti, int cx, int cy);

    struct Burn {
        int count = -1, thing = -1;
    };
    std::array<Burn, 10> burn_{};

    bool burnOn_ = false;
    int burnWait_ = 14;
    std::vector<int> itemThing_;
};
