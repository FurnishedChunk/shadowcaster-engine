
#pragma once

#include <string>
#include <vector>

#include "items.h"

struct Slot {
    int type = -1;
    int uses = 0;
    bool empty() const { return type < 0; }
};

struct FormStats {
    int level = 1;
    int maxHp = 25;
    int hp = 25;
    int exp = 0;
    int nextExp = 75;
    int strength = 2;
    int strengthBase = 2;
    int defense = 3;
    int ac = 3;
};

struct Effect {
    enum Kind { Health, Power } kind = Health;
    int counter = 0;
    int limit = 0;
};

struct PlayerState {
    FormStats form;
    int power = 25;
    int maxPower = 25;
    Slot hands[2];
    Slot bag[8];
    Slot cursor;
    int selectedHand = 0;
    int strengthTimer = 0;
    int healthCountdown = 0;
    int powerCountdown = 0;
    bool dead = false;
    std::vector<Effect> effects;
};

void startPlayer(PlayerState& p);

bool pickUpItem(PlayerState& p, const ItemType& type, int uses);

std::string useHandItem(PlayerState& p, const ItemType* types, int typeCount, int hand);

std::string eatCursor(PlayerState& p, const ItemType* types, int typeCount);

std::string addExperience(PlayerState& p, int amount);

std::vector<std::string> tickPlayer(PlayerState& p);

std::string describePlayer(const PlayerState& p);
