#include "hud.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "castr.h"
#include "events.h"
#include "items.h"
#include "game_random.h"

namespace {

const uint8_t kSlotColors[4] = {0x47, 0x5E, 0x87, 0x7F};
int16_t rd16(const uint8_t* p) { return static_cast<int16_t>(p[0] | (p[1] << 8)); }
int32_t rd32(const uint8_t* p) {
    return static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24));
}

const int kGemBefore[] = {89, 101, 113, 125, 137, 149, 161, 173};
const int kGemForm1[] = {13, 25, 37, 49, 61, 73, 85, 97, 108, 119, 130};
const int kGemForm2[] = {29, 41, 53, 65, 77, 89, 101, 113, 125, 137, 149, 161, 173};

const int kViewSizes[9][2] = {{96, 65},   {112, 76},  {128, 86},  {144, 97}, {160, 108},
                              {176, 119}, {192, 130}, {208, 140}, {248, 200}};

const uint8_t kBorderColors[30] = {63, 62, 61, 61, 60, 61, 61, 61, 62, 62, 61, 62, 61, 62, 63,
                                   62, 62, 63, 62, 61, 60, 61, 62, 61, 62, 62, 61, 62, 61, 62};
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

    option_ = need("option");
    retShaded_ = need("retShaded");
    savShaded_ = need("savShaded");

    cursor_ = need("cursor");
    cspell_ = need("cspell");
    cability_ = need("cability");
    chand_ = need("chand");
    cursorPic_ = cursor_;

    megaaltbar_ = need("megaaltbar");
    megcomm_ = need("megcomm");
    megamorph_ = need("megamorph");
    megainven_ = need("megainven");
    redmegabar_ = need("redmegabar");
    bluemegabar_ = need("bluemegabar");
    blankmegabar_ = need("blankmegabar");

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
    setupGroups();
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

