
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "level.h"
#include "monsters.h"

namespace {
[[noreturn]] void stop(const char* fmt, int a, int b) {
    std::fprintf(stderr, fmt, a, b);
    std::fprintf(stderr, "\n");
    std::exit(1);
}

int32_t fxMul(int32_t a, int32_t b) { return static_cast<int32_t>((static_cast<int64_t>(a) * b) >> 16); }

struct Trig {
    int32_t c[256], s[256];
    Trig() {
        const double k = 3.14159265358979323846 * 2 / 256;
        for (int i = 0; i < 256; ++i) {
            c[i] = static_cast<int32_t>(std::lround(std::cos(i * k) * 65536));
            s[i] = static_cast<int32_t>(std::lround(std::sin(i * k) * 65536));
        }
    }
};
const Trig& trig() {
    static const Trig t;
    return t;
}

int dirTo(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    const uint32_t ax = static_cast<uint32_t>(std::abs(x1 - x0)), ay = static_cast<uint32_t>(std::abs(y1 - y0));
    if (ax == 0 && ay == 0) return 0;
    int a = ax < ay ? 64 - static_cast<int>(ax * 32 / ay) : static_cast<int>(ay * 32 / ax);
    if (x0 > x1) a = 128 - a;
    if (y0 < y1) a = 256 - a;
    return a;
}

int turnStep(int now, int goal) {
    if (goal > now) return goal - now < 128 ? 1 : -1;
    if (now > goal) return now - goal < 128 ? -1 : 1;
    return 0;
}

int32_t picAt(const std::array<int32_t, 15>& p, int i) { return i >= 0 && i < 15 ? p[i] : -1; }
int waitAt(const std::array<uint8_t, 15>& w, int i) { return i >= 0 && i < 15 ? w[i] : 0; }
int16_t i16(int32_t v) { return static_cast<int16_t>(v); }
}

void Monsters::tick(const MonsterTarget& p, Collision& col, const Level& lv, GameRandom& rng) {

    for (size_t k = 1; k < trail_.size(); ++k)
        if (trail_[k] > 0) --trail_[k];
    if (hidden_ || !sprites_) return;
    const Ctx c{p, col, lv, rng};
    constexpr int32_t kNear = 0x1800000;
    for (int i = 0; i < kMax; ++i) {
        Monster& m = list_[i];
        if (p.dead && p.dead()) break;
        if (m.sprite < 0 || m.type == 0xFF) continue;
        const SpriteFrame& f = sprites_->at(m.sprite);
        if (std::abs(f.X - p.x) > kNear || std::abs(f.Y - p.y) > kNear) continue;
        if (m.ai != 2) {
            const MonsterType& t = types_[m.type];
            if (regen1_[i] != 0) --regen1_[i];
            if (regen2_[i] != 0) --regen2_[i];
            if (regen1_[i] == 0 && t.v15 != 0 && m.v106 < t.v11) {
                m.v106 += t.v15;
                regen1_[i] = static_cast<uint16_t>(t.v21);
            }
            if (regen2_[i] == 0 && m.maxHealth - t.v1D > m.health) {
                m.health += t.v1D;
                regen2_[i] = static_cast<uint16_t>(t.v21);
            }
        }
        think(m, c);
        act(i, c);
        animate(i, c);
    }
}

int32_t Monsters::distance(const Monster& m, const Ctx& c) const {
    const SpriteFrame& f = sprites_->at(m.sprite);
    return std::max({std::abs((f.X >> 16) - (c.p.x >> 16)), std::abs((f.Y >> 16) - (c.p.y >> 16)),
                     std::abs((f.Z >> 16) - c.p.box.z0)});
}

bool Monsters::sees(const Monster& m, const Ctx& c) const {
    return c.col.clearLine(dirTo(c.p.x, c.p.y, m.X, m.Y), m.box, c.p.box);
}

