#include "items.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

#include <cmath>

#include "castr.h"
#include "collide.h"
#include "level.h"
#include "lib_archive.h"
#include "sprites.h"

namespace {
int32_t rd32(const uint8_t* p) {
    return static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24));
}
int16_t rd16(const uint8_t* p) { return static_cast<int16_t>(p[0] | (p[1] << 8)); }
uint16_t ru16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
constexpr size_t kTypeSize = 178;
constexpr size_t kItmSize = 42;
constexpr int kTypeMaxRecords = 67;
constexpr int kTypeSearch = 66;
constexpr int32_t kRest = 0x9F00;

struct Trig {
    int32_t c[256], s[256];
    Trig() {
        const double pi = 3.14159265358979323846;
        for (int a = 0; a < 256; ++a) {
            c[a] = static_cast<int32_t>(std::cos(a * 2.0 * pi / 256.0) * 65536.0 + 0.5);
            s[a] = static_cast<int32_t>(std::sin(a * 2.0 * pi / 256.0) * 65536.0 + 0.5);
        }
    }
};
const Trig& trig() {
    static const Trig t;
    return t;
}

int32_t fxMul(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>((static_cast<int64_t>(a) * b) >> 16));
}
}

void MoveBox::ends() {
    x0 = (X >> 16) - (w >> 1);
    x1 = x0 + w;
    y0 = (Y >> 16) - (d >> 1);
    y1 = y0 + d;
    z0 = Z >> 16;
    z1 = z0 + h;
}

bool Items::loadTypes(const std::string& path, std::string* err) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (err) *err = "Error opening file itemtype.nfo in LoadItems().";
        return false;
    }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const size_t n = data.size() / kTypeSize;
    if (n > static_cast<size_t>(kTypeMaxRecords)) {
        if (err) *err = "Exceeded maximum number of archItems in LoadItems.";
        return false;
    }
    types_.clear();
    for (size_t i = 0; i < n; ++i) {
        const uint8_t* r = data.data() + i * kTypeSize;
        ItemType t;
        t.id = ru16(r + 0x00);
        std::string name;
        for (int k = 0; k < 20 && r[0x0C + k] != 0; ++k) name += static_cast<char>(r[0x0C + k]);
        t.name = name;
        t.pic = rd32(r + 0x34);
        t.count = rd32(r + 0x38);
        t.consume = rd32(r + 0x3C);
        t.floorOff = rd32(r + 0x92);
        t.handOff = rd32(r + 0x96);
        t.use = rd32(r + 0x9A);
        t.power = rd32(r + 0x9E) & 0xFF;
        t.flags = r[0x59];
        t.throwW = rd32(r + 0x86);
        t.throwD = rd32(r + 0x8A);
        t.throwH = rd32(r + 0x8E);
        types_.push_back(t);
    }
    return true;
}

const ItemType* Items::typeOf(int item) const {
    if (item < 0 || item >= count()) return nullptr;
    const int t = items_[item].type;
    return t >= 0 && t < static_cast<int>(types_.size()) ? &types_[t] : nullptr;
}

int Items::handPic(int item) const {
    const ItemType* t = typeOf(item);
    return t ? t->pic + t->handOff : -1;
}

int Items::floorPic(int item) const {
    const ItemType* t = typeOf(item);
    return t ? t->pic + t->floorOff : -1;
}

bool Items::pickable(int item) const {
    return item >= 0 && item < count() && (items_[item].kind == 5 || items_[item].kind == 8);
}

void Items::newSprite(int item, Sprites& sprites) {

    sprites.markLoaded(floorPic(item));
    const int idx = sprites.acquire();
    SpriteFrame& f = sprites.at(idx);
    f.pic = floorPic(item);
    f.dirs = 0;
    f.owner = item;
    items_[item].sprite = idx;
}

