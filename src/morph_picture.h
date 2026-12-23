
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "events.h"

class Catalogs;
class Collision;
class Objects;
class Sprites;

class PictureMorph {
public:
    PictureMorph(Catalogs& cat, EventTable& ev, Objects& ob, Sprites& sp, Collision& col)
        : cat_(cat), events_(ev), objects_(ob), sprites_(sp), collision_(col) {}

    void prepare();

    void start(int a, int b, int gap, int n);
    static EventHandler handler() { return tick; }

    void blend(int a, int b, int t);
    const std::vector<uint8_t>& picture() const { return pic_; }
    int randomCount() const { return randomCount_; }

private:
    static constexpr int kColumns = 100, kColumnBytes = 0x66, kFirstColumn = 0x204;

    Catalogs& cat_;
    EventTable& events_;
    Objects& objects_;
    Sprites& sprites_;
    Collision& collision_;
    std::vector<uint8_t> pic_;
    std::array<uint8_t, 10000> mark_{};
    int t_ = 0;

    std::array<int16_t, 32> table_{1312, 60,  2567, 35,  5001, 2068, 5689, 4892, 102,  1045, 6,
                                   10013, 678, 324, 456, 234,  567,  345,  1678, 4365, 12,   47,
                                   136,  15,  578,  5436, 7865, 1200, 4326, 2534, 28,  54};
    int j_ = 0, k_ = 16;
    int randomCount_ = 0;
    int random();

    static void tick(Event& e, void* ctx);
};