void Monsters::setMode(Monster& m, int mode) {
    if (m.mode == mode) return;
    m.frame = 0;
    m.mode = static_cast<uint8_t>(mode);
}

void Monsters::think(Monster& m, const Ctx& c) {
    const MonsterType& t = types_[m.type];
    SpriteFrame& f = sprites_->at(m.sprite);
    const int32_t d = distance(m, c);

    int r = 0;
    {
        const int a = 255 - c.p.angle16 / 256;
        const int b = 256 - dirTo(c.p.x, c.p.y, f.X, f.Y);
        if (a > b) r = 255 - (a - b);
        else r = b - a < 128 ? b - a : 255 - (b - a);
    }
    const bool facing = r > 0xDC || r < 0x2D;
    const bool scared = c.p.scared;
    const int32_t cells = d >> 6, R = t.v79;

    auto strike = [&]() {
        if (d > R || !sees(m, c)) return false;
        m.v12F = 0;
        setMode(m, 2);
        return true;
    };
    switch (m.ai) {
        case 1:
            if (cells <= m.vB6 && !scared) {
                setMode(m, 1);
            } else {
                m.dir = f.angle = dirTo(m.X, m.Y, c.p.x, c.p.y);
                setMode(m, 3);
            }
            break;
        case 2:
        case 14: break;
        case 3:
            if (scared) setMode(m, 6);
            else if (!strike()) setMode(m, facing ? 3 : 9);
            break;
        case 4:
        case 8:
            if (cells <= m.v0E && m.v0D != 0 && !scared) {
                m.ai = 12;
                setMode(m, 5);
            } else {
                setMode(m, m.ai == 4 ? 6 : 8);
            }
            break;
        case 5: {
            if (scared) {
                setMode(m, 6);
                break;
            }
            bool found = false;
            if (m.v12F != 0 && d <= R) {
                if (t.mode11.waits[0] != 0 && m.v106 > 0) {
                    m.ai = 10;
                    setMode(m, 5);
                    found = true;
                } else {
                    for (const MonsterType::Attack& a : t.attacks) {
                        if (a.waits[0] == 0) continue;
                        m.ai = 12;
                        setMode(m, 5);
                        found = true;
                    }
                }
            }
            if (!found) setMode(m, 4);
            break;
        }
        case 6:
            if (scared) setMode(m, 6);
            else if (!strike()) setMode(m, facing ? 4 : 5);
            break;
        case 7: setMode(m, d <= R && m.v0D != 0 && sees(m, c) ? 2 : 3); break;
        case 9:
            if (scared) setMode(m, 6);
            else if (cells > m.vB6) setMode(m, 5);
            else if (d < m.vB6) setMode(m, 4);
            else setMode(m, 3);
            if (t.mode11.waits[0] != 0 && m.v106 > 5 && m.v0D != 0) {
                setMode(m, 11);
                m.ai = 10;
                m.v0D = 0;
            }
            break;
        case 10:
            if (scared) {
                setMode(m, 6);
            } else if (cells > m.v0E || cells > m.vB6) {
                setMode(m, 5);
            } else if (m.v106 > 4) {
                m.v12F = 0;
                setMode(m, sees(m, c) ? 11 : 5);
            } else if (m.v0D != 0 && t.attacks[0].waits[0] != 0) {
                setMode(m, d > R ? 5 : 2);
            } else {
                m.ai = 5;
                if (m.vB6 != 0) m.ai = 9, m.v0D = 1;
                setMode(m, 4);
            }
            break;
        case 11:
            if (scared) setMode(m, 6);
            else if (cells > m.v0E) setMode(m, 3);
            else if (cells > m.vB6) setMode(m, 5);
            else if (cells < m.vB6) setMode(m, 4);
            else if (m.v106 > 4 && sees(m, c)) m.v12F = 0, setMode(m, 11);
            else if (m.v0D != 0) setMode(m, 5);
            else m.ai = 9, setMode(m, 5);
            break;
        case 12:
            if (scared) setMode(m, 6);
            else if (cells > m.v0E) setMode(m, 3);
            else if (!strike()) setMode(m, 5);
            break;
        case 13:
            if (scared) setMode(m, 6);
            else if (m.v0D == 0 || !strike()) setMode(m, facing ? 3 : 5);
            break;
        default:
            stop("Unknown Monster AI Type (%d) for Monster ID #%d.", m.ai, static_cast<int>(&m - list_.data()));
    }
}

