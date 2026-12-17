#include "collide.h"

#include <cstdio>
#include <cstdlib>

#include "door.h"
#include "level.h"
#include "objects.h"
#include "sprites.h"

Box makeBox(int32_t X, int32_t Y, int32_t Z, int w, int d, int h) {
    Box b;
    b.x0 = (X >> 16) - w / 2;
    b.x1 = b.x0 + w;
    b.y0 = (Y >> 16) - d / 2;
    b.y1 = b.y0 + d;
    b.z0 = Z >> 16;
    b.z1 = b.z0 + h;
    return b;
}

bool overlap(const Box& a, const Box& b) {
    if (a.x1 < b.x0 || b.x1 < a.x0) return false;
    if (a.y1 < b.y0 || b.y1 < a.y0) return false;
    if (a.z1 < b.z0 || b.z1 < a.z0) return false;
    return true;
}

void Collision::build(const Level& lv, const Doors* doors, const Objects* objects) {
    doors_ = doors;
    objects_ = objects;
    things_.clear();
    for (auto& c : cells_) c.clear();
    auto add = [&](int x, int y, uint16_t flags, int value) {
        if (static_cast<int>(things_.size()) >= kMaxWalls) {
            std::fprintf(stderr, "Out of walls, rediminsion MAX_WALLS\n");
            std::exit(1);
        }
        Thing t;
        t.kind = 2;
        t.flags = flags;
        t.cx = x;
        t.cy = y;
        t.value = value;
        things_.push_back(t);
        auto& cell = cells_[y * 32 + x];
        cell.insert(cell.begin(), static_cast<int>(things_.size()) - 1);
    };
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
            const int i = y * 32 + x;
            if (lv.G[i] != 0) add(x, y, 0xC0, lv.G[i]);
            if (lv.E[i] != 0) add(x, y, 0xA0, lv.E[i]);
        }
    }
    if (doors) {
        const auto& list = doors->list();
        for (size_t k = 0; k < list.size(); ++k) {
            const Door& d = list[k];
            if (!Level::inMap(d.cx, d.cy)) continue;
            Thing t;
            t.kind = 1;
            t.cx = d.cx;
            t.cy = d.cy;
            t.ref = static_cast<int>(k);
            things_.push_back(t);
            auto& cell = cells_[d.cy * 32 + d.cx];
            cell.insert(cell.begin(), static_cast<int>(things_.size()) - 1);
        }
    }
    if (objects) {
        const auto& list = objects->list();
        for (size_t k = 0; k < list.size(); ++k) {
            const Object& o = list[k];
            if (!Level::inMap(o.cx, o.cy)) continue;
            Thing t;
            t.kind = 3;
            t.cx = o.cx;
            t.cy = o.cy;
            t.ref = static_cast<int>(k);
            things_.push_back(t);
            auto& cell = cells_[o.cy * 32 + o.cx];
            cell.insert(cell.begin(), static_cast<int>(things_.size()) - 1);
        }
    }
}

bool Collision::hasOtherThings(int cx, int cy) const {
    if (!Level::inMap(cx, cy)) return false;
    for (int ti : cells_[cy * 32 + cx])
        if (things_[ti].kind != 1 && things_[ti].kind != 2) return true;
    return false;
}

Box Collision::thingBox(const Level& lv, const Thing& t) const {
    Box b;
    if (t.kind == 1) {
        if (!doors_ || t.ref < 0) return b;
        const Door& d = doors_->list()[t.ref];
        if (d.state & kDoorOpen) {
            b.x1 = b.y1 = b.z1 = 1;
            return b;
        }
        const int sx = d.cx * 64, sy = d.cy * 64;
        if (!d.yDir) {
            b.x0 = sx;
            b.x1 = sx + 63;
            b.y0 = sy + 31;
            b.y1 = sy + 32;
        } else {
            b.x0 = sx + 31;
            b.x1 = sx + 32;
            b.y0 = sy;
            b.y1 = sy + 63;
        }
        b.z0 = -500;
        b.z1 = 500;
        return b;
    }
    if (t.kind == 3) {
        if (!objects_ || t.ref < 0) return b;
        const Object& o = objects_->list()[t.ref];
        if (!(o.flags & 0x10)) return b;
        const SpriteFrame& f = objects_->sprites()->at(o.sprite);
        return makeBox(f.X, f.Y, f.Z, o.w, o.d, o.h);
    }

    if (t.kind != 2 || !(t.flags & 0x80)) return b;
    const int sx = t.cx * 64, sy = t.cy * 64;
    if (t.flags & 0x40) {
        b.x0 = b.x1 = sx;
        b.y0 = sy;
        b.y1 = sy + 63;
    } else {
        b.x0 = sx;
        b.x1 = sx + 63;
        b.y0 = b.y1 = sy;
    }

    const int i = t.cy * 32 + t.cx;
    b.z0 = lv.B[i];
    b.z1 = lv.D[i];
    return b;
}

bool Collision::hits(const Level& lv, int32_t centerX, int32_t centerY, const Box& box) const {
    const int cx = centerX >> 22, cy = centerY >> 22;

    auto clamp31 = [](int v) { return v < 0 ? 0 : (v > 31 ? 31 : v); };
    const int x0 = clamp31(cx - 1), y0 = clamp31(cy - 1);
    for (int y = y0; y <= cy + 1; ++y) {
        for (int x = x0; x <= cx + 1; ++x) {

            const int idx = y * 32 + x;
            if (idx < 0 || idx >= 1024) continue;
            for (int ti : cells_[idx]) {
                if (overlap(box, thingBox(lv, things_[ti]))) return true;
            }
        }
    }
    return false;
}
