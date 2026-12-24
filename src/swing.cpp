#include "swing.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "castr.h"
#include "collide.h"
#include "game_random.h"
#include "level.h"

namespace {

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

int32_t fxMul(int32_t a, int32_t b) { return static_cast<int32_t>((static_cast<int64_t>(a) * b) >> 16); }
int rd16(const uint8_t* p) { return static_cast<int16_t>(p[0] | (p[1] << 8)); }
}

void Swing::init(Catalogs& cat) {
    cat_ = &cat;
    static const char* const kName[7] = {nullptr, "pnchcat", "punchpix", "floaterpunch", "swimpunch", "pnchdrag", "punchg1"};
    for (int f = 1; f < 7; ++f) first_[f] = cat.find(kName[f]);
    topChop_ = cat.find("topchop");
    backChop_ = cat.find("backchop");
    openHand_ = cat.find("openhand");
    spark_ = cat.find("powhit");
}

Swing::Pic Swing::pic(int num) const {
    Pic p;
    const std::vector<uint8_t>* d = num >= 0 && cat_ ? cat_->get(num) : nullptr;
    if (!d || d->size() < 8) return p;
    const int w = rd16(d->data()), h = rd16(d->data() + 2);
    if (w <= 0 || h <= 0 || d->size() < 8 + static_cast<size_t>(w) * h) return p;
    p.w = w, p.h = h, p.px = d->data() + 8;
    return p;
}

void Swing::start(int kind, bool left, int mouseX) {
    if (kind_ != 0) return;
    wait_ = 1;
    stage_ = 0;
    mouseX_ = mouseX;
    kind_ = kind;
    left_ = left;

    fresh_ = true;
}

void Swing::reset() {
    kind_ = 0;
    pic_ = -1;
}

void Swing::finish() {
    pic_ = -1;
    kind_ = stage_ = wait_ = 0;
}

void Swing::tick(const World& w) {
    if (kind_ == 0) return;
    if (--wait_ > 0) return;
    if (kind_ == 1) fists(w);
    else finish();
}

void Swing::place(int num, int sx, int w, int h) {
    const Pic p = pic(num);
    pic_ = num;
    sx_ = sx;
    w_ = w ? w : p.w;
    h_ = h ? h : p.h;
    handX_ = left_ ? 8 : 215 - w_;
    handY_ = 155 - h_;
}

void Swing::fists(const World& w) {
    if (w.form == 0) human(w);
    else beast(w);
    flip_ = !left_;
}

void Swing::human(const World& w) {
    const int power = w.rng->next() % 3 + 2 + w.extra;
    if (fresh_) {
        struck_ = false;
        fresh_ = false;
        w.rng->next();
        std::fill(std::begin(order_), std::end(order_), -1);
        auto set = [&](std::initializer_list<int> pics) { std::copy(pics.begin(), pics.end(), order_); };
        if (w.mouseY < w.top + (w.bottom - w.top) / 2) set({topChop_, topChop_ + 2, topChop_ + 1, topChop_});
        else if (left_) set({backChop_, backChop_ + 1, backChop_});
        else set({openHand_, openHand_ + 2, openHand_ + 1, openHand_});
    }
    if (stage_ > 4 || order_[stage_] < 0) {
        finish();
        fresh_ = true;
        return;
    }
    place(order_[stage_]);
    seek(w, stage_ * 8, power);
    wait_ = 8;
    ++stage_;
}

