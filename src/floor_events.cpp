#include "floor_events.h"

#include "level.h"
#include "player.h"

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

void restoreSpeeds(Player& p, int eye) {
    p.fwdMax = 0x30000;
    p.eye = eye;
    p.turnMax = 0x17F;
    p.backSpeed = 0x10000;
}

int sink(int eye) { return static_cast<int>(eye / 1.25); }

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

void FloorEvents::onEnterCell() {

    if (flyingState(*player)) return;
    const int a = footA(*this);
    if (in(a, 0x19, 0x1B) || in(a, 0x2F, 0x31) || in(a, 0x69, 0x6B) || in(a, 0x7B, 0x7D)) {
        createLava(*this);
    } else if (in(a, 0x3E, 0x40)) {
        createMud(*this);
    }

}

EventHandler mudHandler() { return mudTick; }
EventHandler lavaHandler() { return lavaTick; }
