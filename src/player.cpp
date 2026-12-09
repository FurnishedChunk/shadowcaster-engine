#include "player.h"

#include <algorithm>
#include <cstdio>

namespace {

constexpr int kHealthRegenHuman[13] = {2100, 1400, 1050, 840, 700, 560, 420, 350, 280, 210, 175, 140, 70};
constexpr int kPowerRegenHuman[13] = {2100, 1050, 700, 560, 420, 350, 280, 210, 175, 140, 105, 70, 35};
constexpr int kMaxHpPerLevelHuman = 25;

constexpr int kHealthRegenForm2[13] = {1435, 700, 455, 350, 280, 245, 210, 175, 140, 105, 70, 35, 35};

constexpr int kStartLevel[kFormCount] = {1, 1, 2, 3, 4, 5, 6};
constexpr int kStartExp[kFormCount] = {0, 0, 100, 375, 1050, 3000, 7750};
constexpr int kHpPerLevel[kFormCount] = {25, 35, 10, 15, 20, 40, 50};
constexpr double kExpCoef[kFormCount] = {37.5, 25, 50, 62.5, 75, 100, 125};
constexpr int kStartStrength[kFormCount] = {2, 4, 1, 0, 2, 6, 12};
constexpr int kDefense[kFormCount] = {3, 6, 5, 1, 1, 7, 15};
constexpr int kAc[kFormCount] = {3, 5, 2, 1, 1, 6, 7};
constexpr int kMorphNeed[kFormCount] = {0, 1, 1, 1, 2, 4, 6};
constexpr int kMorphDrain[kFormCount] = {0, 1, 2, 3, 2, 5, 8};
constexpr int kBoxHeight[kFormCount] = {38, 38, 20, 32, 32, 38, 51};
constexpr int kMorphTicks = 2880;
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

FormStats makeForm(int f) {
    FormStats s;
    s.level = kStartLevel[f];
    s.maxHp = kHpPerLevel[f] * s.level;
    s.hp = s.maxHp;
    s.exp = kStartExp[f];
    s.nextExp = static_cast<int>(kExpCoef[f] * (1 << s.level));
    s.strength = s.strengthBase = kStartStrength[f];
    s.defense = kDefense[f];
    s.ac = kAc[f];
    return s;
}

int healthRegenTicks(const PlayerState& p) {
    if (p.formIndex == 0) return kHealthRegenHuman[regenIndex(p.form.level)];
    if (p.formIndex == 2) return kHealthRegenForm2[regenIndex(p.form.level)];
    return 0;
}

void syncHealth(PlayerState& p) {
    if (p.form.maxHp <= 0) return;
    const int pct = p.form.hp * 100 / p.form.maxHp;
    for (int i = 0; i < kFormCount; ++i) {
        if (i == p.formIndex || !p.canMorph[i]) continue;
        const int v = pct * p.stored[i].maxHp;
        p.stored[i].hp = v / 100 + ((v % 100) >= 50 ? 1 : 0);
    }
}
}

void startPlayer(PlayerState& p) {
    p = PlayerState{};
    for (int i = 0; i < kFormCount; ++i) p.stored[i] = makeForm(i);
    p.form = p.stored[0];
    p.formIndex = 0;
    p.power = p.form.level * kMaxHpPerLevelHuman;
    p.maxPower = p.power;
    p.healthCountdown = healthRegenTicks(p);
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

void returnThrown(PlayerState& p) {
    ThrownItem& f = p.thrown;
    if (!f.active || f.stage != 2) return;
    Slot* target = nullptr;
    if (p.hands[f.hand].empty()) {
        target = &p.hands[f.hand];
    } else if (p.hands[1 - f.hand].empty()) {
        target = &p.hands[1 - f.hand];
    }
    if (!target) return;
    *target = f.item;
    f.item = Slot{};
    f.active = false;
    f.flying = false;
    f.stopped = false;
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
            for (auto& f : p.stored) f.strength = f.strengthBase + kStrengthBonus;
            p.form.strength = p.form.strengthBase + kStrengthBonus;
            p.strengthTimer = std::max(p.strengthTimer, kStrengthTicksHand);
            msg = "You feel your strength increase.";
            break;
        case kUseLight:
            msg = "light (not implemented)";
            break;
        case kUseThrowHand:

            if (p.thrown.active || p.thrown.pending) return "";
            p.thrown.pending = true;
            p.thrown.item = slot;
            p.thrown.hand = p.selectedHand - 1;
            slot = Slot{};
            return "";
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

    const int f = p.formIndex;
    p.form.level += 1;
    const int perLevel = kHpPerLevel[f];
    p.form.maxHp = perLevel * p.form.level;
    p.form.hp = std::min(p.form.hp + perLevel, p.form.maxHp);
    p.form.nextExp += static_cast<int>(kExpCoef[f] * (1 << p.form.level));
    if (f == 0) {
        p.maxPower = p.form.level * kMaxHpPerLevelHuman;
        p.power = std::min(p.power + kMaxHpPerLevelHuman, p.maxPower);
    }
    syncHealth(p);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "reached level %d", p.form.level);
    return buf;
}

