#include "collide.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "door.h"
#include "level.h"
#include "monsters.h"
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

void Collision::build(const Level& lv, const Doors* doors, const Objects* objects, const Monsters* monsters,
                      const std::vector<WallRecord>* walls) {
    doors_ = doors;
    objects_ = objects;
    monsters_ = monsters;
    things_.clear();
    itemThing_.clear();
    burn_.fill(Burn{});
    cells_.fill(-1);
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
        push(static_cast<int>(things_.size()) - 1, x, y);
    };
    if (walls) {
        for (const WallRecord& w : *walls) {
            if (w.cell >= 1024) continue;
            const int v = (w.flags & 0x20) ? lv.E[w.cell] : lv.G[w.cell];
            if (v != 0) add(w.cell & 31, w.cell >> 5, w.flags, v);
        }
    }
    for (int y = 0; y < 32 && !walls; ++y) {
        for (int x = 0; x < 32; ++x) {
            const int i = y * 32 + x;
            if (lv.G[i] != 0) add(x, y, 0xC0, lv.G[i]);
            if (lv.E[i] != 0) add(x, y, 0xA0, lv.E[i]);
        }
    }

    monThing_.clear();
    if (monsters) {
        monThing_.assign(Monsters::kMax, -1);
        for (int i = 0; i < Monsters::kMax; ++i) {
            const Monster& m = monsters->list()[i];
            if (!Monsters::alive(m)) continue;
            monThing_[i] = static_cast<int>(things_.size());
            Thing t;
            t.kind = 4;
            t.ref = i;
            things_.push_back(t);
            if (!monsters->hidden()) linkMonster(i, m.X >> 22, m.Y >> 22);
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
            push(static_cast<int>(things_.size()) - 1, d.cx, d.cy);
        }
    }
    objThing_.clear();
    if (objects) {
        const auto& list = objects->list();
        objThing_.assign(list.size(), -1);
        for (size_t k = 0; k < list.size(); ++k) {
            const Object& o = list[k];
            if (o.sprite < 0) continue;
            if (!Level::inMap(o.cx, o.cy)) continue;
            objThing_[k] = static_cast<int>(things_.size());
            Thing t;
            t.kind = 3;
            t.cx = o.cx;
            t.cy = o.cy;
            t.ref = static_cast<int>(k);
            things_.push_back(t);
            push(static_cast<int>(things_.size()) - 1, o.cx, o.cy);
        }
    }
}

void Collision::push(int ti, int cx, int cy) {
    things_[ti].next = cells_[cy * 32 + cx];
    cells_[cy * 32 + cx] = ti;
}

void Collision::pull(int ti, int cx, int cy) {
    int prev = -1;
    size_t steps = 0;
    for (int k = cells_[cy * 32 + cx]; k >= 0; k = things_[k].next) {
        if (k == ti) {
            if (prev < 0) cells_[cy * 32 + cx] = things_[k].next;
            else things_[prev].next = things_[k].next;
            return;
        }
        prev = k;
        if (guardLoops && ++steps > things_.size()) return;
    }
}

void Collision::removeWall(Level& lv, int edge, int cx, int cy) {
    if (!Level::inMap(cx, cy)) return;
    const uint16_t bit = edge == 0 ? 0x20 : 0x40;
    size_t steps = 0;
    for (int k = cells_[cy * 32 + cx]; k >= 0; k = things_[k].next) {
        Thing& t = things_[k];
        if (t.kind == 2 && (t.flags & bit)) {
            pull(k, cx, cy);
            t.kind = 0;
            (edge == 0 ? lv.E : lv.G)[cy * 32 + cx] = 0;
            return;
        }
        if (guardLoops && ++steps > things_.size()) return;
    }
}

bool Collision::addWall(Level& lv, int startwalls, int cx, int cy, int value, int flags) {
    if (!(flags & 0x60)) return false;
    if (!Level::inMap(cx, cy)) return true;

    int ti = -1, walls = 0;
    for (size_t i = 0; i < things_.size(); ++i) {
        if (things_[i].kind == 2) ++walls;
        else if (things_[i].kind == 0 && things_[i].ref < 0 && ti < 0) ti = static_cast<int>(i);
    }
    if (walls >= kMaxWalls) {
        std::fprintf(stderr, "Out of walls, rediminsion MAX_WALLS\n");
        std::exit(1);
    }
    if (ti < 0) {
        ti = static_cast<int>(things_.size());
        things_.push_back({});
    }
    Thing& t = things_[ti];
    t = Thing{};
    t.kind = 2;
    t.flags = static_cast<uint16_t>(flags);
    t.cx = cx;
    t.cy = cy;
    t.value = value;
    const int i = cy * 32 + cx;
    if (flags & 0x20) {
        lv.E[i] = static_cast<uint16_t>(value + startwalls);
        lv.F[i] = lv.B[i];
    } else {
        lv.G[i] = static_cast<uint16_t>(value);
        lv.H[i] = lv.B[i];
    }
    push(ti, cx, cy);
    return true;
}

