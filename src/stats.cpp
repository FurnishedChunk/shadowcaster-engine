#include "stats.h"

#include <cmath>

#include <algorithm>
#include "render.h"

#include <cstdio>
#include <cstdlib>
#include <string>

#include "events.h"
#include "game_random.h"
#include "hud.h"
#include "items.h"
#include "sprites.h"

namespace {

const int kStartLevel[7] = {1, 1, 2, 3, 4, 5, 6};
const int kStartExp[7] = {0, 0, 100, 375, 1050, 3000, 7750};
const int kHpPerLevel[7] = {25, 35, 10, 15, 20, 40, 50};
const double kExpCoef[7] = {37.5, 25, 50, 62.5, 75, 100, 125};
const int kStrength[7] = {2, 4, 1, 0, 2, 6, 12};
const int kDefense[7] = {3, 6, 5, 1, 1, 7, 15};
const int kAc[7] = {3, 5, 2, 1, 1, 6, 7};

const uint8_t kBaseDefense[7][10] = {
    {3, 3, 3, 3, 3, 3, 3, 3, 3, 3},           {5, 3, 3, 2, 1, 3, 1, 4, 1, 3},
    {4, 4, 4, 5, 6, 4, 4, 4, 1, 4},           {6, 6, 3, 8, 6, 5, 8, 6, 6, 6},
    {5, 1, 6, 3, 3, 3, 2, 3, 6, 3},           {1, 8, 4, 5, 5, 5, 7, 4, 2, 5},
    {15, 15, 15, 15, 15, 15, 15, 15, 15, 15}};
const int kUnused08[7] = {50, 100, 75, 40, 60, 75, 25};
const int kMorphCost[7] = {0, 1, 1, 1, 2, 4, 6};
const int kMorphDrain[7] = {0, 1, 2, 3, 2, 5, 8};
const bool kHealthRegenForm[7] = {true, false, true, false, false, false, false};

const int kHealthRegen0[13] = {2100, 1400, 1050, 840, 700, 560, 420, 350, 280, 210, 175, 140, 70};
const int kHealthRegen2[13] = {1435, 700, 455, 350, 280, 245, 210, 175, 140, 105, 70, 35, 35};

const int kPowerRegen[13] = {2100, 1050, 700, 560, 420, 350, 280, 210, 175, 140, 105, 70, 35};

int tableIndex(int level) {
    int L = level - 1;
    if (L > 12) L = 12;
    if (L < 0) L = 0;
    return L;
}

std::string fmtName(const char* fmt, const std::string& name) {
    char buf[96];
    std::snprintf(buf, sizeof buf, fmt, name.c_str());
    return buf;
}
}

void PlayerStats::message(const std::string& s) {
    if (hud_ && events_) hud_->message(s, 1, *events_);
}

void PlayerStats::newGame(GameRandom& rng) {
    for (int n = 0; n < 7; ++n) {
        Form& x = f[n];
        x = Form{};
        x.level = kStartLevel[n];
        x.maxHealth = kHpPerLevel[n] * x.level;
        x.health = x.maxHealth;
        x.exp = kStartExp[n];
        x.nextExp = static_cast<int>(kExpCoef[n] * static_cast<double>(1 << x.level));
        x.strength = x.baseStrength = kStrength[n];
        x.unused08 = x.baseUnused08 = kUnused08[n];
        x.ac = kAc[n];
        x.defense = kDefense[n];
        x.v20 = 0;

        for (int k = 0; k < 10; ++k) x.baseDefense[k] = kBaseDefense[n][k];
        canMorph[n] = n == 0;
    }
    maxPower = f[0].level * 25;
    power = maxPower;
    mult1 = mult2 = 100;
    strengthTicks = 0;
    dead = false;
    strengthOn = false;
    light = false;
    setForm(0, rng);
}

bool PlayerStats::setForm(int n, GameRandom& rng) {

    if (power < kMorphCost[n] + kMorphDrain[n]) {
        message("You haven't enough power.");
        morphing = false;
        return false;
    }

    if (hud_) hud_->resetFace(rng);
    else rng.next();

    form = n;
    powerRegen = 0;

    if (n == 0) healthRegen = kHealthRegen0[tableIndex(f[n].level)];
    else if (n == 2) healthRegen = kHealthRegen2[tableIndex(f[n].level)];

    syncPercent();

    if (hud_) {
        if (hud_->page() == 1) {
            hud_->markGroup(2);
            hud_->markGroup(3);
        } else if (hud_->page() == 2) {
            hud_->markGroup(hud_->panel() == 1 ? 11 : 10);
        }
    }

    if (n != 0) {
        power -= kMorphCost[n];
        drain = 2880;
    }

    if (hud_) hud_->setShownHealth(f[n].health);

    return true;
}