void Hud::setupGroups() {
    auto btn = [](int x0, int y0, int x1, int y1, int num, int l, int r) { return Button{x0, y0, x1, y1, num, l, r}; };

    Group& g0 = groups_[0];
    g0.b = {btn(0, 0, -1, -1, 0, kNone, kUse3D), btn(0, 16, 8, 156, 1, kBand, kBand),
            btn(216, 16, 224, 156, 2, kBand, kBand)};

    Group& g1 = groups_[1];
    g1.x0 = 0, g1.y0 = 0, g1.x1 = 223, g1.y1 = 14;
    g1.b = {btn(0, 0, 7, 14, -1, kUp, kUp),            btn(217, 0, 224, 14, -1, kUp, kUp),
            btn(100, 3, 123, 11, 0, kNone, kNone),     btn(17, 5, 74, 9, -1, kBar, kBar),
            btn(149, 5, 206, 9, -2, kBar, kBar),       btn(17, 5, 74, 11, -1, kBar, kBar),
            btn(149, 5, 206, 11, -2, kBar, kBar)};

    Group& g2 = groups_[2];
    g2.x0 = 224, g2.y0 = 0, g2.x1 = 319, g2.y1 = 199;
    g2.b = {btn(225, 0, 239, 14, -1, kViewSize, kViewSize), btn(304, 0, 314, 14, 1, kViewSize, kViewSize),
            btn(248, 1, 295, 48, 0, kNone, kEat)};

    for (int i = 0; i < 8; ++i)
        g2.b.push_back(btn(kSlotRect[i][0], kSlotRect[i][1], kSlotRect[i][2], kSlotRect[i][3], i, kSlot, kSlot));

    {
        static const int kMorphRect[6][4] = {{226, 159, 254, 177}, {257, 159, 285, 177}, {288, 159, 316, 177},
                                             {226, 179, 254, 197}, {257, 179, 285, 197}, {288, 179, 316, 197}};
        for (int i = 0; i < 6; ++i)
            g2.b.push_back(btn(kMorphRect[i][0], kMorphRect[i][1], kMorphRect[i][2], kMorphRect[i][3], i + 1, kMorph,
                               kMorph));
    }

    Group& g3 = groups_[3];
    g3.x0 = 0, g3.y0 = 156, g3.x1 = 223, g3.y1 = 188;

    g3.b = {btn(17, 163, 38, 183, 0, kOptions, kOptions),   btn(49, 163, 70, 183, 0, kNone, kNone),
            btn(85, 163, 106, 183, 1, kHand, kHandSwap), btn(117, 163, 138, 183, 2, kHand, kHandSwap),
            btn(153, 163, 174, 183, 3, kHand, kHand), btn(185, 163, 206, 183, 4, kHand, kHand)};

    groups_[4].x0 = 0, groups_[4].y0 = 189, groups_[4].x1 = 225, groups_[4].y1 = 199;
    groups_[4].b = {btn(0, 189, 225, 199, 0, kNone, kNone)};
    groups_[5].x0 = 0, groups_[5].y0 = 189, groups_[5].x1 = 248, groups_[5].y1 = 199;
    groups_[5].b = {btn(0, 189, 248, 199, 0, kNone, kNone)};

    groups_[6].x0 = 0, groups_[6].y0 = 0, groups_[6].x1 = 319, groups_[6].y1 = 199;
    groups_[6].b = {btn(0, 156, 225, 199, 0, kText, kText), btn(0, 0, 320, 199, 1, kText, kText)};

    Group& g10 = groups_[10];
    g10.x0 = 257, g10.y0 = 0, g10.x1 = 319, g10.y1 = 199;
    g10.b = {btn(260, 5, 262, 44, -1, kBar, kBar),         btn(315, 5, 317, 44, -2, kBar, kBar),
             btn(265, 1, 312, 48, 0, kFaceToggle, kEat), btn(260, 53, 283, 61, 0, kNone, kNone),
             btn(291, 53, 315, 61, 0, kNone, kNone),      btn(263, 65, 284, 85, 1, kHand, kHandSwap),
             btn(291, 65, 312, 85, 2, kHand, kHandSwap),  btn(263, 90, 284, 110, 3, kHand, kHand),
             btn(291, 90, 312, 110, 4, kHand, kHand),     btn(263, 115, 284, 135, 0, kOptions, kOptions),
             btn(291, 115, 312, 135, 0, kNone, kNone),    btn(258, 139, 286, 157, 1, kMorph, kMorph),
             btn(289, 139, 317, 157, 2, kMorph, kMorph),  btn(258, 159, 286, 177, 3, kMorph, kMorph),
             btn(289, 159, 317, 177, 4, kMorph, kMorph),  btn(258, 179, 286, 197, 5, kMorph, kMorph),
             btn(289, 179, 317, 197, 6, kMorph, kMorph)};

    Group& g11 = groups_[11];
    g11.x0 = 257, g11.y0 = 0, g11.x1 = 319, g11.y1 = 199;
    g11.b = {btn(260, 5, 262, 44, -1, kBar, kBar),         btn(315, 5, 317, 44, -2, kBar, kBar),
             btn(265, 1, 312, 48, 0, kFaceToggle, kEat), btn(260, 53, 284, 61, 0, kNone, kNone),
             btn(291, 53, 315, 61, 0, kNone, kNone),      btn(263, 65, 284, 85, 1, kHand, kHandSwap),
             btn(291, 65, 312, 85, 2, kHand, kHandSwap),  btn(265, 92, 283, 110, 0, kSlot, kSlot),
             btn(291, 92, 315, 110, 1, kSlot, kSlot),     btn(265, 116, 283, 134, 2, kSlot, kSlot),
             btn(291, 116, 315, 134, 3, kSlot, kSlot),    btn(265, 140, 283, 158, 4, kSlot, kSlot),
             btn(291, 140, 315, 158, 5, kSlot, kSlot),    btn(265, 164, 283, 182, 6, kSlot, kSlot),
             btn(291, 164, 315, 182, 7, kSlot, kSlot)};

    Group& g8 = groups_[8];
    g8.x0 = 0, g8.y0 = 0, g8.x1 = 319, g8.y1 = 199;
    auto b8 = [&](int x0, int y0, int x1, int y1, int num, int act) { return btn(x0, y0, x1, y1, num, act, act); };
    g8.b = {b8(86, 77, 141, 95, 1, kNone),        b8(86, 100, 145, 122, 2, kNone),
            b8(149, 126, 310, 182, 4, kNone),     b8(211, 113, 271, 126, 5, kNone),
            b8(1, 7, 69, 52, 1, kNone),           b8(1, 54, 69, 99, 2, kNone),
            b8(1, 101, 69, 146, 3, kNone),        b8(1, 148, 69, 193, 4, kNone),
            b8(91, 130, 136, 147, 10, kOptSound), b8(91, 152, 136, 179, 11, kOptMusic),
            b8(86, 54, 135, 72, 12, kOptReturn),  b8(86, 31, 135, 49, 13, kOptQuit),
            b8(86, 9, 141, 26, 14, kOptNewGame),  b8(92, 175, 131, 190, 15, kOptDiff),
            b8(175, 8, 298, 18, 0, kOptDiffPick), b8(175, 24, 298, 32, 1, kOptDiffPick),
            b8(175, 40, 298, 48, 2, kOptDiffPick), b8(175, 56, 298, 64, 3, kOptDiffPick),
            b8(175, 72, 298, 80, 4, kOptDiffPick), b8(179, 88, 229, 103, 5, kOptDiffPick),
            b8(250, 88, 300, 103, 6, kOptDiffPick)};

    Group& g13 = groups_[13];
    g13.x0 = 248, g13.y0 = 0, g13.x1 = 257, g13.y1 = 199;
    g13.b = {btn(248, 0, 256, 14, -1, kViewSize, kViewSize), btn(250, 16, 256, 30, -1, kUp, kUp),
             btn(248, 0, 256, 199, 1, kBand, kBand)};
}

void Hud::openPage(int page) {
    for (Group& g : groups_) g.enabled = g.dirty = false;
    page_ = page;
    if (page == 1) {
        for (int g : {1, 0, 2, 3, 4}) groups_[g].enabled = groups_[g].dirty = true;
    } else if (page == 3 || page == 4) {

        groups_[6].enabled = true;
        if (page == 4) groups_[5].enabled = true;
    } else if (page == 5) {
        groups_[8].enabled = groups_[8].dirty = true;
    } else {
        for (int g : {panel_ == 1 ? 11 : 10, 5, 0, 13}) groups_[g].enabled = groups_[g].dirty = true;
    }
}

void Hud::start() {
    step_ = 7;
    setView(kViewSizes[7][0], kViewSizes[7][1]);
    openPage(1);
}