void Monsters::act(int i, const Ctx& c) {
    Monster& m = list_[i];
    const MonsterType& t = types_[m.type];
    if (m.v12F > 0 && m.mode == 5) {
        --m.v12F;
        wander(i, c);
    } else {
        switch (m.mode) {

            case 1: step(m, 0, 0, 0x4F800, c); break;
            case 4: flee(i, c); break;
            case 5: chase(i, c); break;
            case 6: wander(i, c); break;
            case 8: patrol(i, c); break;
            case 9: circle(i, c); break;
            default: break;
        }
    }

    if ((t.moveFlags != 4 && t.moveFlags != 8) || m.v0D == 0 || m.ai == 7) return;
    if (m.vD4 != 0) {
        --m.vD4;
    } else {
        m.vD8 = m.vD8 >= 14 ? 0 : m.vD8 + 1;
        m.vD4 = waitAt(t.bob.waits, m.vD8);
        step(m, 0, 0, picAt(t.bob.pics, m.vD8) * 0x9F00, c);
    }
    if (m.mode != 4 && m.mode != 5) return;
    const int32_t floor = c.lv.floorHeight(m.X, m.Y);
    const int32_t room = c.lv.ceilingHeight(m.X, m.Y) - t.h * 65536;
    const bool above = m.Z > c.p.z, below = m.Z < c.p.z;
    if (m.mode == 5) {
        if (above && floor < m.Z) step(m, 0, 0, -m.speed, c);
        else if (below && room > m.Z) step(m, 0, 0, m.speed, c);
    } else {
        if (below && floor < m.Z) step(m, 0, 0, -m.speed, c);
        else if (above && room > m.Z) step(m, 0, 0, m.speed, c);
    }
}

bool Monsters::step(Monster& m, int dir, int32_t speed, int32_t up, const Ctx& c) {
    const int32_t dx = fxMul(speed, trig().c[dir & 255]), dy = -fxMul(speed, trig().s[dir & 255]);
    const int32_t Z = m.Z + up;
    int32_t X = m.X + dx, Y = m.Y + dy;
    const int cx = X >> 22, cy = Y >> 22;
    if (cx < 0 || cx > 32 || cy < 0 || cy > 32 || (Z >> 16) < 0 || (Z >> 16) > 255) return false;
    Box b = makeBox(X, Y, Z, m.w, m.d, m.h);
    auto hit = [&]() { return c.col.hitsWithPlayer(c.lv, X, Y, b, c.p.box, c.p.x, c.p.y); };
    if (hit()) {
        X = m.X + 6 * dx + dy, Y = m.Y;
        b = makeBox(X, Y, Z, m.w, m.d, m.h);
        if (hit()) {
            X = m.X, Y = m.Y + 6 * dy + dx;
            b = makeBox(X, Y, Z, m.w, m.d, m.h);
            if (hit()) return false;
        }
    }
    if (types_[m.type].moveFlags == 1) {
        const int k = c.lv.floorType(b.x0 >> 6, b.y0 >> 6);
        if (k != 1 && k != 2) return false;
        if (c.lv.floorType(b.x1 >> 6, b.y0 >> 6) != k || c.lv.floorType(b.x0 >> 6, b.y1 >> 6) != k ||
            c.lv.floorType(b.x1 >> 6, b.y1 >> 6) != k)
            return false;
    }
    SpriteFrame& f = sprites_->at(m.sprite);
    m.X = f.X = X;
    m.Y = f.Y = Y;
    m.Z = f.Z = Z;
    m.box = b;
    return true;
}