int Items::create(int t, Sprites& sprites, bool dev) {
    if (t < 0 || t >= static_cast<int>(types_.size())) return -1;
    int idx = -1;
    for (int i = 0; i < count() && idx < 0; ++i)
        if (items_[i].devFree) idx = i;
    if (idx >= 0) {

        const int s = items_[idx].sprite;
        if (s >= 0 && sprites.at(s).owner == idx) {
            sprites.at(s).owner = -1;
            sprites.release(s);
        }
    }
    if (static_cast<int>(sprites.used().size()) >= Sprites::kMax) return -1;
    if (idx < 0) {
        if (count() >= kMax) return -1;
        items_.emplace_back();
        idx = count() - 1;
    }
    Item it;
    it.type = t;
    it.editorId = -1;
    it.charges = types_[t].count;
    it.dev = dev;
    items_[idx] = it;
    newSprite(idx, sprites);
    return idx;
}

int Items::spawn(int id, int charges, int32_t X, int32_t Y, int32_t Z, Sprites& sprites, Collision& col) {
    int t = -1;
    for (int k = 0; k < std::min<int>(kTypeSearch, static_cast<int>(types_.size())) && t < 0; ++k)
        if (types_[k].id == id) t = k;
    if (t < 0) {
        std::fprintf(stderr, "Didn't find item archetype in CreateItem. (%d)\n", id);
        std::exit(1);
    }
    const int i = create(t, sprites, false);
    if (i < 0) return -1;
    Item& it = items_[i];
    it.charges = charges;
    it.map = map_;
    it.box.X = X, it.box.Y = Y, it.box.Z = Z;
    if (it.sprite >= 0) {
        SpriteFrame& f = sprites.at(it.sprite);
        f.X = X, f.Y = Y, f.Z = Z;
    }
    col.linkItem(i, X >> 22, Y >> 22);
    return i;
}

int Items::clearHeld(int form) {
    int n = 0;
    auto wipe = [&](int& v) {
        if (v < 0) return;
        Item& it = items_[v];
        it.kind = 0;
        it.map = -1;
        it.devFree = it.dev;
        v = -1;
        ++n;
    };
    for (int& v : inv_[form]) wipe(v);
    for (int& v : hands_[form]) wipe(v);
    return n;
}

void Items::leaveMap(const Sprites& sprites) {
    for (Item& it : items_)
        if (it.map == map_ && it.kind == 5 && it.sprite >= 0) {
            const SpriteFrame& f = sprites.at(it.sprite);
            it.X = f.X;
            it.Y = f.Y;
            it.Z = f.Z;
        }
}

void Items::rebuildHeld(Catalogs& cat, Sprites& sprites) {

    auto renew = [&](int v) {
        cat.get(floorPic(v));
        newSprite(v, sprites);
    };
    for (int i = 0; i < 7; ++i) {
        for (int j = 0; j < 8; ++j) {
            const int P = inv_[i][j];
            if (P < 0 || items_[P].kind != 5) continue;

            const int n = 2 * i + j;
            const int H = n < 14 ? hands_[n / 2][n % 2] : inv_[0][n - 14];

            const bool hasPic = H < 0 ? true : items_[H].sprite >= 0;
            if (hasPic) renew(P);
        }
        for (int j = 0; j < 2; ++j) {
            const int v = hands_[i][j];
            if (v >= 0 && items_[v].kind == 5 && items_[v].sprite >= 0) renew(v);
        }
    }
    if (cursor_ >= 0 && items_[cursor_].kind == 5 && items_[cursor_].sprite >= 0) renew(cursor_);
}