void Hud::setView(int w, int h) {
    renderW_ = w;
    renderH_ = std::min(h, 200);
    Group& g0 = groups_[0];
    if (w < 210) {
        vl_ = (209 - w) / 2 + 8;
        vt_ = (140 - h) / 2 + 16;
        vr_ = vl_ + w;
        vb_ = vt_ + h;
        drawPic(backdrop_, 8, 16, false);
        if (w < 208) drawBorder(vl_, vt_, vr_ - 1, vb_ - 1);
        g0.y0 = vt_, g0.x1 = 226, g0.y1 = 156;
        g0.b[1].y0 = 16, g0.b[1].x1 = 8, g0.b[1].y1 = 156;
        g0.b[2] = Button{216, 16, 224, 156, 2, kBand, kBand};
    } else {
        vl_ = 0, vt_ = 0, vr_ = 247, vb_ = std::min(h, 199);
        g0.y0 = 0, g0.x1 = 247, g0.y1 = vb_;
        g0.b[1].y0 = 0, g0.b[1].x1 = 35, g0.b[1].y1 = 199;
        g0.b[2] = Button{247, 0, 319, 199, 2, kBand, kBand};
    }
    g0.b[0].x0 = vl_, g0.b[0].y0 = vt_, g0.b[0].x1 = vr_, g0.b[0].y1 = vb_;
}

void Hud::drawBorder(int x0, int y0, int x1, int y1) {
    frameRect(x0 - 1, y0 - 1, x1 + 1, y1 + 1, 0);
    frameRect(x0 - 3, y0 - 3, x1 + 3, y1 + 3, 0);
    const int a = x0 - 2, b = y0 - 2, c = x1 + 2, d = y1 + 2;
    int k = 0;
    auto put = [&](int x, int y) {
        putPx(x, y, kBorderColors[k]);
        k = (k + 1) % 30;
    };
    for (int x = a; x < c; ++x) put(x, b);
    for (int y = b; y < d; ++y) put(c, y);
    for (int x = c; x > a; --x) put(x, d);
    for (int y = d; y > b; --y) put(a, y);
}

void Hud::toggleForm() {
    if (page_ == 1) {
        setView(kViewSizes[8][0], kViewSizes[8][1]);
        savedPanel_ = panel_;
        openPage(2);
        step_ = 8;
    } else {
        step_ = 7;
        setView(kViewSizes[7][0], kViewSizes[7][1]);
        panel_ = savedPanel_;
        openPage(1);
    }
    if (groups_[0].enabled) groups_[0].dirty = true;
}

void Hud::enterSteps(int s, const std::function<void()>& show) {

    step_ = 7;
    setView(kViewSizes[7][0], kViewSizes[7][1]);
    openPage(1);
    if (s == 7) return;
    if (s == 8) {

        setView(kViewSizes[8][0], kViewSizes[8][1]);
        toggleForm();
        return;
    }

    step_ = 7;
    while (step_ != s && step_ >= 0) {
        if (show) show();
        drawPic(backdrop_, 8, 16, false);
        setView(kViewSizes[step_][0], kViewSizes[step_][1]);
        --step_;
    }
    if (show) show();
}

void Hud::changeViewSize(int dir) {
    if (dir == 1) {
        if (step_ == 8) return toggleForm();
        if (step_ >= 1) --step_;
    } else if (dir == 2) {
        if (step_ == 7) return toggleForm();
        if (step_ < 7) ++step_;
    }
    setView(kViewSizes[step_][0], kViewSizes[step_][1]);
}

void Hud::markHandGroups() {
    auto mark = [&](int g) {
        if (groups_[g].enabled) groups_[g].dirty = true;
    };
    if (page_ == 1) {
        mark(3);
        mark(2);
    } else {
        mark(13);
        mark(panel_ == 1 ? 11 : 10);
    }
}

void Hud::selectHand(int value, int& selectedHand) {
    selectedHand = selectedHand == value ? 0 : value;
    markHandGroups();
}

void Hud::faceToggle() {
    if (timedShown_) putMessage("", 2);
    panel_ = panel_ == 1 ? 2 : 1;
    openPage(2);
    groups_[13].dirty = true;
    groups_[panel_ == 1 ? 11 : 10].dirty = true;
}