bool PlayerStats::gainExp(int n, int score, int exp) {
    Form& x = f[n];
    x.v20 += score;
    x.exp += exp;
    if (x.exp < x.nextExp) return false;

    ++x.level;
    x.maxHealth = kHpPerLevel[n] * x.level;
    x.health = std::min(x.health + kHpPerLevel[n], x.maxHealth);
    x.nextExp += static_cast<int>(kExpCoef[n] * std::ldexp(1.0, x.level));
    if (n == 0) {
        maxPower = x.level * 25;
        power = std::min(power + 25, maxPower);
    }
    return true;
}

void PlayerStats::addExp(int e, float difficulty) {
    const int score = static_cast<int>(static_cast<double>(e) * difficulty * 10.0);
    const int exp = static_cast<int>(static_cast<double>(e) / difficulty);
    if (gainExp(form, score, exp)) message("YOU FEEL A SURGE OF LIFE AND POWER.");
    if (form != 0) gainExp(0, score / 8, exp / 8);
    syncPercent();
}

bool PlayerStats::monsterHit(int kinds, int32_t least, int32_t most, int aim, GameRandom& rng) {
    Form& x = f[form];

    const int guard = x.defense * mult1 / 100 * mult2 / 100;
    if (rng.next() % 50 > aim - guard) return false;

    rng.next();

    const int32_t range = most - least + 1;
    const int32_t force = least + (range != 0 ? rng.next() % range : 0);

    int n = 0;
    for (int k = 0; k < 10; ++k) n += (kinds >> k) & 1;
    int32_t p = 0;
    for (int k = 0; k < 10; ++k)
        if ((kinds >> k) & 1) p += x.baseDefense[k] / n;
    p += x.defense;

    if (force > p) x.health -= force - p;
    return true;
}

void PlayerStats::syncPercent() {
    const Form& c = f[form];
    percent = c.maxHealth > 0 ? c.health * 100 / c.maxHealth : 0;
    for (int n = 0; n < 7; ++n) {
        if (n == form || !canMorph[n]) continue;
        const int v = percent * f[n].maxHealth;
        f[n].health = v / 100 + (v % 100 >= 50 ? 1 : 0);
    }
}

void PlayerStats::tick() {

    if (strengthOn) {
        --strengthTicks;
        if (strengthTicks == 0) strengthEffect(false);
    }

    const int L = tableIndex(f[form].level);

    ++powerRegen;
    if (form == 0 && powerRegen >= kPowerRegen[L]) {
        powerRegen = 0;
        ++power;
        if (power > maxPower) power = maxPower;
    }

    if (kHealthRegenForm[form]) {
        const int before = healthRegen--;
        if (before <= 0) {
            Form& c = f[form];
            if (c.health < c.maxHealth) ++c.health;
            healthRegen = form == 0 ? kHealthRegen0[L] : kHealthRegen2[L];
            syncPercent();
        }
    }

    if (--drain < 1) {
        drain = 2880;
        if (form != 0 && power < kMorphDrain[form]) {
            message("You ran out of power.");
            if (onRanOutOfPower) onRanOutOfPower();
        } else {
            power -= kMorphDrain[form];
        }
        if (hud_) hud_->markGroup(1);
    }
}

void PlayerStats::strengthEffect(bool on) {
    if (on) {
        message("You feel your strength increase.");
        for (Form& x : f) x.strength = x.baseStrength + 10;
        strengthOn = true;
    } else {
        message("Your strength has returned to normal.");
        for (Form& x : f) x.strength = x.baseStrength;
        strengthOn = false;
        strengthTicks = 0;
    }
}

int PlayerStats::spellLevel(int useType, int selectedHand) const {
    int lv;
    const int handItem = (selectedHand == 1 || selectedHand == 2) ? items_->hand(form, selectedHand - 1) : -1;
    const int cur = items_->cursor();
    if (handItem >= 0 && items_->typeOf(handItem)) {
        lv = items_->typeOf(handItem)->power;
    } else if (cur >= 0 && items_->typeOf(cur) && items_->typeOf(cur)->use == useType) {
        lv = items_->typeOf(cur)->power;
    } else {
        lv = f[form].level;
    }
    return lv < 1 ? 1 : lv;
}

bool PlayerStats::use(int useType, int , int , int selectedHand) {
    lastUse = useType;

    if (useType != 13 && useType != 18 && useType != 31 && useType != 32) return false;

    if (selectedHand == 1 || selectedHand == 2) {
        if (items_->hand(form, selectedHand - 1) < 0) return false;
    }

    if (!sprites_ || !sprites_->hasFree()) return false;
    if (useType == 31) {

        int target = -1;
        if (selectedHand == 1 || selectedHand == 2) target = 6300;
        else if (items_->cursor() >= 0 && items_->typeOf(items_->cursor()) &&
                 items_->typeOf(items_->cursor())->use == 31)
            target = 8400;
        if (target >= 0 && strengthTicks < target) strengthTicks = target;
        strengthEffect(true);
        return true;
    }

    const int lv = spellLevel(useType, selectedHand);
    if (useType == 32) {

        light = true;
        Event* e = events_->acquire();
        e->kind = 6;
        e->count = 0;
        e->v09 = 0x4C;
        e->v0D = renderer_ ? renderer_->viewDist() : 0;
        e->v11 = lv;
        e->owner = this;
        e->handler = &PlayerStats::lightEvent;
        return true;
    }
    Event* e = events_->acquire();
    e->kind = 1;
    e->count = 0;
    e->v09 = lv;
    e->owner = this;
    if (useType == 13) e->handler = &PlayerStats::healthEvent;
    else e->handler = &PlayerStats::powerEvent;
    return true;
}

