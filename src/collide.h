
#pragma once
#include <array>
#include <cstdint>
#include <vector>

struct Level;
class Doors;
class Objects;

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
};

class Collision {
public:
    static constexpr int kMaxWalls = 1000;

    void build(const Level& lv, const Doors* doors, const Objects* objects);

    bool hasOtherThings(int cx, int cy) const;

    bool hits(const Level& lv, int32_t centerX, int32_t centerY, const Box& box) const;

private:
    Box thingBox(const Level& lv, const Thing& t) const;

    const Doors* doors_ = nullptr;
    const Objects* objects_ = nullptr;
    std::vector<Thing> things_;

    std::array<std::vector<int>, 1024> cells_{};
};
