#include "script_motion.h"

#include <cstdio>
#include <cstdlib>

#include "collide.h"
#include "level.h"
#include "objects.h"
#include "sprites.h"

Event* ScriptMotion::create(const std::vector<int32_t>& a, EventHandler fn) {
    Event* e = events_.acquire();
    if (!e) return nullptr;
    e->kind = 1;
    e->count = 0;
    e->v09 = e->v0D = e->v11 = 0;
    e->v15 = 0;
    e->args.fill(0);
    for (size_t i = 0; i < a.size() && i < e->args.size(); ++i) e->args[i] = a[i];
    e->handler = fn;
    e->owner = this;
    return e;
}

void ScriptMotion::placeObject(int idx, int cx, int cy, int z) {
    if (idx < 0 || idx >= static_cast<int>(objects_.list().size())) return;
    const int s = objects_.list()[idx].sprite;
    if (s < 0) return;
    SpriteFrame& f = sprites_.at(s);
    collision_.unlinkObject(idx, f.X >> 22, f.Y >> 22);
    f.X = (cx * 64 + 32) * 65536;
    f.Y = (cy * 64 + 32) * 65536;
    f.Z = z * 65536;

    collision_.linkObject(idx, f.X >> 22, f.Y >> 22);
}

void ScriptMotion::startSlide(const std::vector<int32_t>& a) {
    Event* e = create(a, slideTick);
    if (!e) return;
    e->v0D = e->args[2];
    e->v09 = e->args[4];
    e->v11 = e->args[6];
}

void ScriptMotion::slideTick(Event& e, void* ) {
    ScriptMotion& m = *static_cast<ScriptMotion*>(e.owner);

    const auto& list = m.objects_.list();
    int idx = -1;
    for (size_t i = 0; i < list.size(); ++i)
        if (static_cast<int16_t>(list[i].number) == e.args[0]) idx = static_cast<int>(i);
    if (idx < 0) {
        std::fprintf(stderr, "Object with editor ID %d not found for SlideObject.\n", e.args[0]);
        std::exit(1);
    }
    if (list[idx].sprite < 0) return;
    SpriteFrame& f = m.sprites_.at(list[idx].sprite);

    const int cx = f.X >> 22, cy = f.Y >> 22;
    m.collision_.unlinkObject(idx, cx, cy);

    if (e.count == e.args[7]) {
        e.count = 0;
        int32_t X = f.X, Y = f.Y, Z = f.Z;
        if (e.v0D != 0) {
            X += e.args[1] ? 65536 : -65536;
            --e.v0D;
        }
        if (e.v09 != 0) {
            Y += e.args[3] ? -65536 : 65536;
            --e.v09;
        }
        if (e.v11 != 0) {
            Z += e.args[5] ? 65536 : -65536;
            --e.v11;
        }
        m.collision_.linkObject(idx, cx, cy);
        if (e.v0D == 0 && e.v09 == 0 && e.v11 == 0) {
            m.events_.release(&e);
        } else {
            f.X = X;
            f.Y = Y;
            f.Z = Z;
        }
    }
    ++e.count;
}

void ScriptMotion::startFloor(const std::vector<int32_t>& a) {
    if (a.size() < 7 || a[5] == 0) return;
    Event* e = create(a, floorTick);
    if (!e) return;
    e->v0D = Level::inMap(a[1], a[3]) ? level_.B[a[3] * 32 + a[1]] : 0;
}

void ScriptMotion::floorTick(Event& e, void* ) {
    ScriptMotion& m = *static_cast<ScriptMotion*>(e.owner);
    if (e.count == e.args[6]) {
        e.count = 0;
        e.v0D += e.args[0] ? 1 : -1;
        m.level_.setFloorHeight(e.args[1], e.args[2], e.args[3], e.args[4], e.v0D);
    }
    const bool done = e.v0D == e.args[5];
    ++e.count;
    if (done) m.events_.release(&e);
}

void ScriptMotion::startCeiling(const std::vector<int32_t>& a) {
    if (a.size() < 7 || a[5] == 0) return;
    create(a, ceilingTick);
}

void ScriptMotion::ceilingTick(Event& e, void* ) {
    ScriptMotion& m = *static_cast<ScriptMotion*>(e.owner);
    const auto& a = e.args;
    if (e.count == a[6]) {
        e.count = 0;
        ++m.ceilingCount_;
        if (a[0]) m.level_.addCeilingHeight(a[1], a[2], a[3], a[4], 1);
        else m.level_.addCeilingHeight(a[1], a[3], a[2], a[4], -1);
    }
    ++e.count;
    if (static_cast<int16_t>(m.ceilingCount_) == a[5]) {
        m.ceilingCount_ = 0;
        m.events_.release(&e);
    }
}

void ScriptMotion::startWallBottom(const std::vector<int32_t>& a) { create(a, wallTick); }

void ScriptMotion::wallTick(Event& e, void* ) {
    ScriptMotion& m = *static_cast<ScriptMotion*>(e.owner);
    if (e.count == e.args[5]) {
        e.count = 0;
        ++e.v0D;
        if (Level::inMap(e.args[2], e.args[3])) {
            uint8_t& v = (e.args[1] ? m.level_.H : m.level_.F)[e.args[3] * 32 + e.args[2]];
            if (e.args[0]) {
                if (v < 255) ++v;
            } else {
                if (v > 0) --v;
            }
        }
    }
    const bool done = e.v0D == e.args[4];
    ++e.count;
    if (done) m.events_.release(&e);
}
