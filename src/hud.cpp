#include "hud.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "castr.h"
#include "events.h"
#include "game_random.h"

namespace {
int16_t rd16(const uint8_t* p) { return static_cast<int16_t>(p[0] | (p[1] << 8)); }
int32_t rd32(const uint8_t* p) {
    return static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24));
}

const int kGemBefore[] = {89, 101, 113, 125, 137, 149, 161, 173};
const int kGemForm1[] = {13, 25, 37, 49, 61, 73, 85, 97, 108, 119, 130};
const int kGemForm2[] = {29, 41, 53, 65, 77, 89, 101, 113, 125, 137, 149, 161, 173};
}

bool Hud::init(Catalogs& cat, std::string* err) {
    cat_ = &cat;
    bool ok = true;
    auto need = [&](const char* name) {
        const int n = cat.find(name);
        if (n < 0) {
            if (err && ok) *err = std::string("not found in the catalogs: ") + name;
            ok = false;
        }
        return n;
    };
    top_ = need("top");
    compass_ = need("compass");
    manabar_ = need("manabar");
    hpbar_ = need("hpbar");
    blankbar_ = need("blankbar");
    leftb_ = need("leftb");
    rightb_ = need("rightb");
    inven_ = need("inven");
    bbar_ = need("bbar");
    comm_ = need("comm");
    backdrop_ = need("backdrop");
    gem_ = need("gem");
    morphA_ = need("morphA");
    morphB_ = need("morphB");
    morphC_ = need("morphC");
    font_ = need("fontdisk");

    const int sh = need("starthandicons"), eh = need("endhandicons");
    for (int i = 0; i < 14; ++i) handIcons_[i] = (sh >= 0 && sh + 1 + i < eh) ? sh + 1 + i : -1;

    static const char* faceNames[7] = {"humanface",  "catface", "pixieface", "floaterface",
                                       "swimmerface", "dragonface", "golemface"};
    for (int f = 0; f < 7; ++f) {
        const int n = need(faceNames[f]);
        for (int k = 0; k < 4; ++k) faces_[f][k] = n >= 0 ? n + k : -1;
    }

    static const char* techNames[7][2] = {{"h1", "h2"}, {"c1", "c2"}, {"P1", "P2"}, {"F1", "F2"},
                                          {"S1", "S2"}, {"D1", "D2"}, {"G1", "G2"}};
    for (int f = 0; f < 7; ++f)
        for (int i = 0; i < 2; ++i) techs_[f][i] = need(techNames[f][i]);
    return ok;
}

Hud::Pic Hud::pic(int num) const {
    Pic p;
    if (num < 0) return p;
    const std::vector<uint8_t>* d = cat_->get(num);
    if (!d || d->size() < 8) return p;
    p.w = rd16(d->data());
    p.h = rd16(d->data() + 2);
    p.xo = rd16(d->data() + 4);
    p.yo = rd16(d->data() + 6);
    if (p.w <= 0 || p.h <= 0 || d->size() < 8 + static_cast<size_t>(p.w) * p.h) return Pic{};
    p.px = d->data() + 8;
    return p;
}

void Hud::putPx(int x, int y, uint8_t c) {
    if (x >= 0 && y >= 0 && x < kW && y < kH) back_[y * kW + x] = c;
}

void Hud::drawPic(int num, int x, int y, bool transparent) {
    const Pic p = pic(num);
    if (!p.px) return;

    for (int r = std::max(0, -y); r < p.h && y + r < kH; ++r)
        for (int c = std::max(0, -x); c < p.w && x + c < kW; ++c) {
            const uint8_t v = p.px[r * p.w + c];
            if (transparent && v == 0) continue;
            back_[(y + r) * kW + x + c] = v;
        }
}

void Hud::drawPart(int num, int sx, int sy, int w, int h, int x, int y) {
    const Pic p = pic(num);
    if (!p.px) return;
    for (int r = 0; r < h; ++r)
        for (int c = 0; c < w; ++c) {
            const int srcX = sx + c, srcY = sy + r;
            if (srcX < 0 || srcY < 0 || srcX >= p.w || srcY >= p.h) continue;
            putPx(x + c, y + r, p.px[srcY * p.w + srcX]);
        }
}

void Hud::fill(int x0, int y0, int x1, int y1, uint8_t c) {
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) putPx(x, y, c);
}

void Hud::frameRect(int x0, int y0, int x1, int y1, uint8_t c) {
    for (int x = x0; x <= x1; ++x) {
        putPx(x, y0, c);
        putPx(x, y1, c);
    }
    for (int y = y0; y <= y1; ++y) {
        putPx(x0, y, c);
        putPx(x1, y, c);
    }
}

int Hud::textWidth(const std::string& s) const {
    const std::vector<uint8_t>* f = cat_->get(font_);
    if (!f || f->size() < 0x1E8) return 0;
    int w = 0;
    for (unsigned char ch : s) {
        if (ch < 0x20 || ch > 0x7F) continue;
        w += (*f)[0x188 + (ch - 0x20)] + 1;
    }
    return w;
}

