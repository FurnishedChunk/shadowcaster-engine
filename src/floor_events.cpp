#include "floor_events.h"

#include "items.h"
#include "level.h"
#include "monsters.h"
#include "player.h"
#include "stats.h"

namespace {
bool in(int a, int lo, int hi) { return a >= lo && a <= hi; }

int footA(const FloorEvents& f) {
    const Player& p = *f.player;
    return f.level->a(p.x >> 22, p.y >> 22);
}

bool flyingState(const Player& p) { return p.state == 0x10 || p.state == 0x80; }

void slowDown(Player& p) {
    if (p.backSpeed > 0x1000) p.backSpeed /= 4;
    if (p.fwdMax > 0x3000) p.fwdMax /= 4;
    if (p.turnMax > 0x2F) p.turnMax /= 2;
}

void restoreSpeeds(Player& p, int32_t eye) {
    p.fwdMax = 0x30000;
    p.eye = eye;
    p.turnMax = 0x17F;
    p.backSpeed = 0x10000;
}

int32_t sink(int32_t eye) { return static_cast<int32_t>(eye / 1.25); }

void mudTick(Event& e, void* ctx) {
    FloorEvents& f = *static_cast<FloorEvents*>(ctx);
    Player& p = *f.player;
    if (p.eye > e.count) e.count = p.eye;
    if (e.count / 2 < p.eye) p.eye = sink(p.eye);
    slowDown(p);
    const uint8_t before = f.mud++;
    if (before == 210) {

        int& hp = f.stats->f[f.stats->form].health;
        if (hp != 0) {
            f.mud = 1;
            --hp;
            if (f.drawBars) f.drawBars();
        }
    }
    p.shakeStepHalf();
    if (in(footA(f), 0x3E, 0x40) && !flyingState(p)) return;
    restoreSpeeds(p, e.count);
    f.events->release(&e);
    f.mud = 0;
}

void lavaTick(Event& e, void* ctx) {
    FloorEvents& f = *static_cast<FloorEvents*>(ctx);
    Player& p = *f.player;
    const int a = footA(f);
    if (p.eye > e.v11) e.v11 = p.eye;
    if (in(a, 0x69, 0x6B)) {
        if (e.v11 / 4 < p.eye) p.eye = sink(p.eye);
        slowDown(p);
    } else {
        restoreSpeeds(p, e.v11);
        if (!((in(a, 0x19, 0x1B) || in(a, 0x2F, 0x31)) && !flyingState(p))) {
            f.lava = 0;
            f.events->release(&e);
            return;
        }
    }
    ++e.count;
    p.shakeStepHalf(true);

    const int form = f.stats->form;
    int& hp = f.stats->f[form].health;
    if (((e.count >= 4 && form != 6) || e.count >= 8) && hp != 0) {
        e.count = 0;
        --hp;
        if (in(a, 0x69, 0x6B) && hp != 0) --hp;
        if (f.drawBars) f.drawBars();
    }
}

void pushTick(Event& e, void* ctx) {
    FloorEvents& c = *static_cast<FloorEvents*>(ctx);
    if (c.pushWait > 0) {
        --c.pushWait;
        return;
    }
    c.player->step(*c.level, e.v09, 0x30000, 0);
    c.pushWait = 5;
    if (++e.count >= 5) c.events->release(&e);
}

void waterTick(Event& e, void* ctx) {
    FloorEvents& f = *static_cast<FloorEvents*>(ctx);
    Player& p = *f.player;
    const int t = f.level->floorType(p.x >> 22, p.y >> 22);

    const uint8_t before = f.waterCount++;
    const uint8_t after = f.waterCount;

    bool turn;
    if (p.state == 0x40) turn = after > 16;
    else if (flyingState(p)) turn = false;
    else turn = before > 32;

    if (turn && f.stats) {
        PlayerStats& s = *f.stats;
        if ((t == 3 && s.form == 1) || t == 8 || t == 7 || p.state == 0x40) {
            static const int kDamage[7] = {1, 3, 1, 1, 0, 1, 2};
            PlayerStats::Form& c = s.f[s.form];
            if (c.health > 0) c.health -= kDamage[s.form];
            f.waterCount = 0;

        }
        s.syncPercent();

        const int pg = f.page ? f.page() : 0;
        if (pg == 1 || pg == 2) {
            if (f.drawBars) f.drawBars();
            if (s.f[s.form].health <= 0) {
                if (f.message) f.message("You Have Died!");
                f.water = 0;
                f.events->release(&e);
            }
        }
    }

    if (p.state != 0x40 && p.state != 8 && t != 3 && t != 7 && t != 8) {
        f.events->release(&e);
        f.water = 0;
    }

    ++e.count;
}

void manaTick(Event& e, void* ctx) {
    FloorEvents& f = *static_cast<FloorEvents*>(ctx);
    Player& p = *f.player;
    PlayerStats& s = *f.stats;

    FloorEvents::Spring* k = nullptr;
    for (auto& sp : f.springs)
        if (sp.cell == e.v09) {
            k = &sp;
            break;
        }

    if (++e.count == 35) {
        e.count = 0;
        if (k && k->amount != 0) {
            if (s.power < s.maxPower) {
                ++s.power;
                --k->amount;
                if (f.drawBars) f.drawBars();
            } else if (f.items) {

                for (int i = 0; i < 8 && k->amount > 0; ++i) {
                    const int it = f.items->slot(s.form, i);
                    if (it < 0) continue;
                    const ItemType* t = f.items->typeOf(it);
                    if (!t || f.items->at(it).charges >= t->count) continue;
                    ++f.items->at(it).charges;
                    --k->amount;
                }
            }
        } else if (k) {

            const int x = p.x >> 22, y = p.y >> 22;
            if (Level::inMap(x, y)) f.level->A[y * 32 + x] = 2;
        }
    }

    if (!in(footA(f), 0x44, 0x46)) {
        f.events->release(&e);
        f.mana = 0;
    }
}

void acidTick(Event& e, void* ctx) {
    FloorEvents& f = *static_cast<FloorEvents*>(ctx);
    if (e.count == 0) e.count = 1;

    if (flyingState(*f.player)) {
        f.events->release(&e);
        f.acid = 0;
    }
    int& hp = f.stats->f[f.stats->form].health;
    if (e.count == 5 && hp != 0) {
        e.count = 0;
        --hp;
        if (f.drawBars) f.drawBars();
    }
    if (in(footA(f), 0x5A, 0x5C)) {
        ++e.count;
    } else {
        f.events->release(&e);
        f.acid = 0;
    }
}

void shockTick(Event& e, void* ctx) {
    FloorEvents& f = *static_cast<FloorEvents*>(ctx);
    Player& p = *f.player;
    PlayerStats& s = *f.stats;
    const int t = f.level->floorType(p.x >> 22, p.y >> 22);

    if (t != 11) {
        f.shock = 0;
        f.events->release(&e);
    }

    const uint8_t before = f.shockCount++;
    if (before > 35 && !flyingState(p)) {
        int& hp = s.f[s.form].health;
        if (t == 11) {
            static const int kDamage[7] = {13, 13, 12, 0, 10, 0, 10};
            if (hp > 0) hp -= kDamage[s.form];
            f.shockCount = 0;
        }

        s.syncPercent();
        if (f.drawBars) f.drawBars();
        if (hp <= 0) {
            if (f.message) f.message("You Have Died!");
            f.shock = 0;
            f.events->release(&e);
        }
    }
    ++e.count;
}

void createMana(FloorEvents& f) {
    if (f.mana != 0) return;
    Event* e = f.events->acquire();
    if (!e) return;
    const int x = f.player->x >> 22, y = f.player->y >> 22;
    e->kind = 1;
    e->count = 0;
    e->v09 = y * 32 + x;
    e->v0D = f.level->a(x, y);
    e->handler = manaTick;
    f.mana = 1;
}

void createAcid(FloorEvents& f) {
    if (f.acid != 0) return;
    f.acid = 1;
    Event* e = f.events->acquire();
    if (!e) return;
    e->kind = 1;
    e->count = 0;
    e->v09 = 0;
    e->v0D = 0;
    e->handler = acidTick;
}

void createMud(FloorEvents& f) {
    if (f.mud != 0) return;
    Event* e = f.events->acquire();
    if (!e) return;
    e->kind = 1;
    e->count = 0;
    e->v09 = 0;
    e->v0D = 0;
    e->handler = mudTick;
}

void createLava(FloorEvents& f) {
    if (f.lava != 0) return;
    Event* e = f.events->acquire();
    if (!e) return;
    e->kind = 1;
    e->v11 = 0;
    e->count = 0;
    e->v09 = 0;
    e->v0D = 0;
    e->handler = lavaTick;
    f.lava = 1;
}
}

