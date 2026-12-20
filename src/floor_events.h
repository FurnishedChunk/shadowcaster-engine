
#pragma once
#include <cstdint>

#include "events.h"

struct Level;
struct Player;
class PlayerStats;

struct FloorEvents {
    Player* player = nullptr;
    const Level* level = nullptr;
    EventTable* events = nullptr;
    PlayerStats* stats = nullptr;

    uint8_t mana = 0;
    uint8_t lava = 0;
    uint8_t acid = 0;
    uint8_t mud = 0;
    uint8_t water = 0;
    uint8_t shock = 0;
    uint8_t waterCount = 0;

    void createWater();

    void removeWaterEvents();

    void onEnterCell();
};

EventHandler mudHandler();
EventHandler lavaHandler();
EventHandler waterHandler();