std::vector<Collision::WallRecord> Collision::wallRecords() const {
    std::vector<WallRecord> v;
    for (const Thing& t : things_)
        if (t.kind == 2) v.push_back({static_cast<uint16_t>(t.cy * 32 + t.cx), t.flags});
    return v;
}

void Collision::startBurn(int mask, int cx, int cy) {
    if (!Level::inMap(cx, cy)) return;
    size_t steps = 0;
    for (int k = cells_[cy * 32 + cx]; k >= 0; k = things_[k].next) {
        Thing& t = things_[k];
        if (t.kind == 2 && (t.flags & mask) && !(t.flags & 0x02)) {
            t.flags |= 0x06;
            for (Burn& b : burn_) {
                if (b.count != -1) continue;
                b.count = 0;
                b.thing = k;
                break;
            }
            burnOn_ = true;
        }
        if (guardLoops && ++steps > things_.size()) return;
    }
}

void Collision::burnTick(Level& lv, int fire) {
    if (!burnOn_) return;
    if (--burnWait_ != 0) return;
    burnWait_ = 14;
    burnOn_ = false;
    for (Burn& b : burn_) {
        if (b.count < 0 || b.count >= 5) continue;
        burnOn_ = true;
        Thing& t = things_[b.thing];
        const int i = t.cy * 32 + t.cx;
        uint16_t& edge = (t.flags & 0x20) ? lv.E[i] : lv.G[i];
        if (b.count < 4) {
            edge = static_cast<uint16_t>(fire + b.count);
            ++b.count;
        } else {
            b.count = -1;
            edge = 0;
            pull(b.thing, t.cx, t.cy);
            t.kind = 0;
        }
    }
}

void Collision::linkItem(int item, int cx, int cy) {
    if (item < 0 || !Level::inMap(cx, cy)) return;
    if (static_cast<int>(itemThing_.size()) <= item) itemThing_.resize(item + 1, -1);
    if (itemThing_[item] < 0) {
        Thing t;
        t.kind = 5;
        t.ref = item;
        itemThing_[item] = static_cast<int>(things_.size());
        things_.push_back(t);
    }

    unlinkItem(item, cx, cy);
    things_[itemThing_[item]].cell = cy * 32 + cx;
    push(itemThing_[item], cx, cy);
}

void Collision::removeObject(int k, int cx, int cy) {
    if (k < 0 || k >= static_cast<int>(objThing_.size()) || objThing_[k] < 0) return;
    if (Level::inMap(cx, cy)) pull(objThing_[k], cx, cy);
    things_[objThing_[k]].kind = 0;
}

void Collision::linkObject(int k, int cx, int cy) {
    if (k < 0 || k >= static_cast<int>(objThing_.size()) || objThing_[k] < 0 || !Level::inMap(cx, cy)) return;
    push(objThing_[k], cx, cy);
}

void Collision::unlinkObject(int k, int cx, int cy) {
    if (k < 0 || k >= static_cast<int>(objThing_.size()) || objThing_[k] < 0 || !Level::inMap(cx, cy)) return;
    pull(objThing_[k], cx, cy);
}

void Collision::linkMonster(int i, int cx, int cy) {
    if (i < 0 || i >= static_cast<int>(monThing_.size()) || monThing_[i] < 0 || !Level::inMap(cx, cy)) return;
    push(monThing_[i], cx, cy);
}

void Collision::unlinkMonster(int i, int cx, int cy) {
    if (i < 0 || i >= static_cast<int>(monThing_.size()) || monThing_[i] < 0 || !Level::inMap(cx, cy)) return;
    pull(monThing_[i], cx, cy);
}

void Collision::unlinkItem(int item, int, int) {
    if (item < 0 || item >= static_cast<int>(itemThing_.size()) || itemThing_[item] < 0) return;
    int& cell = things_[itemThing_[item]].cell;
    if (cell < 0) return;
    pull(itemThing_[item], cell & 31, cell >> 5);
    cell = -1;
}

bool Collision::hasOtherThings(int cx, int cy) const {
    if (!Level::inMap(cx, cy)) return false;
    size_t steps = 0;
    for (int ti = cells_[cy * 32 + cx]; ti >= 0; ti = things_[ti].next) {
        if (things_[ti].kind != 1 && things_[ti].kind != 2) return true;
        if (guardLoops && ++steps > things_.size()) break;
    }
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
        if (!(o.flags & 0x10) || o.sprite < 0) return b;
        const SpriteFrame& f = objects_->sprites()->at(o.sprite);
        return makeBox(f.X, f.Y, f.Z, o.w, o.d, o.h);
    }
    if (t.kind == 4) return monsters_ && t.ref >= 0 ? monsters_->list()[t.ref].box : b;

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
    return find(lv, centerX, centerY, box) >= 0;
}

