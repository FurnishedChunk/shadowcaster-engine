#include "floor_events.h"

#include "level.h"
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

        f.mud = 1;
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

void FloorEvents::onEnterCell() {

    if (stats && stats->f[stats->form].health <= 0 && die) die();
    if (flyingState(*player)) return;
    const int a = footA(*this);
    if (in(a, 0x19, 0x1B) || in(a, 0x2F, 0x31) || in(a, 0x69, 0x6B) || in(a, 0x7B, 0x7D)) {
        createLava(*this);
    } else if (in(a, 0x3E, 0x40)) {
        createMud(*this);
    } else if (in(a, 0x41, 0x43)) {
        createWater();
    }

}

EventHandler mudHandler() { return mudTick; }
EventHandler lavaHandler() { return lavaTick; }
EventHandler waterHandler() { return waterTick; }