void Swing::beast(const World& w) {
    const int p = first_[w.form];
    int s = stage_;
    if (s == 0) struck_ = false;
    int power = 0, gap = 3, reach = 0;
    switch (w.form) {
        case 1:
            power = w.rng->next() % 7 + 2;
            if (s > 6) return finish();
            place(p + s);
            reach = s * 8;
            break;
        case 2:
            power = w.rng->next() % 2 + 1;
            if (s > 9) {
                finish();
                seek(w, 0, power + w.extra);
                return;
            }
            place(p + (s < 5 ? s : 9 - s));

            reach = s <= 5 ? s * 4 : (5 - s) * 4;
            break;
        case 3:
            power = w.rng->next() % 2;
            if (s > 5) return finish();
            place(p + (s < 3 ? s : 5 - s));
            reach = s < 3 ? s * 9 : (6 - s) * 9;
            gap = 6;
            break;
        case 4:
            power = w.rng->next() % 3 + 1;
            if (s > 4) return finish();
            place(p + s);
            reach = s * 8;
            gap = 6;
            break;
        case 5:
            power = w.rng->next() % 7 + 6;
            if (s > 4) return finish();
            place(p + s);
            reach = s * 8;
            gap = 4;
            break;
        case 6: {
            power = w.rng->next() % 13 + 12;
            if (s > 12) return finish();
            static const int kCrop[3][3] = {{38, 62, 19}, {27, 75, 28}, {10, 90, 38}};
            const int k = s <= 6 ? s : 12 - s;
            if (k < 3) place(p, kCrop[k][0], kCrop[k][1], kCrop[k][2]);
            else place(p + k - 3);
            reach = s <= 6 ? s * 8 : (14 - s) * 8;
            gap = 4;
            break;
        }
        default: return finish();
    }
    const bool before = struck_;
    seek(w, reach, power + w.extra);

    if (w.form == 6 && struck_ && !before && stage_ < 6) stage_ = 11 - stage_;
    wait_ = gap;
    ++stage_;
}

void Swing::seek(const World& w, int reach, int power) {

    const int width = w.right - w.left;
    const int s = width > 0 ? 8 - (mouseX_ - w.left) * 17 / width : 0;
    const auto& t = trig();
    const int a = w.angle & 255, b = (a + 64) & 255;

    const int side = s / 8 * (w.boxW / 2);
    const int32_t X = w.x + fxMul(reach * 65536, t.c[a]) + fxMul(side, t.c[b]);
    const int32_t Y = w.y - fxMul(reach * 65536, t.s[a]) - fxMul(side, t.s[b]);
    Box box = makeBox(X, Y, w.z, 2, w.boxD, w.boxH);
    box.x1 = X >> 16;
    box.x0 = box.x1 - 2;
    const int hit = w.col->find(*w.level, X, Y, box);
    if (hit < 0) return;
    const Thing thing = w.col->thing(hit);
    if (thing.kind == 4) {
        sparkX_ = handX_ + w_ / 2;
        sparkY_ = handY_;
        sparkLeft_ = 2;
        sparkOn_ = true;
    } else {
        sparkOn_ = false;
    }
    if (struck_) return;
    struck_ = true;
    if (thing.kind == 4) {
        if (w.onMonster) w.onMonster(thing.ref, power);
    } else if (thing.kind == 2) {
        w.col->strikeWall(hit);
        if (w.onWall) w.onWall(thing.value);
    }
}

void Swing::scaled(std::vector<uint8_t>& view, int W, int H, int num, int sx, int w, int h, int corner, int x, int y) const {
    const Pic p = pic(num);
    const int dw = W * w / 207, dh = H * h / 139;
    if (!p.px || dw <= 0 || dh <= 0) return;
    const int x0 = corner == 0 ? W * (x - 8) / 207 : corner == 1 ? 0 : W - dw;
    const int y0 = corner == 0 ? H * (y - 16) / 139 : H - dh;
    const int stepX = (w << 16) / dw, stepY = (h << 16) / dh;
    for (int j = 0; j < dh; ++j) {
        const int row = (j * stepY) >> 16, Y = y0 + j;
        if (Y < 0 || Y >= H || row >= p.h) continue;
        for (int i = 0; i < dw; ++i) {
            const int col = sx + ((i * stepX) >> 16), X = corner == 2 ? x0 + dw - 1 - i : x0 + i;
            if (X < 0 || X >= W || col < 0 || col >= p.w) continue;
            const uint8_t c = p.px[row * p.w + col];
            if (c) view[static_cast<size_t>(Y) * W + X] = c;
        }
    }
}

void Swing::draw(std::vector<uint8_t>& view, int w, int h, bool advance) {
    if (pic_ >= 0) scaled(view, w, h, pic_, sx_, w_, h_, flip_ ? 2 : 1, 0, 0);
    if (!sparkOn_) return;
    if (sparkLeft_ == 2 || sparkLeft_ == 1) scaled(view, w, h, spark_ + 2 - sparkLeft_, 97, 18, 16, 0, sparkX_, sparkY_);
    else sparkOn_ = false;
    if (advance) --sparkLeft_;
}