void Hud::drawTextPass(const std::string& s, int x, int y, bool shadow) {
    const std::vector<uint8_t>* f = cat_->get(font_);
    if (!f || f->size() < 0x1E8) return;
    const uint8_t* d = f->data();
    const int height = rd32(d);
    const int pairs = (height + 1) / 2;
    const uint8_t* base = d + 0x1E8;
    const int colorPos = rd32(d + 0x184);
    const uint8_t* colors = base + colorPos;
    for (unsigned char ch : s) {
        if (ch < 0x20 || ch > 0x7F) continue;
        const int i = ch - 0x20;
        const int w = d[0x188 + i];
        const uint8_t* g = base + rd32(d + 4 + i * 4);
        for (int c = 0; c < w; ++c)
            for (int k = 0; k < pairs; ++k) {
                const size_t off = static_cast<size_t>(g - d) + c * pairs + k;
                if (off >= f->size()) continue;
                const uint8_t b = d[off];
                for (int half = 0; half < 2; ++half) {
                    const int row = k * 2 + half;
                    if (row >= height) break;
                    const int nib = half == 0 ? (b & 15) : (b >> 4);
                    const uint8_t col = colors[nib];
                    if (col == 0) continue;
                    putPx(x + c, y + row, shadow ? shadowColor_ : col);
                }
            }
        x += w + 1;
    }
}

void Hud::drawText(const std::string& s) {
    static const int dx[12] = {0, 1, 0, 1, 0, 1, 0, -1, 0, -1, 0, -1};
    static const int dy[12] = {0, -1, -1, 0, 1, 1, 0, 1, 0, 0, 0, -1};
    const bool hasShadow = shadowType_ >= 1 && shadowType_ <= 11 && shadowType_ != 6 && shadowType_ != 8 &&
                           shadowType_ != 10;
    if (hasShadow) drawTextPass(s, tx_ + dx[shadowType_], ty_ + dy[shadowType_], true);
    drawTextPass(s, tx_, ty_, false);
    tx_ += textWidth(s);
}

void Hud::openPage1() {

    for (int g : {1, 0, 2, 3, 4}) enabled_[g] = dirty_[g] = true;

    drawPic(backdrop_, 8, 16, false);
}

void Hud::drawBars(const HudPlayer& p) {
    auto bar = [&](int x0, int y0, int x1, int cur, int max, int full) {
        const int width = x1 - x0 + 1;
        const int len = max > 0 ? width * cur / max : 0;
        if (len < 1) return;
        drawPic(blankbar_, x0, y0, false);
        drawPart(full, 0, 0, len, 5, x0, y0);
    };
    bar(17, 5, 74, shownPower_, p.maxPower, manabar_);
    bar(149, 5, 206, shownHealth_, p.maxHealth, hpbar_);
}

void Hud::drawCompass(int angle8) {

    drawPart(compass_, 127 - (angle8 & 255) / 2, 0, 24, 9, 100, 3);
}

void Hud::drawGem(const HudPlayer& p) {

    drawGroup(0, p);
    const int step = (p.cellD - p.cellB) / 11;
    if (step == 0) return;
    const int n = ((p.eyeZ >> 16) - p.cellB) / step;
    const int idx = 10 - n;
    int y;
    if (idx >= 0 && idx <= 10) y = kGemForm1[idx];
    else if (idx > 10 && idx - 11 < 13) y = kGemForm2[idx - 11];
    else if (idx < 0 && -idx <= 8) y = kGemBefore[8 + idx];
    else y = 130;
    if (y > 130) y = 130;
    drawPic(gem_, 1, y, false);
    drawPic(gem_, 218, y, false);
}

void Hud::drawFaceNumber(const HudPlayer& p) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%d", p.value20);
    shadowType_ = 5;
    shadowColor_ = 0;
    tx_ = 249 - textWidth(buf);
    ty_ = 58;
    drawText("          ");
    drawText(buf);
    shadowType_ = 0;
}

