#include "morph_picture.h"

#include <algorithm>

#include "castr.h"
#include "collide.h"
#include "objects.h"
#include "sprites.h"

namespace {
constexpr int32_t kCorner = 0x200000;

int rd16(const std::vector<uint8_t>& d, size_t p) {
    return p + 1 < d.size() ? static_cast<int16_t>(d[p] | (d[p + 1] << 8)) : 0;
}
int rd8(const std::vector<uint8_t>& d, size_t p) { return p < d.size() ? d[p] : 0; }
int64_t between(int64_t a, int64_t b, int t) { return a + (((b - a) * t) >> 7); }
}

int PictureMorph::random() {
    table_[j_] = static_cast<int16_t>(static_cast<uint16_t>(table_[j_]) + static_cast<uint16_t>(table_[k_]));
    const int v = table_[j_];
    j_ = (j_ + 1) & 31;
    k_ = (k_ + 1) & 31;
    ++randomCount_;
    return v;
}

void PictureMorph::prepare() {
    pic_.assign(kFirstColumn + kColumns * kColumnBytes, 0);
    for (int i = 0; i < kColumns; ++i) {
        const int p = kFirstColumn + i * kColumnBytes;
        pic_[4 + i * 2] = static_cast<uint8_t>(p);
        pic_[5 + i * 2] = static_cast<uint8_t>(p >> 8);
    }
    cat_.setExtra(pic_);
    sprites_.markLoaded(cat_.extraNumber());
}

void PictureMorph::blend(int a, int b, int t) {
    const std::vector<uint8_t>*pa = cat_.get(a), *pb = cat_.get(b);
    if (!pa || !pb || pic_.empty()) return;
    const std::vector<uint8_t>&A = *pa, &B = *pb;

    if (t == 0) mark_.fill(0);
    auto put16 = [&](size_t p, int v) {
        pic_[p] = static_cast<uint8_t>(v);
        pic_[p + 1] = static_cast<uint8_t>(v >> 8);
    };

    put16(0, static_cast<int>(between(rd16(A, 0), rd16(B, 0), t)));

    const int na = rd16(A, 2), nb = rd16(B, 2);
    if (na <= 0 || nb <= 0) return;
    const int64_t colA = na > nb ? 65536 : static_cast<int64_t>(na) * 65536 / nb;
    const int64_t colB = na > nb ? static_cast<int64_t>(nb) * 65536 / na : 65536;
    int last = 0;
    for (int64_t xa = 0, xb = 0; xa < static_cast<int64_t>(na) * 65536; xa += colA, xb += colB) {
        const int ca = static_cast<int>(xa >> 16), cb = static_cast<int>(xb >> 16);
        const int c = static_cast<int>(between(xa, xb, t) >> 16);
        last = c;

        if (cb >= nb || c < 0 || c >= kColumns) continue;
        const size_t da = static_cast<uint16_t>(rd16(A, 4 + ca * 2)), db = static_cast<uint16_t>(rd16(B, 4 + cb * 2));
        int topA = rd8(A, da), topB = rd8(B, db);
        const int botA = rd8(A, da + 1), botB = rd8(B, db + 1);
        if (topA == botA) ++topA;
        if (topB == botB) ++topB;
        const int ha = topA - botA, hb = topB - botB;
        if (ha <= 0 || hb <= 0) continue;

        const int64_t rowA = ha > hb ? 65536 : static_cast<int64_t>(ha) * 65536 / hb;
        const int64_t rowB = ha > hb ? static_cast<int64_t>(hb) * 65536 / ha : 65536;
        const size_t out = kFirstColumn + static_cast<size_t>(c) * kColumnBytes;
        const int rows = std::max(ha, hb);
        for (int i = 0; i <= rows; ++i) {
            const int64_t Na = i * rowA, Nb = i * rowB;
            const int64_t Ha = topA * int64_t{65536} - Na, Hb = topB * int64_t{65536} - Nb;
            const int height = static_cast<int>(between(Ha, Hb, t) >> 16);
            if (i == 0) pic_[out] = static_cast<uint8_t>(height);
            if (i == rows) pic_[out + 1] = static_cast<uint8_t>(height);

            const int m = static_cast<int>(Hb >> 16) * 100 + cb;
            const bool inMark = m >= 0 && m < static_cast<int>(mark_.size());
            bool useB = inMark && mark_[m] == 1;
            if (!useB && random() % 30 + 50 < t) {
                useB = true;
                if (inMark) mark_[m] = 1;
            }
            const int v = useB ? rd8(B, db + 2 + static_cast<size_t>(Nb >> 16)) : rd8(A, da + 2 + static_cast<size_t>(Na >> 16));
            const int row = static_cast<int>(between(Na, Nb, t) >> 16);
            if (row >= 0 && row < kColumnBytes - 2) pic_[out + 2 + row] = static_cast<uint8_t>(v);
        }
    }

    put16(2, last);
    cat_.setExtra(pic_);
}

