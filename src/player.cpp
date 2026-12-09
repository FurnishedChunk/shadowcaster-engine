#include "player.h"

#include <algorithm>
#include <cstdio>

namespace {

constexpr int kHealthRegenHuman[13] = {2100, 1400, 1050, 840, 700, 560, 420, 350, 280, 210, 175, 140, 70};
constexpr int kPowerRegenHuman[13] = {2100, 1050, 700, 560, 420, 350, 280, 210, 175, 140, 105, 70, 35};
constexpr int kMaxHpPerLevelHuman = 25;
constexpr double kExpCoefHuman = 37.5;
constexpr int kStrengthBonus = 10;
constexpr int kStrengthTicksHand = 6300;
constexpr int kStrengthTicksMouth = 8400;

constexpr int kUseHealth = 13;
constexpr int kUsePower = 18;
constexpr int kUseStrength = 31;
constexpr int kUseLight = 32;
constexpr int kUseThrowHand = 6;
constexpr uint8_t kFlagKeepWhenEmpty = 0x08;
constexpr uint8_t kFlagConsumeOnEat = 0x10;

int regenIndex(int level) { return std::min(std::max(level, 1), 13) - 1; }
}

void startPlayer(PlayerState& p) {
    p = PlayerState{};
    p.form.level = 1;
    p.form.maxHp = kMaxHpPerLevelHuman * p.form.level;
    p.form.hp = p.form.maxHp;
    p.form.exp = 0;
    p.form.nextExp = static_cast<int>(kExpCoefHuman * (1 << p.form.level));
    p.form.strength = 2;
    p.form.strengthBase = 2;
    p.form.defense = 3;
    p.form.ac = 3;
    p.power = p.form.level * kMaxHpPerLevelHuman;
    p.maxPower = p.power;
    p.healthCountdown = kHealthRegenHuman[regenIndex(p.form.level)];
    p.powerCountdown = kPowerRegenHuman[regenIndex(p.form.level)];
}

bool pickUpItem(PlayerState& p, const ItemType& type, int uses) {
    Slot s;
    s.type = type.id;
    s.uses = uses;
    if (p.hands[0].empty()) { p.hands[0] = s; return true; }
    if (p.hands[1].empty()) { p.hands[1] = s; return true; }
    for (auto& b : p.bag) {
        if (b.empty()) { b = s; return true; }
    }
    return false;
}

namespace {

std::string useSlot(PlayerState& p, Slot& slot, const ItemType* types, int typeCount);
}

std::string useHandItem(PlayerState& p, const ItemType* types, int typeCount, int hand) {
    if (hand < 1 || hand > 2) return "";
    Slot& slot = p.hands[hand - 1];
    if (slot.empty()) return "(bare hands; combat not implemented)";
    return useSlot(p, slot, types, typeCount);
}

std::string eatCursor(PlayerState& p, const ItemType* types, int typeCount) {
    Slot& slot = p.cursor;
    if (slot.empty()) return "";
    const ItemType* t = nullptr;
    for (int i = 0; i < typeCount; ++i) {
        if (types[i].id == slot.type) { t = &types[i]; break; }
    }
    if (!t) return "(unknown type)";

    if (t->useCode != kUseHealth && t->useCode != kUsePower && t->useCode != kUseStrength) {
        return "You can't swallow a " + t->name + ".";
    }
    if (slot.uses < t->costPerUse) return "The " + t->name + " is powerless.";
    const std::string msg = useSlot(p, slot, types, typeCount);
    if (!slot.empty() && (t->flags & kFlagConsumeOnEat)) {
        slot = Slot{};
        return "You consume the " + t->name + ".";
    }
    return msg;
}