void FloorEvents::syncMarks() {

    if (mud != 0 || lava != 0) player->backSpeed = 0x10000;
    const uint8_t oldMud = mud;
    mana = lava = acid = mud = water = shock = 0;
    for (int i = 0; i < EventTable::kMax; ++i) {
        const Event& e = events->at(i);
        if (e.kind == 0) continue;
        if (e.handler == manaTick) mana = 1;
        else if (e.handler == lavaTick) lava = 1;
        else if (e.handler == acidTick) acid = 1;
        else if (e.handler == mudTick) mud = oldMud != 0 ? oldMud : 1;
        else if (e.handler == waterTick) water = 1;
        else if (e.handler == shockTick) shock = 1;
    }
}

void FloorEvents::createShock() {
    if (shock == 1) return;
    shock = 1;
    Event* e = events->acquire();
    if (!e) return;
    e->kind = 1;
    e->count = 0;
    e->v09 = 0;
    e->v0D = 0;
    e->handler = shockTick;
}

void FloorEvents::createWater() {
    if (water != 0) return;

    water = 1;
    Event* e = events->acquire();
    if (!e) return;
    e->kind = 1;
    e->count = 0;
    e->v09 = 0;
    e->v0D = 0;
    e->handler = waterTick;
}

void FloorEvents::removeWaterEvents() {
    for (int i = 0; i < EventTable::kMax; ++i) {
        Event& e = events->at(i);
        if (e.kind != 0 && e.handler == waterTick) events->release(&e);
    }
}