void Items::enterMap(int mapNum, bool firstVisit, const std::string& levelName, const LibArchive& lib, Catalogs& cat,
                     Sprites& sprites, Collision& col, const Level& lv) {
    map_ = mapNum;
    std::vector<int> held;
    for (auto& f : inv_)
        for (int v : f) held.push_back(v);
    for (auto& f : hands_)
        for (int v : f) held.push_back(v);
    held.push_back(cursor_);

    if (firstVisit) {
        std::vector<uint8_t> data;
        if (lib.read(levelName + ".itm", data, nullptr)) {
            const size_t n = data.size() / kItmSize;
            for (size_t i = 0; i < n; ++i) {
                const uint8_t* r = data.data() + i * kItmSize;
                const int32_t typeId = rd32(r + 0x18);
                int t = -1;
                const int searchN = std::min<int>(kTypeSearch, static_cast<int>(types_.size()));
                for (int k = 0; k < searchN; ++k)
                    if (types_[k].id != 0 && types_[k].id == typeId) {
                        t = k;
                        break;
                    }
                if (t < 0) {
                    std::fprintf(stderr, "Didn't find item archetype %d in LoadCellItems.\n", typeId);
                    std::exit(1);
                }
                const int32_t num = rd32(r + 0x1C);
                for (int k = 0; k < num; ++k) {
                    if (static_cast<int>(items_.size()) >= kMax) {
                        std::fprintf(stderr, "Out of Specific Items. Please redim.\n");
                        std::exit(1);
                    }
                    Item it;
                    it.type = t;
                    it.editorId = rd16(r + 0x00);
                    it.map = mapNum;
                    it.charges = rd32(r + 0x20);

                    const int x = rd32(r + 0x0C) * 64 + rd16(r + 0x24);
                    const int y = rd32(r + 0x10) * 64 + rd16(r + 0x26);
                    it.X = x * 65536;
                    it.Y = y * 65536;
                    it.Z = lv.floorHeight(it.X, it.Y) + rd16(r + 0x28);
                    items_.push_back(it);
                }
            }
        }
    }

    for (int i = 0; i < count(); ++i) {
        Item& it = items_[i];
        if (it.map != mapNum || it.kind != 5) continue;
        bool isHeld = false;
        for (int v : held) isHeld = isHeld || v == i;
        if (isHeld) continue;
        cat.get(floorPic(i));
        sprites.markLoaded(floorPic(i));
        newSprite(i, sprites);
        SpriteFrame& f = sprites.at(it.sprite);
        f.X = it.X;
        f.Y = it.Y;
        f.Z = it.Z;
        col.linkItem(i, it.X >> 22, it.Y >> 22);
    }
}

Items::PickResult Items::pickUp(int item, int playerCellX, int playerCellY, Sprites& sprites, Collision& col) {
    PickResult r;
    Item& it = items_[item];
    if (it.sprite < 0) return r;
    const SpriteFrame& f0 = sprites.at(it.sprite);
    const int dx = (f0.X >> 22) - playerCellX, dy = (f0.Y >> 22) - playerCellY;
    r.reached = dx * dx + dy * dy < 4;
    if (!r.reached || cursor_ >= 0) return r;

    cursor_ = item;
    cursorNumber = numberOf(item);

    it.map = -1;
    SpriteFrame& f = sprites.at(it.sprite);
    if (f.X != 0 || f.Y != 0 || f.Z != 0) {
        col.unlinkItem(item, f.X >> 22, f.Y >> 22);
        f.X = f.Y = f.Z = 0;
    }

    it.kind = 5;

    var79 = 0;
    var80 = static_cast<int16_t>(it.editorId);
    cursorNumber = numberOf(item);
    r.took = true;
    return r;
}

int Items::findByEditor(int id) const {
    for (size_t i = 0; i < items_.size(); ++i)
        if (static_cast<int16_t>(items_[i].editorId) == id) return static_cast<int>(i);
    std::fprintf(stderr, "Item Editor ID %d not found in items list for this level.\n", id);
    std::exit(1);
}

void Items::drop(int item, int x, int y, Sprites& sprites, Collision& col, const Level& lv) {
    Item& it = items_[item];
    it.map = map_;
    it.kind = 5;
    it.speed = it.fall = 0;
    it.box = MoveBox{};

    if (it.sprite >= 0) {
        SpriteFrame& f = sprites.at(it.sprite);
        f.X = x * 65536;
        f.Y = y * 65536;
        f.Z = lv.floorHeight(f.X, f.Y) + kRest;
    }
    col.linkItem(item, x >> 6, y >> 6);
}

