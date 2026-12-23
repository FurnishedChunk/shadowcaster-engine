
#pragma once
#include <cstdint>
#include <vector>

#include "events.h"

struct Level;
class Collision;
class Objects;
class Sprites;

class ScriptMotion {
public:
    ScriptMotion(EventTable& ev, Level& lv, Objects& ob, Sprites& sp, Collision& col)
        : events_(ev), level_(lv), objects_(ob), sprites_(sp), collision_(col) {}

    void placeObject(int idx, int cx, int cy, int z);

    void startSlide(const std::vector<int32_t>& a);

    void startFloor(const std::vector<int32_t>& a);

    void startCeiling(const std::vector<int32_t>& a);

    void startWallBottom(const std::vector<int32_t>& a);

    static EventHandler slideHandler() { return slideTick; }
    static EventHandler floorHandler() { return floorTick; }
    static EventHandler ceilingHandler() { return ceilingTick; }
    static EventHandler wallHandler() { return wallTick; }

private:
    EventTable& events_;
    Level& level_;
    Objects& objects_;
    Sprites& sprites_;
    Collision& collision_;

    uint16_t ceilingCount_ = 0;

    Event* create(const std::vector<int32_t>& a, EventHandler fn);
    static void slideTick(Event& e, void* ctx);
    static void floorTick(Event& e, void* ctx);
    static void ceilingTick(Event& e, void* ctx);
    static void wallTick(Event& e, void* ctx);
};