void Monsters::turnA(Monster& m, const Ctx& c) {
    int32_t& f = sprites_->at(m.sprite).angle;
    const int32_t t = m.dir;
    if (t < f || t > f + 0x80) {
        if (--f < 0) f = 0xFF;
    } else if (t > f) {
        if (++f == 0x100) f = 0;
    }
    if (f == t) step(m, m.dir, m.speed, 0, c);
}

void Monsters::chase(int i, const Ctx& c) {
    Monster& m = list_[i];
    SpriteFrame& f = sprites_->at(m.sprite);
    fleeDir_[4] = static_cast<uint8_t>(m.dir);
    int dir = fleeDir_[4];
    const int cx = f.X >> 22, cy = f.Y >> 22;
    const int xa = m.box.x0 >> 6, xb = m.box.x1 >> 6, ya = m.box.y0 >> 6, yb = m.box.y1 >> 6;
    const struct {
        int x, y, dir;
    } look[8] = {{xa + 1, cy, 0},        {xa + 1, yb - 1, 0x20}, {cx, yb - 1, 0x40}, {xb - 1, yb - 1, 0x60},
                 {xb - 1, cy, 0x80},     {xb - 1, ya + 1, 0xA0}, {cx, ya + 1, 0xC0}, {xa + 1, ya + 1, 0xE0}};
    int best = 0;
    for (const auto& k : look)
        if (trail(k.x, k.y) > best) best = trail(k.x, k.y), dir = k.dir;
    if (best == 0) {
        const int px = c.p.x >> 22, py = c.p.y >> 22;
        auto solid = [&](int x, int y) {
            const int k = y * 32 + x;
            return k >= 0 && k < 1024 && c.lv.A[k] == 1;
        };
        uint32_t least = 0xFFFFFFFFu;
        auto tryDir = [&](int x, int y, bool open, int to) {
            const uint32_t n = static_cast<uint32_t>(std::abs(x - px) + std::abs(y - py));
            if (open && n < least) least = n, dir = to;
        };
        tryDir(xa + 1, cy, !solid(xa + 1, ya) && !solid(xa + 1, yb), 0);
        tryDir(xb - 1, cy, !solid(xb - 1, ya) && !solid(xb - 1, yb), 0x80);
        tryDir(cx, ya + 1, !solid(xa, ya + 1) && !solid(xb, ya + 1), 0xC0);
        tryDir(cx, yb - 1, !solid(xa, yb - 1) && !solid(xb, yb - 1), 0x40);
    }
    f.angle = (f.angle + turnStep(f.angle, dir)) & 0xFF;
    m.dir = f.angle;
    c.col.unlinkMonster(i, cx, cy);
    if (!step(m, f.angle, m.speed, 0, c)) m.v12F = 10;
    c.col.linkMonster(i, f.X >> 22, f.Y >> 22);
}

void Monsters::flee(int i, const Ctx& c) {
    Monster& m = list_[i];
    SpriteFrame& f = sprites_->at(m.sprite);
    fleeDir_[4] = static_cast<uint8_t>(m.dir);
    const int ex = f.X >> 16, ey = f.Y >> 16, px = c.p.x >> 16, py = c.p.y >> 16;
    int far = 0;
    for (int k = 0; k < 9; ++k) {
        const int dx = ex + k % 3 - 1 - px, dy = ey + k / 3 - 1 - py;
        if (dy * dy + dx * dx > far) far = dy * dy + dx * dx, fleeGoal_ = fleeDir_[k];
    }
    f.angle = (f.angle + turnStep(f.angle, fleeGoal_)) & 0xFF;
    m.dir = f.angle;
    if (std::abs(f.angle - fleeGoal_) >= 32) return;
    c.col.unlinkMonster(i, f.X >> 22, f.Y >> 22);
    if (!step(m, f.angle, m.speed, 0, c)) m.v12F = 1;
    c.col.linkMonster(i, f.X >> 22, f.Y >> 22);
}

