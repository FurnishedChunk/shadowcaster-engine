#include "monsters.h"

#include <cstdio>
#include <cstdlib>
#include <type_traits>
#include <vector>

#include "castr.h"
#include "level.h"
#include "lib_archive.h"

namespace {
int32_t rd32(const uint8_t* p) {
    return static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24));
}
int16_t rd16(const uint8_t* p) { return static_cast<int16_t>(p[0] | (p[1] << 8)); }

[[noreturn]] void stop(const std::string& text) {
    std::fprintf(stderr, "%s\n", text.c_str());
    std::exit(1);
}

constexpr size_t kArcSize = 0x443, kCrtSize = 0xCA;

template <class M, class F>
void eachValue(M& m, F&& f) {
    f(m.used), f(m.v0B), f(m.ai), f(m.v0D), f(m.v0E);
    for (int n = 0; n < 20; ++n) f(m.wayX[n]), f(m.wayY[n]);
    f(m.way), f(m.vB6), f(m.type), f(m.mode), f(m.attack), f(m.frame), f(m.dir), f(m.speed), f(m.waitMul), f(m.wait);
    f(m.vD0), f(m.vD4), f(m.vD8), f(m.health), f(m.maxHealth), f(m.exp);
    f(m.box.x0), f(m.box.x1), f(m.box.y0), f(m.box.y1), f(m.box.z0), f(m.box.z1), f(m.w), f(m.d), f(m.h);
    f(m.X), f(m.Y), f(m.Z), f(m.v106), f(m.v10A), f(m.v10B), f(m.v10C), f(m.group), f(m.v10E);
    for (auto& d : m.drops) f(d.kind), f(d.count);
    f(m.v12F);
}
}

void Monsters::load(const LibArchive& lib, Catalogs& cat, const std::string& levelName, const Level& lv,
                    Sprites& sprites) {
    sprites_ = &sprites;
    list_.fill(Monster{});
    regen1_.fill(0);
    trail_.fill(0);
    loadTypes(lib, cat, levelName);
    loadMonsters(lib, levelName, lv);
}

void Monsters::loadTypes(const LibArchive& lib, Catalogs& cat, const std::string& levelName) {
    typeCount_ = 0;
    std::vector<uint8_t> data;
    if (!lib.read(levelName + ".arc", data, nullptr)) return;
    const int n = static_cast<int>(data.size() / kArcSize);
    if (n > kMaxTypes) stop("Exceeded NUM_ARCHMON in LoadArchetypes.");
    typeCount_ = n;
    auto want = [&](int pic) {
        cat.get(pic);
        sprites_->markLoaded(pic);
    };
    for (int i = 0; i < n; ++i) {
        const uint8_t* r = data.data() + i * kArcSize;
        MonsterType& t = types_[i];
        t.id = rd32(r);
        t.dirs = r[0x60];
        t.w = r[0x65];
        t.d = r[0x61];
        t.h = r[0x69];
        t.moveFlags = r[0x54];
        t.speed = static_cast<int32_t>(0x800u << (rd32(r + 0x38) & 31));
        t.v15 = rd32(r + 0x40);
        t.basePic = rd32(r + 0x44);
        t.name.clear();
        for (const uint8_t* p = r + 0x10; p < r + 0x38 && *p; ++p) t.name += static_cast<char>(*p);
        if (t.basePic == -1) stop("Uninitialized base lump for " + t.name + ".");
        t.v1D = rd32(r + 0x4C);
        t.v21 = rd32(r + 0x50);
        for (int k = 0; k < 10; ++k) t.guard[k] = r[0x56 + k];
        t.v2F = r[0x55];
        t.v79 = rd32(r + 0x48);
        const struct {
            MonsterType::Frames* to;
            int pics, waits;
        } kTables[] = {{&t.mode1, 0x6D, 0x1D5},  {&t.mode3, 0xA9, 0x1E4}, {&t.mode11, 0xE5, 0x1F3},
                       {&t.dying, 0x121, 0x202}, {&t.walk, 0x15D, 0x211}, {&t.bob, 0x199, 0x220}};
        for (const auto& k : kTables)
            for (int j = 0; j < 15; ++j) {
                k.to->pics[j] = rd32(r + k.pics + j * 4);
                k.to->waits[j] = r[k.waits + j];
            }
        want(t.basePic);

        t.attackCount = 0;
        for (int g = 0; g < 6; ++g) {
            const uint8_t* G = r + 0x22F + g * 0x56;
            const uint32_t sum = static_cast<uint32_t>(static_cast<int32_t>(rd16(G))) +
                                 static_cast<uint32_t>(rd32(G + 2)) + static_cast<uint32_t>(rd32(G + 6));
            if (static_cast<int32_t>(sum) <= 0) continue;
            MonsterType::Attack& a = t.attacks[t.attackCount++];
            a.v0 = G[0];
            a.v2 = rd32(G + 2);
            a.v6 = rd32(G + 6);
            a.vA = G[0x55];
            for (int j = 0; j < 15; ++j) {
                a.pics[j] = rd32(G + 0x0A + j * 4);
                a.waits[j] = G[0x46 + j];
                if (a.pics[j] >= 0) want(t.basePic + a.pics[j]);
            }
        }

        for (int j = 0; j < 15; ++j) {
            if (t.walk.pics[j] >= 0)
                for (int k = 0; k < (t.dirs == 8 ? 8 : 1); ++k) want(t.basePic + t.walk.pics[j] + k);
            for (const MonsterType::Frames* f : {&t.mode1, &t.dying, &t.mode3, &t.mode11})
                if (f->pics[j] > 0) want(t.basePic + f->pics[j]);
        }
    }
}