void Hud::drawGroup(int g, const HudPlayer& p) {
    switch (g) {
        case 0:
            drawPic(leftb_, 0, 16, false);
            drawPic(rightb_, 216, 16, false);
            break;
        case 1:
            drawPic(top_, 0, 0, false);
            drawCompass(p.angle8);
            drawBars(p);
            drawGem(p);
            break;
        case 2: {
            drawPic(inven_, 224, 0, false);
            if (p.form >= 0 && p.form < 7) drawPic(faces_[p.form][faceState_ & 3], 248, 1, false);

            static const int fx[6] = {226, 257, 288, 226, 257, 288}, fy[6] = {159, 159, 159, 179, 179, 179};
            if (p.form == 0) {
                for (int n = 1; n <= 6; ++n)
                    if (p.canMorph[n]) drawPic(morphA_ + (n - 1), fx[n - 1], fy[n - 1], false);
            } else if (p.form == 2 || p.form == 3) {
                const int base = p.form == 2 ? morphB_ : morphC_;
                for (int n = 1; n <= 6; ++n) drawPic(base + (n - 1), fx[n - 1], fy[n - 1], false);
            } else {
                drawPic(morphC_, fx[0], fy[0], false);
            }
            break;
        }
        case 3: {
            drawPic(bbar_, 0, 156, false);
            static const int hx[2] = {85, 117};
            for (int i = 0; i < 2; ++i) {
                fill(hx[i], 163, hx[i] + 21, 183, 1);

                const int idx = p.form * 2 + i;
                if (idx >= 0 && idx < 14) drawPic(handIcons_[idx], hx[i], 163, true);
                if (p.selectedHand == i + 1) frameRect(hx[i] - 1, 162, hx[i] + 22, 184, 15);
            }
            static const int tx[2] = {153, 185};
            for (int i = 0; i < 2; ++i) {
                if (p.form >= 0 && p.form < 7) drawPic(techs_[p.form][i], tx[i], 163, false);
                if (p.selectedHand == i + 3) frameRect(tx[i] - 1, 162, tx[i] + 22, 184, 15);
            }
            break;
        }
        case 4:
            drawPic(comm_, 0, 189, false);
            break;
        default:
            break;
    }
}

void Hud::frame(const HudPlayer& p, const std::vector<uint8_t>& view3d, int w, int h) {
    if (shownPower_ < 0) {
        shownPower_ = p.power;
        shownHealth_ = p.health;
    }

    drawFaceNumber(p);

    while (shownPower_ != p.power) {
        shownPower_ += shownPower_ < p.power ? 1 : -1;
        drawBars(p);
    }
    while (shownHealth_ != p.health) {
        shownHealth_ += shownHealth_ < p.health ? 1 : -1;
        drawBars(p);
    }
    if (p.angle8 != lastAngle_) drawCompass(p.angle8);
    lastAngle_ = p.angle8;
    drawGem(p);

    const int x0 = viewX() & ~3, y0 = viewY();
    for (int r = 0; r < h && y0 + r < kH; ++r)
        std::copy(view3d.begin() + static_cast<size_t>(r) * w, view3d.begin() + static_cast<size_t>(r + 1) * w,
                  back_.begin() + (y0 + r) * kW + x0);

    for (int g = 0; g <= 12; ++g)
        if (enabled_[g] && dirty_[g]) {
            drawGroup(g, p);
            dirty_[g] = false;
        }
}

namespace {
const int kFaceA[5][9] = {{2, 14, 1, 1, 0},
                          {2, 28, 1, 1, 0},
                          {3, 28, 1, 7, 4, 28, 1, 1, 0},
                          {3, 28, 1, 1, 0},
                          {4, 28, 1, 1, 0}};
const int kFaceB[5][9] = {{2, 7, 1, 1, 0},
                          {2, 14, 1, 1, 0},
                          {3, 14, 1, 7, 4, 14, 1, 1, 0},
                          {3, 14, 1, 1, 0},
                          {4, 7, 1, 1, 0}};
}

void Hud::resetFace(GameRandom& rng) {
    faceState_ = 0;
    faceWait_ = rng.next() % 140 + 70;
    faceSeq_ = nullptr;
}

void Hud::faceTick(int form, GameRandom& rng) {
    if (--faceWait_ <= 0) handleFace(form, rng);
}

void Hud::handleFace(int form, GameRandom& rng) {

    if (!faceSeq_) {
        const int k = rng.next() % 5;
        switch (form) {
            case 0: case 1: case 2: case 3: case 5: faceSeq_ = kFaceA[k]; break;
            case 4: case 6: faceSeq_ = kFaceB[k]; break;
            default:
                std::fprintf(stderr, "Unknown bodyType in HandleFace!\n");
                std::exit(1);
        }
    }

    faceState_ = faceSeq_[0] - 1;
    faceWait_ = faceSeq_[1];
    faceSeq_ += 2;

    if (faceSeq_[0] == 0) {
        faceWait_ = rng.next() % 140 + 70;
        faceSeq_ = nullptr;
    }

    if (enabled_[2] && form >= 0 && form < 7) drawPic(faces_[form][faceState_], 248, 1, false);
}

void Hud::timedTick(Event& e, void* ) {
    Hud* h = static_cast<Hud*>(e.owner);
    if (e.count > 209) {
        h->drawPic(h->comm_, 0, 189, false);
        h->timedShown_ = false;
        h->timedEvent_ = nullptr;
        h->events_->release(&e);
        return;
    }
    ++e.count;
}

void Hud::message(const std::string& text, int mode, EventTable& events) {
    drawPic(comm_, 0, 189, false);
    tx_ = 12;
    ty_ = 191;
    if (mode == 0) {
        drawText(text);
    } else if (mode == 1) {
        timedText_ = text;
        timedShown_ = true;
        events_ = &events;
        if (!timedEvent_) timedEvent_ = events.acquire();
        Event& e = *timedEvent_;
        e.kind = 10;
        e.count = 0;
        e.v09 = tx_;
        e.v0D = ty_;
        e.handler = &Hud::timedTick;
        e.owner = this;
        drawText(timedText_);
    }

}
