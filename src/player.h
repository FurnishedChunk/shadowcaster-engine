
#pragma once

#include <functional>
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

constexpr int kFormCount = 7;

struct ThrownItem {
    bool pending = false;
    bool active = false;
    Slot item;
    int hand = 0;
    int stage = 0;
    int steps = 0;
    int stepLimit = 11;
    int count = 0;
    int frame = 0;
    int pic = 0;
    bool flying = false;
    bool stopped = false;
    double x = 0, y = 0, z = 0;
    double angle = 0;
    double pitch = 0;
    double speed = 3.0;
    int size = 10;
};

struct PlayerState {
    FormStats form;
    int formIndex = 0;
    int power = 25;
    int maxPower = 25;
    Slot hands[2];
    Slot bag[8];

    FormStats stored[kFormCount];
    Slot storedHands[kFormCount][2];
    Slot storedBag[kFormCount][8];
    bool canMorph[kFormCount] = {true, false, false, false, false, false, false};
    int morphCountdown = 0;
    Slot cursor;
    ThrownItem thrown;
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

void returnThrown(PlayerState& p);

std::string eatCursor(PlayerState& p, const ItemType* types, int typeCount);

std::string addExperience(PlayerState& p, int amount);

std::vector<std::string> tickPlayer(PlayerState& p, const std::function<bool(int)>& headroom = {});

int formBoxHeight(int form);

void grantForm(PlayerState& p, int form);

std::string morphTo(PlayerState& p, int n, bool* ok = nullptr);

std::string startMorph(PlayerState& p, int n, bool headroomOk);

std::string describePlayer(const PlayerState& p);