void Monsters::loadMonsters(const LibArchive& lib, const std::string& levelName, const Level& lv) {
    std::vector<uint8_t> data;
    if (!lib.read(levelName + ".crt", data, nullptr)) return;
    const int n = static_cast<int>(data.size() / kCrtSize);
    for (int i = 0; i < n; ++i) {
        if (i >= kMax) stop("Out of monsters, rediminsion MAX_MONSTERS");
        const uint8_t* r = data.data() + i * kCrtSize;
        Monster& m = list_[i];
        m.used = true;
        m.sprite = sprites_->acquire();
        SpriteFrame& f = sprites_->at(m.sprite);
        m.v0B = r[0x00];
        int k = 0;
        while (k < typeCount_ && types_[k].id != rd32(r + 0x0C)) ++k;
        if (k >= typeCount_) stop("Monster of unknown type in LoadMonsters.");
        m.type = static_cast<uint8_t>(k);
        MonsterType& t = types_[k];
        m.health = m.maxHealth = rd32(r + 0x10);
        m.v106 = t.v11 = rd32(r + 0x14);
        m.exp = rd32(r + 0x1C);
        for (int j = 0; j < 8; ++j) {
            m.drops[j].kind = static_cast<uint16_t>(rd16(r + 0x20 + j * 4));
            m.drops[j].count = static_cast<uint16_t>(rd16(r + 0x22 + j * 4));
        }
        m.ai = r[0x40];
        m.v0D = r[0x44];
        m.v0E = rd32(r + 0x45);
        m.vB6 = rd32(r + 0x49);
        m.w = t.w;
        m.d = t.d;
        m.h = t.h;
        for (int p = 0; p < 20; ++p) {
            const uint8_t* q = r + 0x4D + p * 5;
            const int x = rd16(q), y = rd16(q + 2);
            if (x == -1) {
                m.wayX[p] = -1;
                m.wayY[p] = 0;
                continue;
            }
            m.wayX[p] = x * 64 + 32;
            m.wayY[p] = y * 64 + 32;
            if (q[4] == 0) continue;

            if (lv.a(x, y) == 1)
                stop("Possible monster (#" + std::to_string(i) + ") outside map at (" + std::to_string(x) + ", " +
                     std::to_string(y) + ")!");
            m.way = p;
            m.X = f.X = (x * 64 + 32) * 65536;
            m.Y = f.Y = (y * 64 + 32) * 65536;
            if (t.moveFlags & 0x08) {
                const int top = lv.d(x, y), low = lv.b(x, y);
                m.Z = (top - t.h - (top - low) / 3 + low / 4) * 65536;
            } else if (t.moveFlags & 0x10) {
                m.Z = lv.ceilingHeight(m.X, m.Y) - t.h * 65536;
            } else {
                m.Z = lv.floorHeight(m.X, m.Y);
            }
            f.Z = m.Z;
            m.dir = f.angle = r[0xB3];
            m.box = makeBox(m.X, m.Y, m.Z, m.w, m.d, m.h);
        }
        m.speed = t.speed;
        m.waitMul = 1;
        m.v10A = 100;
        m.v10B = r[0xB1];
        m.v10C = r[0xB2];
        m.v10E = r[0xB4];
        m.group = r[0xB5];
        f.pic = t.basePic + t.walk.pics[0];
    }
}

void Monsters::save(ChunkFile::Writer& w) const {
    w.u16(kMax);
    for (const Monster& m : list_) eachValue(m, [&](const auto& v) { w.i32(static_cast<int32_t>(v)); });
}

void Monsters::restore(ChunkFile::Reader& r) {
    if (!sprites_) return;
    const int n = r.u16();
    std::array<Monster, kMax> in{};
    for (int i = 0; i < n && i < kMax; ++i)
        eachValue(in[i], [&](auto& v) { v = static_cast<std::decay_t<decltype(v)>>(r.i32()); });
    if (!r.ok) return;
    for (const Monster& m : in)
        if (alive(m) && m.type >= typeCount_) return;
    for (int i = 0; i < kMax; ++i) {
        const int sprite = list_[i].sprite;
        list_[i] = in[i];
        Monster& m = list_[i];
        if (!alive(m)) {
            if (sprite >= 0) sprites_->release(sprite);
            m.sprite = -1;
            continue;
        }
        m.sprite = sprite >= 0 ? sprite : sprites_->acquire();
        SpriteFrame& f = sprites_->at(m.sprite);
        f = SpriteFrame{};
        f.X = m.X;
        f.Y = m.Y;
        f.Z = m.Z;
        f.pic = types_[m.type].basePic & 0xFFFF;
        f.angle = m.dir;
    }
}

void Monsters::hideFrame(int i) {
    Monster& m = list_[i];
    if (m.sprite < 0) return;
    kept_[i] = sprites_->at(m.sprite);
    sprites_->release(m.sprite);
    m.sprite = -1;
}

void Monsters::applyHidden() {
    if (!hidden_ || !sprites_) return;
    kept_.fill(SpriteFrame{});
    for (int i = 0; i < kMax; ++i) hideFrame(i);
}

bool Monsters::setHidden(bool on, Collision& col, const Box& player) {
    if (on == hidden_ || !sprites_) return true;
    if (!on)
        for (const Monster& m : list_)
            if (alive(m) && overlap(m.box, player)) return false;
    hidden_ = on;
    for (int i = 0; i < kMax; ++i) {
        Monster& m = list_[i];
        if (!alive(m)) continue;
        if (on) {
            hideFrame(i);
            col.unlinkMonster(i, m.X >> 22, m.Y >> 22);
        } else {
            m.sprite = sprites_->acquire();
            sprites_->at(m.sprite) = kept_[i];
            col.linkMonster(i, m.X >> 22, m.Y >> 22);
        }
    }
    return true;
}