void Monsters::circle(int i, const Ctx& c) {
    Monster& m = list_[i];
    SpriteFrame& f = sprites_->at(m.sprite);
    c.col.unlinkMonster(i, f.X >> 22, f.Y >> 22);
    const int a = 255 - c.p.angle16 / 256;
    const int32_t R = types_[m.type].v79;
    const int32_t gx = c.p.x + (a <= 0x7F ? -R : R), gy = c.p.y + (a <= 0x3F || a >= 0xC0 ? R : -R);
    m.dir = dirTo(f.X, f.Y, gx, gy);
    turnA(m, c);
    c.col.linkMonster(i, f.X >> 22, f.Y >> 22);
}

void Monsters::patrol(int i, const Ctx& c) {
    Monster& m = list_[i];
    SpriteFrame& f = sprites_->at(m.sprite);
    c.col.unlinkMonster(i, f.X >> 22, f.Y >> 22);

    auto wx = [&](int n) { return n >= 0 && n < 20 ? m.wayX[n] : (n == 20 ? m.way : -1); };
    auto wy = [&](int n) { return n >= 0 && n < 20 ? m.wayY[n] : (n == 20 ? m.vB6 : 0); };
    const int ex = f.X >> 16, ey = f.Y >> 16;
    const int far = std::abs(i16(ex - wx(m.way))) + std::abs(i16(ey - wy(m.way)));
    if (far < 5) m.way = m.way == 20 || wx(m.way + 1) == -1 ? 0 : m.way + 1;
    m.dir = dirTo(ex, ey, wx(m.way), wy(m.way));
    turnA(m, c);
    c.col.linkMonster(i, f.X >> 22, f.Y >> 22);
}

void Monsters::wander(int i, const Ctx& c) {
    Monster& m = list_[i];
    SpriteFrame& f = sprites_->at(m.sprite);
    c.col.unlinkMonster(i, f.X >> 22, f.Y >> 22);
    turnA(m, c);
    c.col.linkMonster(i, f.X >> 22, f.Y >> 22);
    if ((c.rng.next() & 0x3E8) < 2) m.dir = c.rng.next() & 0xFF;
}

void Monsters::show(Monster& m, int pic, int n) {
    SpriteFrame& f = sprites_->at(m.sprite);
    f.pic = pic;
    if (types_[m.type].dirs <= 1 || m.ai == 2 || m.mode == 2 || m.mode == 11 || m.mode == 1 || m.mode == 3) f.dirs = 0;
    else if (n >= 0 && n <= 7) f.dirs = static_cast<uint8_t>(0x80 + n);
}

void Monsters::animate(int i, const Ctx& c) {
    Monster& m = list_[i];
    const MonsterType& t = types_[m.type];
    if (m.wait != 0) {
        --m.wait;
        return;
    }

    auto advance = [&](const std::array<int32_t, 15>& pics) {
        if (picAt(pics, m.frame + 1) == -1) return false;
        ++m.frame;
        return true;
    };

    auto put = [&](const std::array<int32_t, 15>& pics, const std::array<uint8_t, 15>& waits, int n) {
        show(m, t.basePic + picAt(pics, m.frame), n);
        m.wait = waitAt(waits, m.frame) * m.waitMul;
    };
    switch (m.mode) {
        case 1:
            if (!advance(t.mode1.pics)) {

                m.ai = 12;
                m.frame = 0;
                m.mode = 5;
                m.wait = t.mode1.waits[0] * m.waitMul;
                break;
            }
            put(t.mode1.pics, t.mode1.waits, 1);
            break;
        case 2: {
            const int k = std::min<int>(m.attack, 5);
            if (!advance(t.attacks[k].pics)) {

                if (c.p.strike) c.p.strike(t.attacks[k], m.dir);
                if (++m.attack >= t.attackCount) m.attack = 0;
                m.frame = 0;
            }
            const MonsterType::Attack& a = t.attacks[std::min<int>(m.attack, 5)];
            put(a.pics, a.waits, 0);
            break;
        }
        case 3:
            if (t.mode3.waits[0] == 0) {
                m.frame = 0;
                m.wait = 1;
                show(m, t.basePic, 1);
                break;
            }
            if (!advance(t.mode3.pics)) m.frame = 0;
            put(t.mode3.pics, t.mode3.waits, 1);
            break;
        case 4:
        case 5:
        case 6:
        case 8:
        case 9:
            if (!advance(t.walk.pics)) m.frame = 0;
            put(t.walk.pics, t.walk.waits, m.dir / 32);
            break;
        case 7:
            if (!advance(t.dying.pics)) {
                removeDead(i, waitAt(t.dying.waits, m.frame + 1) != 0, c);
                break;
            }
            put(t.dying.pics, t.dying.waits, 0);
            break;
        case 11:
            if (!advance(t.mode11.pics)) {
                if (!step(m, m.dir, 0x800, 0, c)) cast(m, c);
                m.frame = 0;
            }
            put(t.mode11.pics, t.mode11.waits, 0);
            break;
        case 12: break;
        default: stop("Unknown Mode (%d) for Monster #%d in AnimateMons", m.mode, i);
    }
}