bool Hud::click(int x, int y, int button, int& selectedHand, EventTable& events) {
    auto in = [&](int x0, int y0, int x1, int y1) { return x >= x0 && x <= x1 && y >= y0 && y <= y1; };

    if (confirm_.open) {
        if (y >= 101 && y <= 113) {
            if (x >= 123 && x <= 154) closeConfirm(true);
            else if (x >= 170 && x <= 201) closeConfirm(false);
        }
        return false;
    }
    for (Group& g : groups_) {
        if (!g.enabled || !in(g.x0, g.y0, g.x1, g.y1)) continue;

        for (const Button& b : g.b) {
            if (!in(b.x0, b.y0, b.x1, b.y1)) continue;
            const int act = button == 1 ? b.left : b.right;
            switch (act) {
                case kViewSize:
                    if (b.num == -1) changeViewSize(1);
                    else if (b.num == 1) changeViewSize(2);
                    break;
                case kHand:
                    selectHand(b.num, selectedHand);
                    break;
                case kFaceToggle:
                    faceToggle();
                    break;
                case kUse3D:
                    return true;
                case kSlot:
                    if (!items_) break;
                    if (button == 1) swapSlotHand2(b.num, selectedHand, events);
                    else swapWithCursor(items_->slot(last_.form, b.num), false, events);
                    break;
                case kEat:
                    if (onEat_) onEat_(x, y);
                    break;
                case kOptions:
                    if (onOpenOptions_) onOpenOptions_();
                    break;
                case kUp:
                    if (onUp_) onUp_();
                    break;
                case kBand:
                    if (onBand_) onBand_(y);
                    break;
                case kMorph:
                    if (onMorph_) onMorph_(b.num);
                    break;
                case kText:
                    advanceText();
                    break;
                case kOptSound:
                    if (diffOpen_) break;
                    if (!soundLocked_) soundOn_ = !soundOn_;
                    optFrame(5, soundOn_ ? 0x4B : 1);
                    break;
                case kOptMusic:
                    if (diffOpen_) break;
                    if (!musicLocked_) musicOn_ = !musicOn_;
                    optFrame(6, musicOn_ ? 0x4B : 1);
                    break;
                case kOptDiff:
                    if (diffOpen_) break;
                    drawDifficulty();
                    optMessage("Please Pick a level.", " ");
                    diffSaved_ = difficulty_;
                    diffOpen_ = true;
                    break;
                case kOptDiffPick:
                    if (!diffOpen_) break;
                    if (b.num <= 4) {
                        static const float kVals[5] = {0.5f, 0.75f, 1.0f, 1.25f, 1.5f};
                        difficulty_ = kVals[b.num];
                        drawDifficulty();
                    } else {
                        if (b.num == 6) difficulty_ = diffSaved_;

                        optMessage(" ", " ");
                        drawSnapshot();
                        diffOpen_ = false;
                    }
                    break;
                case kOptReturn:
                    returnFromOptions();
                    break;
                case kOptQuit:
                    askQuit();
                    break;
                case kOptNewGame:
                    if (diffOpen_) break;
                    openConfirm([this](bool yes) {
                        if (!yes) return;
                        snapshot_.clear();
                        if (onNewGame_) onNewGame_();
                        returnFromOptions();
                    });
                    break;
                case kHandSwap:
                    if (items_) swapWithCursor(items_->hand(last_.form, b.num - 1), true, events);
                    break;
                case kBar: {
                    char buf[64];
                    if (b.num == -1)
                        std::snprintf(buf, sizeof buf, "Remaining power: %d of %d points.", last_.power, last_.maxPower);
                    else if (b.num == -2)
                        std::snprintf(buf, sizeof buf, "Remaining health: %d of %d points.", last_.health,
                                      last_.maxHealth);
                    else
                        break;
                    message(buf, 1, events);
                    break;
                }
                default:
                    break;
            }
            return false;
        }
        return false;
    }
    return false;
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

void Hud::drawMegaBars(int power, int health, const HudPlayer& p) {
    auto bar = [&](int x0, int y0, int y1, int cur, int max, int full) {
        const int height = y1 - y0 + 1;
        const int len = max > 0 ? height * cur / max : 0;
        drawPic(blankmegabar_, x0, y0, false);
        if (len >= 1) drawPart(full, 0, height - len, 3, len, x0, y1 - len + 1);
    };
    bar(260, 5, 44, power, p.maxPower, bluemegabar_);
    bar(315, 5, 44, health, p.maxHealth, redmegabar_);
}

void Hud::drawCompassAt(int angle8, int x, int y) {

    drawPart(compass_, 127 - (angle8 & 255) / 2, 0, 24, 9, x, y);
}

void Hud::barsTick(const HudPlayer& p) {

    if (shownPower_ < 0) {
        shownPower_ = p.power;
        shownHealth_ = p.health;
    }
    auto drawAnyBars = [&]() {
        if (page_ == 1) drawBars(p);
        else drawMegaBars(shownPower_, shownHealth_, p);
    };
    while (shownPower_ != p.power) {
        shownPower_ += shownPower_ < p.power ? 1 : -1;
        drawAnyBars();
    }
    while (shownHealth_ != p.health) {
        shownHealth_ += shownHealth_ < p.health ? 1 : -1;
        drawAnyBars();
    }
    if (p.angle8 != lastAngle_) {
        if (page_ == 1) drawCompassAt(p.angle8, 100, 3);
        else if (page_ == 2) drawCompassAt(p.angle8, 260, 53);
    }
    lastAngle_ = p.angle8;
    drawGem(p);
}

void Hud::drawGem(const HudPlayer& p) {

    if (page_ == 1) {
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
    } else if (page_ == 2) {
        drawGroup(13, p);
        const int step = (p.cellD - p.cellB) / 13;
        if (step == 0) return;
        const int n = ((p.eyeZ >> 16) - p.cellB) / step;
        const int idx = 12 - n;
        int y;
        if (idx >= 0 && idx <= 12) y = kGemForm2[idx];
        else if (idx < 0 && idx >= -11) y = kGemForm1[11 + idx];
        else y = 0;
        if (y > 173) y = 173;
        drawPic(gem_, 251, y, false);
    }
}

void Hud::drawFaceNumber(const HudPlayer& p) {

    int x, y;
    if (page_ == 1) x = 249, y = 58;
    else if (page_ == 2 && panel_ == 1) x = 264, y = 189;
    else return;
    char buf[16];
    std::snprintf(buf, sizeof buf, "%d", p.value20);
    shadowType_ = 5;
    shadowColor_ = 0;
    tx_ = x - textWidth(buf);
    ty_ = y;
    drawText("          ");
    drawText(buf);
    shadowType_ = 0;
}

void Hud::drawMegaHands(const HudPlayer& p, int g) {
    for (int i = 0; i < 2; ++i) {
        const Button& b = groups_[g].b[5 + i];
        fill(b.x0, b.y0, b.x1, b.y1, 1);

        drawPic(handPicFor(p, i), b.x0, b.y0, true);
    }
}

void Hud::drawGroup(int g, const HudPlayer& p) {
    auto frameButton = [&](const Button& b) { frameRect(b.x0 - 1, b.y0 - 1, b.x1 + 1, b.y1 + 1, 15); };
    switch (g) {
        case 0:
            if (vt_ > 0) {
                drawPic(leftb_, 0, 16, false);
                drawPic(rightb_, 216, 16, false);
            }
            break;
        case 1:
            drawPic(top_, 0, 0, false);
            if (page_ == 1) {
                drawCompassAt(p.angle8, 100, 3);
                drawBars(p);
            }
            drawGem(p);
            break;
        case 2: {
            drawPic(inven_, 224, 0, false);
            if (p.form >= 0 && p.form < 7) drawPic(faces_[p.form][faceState_ & 3], 248, 1, false);

            for (int k = 0; k < 8; ++k)
                if (items_ && p.form >= 0 && p.form < 7 && items_->slot(p.form, k) >= 0)
                    drawInvItem(items_->slot(p.form, k), groups_[2].b[3 + k]);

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
            if (page_ != 1) break;
            drawPic(bbar_, 0, 156, false);
            static const int hx[2] = {85, 117};
            for (int i = 0; i < 2; ++i) {
                fill(hx[i], 163, hx[i] + 21, 183, 1);

                drawPic(handPicFor(p, i), hx[i], 163, true);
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
        case 5:
            drawPic(megcomm_, 0, 189, false);
            break;
        case 10: {
            const Group& G = groups_[10];
            drawGroup(13, p);
            drawPic(megamorph_, 257, 0, false);
            if (p.form >= 0 && p.form < 7) drawPic(faces_[p.form][faceState_ & 3], 265, 1, false);
            drawMegaBars(shownPower_, shownHealth_, p);
            drawCompassAt(p.angle8, 260, 53);
            drawMegaHands(p, 10);
            for (int i = 0; i < 2; ++i) {
                const Button& b = G.b[7 + i];

                if (p.form >= 0 && p.form < 7) drawPic(techs_[p.form][i], b.x0, b.y0, false);
                if (p.selectedHand == i + 3) frameButton(b);
            }
            if (p.selectedHand >= 1 && p.selectedHand <= 4) frameButton(G.b[4 + p.selectedHand]);

            auto at = [&](int i, int pict) { drawPic(pict, G.b[11 + i].x0, G.b[11 + i].y0, false); };
            if (p.form == 0) {
                for (int n = 1; n <= 6; ++n)
                    if (p.canMorph[n]) at(n - 1, morphA_ + (n - 1));
            } else if (p.form == 2 || p.form == 3) {
                const int base = p.form == 2 ? morphB_ : morphC_;
                for (int i = 0; i < 6; ++i) at(i, base + i);
            } else {
                at(0, morphC_);
            }
            break;
        }
        case 11: {
            const Group& G = groups_[11];
            drawGroup(13, p);
            drawPic(megainven_, 257, 0, false);
            if (p.form >= 0 && p.form < 7) drawPic(faces_[p.form][faceState_ & 3], 265, 1, false);
            drawMegaBars(p.power, p.health, p);
            drawCompassAt(p.angle8, 260, 53);
            drawMegaHands(p, 11);
            if (p.selectedHand == 1 || p.selectedHand == 2) frameButton(G.b[4 + p.selectedHand]);

            for (int k = 0; k < 8; ++k)
                if (items_ && p.form >= 0 && p.form < 7 && items_->slot(p.form, k) >= 0)
                    drawInvItem(items_->slot(p.form, k), G.b[7 + k]);
            drawFaceNumber(p);
            break;
        }
        case 13:
            drawPic(megaaltbar_, 248, 0, false);
            break;
        default:
            break;
    }
}

void Hud::frame(const HudPlayer& p, const std::vector<uint8_t>& view3d, int w, int h) {
    if (!viewShown_) {

        for (int g = 0; g <= 12; ++g)
            if (groups_[g].enabled && groups_[g].dirty) {
                drawGroup(g, p);
                groups_[g].dirty = false;
            }
        return;
    }
    if (shownPower_ < 0) {
        shownPower_ = p.power;
        shownHealth_ = p.health;
    }
    last_ = p;

    drawFaceNumber(p);

    barsTick(p);

    blit3D(view3d, w, h);

    drawDirtyGroups(p);
}

void Hud::drawDirtyGroups(const HudPlayer& p) {
    for (int g = 0; g <= 12; ++g)
        if (groups_[g].enabled && groups_[g].dirty) {
            drawGroup(g, p);
            groups_[g].dirty = false;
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

    if (form >= 0 && form < 7) {
        if (groups_[2].enabled && page_ == 1) drawPic(faces_[form][faceState_], 248, 1, false);
        else drawPic(faces_[form][faceState_], 265, 1, false);
    }
}

void Hud::timedTick(Event& e, void* ) {
    Hud* h = static_cast<Hud*>(e.owner);
    if (e.count > 209) {
        h->putMessage(" ", 2);
        h->timedShown_ = false;
        h->timedEvent_ = nullptr;
        h->events_->release(&e);
        return;
    }
    ++e.count;
}

void Hud::putMessage(const std::string& text, int mode) {
    int pict;
    if (page_ == 1) {
        pict = comm_;
        msgShrunk_ = false;
    } else if (page_ == 2) {
        pict = megcomm_;
    } else {
        return;
    }
    drawPic(pict, 0, 189, false);
    tx_ = 12;
    ty_ = 191;
    if (mode == 0) {
        drawText(text);
    } else if (mode == 1) {
        if (page_ == 2 && !msgShrunk_) {
            setView(248, 189);
            msgShrunk_ = true;
        }
    } else if (mode == 2) {
        if (page_ == 2 && msgShrunk_) {
            setView(248, 200);
            msgShrunk_ = false;
        }

    }
}

void Hud::message(const std::string& text, int mode, EventTable& events) {
    if (page_ != 1 && page_ != 2) return;
    putMessage(text, mode);
    if (mode != 1) return;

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

int Hud::handPicFor(const HudPlayer& p, int i) const {
    if (items_ && p.form >= 0 && p.form < 7) {
        const int it = items_->hand(p.form, i);
        if (it >= 0) return items_->handPic(it);
    }
    const int idx = p.form * 2 + i;
    return idx >= 0 && idx < 14 ? handIcons_[idx] : -1;
}

void Hud::drawShadow(int num, int x, int y, uint8_t c) {
    const Pic p = pic(num);
    if (!p.px) return;
    x -= p.xo;
    y -= p.yo;
    for (int r = 0; r < p.h && y + r < kH; ++r)
        for (int col = 0; col < p.w; ++col) {
            const int X = x + col, Y = y + r;
            if (X < 0 || X >= kW || Y < 0) continue;
            if (p.px[r * p.w + col]) back_[Y * kW + X] = c;
        }
}

void Hud::drawInvItem(int item, const Button& b) {
    const int num = items_->handPic(item);
    const Pic p = pic(num);
    if (!p.px) return;
    const int cx = b.x0 + (b.x1 - b.x0) / 2, cy = b.y0 + (b.y1 - b.y0) / 2;
    drawShadow(num, cx + 2, cy + 1, 1);
    drawPic(num, cx - p.xo, cy - p.yo, true);
}

void Hud::markSlotGroups() {
    if (page_ == 1) {
        groups_[2].dirty = true;
    } else if (page_ == 2) {
        groups_[13].dirty = true;
        groups_[panel_ == 1 ? 11 : 10].dirty = true;
    }
}

void Hud::swapSlotHand2(int slot, int& selectedHand, EventTable& events) {
    const int f = last_.form;
    if (f < 0 || f >= 7 || slot < 0 || slot >= 8) return;
    std::swap(items_->slot(f, slot), items_->hand(f, 1));
    const int h2 = items_->hand(f, 1);
    if (h2 >= 0 && items_->typeOf(h2)) message(items_->typeOf(h2)->name, 1, events);
    selectedHand = 2;
    markHandGroups();
}

void Hud::swapWithCursor(int& ref, bool isHand, EventTable& events) {
    items_->var79 = 0;
    std::swap(ref, items_->cursorRef());
    const int c = items_->cursor();
    if (c >= 0) {
        items_->cursorNumber = items_->numberOf(c);
        setCursorPic(items_->handPic(c));
        if (items_->typeOf(c)) message(items_->typeOf(c)->name, 1, events);
    } else {
        items_->cursorNumber = 0;
        resetCursorPic(std::max(0, lastRegion_));
    }
    if (isHand) {
        if (page_ == 1) {
            groups_[3].dirty = true;
            groups_[2].dirty = true;
        } else {
            markSlotGroups();
        }
    } else {
        markSlotGroups();
    }
}

void Hud::keyO(int x, int y, int form, EventTable& events) {
    if (!items_ || form < 0 || form >= 7) return;

    auto in = [&](const Button& b) { return x > b.x0 && x < b.x1 && y > b.y0 && y < b.y1; };
    if (page_ == 1) {
        for (int k = 0; k < 8; ++k)
            if (in(groups_[2].b[3 + k])) return swapWithCursor(items_->slot(form, k), false, events);
        for (int i = 0; i < 2; ++i)
            if (in(groups_[3].b[2 + i])) return swapWithCursor(items_->hand(form, i), true, events);
        if (in(groups_[2].b[2])) {
            if (onEat_) onEat_(x, y);
            return;
        }
    } else if (page_ == 2) {
        if (panel_ == 1)
            for (int k = 0; k < 8; ++k)
                if (in(groups_[11].b[7 + k])) return swapWithCursor(items_->slot(form, k), false, events);
        for (int i = 0; i < 2; ++i)
            if (in(groups_[11].b[5 + i])) return swapWithCursor(items_->hand(form, i), true, events);
        if (in(groups_[panel_ == 1 ? 11 : 10].b[2])) {
            if (onEat_) onEat_(x, y);
            return;
        }
    }
}

int Hud::region(int x, int y) const {
    if (page_ != 1 && page_ != 2) return 0;
    if (x < vl_ || x > vr_ || y < vt_ || y > vb_) return 0;
    const int w = renderW_, h = renderH_;
    const int x1 = vl_ + w / 3, x2 = vr_ - w / 3;
    const int y1 = vt_ + h / 2, y2 = vb_ - h / 4;
    const int row = y <= y1 ? 0 : (y <= y2 ? 1 : 2);
    const int col = x <= x1 ? 0 : (x <= x2 ? 1 : 2);
    return row * 3 + col + 1;
}

void Hud::chooseCursor(int region, int selectedHand) {
    const int prev = lastRegion_;
    lastRegion_ = region;
    if (items_ && items_->cursor() >= 0) return;
    if (region == 0) cursorPic_ = cursor_;
    else if (selectedHand >= 5) cursorPic_ = cspell_;
    else if (selectedHand >= 3) cursorPic_ = cability_;
    else if (selectedHand >= 1) cursorPic_ = chand_;
    else if (region != prev) cursorPic_ = cursor_ + region;
}

void Hud::drawCursor(std::vector<uint8_t>& screen, int mx, int my) const {
    const Pic p = pic(cursorPic_);
    if (!p.px) return;
    if (p.w > 24 || p.h > 24) {
        std::fprintf(stderr, "Cursor too large (24x24)\n");
        std::exit(1);
    }
    const int x0 = mx - p.xo, y0 = my - p.yo;
    for (int r = 0; r < p.h; ++r)
        for (int c = 0; c < p.w; ++c) {
            const int X = x0 + c, Y = y0 + r;
            if (X < 0 || X >= kW || Y < 0 || Y >= kH) continue;
            const uint8_t v = p.px[r * p.w + c];
            if (v) screen[Y * kW + X] = v;
        }
}

void Hud::buttonFrame(int n, uint8_t color) {
    static const int p1[8][2] = {{225, 158}, {256, 158}, {287, 158}, {225, 178},
                                 {256, 178}, {287, 178}, {152, 162}, {184, 162}};
    static const int p2[8][2] = {{257, 138}, {288, 138}, {257, 158}, {288, 158},
                                 {257, 178}, {288, 178}, {262, 89},  {290, 89}};
    if (n < 0 || n > 7) return;
    const int(*t)[2];
    if (page_ == 1) t = p1;
    else if (panel_ == 1) return;
    else t = p2;
    const int w = n <= 5 ? 30 : 23, h = n <= 5 ? 20 : 22;
    frameRect(t[n][0], t[n][1], t[n][0] + w, t[n][1] + h, color);
}

void Hud::drawHandGroupsNow() {
    if (page_ == 1) {
        drawGroup(3, last_);
    } else if (page_ == 2) {
        drawGroup(13, last_);
        drawGroup(panel_ == 1 ? 11 : 10, last_);
    }
}

void Hud::openText(const std::string& text) {
    if (page_ != 1 && page_ != 2) return;
    prevPage_ = page_;
    text_ = text;
    textLeft_ = 320;
    drawTextPage();
}

void Hud::drawTextPage() {
    viewShown_ = false;
    gameRunning_ = false;
    textMore_ = true;
    const bool one = page_ == 1;
    openPage(one ? 3 : 4);
    if (maintalk_ < 0) maintalk_ = cat_->find("maintalk");
    drawPic(maintalk_, one ? 0 : 12, one ? 156 : 145, false);
    const int x = one ? 9 : 21;
    int y = one ? 160 : 149;
    for (int line = 0; line < 4 && textMore_; ++line, y += 10) {
        tx_ = x;
        ty_ = y;
        if (textLeft_ < 42) {
            drawText(text_);
            textMore_ = false;
            textLeft_ = 0;
        } else {
            drawText(text_.substr(0, 42));
            text_.erase(0, 42);
            textLeft_ -= 42;
        }
    }
}

void Hud::advanceText() {
    page_ = prevPage_;
    if (textMore_) {
        drawTextPage();
        return;
    }

    gameRunning_ = true;
    viewShown_ = true;
    openPage(prevPage_);
    text_.clear();
    textLeft_ = 0;
    if (onTextClosed_) onTextClosed_();
}

void Hud::hline(int x, int y, int len, uint8_t c) {
    for (int i = 0; i < len; ++i) putPx(x + i, y, c);
}

void Hud::vline(int x, int y, int len, uint8_t c) {
    for (int i = 0; i < len; ++i) putPx(x, y + i, c);
}

void Hud::optFrame(int n, uint8_t c) {
    static const int t[12][4] = {{86, 8, 54, 17},  {86, 31, 54, 17}, {86, 54, 54, 17}, {86, 77, 54, 17},
                                 {86, 100, 54, 17}, {91, 130, 44, 16}, {91, 152, 44, 16}, {91, 174, 44, 16},
                                 {1, 1, 67, 44},    {1, 52, 67, 44},   {1, 103, 67, 44},  {1, 154, 67, 44}};
    if (n < 0 || n > 11) return;
    const int x = t[n][0], y = t[n][1], w = t[n][2], h = t[n][3];
    hline(x, y, w, c);
    hline(x, y + h, w + 1, c);
    vline(x, y, h, c);
    vline(x + w, y, h + 1, c);
}

void Hud::drawV20Sum(int sum) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%d", sum);
    shadowType_ = 5;
    shadowColor_ = 0;
    tx_ = 271 - textWidth(buf);
    ty_ = 114;
    drawText(buf);
    shadowType_ = 0;
}

void Hud::openOptions(const std::function<const std::vector<uint8_t>&()>& renderThumb, int v20Sum) {

    prevPage_ = page_;
    savedStep_ = step_;
    snapshot_.clear();
    for (int g : {1, 0, 2, 13, 12, 11, 10, 2, 3, 4}) groups_[g].dirty = false;
    openPage(5);
    gameRunning_ = false;
    viewShown_ = false;

    drawPic(option_, 0, 0, false);
    cursorPic_ = cursor_;

    fill(158, 126, 318, 177, 0);
    renderW_ = 0xA0, renderH_ = 0x6C;
    vl_ = 0x9F, vt_ = 2, vr_ = 0x13F, vb_ = 0x6E;
    if (renderThumb) {
        const std::vector<uint8_t>& px = renderThumb();
        const int x0 = viewX(), y0 = viewY();
        for (int r = 0; r < renderH_ && y0 + r < kH; ++r)
            for (int c = 0; c < renderW_ && x0 + c < kW; ++c)
                if (static_cast<size_t>(r * renderW_ + c) < px.size()) back_[(y0 + r) * kW + x0 + c] = px[r * renderW_ + c];
    }

    snapshot_.assign(2 + 160 * 108, 0);
    snapshot_[0] = 0xA0, snapshot_[1] = 0x6C;
    for (int r = 0; r < 108; ++r)
        for (int c = 0; c < 160; ++c) {
            const int X = 159 + c, Y = 2 + r;
            snapshot_[2 + r * 160 + c] = (X < kW && Y < kH) ? back_[Y * kW + X] : 0;
        }

    optFrame(5, soundOn_ ? 0x4B : 1);
    optFrame(6, musicOn_ ? 0x4B : 1);

    if (dead_) {
        drawPic(savShaded_, 86, 100, true);
        drawPic(retShaded_, 86, 54, true);
    }

    for (int i = 0; i < 4; ++i) optFrame(i + 8, kSlotColors[i]);

    drawSlotText();

    drawPart(option_, 211, 113, 60, 13, 211, 113);
    drawV20Sum(v20Sum);
}

void Hud::returnFromOptions() {
    if (diffOpen_ || dead_) return;
    if (page_ != 5) return;

    if (items_ && items_->cursor() >= 0) cursorPic_ = items_->handPic(items_->cursor());
    openPage(savedStep_ == 8 ? 2 : 1);
    prevPage_ = page_;
    gameRunning_ = true;
    viewShown_ = true;
    step_ = savedStep_;
    setView(kViewSizes[step_][0], kViewSizes[step_][1]);
    if (page_ == 1) {
        drawPic(backdrop_, 8, 16, false);
        drawBorder(vl_, vt_, vr_, vb_);
    }
    snapshot_.clear();
}

void Hud::askQuit() {
    openConfirm([this](bool yes) {
        if (yes && onQuit_) onQuit_();
    });
}

void Hud::optionsKey(int ch, bool shift, bool ctrl, bool alt) {
    if (page_ != 5 || confirm_.open) return;
    if (ch == 27) returnFromOptions();
    else if (ch == 'r' && shift) returnFromOptions();
    else if (ch == 'x' && alt) askQuit();
    else if (ch == 'q' && ctrl) askQuit();
    else if (ch == 'q' && shift) askQuit();
    else if (ch == 'n' && shift && !diffOpen_) {
        openConfirm([this](bool yes) {
            if (!yes) return;
            snapshot_.clear();
            if (onNewGame_) onNewGame_();
            returnFromOptions();
        });
    }

}

void Hud::openConfirm(std::function<void(bool)> done) {
    confirm_.saved.assign(107 * 46, 0);
    for (int r = 0; r < 46; ++r)
        for (int c = 0; c < 107; ++c) confirm_.saved[r * 107 + c] = back_[(76 + r) * kW + 107 + c];
    drawPart(option_, 186, 134, 107, 45, 107, 76);
    confirm_.open = true;
    confirm_.done = std::move(done);
}

void Hud::closeConfirm(bool yes) {

    for (int r = 0; r < 46; ++r)
        for (int c = 0; c < 107; ++c) back_[(76 + r) * kW + 107 + c] = confirm_.saved[r * 107 + c];
    confirm_.open = false;
    auto done = std::move(confirm_.done);
    confirm_.done = nullptr;
    if (done) done(yes);
}

void Hud::confirmKey(int ch) {
    if (!confirm_.open) return;
    if (ch == 'y' || ch == 'Y') closeConfirm(true);
    else if (ch == 'n' || ch == 'N') closeConfirm(false);
}

void Hud::optMessage(const std::string& a, const std::string& b) {
    drawPart(option_, 166, 182, 146, 13, 166, 182);
    drawTextPass(a, 167, 182, false);
    drawTextPass(b, 167, 188, false);
}

void Hud::drawSnapshot() {
    if (snapshot_.size() < 2) return;
    const int w = snapshot_[0], h = snapshot_[1];
    for (int r = 0; r < h && r < 0x6C; ++r)
        for (int c = 0; c < w && c < 0xA0; ++c) {
            const size_t i = 2 + static_cast<size_t>(r) * w + c;
            if (i < snapshot_.size()) putPx(0x9F + c, 2 + r, snapshot_[i]);
        }
}

void Hud::drawDifficulty() {
    drawPart(option_, 159, 2, 160, 108, 159, 2);
    const float v = difficulty_;
    int y = 2;
    if (v == 0.5f) y = 9;
    else if (std::lround((v - 0.75f) * 100.0f) == 0) y = 25;
    else if (v == 1.0f) y = 41;
    else if (std::lround((v - 1.25f) * 100.0f) == 0) y = 57;
    else if (v == 1.5f) y = 73;
    drawPart(option_, 183, 126, 7, 8, 183, y);
    drawPart(option_, 183, 126, 7, 8, 290, y);
}

void Hud::drawSlotText() {
    fill(158, 126, 318, 177, 0);
    for (int k = 1; k <= 4; ++k) {
        const int y = 0x7F + 12 * (k - 1);
        drawTextPass(std::to_string(k), 0xA1, y, false);

        for (int r = 0; r < 7; ++r)
            for (int c = 0; c < 5; ++c) {
                const int X = 0xA0 + c, Y = y + r;
                if (X >= kW || Y >= kH) continue;
                uint8_t& px = back_[Y * kW + X];
                px = px == 0 ? kSlotColors[k - 1] : 0;
            }
    }
}

void Hud::blit3D(const std::vector<uint8_t>& view3d, int w, int h) {
    const int x0 = viewX(), y0 = viewY();
    for (int r = 0; r < h && y0 + r < kH; ++r) {
        if (static_cast<size_t>(r + 1) * w > view3d.size()) break;
        const int n = std::min(w, kW - x0);
        std::copy(view3d.begin() + static_cast<size_t>(r) * w, view3d.begin() + static_cast<size_t>(r) * w + n,
                  back_.begin() + (y0 + r) * kW + x0);
    }
}

void Hud::drawGroupNow(int g, const HudPlayer& p) {
    if (g < 0 || g > 13) return;
    drawGroup(g, p);
    if (g != 9) groups_[g].dirty = false;
}

void Hud::redrawPageAfterLoading() {
    openPage(page_);
    if (step_ < 7) {
        drawPic(backdrop_, 8, 16, false);
        setView(kViewSizes[step_][0], kViewSizes[step_][1]);
    }
}

void Hud::adoptTimedEvent(Event* e, EventTable& events) {
    timedEvent_ = e;
    events_ = &events;
    e->owner = this;
}