bool Items::tryMove(MoveBox& b, int dir, int32_t speed, int32_t updown, const Collision& col, const Level& lv) const {
    MoveBox m = b;
    m.X += fxMul(speed, trig().c[dir & 255]);
    m.Y += -fxMul(speed, trig().s[dir & 255]);
    m.Z += updown;
    m.ends();
    Box bb;
    bb.x0 = m.x0, bb.x1 = m.x1, bb.y0 = m.y0, bb.y1 = m.y1, bb.z0 = m.z0, bb.z1 = m.z1;
    if (col.hits(lv, m.X, m.Y, bb)) return false;
    if (lv.floorHeight(m.X, m.Y) > m.Z) return false;
    b = m;
    return true;
}

bool Items::throwItem(int item, const Thrower& p, int mx, int my, int viewW, int viewH, Sprites& sprites,
                      Collision& col, const Level& lv) {
    Item& it = items_[item];
    const ItemType* t = typeOf(item);
    it.kind = 5;
    it.map = map_;
    it.angle = (p.angle16 >> 8) & 255;
    MoveBox& b = it.box;
    b.X = p.x;
    b.Y = p.y;
    b.Z = p.eye + p.z + ((viewH >> 1) - my);
    b.w = t ? t->throwW : 0;
    b.d = t ? t->throwD : 0;
    b.h = t ? t->throwH : 0;
    b.ends();

    if (it.sprite >= 0) {
        SpriteFrame& f0 = sprites.at(it.sprite);
        f0.X = b.X;
        f0.Y = b.Y;
        f0.Z = b.Z;
    }

    const int c = viewW >> 1;
    bool ok;
    if (mx < c) ok = tryMove(b, it.angle + 0x40, (c - mx) * 0x4000, 0, col, lv);
    else if (mx > c) ok = tryMove(b, it.angle - 0x40, (mx - c) * 0x4000, 0, col, lv);
    else ok = tryMove(b, it.angle, 0, 0, col, lv);
    if (!ok) return false;
    col.linkItem(item, p.x >> 22, p.y >> 22);
    it.speed = 0x10000;
    it.fall = 0;
    if (it.sprite >= 0) {
        SpriteFrame& f = sprites.at(it.sprite);
        f.X = b.X;
        f.Y = b.Y;
        f.Z = b.Z - (t ? t->throwH : 0) * 0x10000;
    }
    return true;
}

void Items::tick(Sprites& sprites, Collision& col, const Level& lv) {
    for (int i = 0; i < count(); ++i) {
        Item& it = items_[i];
        if (it.map != map_ || it.kind != 5) continue;
        if (it.sprite < 0) continue;
        SpriteFrame& f = sprites.at(it.sprite);

        if (f.Z > lv.floorHeight(f.X, f.Y) + kRest) {
            col.unlinkItem(i, f.X >> 22, f.Y >> 22);
            it.fall += 0x27C;
        }

        if (it.speed <= 0 && it.fall == 0) continue;

        MoveBox& b = it.box;
        b.X = f.X;
        b.Y = f.Y;
        b.Z = f.Z;
        b.w = b.d = b.h = 0;
        b.ends();

        it.fall += 0x27C;
        if (it.fall > 0x27C00) it.fall = 0x27C00;

        if (!tryMove(b, it.angle, it.speed, -it.fall, col, lv)) {
            if (it.speed == 0) {
                if (tryMove(b, 0, 0, -0x9F0, col, lv)) {
                    it.fall = 0x9F0;
                } else {
                    it.fall = 0;
                    col.linkItem(i, b.X >> 22, b.Y >> 22);
                }
            } else {
                it.speed = 0;
            }
        }

        f.X = b.X;
        f.Y = b.Y;
        f.Z = b.Z;

        const int32_t fl = lv.floorHeight(f.X, f.Y);
        if (f.Z <= fl + kRest) {
            it.speed = it.fall = 0;
            f.Z = fl + kRest;
            col.linkItem(i, f.X >> 22, f.Y >> 22);
        }
    }
}