void FloorEvents::createPush(int dir) {
    Event* e = events->acquire();
    if (!e) return;
    e->count = 0;
    e->v09 = dir & 0xFF;
    e->v15 = 0;
    e->handler = pushTick;
}

void FloorEvents::onEnterCell() {

    if (monsters) monsters->leaveTrail(player->x >> 22, player->y >> 22);

    if (stats && stats->f[stats->form].health <= 0 && die) die();
    if (flyingState(*player)) return;
    const int a = footA(*this);
    if (in(a, 0x19, 0x1B) || in(a, 0x2F, 0x31) || in(a, 0x69, 0x6B) || in(a, 0x7B, 0x7D)) {
        createLava(*this);
    } else if (in(a, 0x3E, 0x40)) {
        createMud(*this);
    } else if (in(a, 0x41, 0x43)) {
        createWater();
    } else if (a == 0x44) {
        createMana(*this);
    } else if (in(a, 0x5A, 0x5C)) {
        createAcid(*this);
    } else if (in(a, 0xC6, 0xC8)) {
        createShock();
    }
}

EventHandler mudHandler() { return mudTick; }
EventHandler lavaHandler() { return lavaTick; }
EventHandler manaHandler() { return manaTick; }
EventHandler pushHandler() { return pushTick; }
EventHandler acidHandler() { return acidTick; }
EventHandler shockHandler() { return shockTick; }
EventHandler waterHandler() { return waterTick; }