void PlayerStats::healthEvent(Event& e, void* ) {
    PlayerStats* s = static_cast<PlayerStats*>(e.owner);
    Hud* h = s->hud_;
    const int hand = s->selectedHand_ ? *s->selectedHand_ : 0;
    auto drawFrame = [&]() {
        if (!h) return;
        if (s->form == 2 && hand == 4) h->buttonFrame(7, 0x4B);
        else if (h->page() == 1 || (h->page() == 2 && h->panel() == 2)) h->buttonFrame(7, hand == 4 ? 15 : 0);
    };

    drawFrame();

    const int n = e.count;
    if (n == 0 && h) h->markGroup(3);

    e.count = n + 1;

    Form& c = s->f[s->form];
    if (n % 35 == 1 && c.health < c.maxHealth) {
        ++c.health;
        s->syncPercent();
    }

    if (n + 1 > e.v09 * 105) {
        if (h && (h->page() == 1 || (h->page() == 2 && h->panel() == 2))) h->buttonFrame(7, hand == 4 ? 15 : 0);
        if (h) h->markGroup(3);
        s->events_->release(&e);
    }
}

void PlayerStats::enterByScript() {
    skillFlags &= 0xFE;

    const int n = form >= 0 && form < 7 ? form : 0;
    for (int k = 0; k < 10; ++k) f[2].baseDefense[k] = kBaseDefense[n][k];
    f[2].defense = kDefense[n];
    flag674CC = 0;
    cat674CD = 0;
    light = false;
}

void PlayerStats::allowMorph(int n) {
    if (n >= 0 && n < 7) canMorph[n] = true;
    syncPercent();
    if (hud_) {
        if (hud_->page() == 1) {
            hud_->markGroup(2);
            hud_->markGroup(3);
        } else if (hud_->page() == 2) {
            hud_->markGroup(hud_->panel() == 1 ? 11 : 10);
        }
    }
}

void PlayerStats::powerEvent(Event& e, void* ) {
    PlayerStats* s = static_cast<PlayerStats*>(e.owner);

    const int n = e.count;
    e.count = n + 1;

    if (n % 35 == 1 && s->power < s->maxPower) ++s->power;

    if (n + 1 > e.v09 * 175) s->events_->release(&e);
}

void PlayerStats::lightEvent(Event& e, void* ) {
    PlayerStats* s = static_cast<PlayerStats*>(e.owner);
    Renderer* r = s->renderer_;
    const int n = e.count;

    const int vd = r ? r->viewDist() : 0;
    if (n >= e.v11 * 720 || vd == e.v0D) {

        s->light = false;
        if (r) r->setViewTarget(e.v0D);
        s->events_->release(&e);
    }

    e.count = n + 1;
    if (r) r->setViewTarget(255);
}

void PlayerStats::eat(int x, int y, int selectedHand) {
    const int c = items_->cursor();
    if (c < 0) return;
    const ItemType* t = items_->typeOf(c);
    if (!t) return;
    if (t->use != 13 && t->use != 18 && t->use != 31) {
        message(fmtName("You can't swallow a %s.", t->name));
        return;
    }
    Item& it = items_->at(c);
    if (it.charges < t->consume) {
        message(fmtName("The %s is powerless.", t->name));
        return;
    }

    if (use(t->use, x, y, eatIgnoresHand ? 0 : selectedHand)) {
        it.charges -= t->consume;

    }

    if (t->flags & 0x10) {
        message(fmtName("You consume the %s.", t->name));

        items_->cursorNumber = 0;
        items_->cursorRef() = -1;
        if (hud_) hud_->resetCursorPic(0);
    }
}

void PlayerStats::useHand(int x, int y, int selectedHand) {
    if (selectedHand != 1 && selectedHand != 2) return;
    int& slot = items_->hand(form, selectedHand - 1);
    if (slot < 0) return;
    const ItemType* t = items_->typeOf(slot);
    if (!t || t->use == 0) return;
    Item& it = items_->at(slot);
    if (it.charges < t->consume) {
        message("Item Out of Power");
        return;
    }
    if (use(t->use, x, y, selectedHand)) {
        it.charges -= t->consume;

    }
    if (!(t->flags & 0x08) && it.charges < 1) {

        it.kind = 0;
        it.map = -1;
        slot = -1;
        if (hud_) hud_->drawHandGroupsNow();
    }
}