void Monsters::cast(Monster& m, const Ctx& c) {

    if (m.v106 < 5) return;
    m.v106 -= 5;
    int32_t& f = sprites_->at(m.sprite).angle;
    const int dir = (dirTo(c.p.x, c.p.y, m.X, m.Y) + 128) & 255;
    f += turnStep(f, dir);
    m.dir = f;
}

void Monsters::removeDead(int i, bool hidePic, const Ctx& c) {
    Monster& m = list_[i];
    SpriteFrame& f = sprites_->at(m.sprite);
    m.box = Box{};
    m.w = m.d = m.h = 0;
    c.col.unlinkMonster(i, f.X >> 22, f.Y >> 22);
    m.type = 0xFF;
    if (hidePic) f.X = f.Y = 0;
}

bool Monsters::hurt(int i, int kinds, int power) {
    Monster& m = list_[i];
    if (m.type == 0xFF || m.ai == 1 || m.ai == 2) return false;
    const MonsterType& t = types_[m.type];

    int guard = 0, n = 0;
    for (int k = 0; k < 10; ++k) n += (kinds >> k) & 1;
    if (n == 0) guard = t.v2F;
    else
        for (int k = 0; k < 10; ++k)
            if ((kinds >> k) & 1) guard += t.guard[k] / n;

    std::string name = t.name;
    for (char& c : name)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    if (name == "HANGING CREATURE" && (m.mode != 2 || m.frame == 0)) return false;
    bool dead = false;
    if (guard < power) {
        m.health -= power - guard;
        if (m.maxHealth != 0) m.v10A = static_cast<uint8_t>(m.health * 100 / m.maxHealth);
        if (m.health < 1) dead = true;
        else if (m.v10A <= m.v10B) m.ai = 5;
    }
    m.v0D = 1;

    return dead;
}

void Monsters::kill(int i) {
    Monster& m = list_[i];
    const MonsterType& t = types_[m.type];
    m.ai = 2;
    m.waitMul = 1;
    setMode(m, 7);
    show(m, t.basePic + picAt(t.dying.pics, m.frame), 0);
    m.wait = waitAt(t.dying.waits, m.frame) * m.waitMul;
}

void Monsters::saveExtra(ChunkFile::Writer& w) const {
    for (const auto* a : {&regen1_, &regen2_})
        for (uint16_t v : *a) w.u16(v);
    for (uint16_t v : trail_) w.u16(v);
}

void Monsters::restoreExtra(ChunkFile::Reader& r) {
    for (auto* a : {&regen1_, &regen2_})
        for (uint16_t& v : *a) v = r.u16();
    for (uint16_t& v : trail_) v = r.u16();
}