int formBoxHeight(int form) {
    return (form >= 0 && form < kFormCount) ? kBoxHeight[form] : kBoxHeight[0];
}

void grantForm(PlayerState& p, int form) {
    if (form < 0 || form >= kFormCount) return;
    p.canMorph[form] = true;
    syncHealth(p);
}

std::string morphTo(PlayerState& p, int n, bool* ok) {
    if (ok) *ok = false;
    if (n < 0 || n >= kFormCount) return "";

    if (p.power < kMorphNeed[n] + kMorphDrain[n]) return "You haven't enough power.";

    const int old = p.formIndex;
    p.stored[old] = p.form;
    for (int h = 0; h < 2; ++h) p.storedHands[old][h] = p.hands[h];
    for (int b = 0; b < 8; ++b) p.storedBag[old][b] = p.bag[b];
    p.formIndex = n;
    p.form = p.stored[n];
    for (int h = 0; h < 2; ++h) p.hands[h] = p.storedHands[n][h];
    for (int b = 0; b < 8; ++b) p.bag[b] = p.storedBag[n][b];

    if (n == 0 || n == 2) p.healthCountdown = healthRegenTicks(p);

    syncHealth(p);

    if (n != 0) {
        p.power -= kMorphNeed[n];
        p.morphCountdown = kMorphTicks;
    }
    if (ok) *ok = true;
    return "";
}

std::string startMorph(PlayerState& p, int n, bool headroomOk) {
    if (p.formIndex == 0) {
        if (n < 1 || n >= kFormCount || !p.canMorph[n]) return "";
        if (!headroomOk) return "Not Enough room to morph.";
        return morphTo(p, n);
    }

    p.selectedHand = 0;
    return morphTo(p, 0);
}

std::vector<std::string> tickPlayer(PlayerState& p, const std::function<bool(int)>& headroom) {
    std::vector<std::string> events;

    bool hpChanged = false;
    for (auto it = p.effects.begin(); it != p.effects.end();) {
        it->counter += 1;
        if (it->counter % 35 == 1) {
            if (it->kind == Effect::Health && p.form.hp < p.form.maxHp) { p.form.hp += 1; hpChanged = true; }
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
            for (auto& f : p.stored) f.strength = f.strengthBase;
            p.form.strength = p.form.strengthBase;
            events.push_back("Your strength has returned to normal.");
        }
    }

    if (p.formIndex == 0 || p.formIndex == 2) {
        p.healthCountdown -= 1;
        if (p.healthCountdown <= 0) {
            if (p.form.hp < p.form.maxHp) { p.form.hp += 1; hpChanged = true; }
            p.healthCountdown = healthRegenTicks(p);
        }
    }

    if (p.formIndex == 0) {
        p.powerCountdown -= 1;
        if (p.powerCountdown <= 0) {
            if (p.power < p.maxPower) p.power += 1;
            p.powerCountdown = kPowerRegenHuman[regenIndex(p.form.level)];
        }
    }

    if (p.formIndex != 0) {
        p.morphCountdown -= 1;
        if (p.morphCountdown < 1) {
            p.morphCountdown = kMorphTicks;
            if (p.power < kMorphDrain[p.formIndex]) {
                events.push_back("You ran out of power.");
                if (!headroom || headroom(0)) {
                    p.selectedHand = 0;
                    morphTo(p, 0);
                } else {

                    morphTo(p, 0);
                    p.dead = true;
                    events.push_back("You die.");
                }
            } else {
                p.power -= kMorphDrain[p.formIndex];
            }
        }
    }
    if (hpChanged) syncHealth(p);
    if (p.form.hp < 1 && !p.dead) {
        p.dead = true;
        events.push_back("You die.");
    }
    return events;
}

std::string describePlayer(const PlayerState& p) {
    char buf[200];
    std::snprintf(buf, sizeof(buf), "Form %d Lv %d HP %d/%d STR %d/%d MUS %d XP %d/%d",
                  p.formIndex, p.form.level, p.form.hp, p.form.maxHp, p.power, p.maxPower,
                  p.form.strength, p.form.exp, p.form.nextExp);
    return buf;
}
