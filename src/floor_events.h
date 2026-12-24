
#pragma once
#include <cstdint>
#include <functional>

#include "events.h"

struct Level;
struct Player;
class PlayerStats;

class Items;
class Monsters;

struct FloorEvents {
    Player* player = nullptr;
    Level* level = nullptr;
    EventTable* events = nullptr;
    PlayerStats* stats = nullptr;
    Items* items = nullptr;
    Monsters* monsters = nullptr;

    std::function<int()> page;
    std::function<void()> drawBars;
    std::function<void(const char*)> message;
    std::function<void()> die;

    uint8_t mana = 0;
    uint8_t lava = 0;
    uint8_t acid = 0;
    uint8_t mud = 0;
    uint8_t water = 0;
    uint8_t shock = 0;
    uint8_t waterCount = 0;

    uint8_t shockCount = 0;

    struct Spring { int32_t cell, amount; };
    Spring springs[5] = {{2 * 32 + 6, 100}, {3 * 32 + 21, 100}, {10 * 32 + 13, 100}, {21 * 32 + 14, 150}, {29 * 32 + 28, 200}};

    void syncMarks();

    void createShock();

    void createWater();

    void removeWaterEvents();

    void createPush(int dir);
    int32_t pushWait = 0;

    void onEnterCell();
};

EventHandler mudHandler();
EventHandler lavaHandler();
EventHandler manaHandler();
EventHandler pushHandler();
EventHandler acidHandler();
EventHandler shockHandler();
EventHandler waterHandler();