namespace {
std::string useSlot(PlayerState& p, Slot& slot, const ItemType* types, int typeCount) {
    if (slot.empty()) return "";
    const ItemType* t = nullptr;
    for (int i = 0; i < typeCount; ++i) {
        if (types[i].id == slot.type) { t = &types[i]; break; }
    }
    if (!t) return "(unknown type)";
    char buf[160];
    if (t->useCode == 0) {
        if (t->isSwing()) {
            std::snprintf(buf, sizeof(buf), "swung %s (damage %d-%d; combat not implemented)", t->name.c_str(), t->minDamage, t->maxDamage);
            return buf;
        }
        return "";
    }
    if (slot.uses < t->costPerUse) return "Item Out of Power";

    std::string msg;
    switch (t->useCode) {
        case kUseHealth:
            p.effects.push_back(Effect{Effect::Health, 0, t->tier * 105});
            msg = "health started to recover";
            break;
        case kUsePower:
            p.effects.push_back(Effect{Effect::Power, 0, t->tier * 175});
            msg = "strength started to recover";
            break;
        case kUseStrength:
            p.form.strength = p.form.strengthBase + kStrengthBonus;
            p.strengthTimer = std::max(p.strengthTimer, kStrengthTicksHand);
            msg = "You feel your strength increase.";
            break;
        case kUseLight:
            msg = "light (not implemented)";
            break;
        case kUseThrowHand:
            slot = Slot{};
            std::snprintf(buf, sizeof(buf), "threw %s (not implemented)", t->name.c_str());
            return buf;
        default:
            std::snprintf(buf, sizeof(buf), "used %s (combat not implemented)", t->name.c_str());
            msg = buf;
            break;
    }
    slot.uses -= t->costPerUse;
    if (slot.uses < 1 && !(t->flags & kFlagKeepWhenEmpty)) slot = Slot{};
    return msg;
}
}

std::string addExperience(PlayerState& p, int amount) {
    p.form.exp += amount;
    if (p.form.exp < p.form.nextExp) return "";

    p.form.level += 1;
    const int perLevel = kMaxHpPerLevelHuman;
    p.form.maxHp = perLevel * p.form.level;
    p.form.hp = std::min(p.form.hp + perLevel, p.form.maxHp);
    p.form.nextExp += static_cast<int>(kExpCoefHuman * (1 << p.form.level));
    p.maxPower = p.form.level * kMaxHpPerLevelHuman;
    p.power = std::min(p.power + kMaxHpPerLevelHuman, p.maxPower);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "reached level %d", p.form.level);
    return buf;
}

std::vector<std::string> tickPlayer(PlayerState& p) {
    std::vector<std::string> events;

    for (auto it = p.effects.begin(); it != p.effects.end();) {
        it->counter += 1;
        if (it->counter % 35 == 1) {
            if (it->kind == Effect::Health && p.form.hp < p.form.maxHp) p.form.hp += 1;
            if (it->kind == Effect::Power && p.power < p.maxPower) p.power += 1;
        }
        if (it->counter > it->limit) {
            it = p.effects.erase(it);
        } else {
            ++it;
        }
    }

    if (p.strengthTimer > 0) {
        p.strengthTimer -= 1;
        if (p.strengthTimer == 0) {
            p.form.strength = p.form.strengthBase;
            events.push_back("Your strength has returned to normal.");
        }
    }

    p.healthCountdown -= 1;
    if (p.healthCountdown <= 0) {
        if (p.form.hp < p.form.maxHp) p.form.hp += 1;
        p.healthCountdown = kHealthRegenHuman[regenIndex(p.form.level)];
    }

    p.powerCountdown -= 1;
    if (p.powerCountdown <= 0) {
        if (p.power < p.maxPower) p.power += 1;
        p.powerCountdown = kPowerRegenHuman[regenIndex(p.form.level)];
    }
    if (p.form.hp < 1 && !p.dead) {
        p.dead = true;
        events.push_back("You die.");
    }
    return events;
}

std::string describePlayer(const PlayerState& p) {
    char buf[200];
    std::snprintf(buf, sizeof(buf), "Lv %d HP %d/%d STR %d/%d MUS %d XP %d/%d",
                  p.form.level, p.form.hp, p.form.maxHp, p.power, p.maxPower,
                  p.form.strength, p.form.exp, p.form.nextExp);
    return buf;
}