void PictureMorph::start(int a, int b, int gap, int n) {
    const int p = objects_.morphObject();
    const auto& list = objects_.list();
    const int count = static_cast<int>(list.size());
    if (p < 0 || a < 0 || a >= count || b < 0 || b >= count) return;
    if (list[a].sprite < 0 || list[b].sprite < 0 || list[p].sprite < 0 || n <= 0) return;
    SpriteFrame &fa = sprites_.at(list[a].sprite), &fp = sprites_.at(list[p].sprite);
    const int picA = fa.pic, picB = sprites_.at(list[b].sprite).pic;
    const int cx = fa.X >> 22, cy = fa.Y >> 22;
    Event* e = events_.acquire();
    if (!e) return;
    t_ = 0;
    e->kind = 8;
    e->count = 1;
    e->v09 = picA;
    e->v11 = picB;
    e->v15 = b;
    e->v0D = 0x80 / std::min(n, 0x80) + gap * 128;
    e->handler = tick;
    e->owner = this;

    fp.X = fa.X;
    fp.Y = fa.Y;
    fp.Z = fa.Z;
    fp.pic = picA;
    collision_.unlinkObject(p, 0, 0);
    collision_.unlinkObject(a, cx, cy);
    fa.X = fa.Y = kCorner;
    collision_.linkObject(p, cx, cy);
    objects_.setHitFlag(p);
    collision_.linkObject(a, 0, 0);
    for (int pic : {picA, picB}) {
        cat_.get(pic);
        sprites_.markLoaded(pic);
    }
}

void PictureMorph::tick(Event& e, void* ) {
    PictureMorph& m = *static_cast<PictureMorph*>(e.owner);
    if (--e.count > 0) return;
    const auto& list = m.objects_.list();
    const int p = m.objects_.morphObject(), target = e.v15;
    if (p < 0 || list[p].sprite < 0) return;
    SpriteFrame& fp = m.sprites_.at(list[p].sprite);
    m.blend(e.v09, e.v11, m.t_);
    fp.pic = m.cat_.extraNumber();
    m.t_ += e.v0D & 0x7F;
    e.count = e.v0D >> 7;
    if (m.t_ <= 0x80) return;

    if (target >= 0 && target < static_cast<int>(list.size()) && list[target].sprite >= 0) {
        SpriteFrame& ft = m.sprites_.at(list[target].sprite);
        m.collision_.unlinkObject(target, ft.X >> 22, ft.Y >> 22);
        ft.X = fp.X;
        ft.Y = fp.Y;
    }
    const int cx = fp.X >> 22, cy = fp.Y >> 22;
    m.collision_.unlinkObject(p, cx, cy);
    fp.X = fp.Y = kCorner;
    if (target >= 0 && target < static_cast<int>(list.size())) m.collision_.linkObject(target, cx, cy);
    m.collision_.linkObject(p, 0, 0);
    m.events_.release(&e);
}