void Collision::strikeWall(int ti) {
    Thing& t = things_[ti];
    if (!(t.flags & 0x04) || (t.flags & 0x02)) return;
    for (Burn& b : burn_) {
        if (b.count != 0) continue;
        b.count = 7;
        b.thing = ti;
        break;
    }
    t.flags |= 0x02;
}

int Collision::find(const Level& lv, int32_t centerX, int32_t centerY, const Box& box) const {
    const int cx = centerX >> 22, cy = centerY >> 22;

    auto clamp31 = [](int v) { return v < 0 ? 0 : (v > 31 ? 31 : v); };
    const int x0 = clamp31(cx - 1), y0 = clamp31(cy - 1);
    for (int y = y0; y <= cy + 1; ++y) {
        for (int x = x0; x <= cx + 1; ++x) {

            const int idx = y * 32 + x;
            if (idx < 0 || idx >= 1024) continue;
            size_t steps = 0;
            for (int ti = cells_[idx]; ti >= 0; ti = things_[ti].next) {
                if (overlap(box, thingBox(lv, things_[ti]))) return ti;

                if (guardLoops && ++steps > things_.size()) break;
            }
        }
    }
    return -1;
}

bool Collision::hitsWithPlayer(const Level& lv, int32_t centerX, int32_t centerY, const Box& box, const Box& player,
                               int32_t px, int32_t py) const {
    if (hits(lv, centerX, centerY, box)) return true;
    const int cx = centerX >> 22, cy = centerY >> 22, x = px >> 22, y = py >> 22;
    return x >= cx - 1 && x <= cx + 1 && y >= cy - 1 && y <= cy + 1 && overlap(box, player);
}

bool Collision::clearLine(int d, const Box& m, const Box& p) const {

    static const uint8_t kPick[8][8] = {
        {0, 0, 1, 0, 0, 1, 1, 1}, {0, 0, 0, 0, 1, 1, 1, 1}, {0, 1, 0, 0, 1, 1, 1, 0}, {1, 0, 1, 0, 0, 1, 0, 1},
        {1, 0, 0, 0, 1, 1, 0, 1}, {0, 0, 0, 0, 1, 1, 1, 1}, {0, 1, 0, 0, 1, 1, 1, 0}, {0, 1, 0, 1, 1, 0, 1, 0}};
    const uint8_t* k = kPick[(d > 255 ? 255 : d) >> 5];
    auto X = [](const Box& b, int hi) { return ((hi ? b.x1 : b.x0) >> 6) & 0xFF; };
    auto Y = [](const Box& b, int hi) { return ((hi ? b.y1 : b.y0) >> 6) & 0xFF; };
    return lineOpen(X(m, k[0]), Y(m, k[1]), X(p, k[2]), Y(p, k[3])) &&
           lineOpen(X(m, k[4]), Y(m, k[5]), X(p, k[6]), Y(p, k[7]));
}

bool Collision::lineOpen(int x0, int y0, int x1, int y1) const {
    const int ox = x1, oy = y1;
    int dx = std::abs(x1 - x0), dy = std::abs(y1 - y0), sx = 1, sy = 1;
    if (dx != 0 && dy != 0) {
        if (dy > dx) sx = (dy + dx - 1) / dx;
        if (dy < dx) sy = (dx + dy - 1) / dy;
    }
    while (true) {
        if (x1 == x0) sx = 0;
        if (y1 == y0) sy = 0;
        if (Level::inMap(x1, y1)) {
            size_t steps = 0;
            for (int k = cells_[y1 * 32 + x1]; k >= 0; k = things_[k].next) {
                const Thing& t = things_[k];
                if (t.kind == 2) {
                    if (x1 != std::min(x0, ox) && (t.flags & 0x40)) return false;
                    if (y1 != std::min(y0, oy) && (t.flags & 0x20)) return false;
                }
                if (guardLoops && ++steps > things_.size()) break;
            }
        }
        if (x1 == x0 && y1 == y0) return true;
        if (sy != 0 && dy % sy == 0) y1 += y1 < y0 ? 1 : (y1 > y0 ? -1 : 0);
        if (sx != 0 && dx % sx == 0) x1 += x1 < x0 ? 1 : (x1 > x0 ? -1 : 0);
        dx = std::abs(x1 - x0);
        dy = std::abs(y1 - y0);
        if (sx != sy && (x1 != x0 || y1 != y0)) sx = dx, sy = dy;
        if (dx > 0 && sx > dx) --sx;
        if (dy > 0 && sy > dy) --sy;
    }
}
