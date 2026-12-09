#include "hud.h"

#include <algorithm>
#include <cstring>

#include "rle0.h"

namespace {

constexpr size_t kHdTop = 22, kHdLeftb = 23, kHdRightb = 24, kHdBbar = 25, kHdComm = 26, kHdInven = 27;
constexpr size_t kHdHpbar = 29, kHdManabar = 30, kHdBlankbar = 31;
constexpr size_t kHdBackdrop = 66, kHdH1 = 51, kHdH2 = 52, kHdCompass = 142;

constexpr size_t kHdMegaaltbar = 75, kHdMegainven = 69, kHdMegamorph = 76, kHdMegcomm = 73;
constexpr size_t kHdBluemegabar = 71, kHdRedmegabar = 70, kHdBlankmegabar = 72;
constexpr size_t kHdMorph = 33;
constexpr size_t kHdOption = 87;

constexpr size_t kFontGlyphStart = 0x1E8;
constexpr size_t kFontWidthTable = 0x188;
constexpr size_t kFontOffsetTable = 0x004;
constexpr size_t kFontColorTable = 1500;

constexpr int kBarW = 58, kBarH = 5;
constexpr int kPowerBarX = 17, kHpBarX = 149, kBarY = 5;
constexpr int kHandX[2] = {85, 117};
constexpr int kHandY = 163, kHandW = 22, kHandH = 21;
constexpr int kTechX[2] = {153, 185};
constexpr int kIconW = 20, kIconH = 19;
constexpr int kMessageX = 12, kMessageY = 191;
constexpr int kMessageTicks = 211;
constexpr uint8_t kShadowIndex = 1;
constexpr uint8_t kOutlineIndex = 15;
constexpr uint8_t kHandFillIndex = 1;

struct Rect { int x0, y0, x1, y1; };
constexpr Rect kBagSlots[8] = {
    {234, 75, 253, 93},  {261, 75, 280, 93},  {288, 75, 307, 93},
    {234, 101, 253, 119}, {261, 101, 280, 119}, {288, 101, 307, 119},
    {234, 127, 253, 145}, {261, 127, 280, 145},
};

constexpr int kF2AltX = 248, kF2InvX = 257;
constexpr int kF2CommY = 189;
constexpr int kF2PowerX = 260, kF2HpX = 315, kF2BarY = 5;
constexpr int kF2CompassX = 260, kF2CompassY = 53;
constexpr int kF2HandX[2] = {263, 291};
constexpr int kF2HandY = 65;
constexpr int kF2MorphX[2] = {258, 287};
constexpr int kF2MorphY = 139, kF2MorphStepY = 19;
constexpr Rect kF2Bag[8] = {
    {265, 92, 283, 110},  {291, 92, 315, 110},
    {265, 116, 283, 134}, {291, 116, 315, 134},
    {265, 140, 283, 158}, {291, 140, 315, 158},
    {265, 164, 283, 182}, {291, 164, 315, 182},
};
constexpr Rect kF2Face = {265, 1, 312, 48};

int32_t readI32(const std::vector<uint8_t>& b, size_t at) {
    return static_cast<int32_t>(static_cast<uint32_t>(b[at]) | (static_cast<uint32_t>(b[at + 1]) << 8) |
                                (static_cast<uint32_t>(b[at + 2]) << 16) | (static_cast<uint32_t>(b[at + 3]) << 24));
}
int16_t readI16(const std::vector<uint8_t>& b, size_t at) {
    return static_cast<int16_t>(static_cast<uint16_t>(b[at] | (b[at + 1] << 8)));
}

bool readPic(const ResourcePack& pack, size_t index, HudPic& out, std::string* err) {
    const auto& all = pack.resources();
    if (index >= all.size()) {
        if (err) *err = "picture entry out of range: " + std::to_string(index);
        return false;
    }
    std::vector<uint8_t> raw, dec;
    if (!pack.read(all[index], raw)) {
        if (err) *err = "cannot read picture: " + std::to_string(index);
        return false;
    }
    const std::vector<uint8_t>* src = &raw;
    if (all[index].flags == 1) {
        if (!rle0Decode(raw, dec, err)) return false;
        src = &dec;
    }
    if (src->size() < 8) {
        if (err) *err = "picture too short: " + std::to_string(index);
        return false;
    }
    out.w = readI16(*src, 0);
    out.h = readI16(*src, 2);
    if (out.w <= 0 || out.h <= 0 || src->size() < 8 + static_cast<size_t>(out.w) * out.h) {
        if (err) *err = "picture size mismatch: " + std::to_string(index);
        return false;
    }
    out.px.assign(src->begin() + 8, src->begin() + 8 + static_cast<size_t>(out.w) * out.h);
    return true;
}

uint32_t packRgb(const Palette& pal, uint8_t idx) {
    const uint8_t* c = pal.rgb[idx];
    return (static_cast<uint32_t>(c[0]) << 16) | (static_cast<uint32_t>(c[1]) << 8) | c[2];
}

void putIdx(uint32_t* canvas, const Palette& pal, int x, int y, uint8_t idx) {
    if (x < 0 || y < 0 || x >= kScreenW || y >= kScreenH) return;
    canvas[y * kScreenW + x] = packRgb(pal, idx);
}

void blitRegion(uint32_t* canvas, const Palette& pal, const std::vector<uint8_t>& px, int pw,
                int sx, int sy, int cw, int ch, int x, int y, bool transparent) {
    for (int py = 0; py < ch; ++py) {
        for (int qx = 0; qx < cw; ++qx) {
            const uint8_t idx = px[(sy + py) * pw + (sx + qx)];
            if (transparent && idx == 0) continue;
            putIdx(canvas, pal, x + qx, y + py, idx);
        }
    }
}

void blitPic(uint32_t* canvas, const Palette& pal, const HudPic& pic, int x, int y, bool transparent) {
    if (!pic.ok()) return;
    blitRegion(canvas, pal, pic.px, pic.w, 0, 0, pic.w, pic.h, x, y, transparent);
}

void fillRect(uint32_t* canvas, const Palette& pal, int x0, int y0, int x1, int y1, uint8_t idx) {
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) putIdx(canvas, pal, x, y, idx);
    }
}

void outlineRect(uint32_t* canvas, const Palette& pal, int x0, int y0, int x1, int y1, uint8_t idx) {
    for (int x = x0; x <= x1; ++x) {
        putIdx(canvas, pal, x, y0, idx);
        putIdx(canvas, pal, x, y1, idx);
    }
    for (int y = y0; y <= y1; ++y) {
        putIdx(canvas, pal, x0, y, idx);
        putIdx(canvas, pal, x1, y, idx);
    }
}

void drawItemIcon(uint32_t* canvas, const Palette& pal, const std::vector<uint8_t>& icon, int left, int top) {
    for (int py = 0; py < kIconH; ++py) {
        for (int px = 0; px < kIconW; ++px) {
            if (icon[py * kIconW + px] == 0) continue;
            putIdx(canvas, pal, left + 2 + px, top + 1 + py, kShadowIndex);
        }
    }
    for (int py = 0; py < kIconH; ++py) {
        for (int px = 0; px < kIconW; ++px) {
            const uint8_t idx = icon[py * kIconW + px];
            if (idx == 0) continue;
            putIdx(canvas, pal, left + px, top + py, idx);
        }
    }
}

void drawText(uint32_t* canvas, const Palette& pal, const std::vector<uint8_t>& font, int x, int y,
              const std::string& text) {
    if (font.size() < kFontGlyphStart + kFontColorTable + 16) return;
    const int fh = readI32(font, 0);
    const int colStride = (fh + 1) / 2;
    int cx = x;
    for (unsigned char ch : text) {
        if (ch < 0x20 || ch > 0x7F) {
            cx += 5;
            continue;
        }
        const size_t idx = ch - 0x20;
        const int width = font[kFontWidthTable + idx];
        const size_t glyph = kFontGlyphStart + static_cast<size_t>(readI32(font, kFontOffsetTable + 4 * idx));
        for (int col = 0; col < width; ++col) {
            const size_t colBase = glyph + static_cast<size_t>(col) * colStride;
            if (colBase + colStride > font.size()) break;
            for (int k = 0; k < fh; ++k) {
                const uint8_t byte = font[colBase + k / 2];
                const uint8_t nib = (k % 2 == 0) ? (byte & 0x0F) : (byte >> 4);
                if (nib == 0) continue;
                putIdx(canvas, pal, cx + col, y + k, font[kFontGlyphStart + kFontColorTable + nib]);
            }
        }
        cx += width + 1;
    }
}

void updateShown(int& shown, int actual) {
    if (shown < 0) { shown = actual; return; }
    if (shown < actual) ++shown;
    else if (shown > actual) --shown;
}

void drawBar(uint32_t* canvas, const Palette& pal, const HudAssets& a, int x, int y, int shown, int maxValue,
             const HudPic& fill) {
    if (maxValue <= 0) return;
    int len = kBarW * shown / maxValue;
    len = std::min(std::max(len, 0), kBarW);
    if (len < 1) return;
    blitPic(canvas, pal, a.blankbar, x, y, false);
    blitRegion(canvas, pal, fill.px, fill.w, 0, 0, len, kBarH, x, y, false);
}
}

bool loadHudAssets(const std::string& dataDir, HudAssets& out, std::string* err) {
    ResourcePack hd, cd;
    if (!hd.open(dataDir + "/HD_CASTR.DAT", err)) return false;
    if (!cd.open(dataDir + "/CD_CASTR.DAT", err)) return false;
    if (!readPic(hd, kHdTop, out.top, err)) return false;
    if (!readPic(hd, kHdLeftb, out.leftb, err)) return false;
    if (!readPic(hd, kHdRightb, out.rightb, err)) return false;
    if (!readPic(hd, kHdBbar, out.bbar, err)) return false;
    if (!readPic(hd, kHdComm, out.comm, err)) return false;
    if (!readPic(hd, kHdInven, out.inven, err)) return false;
    if (!readPic(hd, kHdBackdrop, out.backdrop, err)) return false;
    if (!readPic(hd, kHdCompass, out.compass, err)) return false;
    if (!readPic(hd, kHdManabar, out.manabar, err)) return false;
    if (!readPic(hd, kHdHpbar, out.hpbar, err)) return false;
    if (!readPic(hd, kHdBlankbar, out.blankbar, err)) return false;
    if (!readPic(hd, kHdMegaaltbar, out.megaaltbar, err)) return false;
    if (!readPic(hd, kHdMegainven, out.megainven, err)) return false;
    if (!readPic(hd, kHdMegamorph, out.megamorph, err)) return false;
    if (!readPic(hd, kHdMegcomm, out.megcomm, err)) return false;
    if (!readPic(hd, kHdBluemegabar, out.bluemegabar, err)) return false;
    if (!readPic(hd, kHdRedmegabar, out.redmegabar, err)) return false;
    if (!readPic(hd, kHdBlankmegabar, out.blankmegabar, err)) return false;
    for (size_t k = 0; k < 6; ++k) {
        if (!readPic(hd, kHdMorph + k, out.morph[k], err)) return false;
    }
    if (!readPic(hd, kHdOption, out.option, err)) return false;
    if (!readPic(hd, kHdH1, out.human[0], err)) return false;
    if (!readPic(hd, kHdH2, out.human[1], err)) return false;

    size_t startIdx = hd.resources().size();
    for (size_t k = 0; k < hd.resources().size(); ++k) {
        if (hd.resources()[k].name == "starthandicons") { startIdx = k; break; }
    }
    if (startIdx < hd.resources().size()) {
        for (int h = 0; h < 2; ++h) {
            HudPic p;
            if (!readPic(hd, startIdx + 1 + h, p, err)) return false;
            out.handIcons.push_back(p);
        }
    }

    const PackResource* font = cd.find("fontdisk");
    if (!font || !cd.read(*font, out.font)) {
        if (err) *err = "cannot read font pictures (fontdisk)";
        return false;
    }
    return true;
}

void hudSetMessage(HudState& hs, const std::string& text) {
    hs.message = text;
    hs.messageTicks = 0;
}

void hudTick(HudState& hs) {
    if (hs.messageTicks < 0) return;
    hs.messageTicks += 1;
    if (hs.messageTicks >= kMessageTicks) {
        hs.messageTicks = -1;
        hs.message.clear();
    }
}

namespace {

constexpr int kSegW[9] = {96, 112, 128, 144, 160, 176, 192, 208, 248};
constexpr int kSegH[9] = {65, 76, 86, 97, 108, 119, 130, 140, 200};
}

void hudSetSegment(HudState& hs, int segment) {
    hs.segment = std::min(8, std::max(0, segment));
    hs.form = hs.segment >= 8 ? 2 : 1;
}

void hudGrow(HudState& hs) {
    if (hs.form == 2) return;
    if (hs.segment == 7) hudSetSegment(hs, 8);
    else if (hs.segment < 7) hudSetSegment(hs, hs.segment + 1);
}

void hudShrink(HudState& hs) {
    if (hs.form == 2) {
        hudSetSegment(hs, 7);
        return;
    }
    if (hs.segment > 0) hudSetSegment(hs, hs.segment - 1);
}

void hudToggleForm(HudState& hs) {
    hudSetSegment(hs, hs.form == 1 ? 8 : 7);
}

void hudViewSize(const HudState& hs, int& w, int& h) {
    if (hs.form == 2) {
        w = kView2W;
        h = (hs.messageTicks >= 0 && !hs.message.empty()) ? kScreenH - 11 : kView2H;
        return;
    }
    w = kSegW[hs.segment];
    h = kSegH[hs.segment];
}

void hudViewPos(const HudState& hs, int& x, int& y) {
    if (hs.form == 2) {
        x = 0;
        y = 0;
        return;
    }

    int w = 0, h = 0;
    hudViewSize(hs, w, h);
    x = ((209 - w) / 2 + 8) & ~3;
    y = (140 - h) / 2 + 16;
}

bool hudFaceHit(const HudState& hs, int x, int y) {
    return hs.form == 2 && x >= kF2Face.x0 && x <= kF2Face.x1 && y >= kF2Face.y0 && y <= kF2Face.y1;
}

namespace {

void drawHand(uint32_t* canvas, const Palette& pal, const HudAssets& a, const PlayerState& ps,
              const std::map<int, std::vector<uint8_t>>& icons, int h, int x, int y) {
    fillRect(canvas, pal, x, y, x + kHandW - 1, y + kHandH - 1, kHandFillIndex);
    const Slot& s = ps.hands[h];
    if (!s.empty()) {
        const auto it = icons.find(s.type);
        if (it != icons.end()) drawItemIcon(canvas, pal, it->second, x, y);
    } else if (h < static_cast<int>(a.handIcons.size())) {
        blitPic(canvas, pal, a.handIcons[h], x, y, true);
    }
}

void drawSelectedHand(uint32_t* canvas, const Palette& pal, const PlayerState& ps, const int* handX, int handY) {
    if (ps.selectedHand < 1 || ps.selectedHand > 2) return;
    const int h = ps.selectedHand - 1;
    outlineRect(canvas, pal, handX[h] - 1, handY - 1, handX[h] + kHandW, handY + kHandH, kOutlineIndex);
}

void drawBag(uint32_t* canvas, const Palette& pal, const PlayerState& ps,
             const std::map<int, std::vector<uint8_t>>& icons, const Rect* slots) {
    for (int i = 0; i < 8; ++i) {
        const Rect& r = slots[i];
        const Slot& s = ps.bag[i];
        if (s.empty()) continue;
        const auto it = icons.find(s.type);
        if (it == icons.end()) continue;
        const int cx = r.x0 + (r.x1 - r.x0) / 2;
        const int cy = r.y0 + (r.y1 - r.y0) / 2;
        drawItemIcon(canvas, pal, it->second, cx - 10, cy - 9);
    }
}

void drawCompass(uint32_t* canvas, const Palette& pal, const HudAssets& a, int viewDir, int x, int y) {
    if (!a.compass.ok()) return;
    int left = 127 - viewDir / 2;
    left = std::min(std::max(left, 0), a.compass.w - 24);
    blitRegion(canvas, pal, a.compass.px, a.compass.w, left, 0, 24, 9, x, y, false);
}

void drawVBar(uint32_t* canvas, const Palette& pal, const HudPic& blank, const HudPic& fill, int x, int y,
              int shown, int maxValue) {
    blitPic(canvas, pal, blank, x, y, false);
    if (maxValue <= 0) return;
    const int height = blank.h;
    int len = height * shown / maxValue;
    len = std::min(std::max(len, 0), height);
    if (len < 1) return;
    blitRegion(canvas, pal, fill.px, fill.w, 0, fill.h - len, fill.w, len, x, y + height - len, false);
}

void composeForm1(uint32_t* canvas, const Palette& pal, const HudAssets& a, const PlayerState& ps, int viewDir,
                  HudState& hs, const uint32_t* view, int viewW, int viewH,
                  const std::map<int, std::vector<uint8_t>>& icons) {
    blitPic(canvas, pal, a.top, 0, 0, false);
    blitPic(canvas, pal, a.leftb, 0, 16, false);
    blitPic(canvas, pal, a.rightb, 216, 16, false);
    blitPic(canvas, pal, a.bbar, 0, 156, false);
    blitPic(canvas, pal, a.comm, 0, 189, false);
    blitPic(canvas, pal, a.inven, 224, 0, false);
    blitPic(canvas, pal, a.backdrop, kViewX, kViewY, false);

    int vx = 0, vy = 0;
    hudViewPos(hs, vx, vy);
    for (int y = 0; y < viewH; ++y) {
        for (int x = 0; x < viewW; ++x) {
            const int cx = vx + x, cy = vy + y;
            if (cx < 0 || cy < 0 || cx >= kScreenW || cy >= kScreenH) continue;
            canvas[cy * kScreenW + cx] = view[y * viewW + x];
        }
    }

    drawCompass(canvas, pal, a, viewDir, 100, 3);

    updateShown(hs.shownPower, ps.power);
    updateShown(hs.shownHp, ps.form.hp);
    if (a.manabar.ok() && a.blankbar.ok()) drawBar(canvas, pal, a, kPowerBarX, kBarY, hs.shownPower, ps.maxPower, a.manabar);
    if (a.hpbar.ok() && a.blankbar.ok()) drawBar(canvas, pal, a, kHpBarX, kBarY, hs.shownHp, ps.form.maxHp, a.hpbar);

    for (int h = 0; h < 2; ++h) drawHand(canvas, pal, a, ps, icons, h, kHandX[h], kHandY);
    for (int t = 0; t < 2; ++t) blitPic(canvas, pal, a.human[t], kTechX[t], kHandY, false);
    const int handX[2] = {kHandX[0], kHandX[1]};
    drawSelectedHand(canvas, pal, ps, handX, kHandY);

    drawBag(canvas, pal, ps, icons, kBagSlots);

    if (hs.messageTicks >= 0 && !hs.message.empty()) drawText(canvas, pal, a.font, kMessageX, kMessageY, hs.message);
}

void composeForm2(uint32_t* canvas, const Palette& pal, const HudAssets& a, const PlayerState& ps, int viewDir,
                  HudState& hs, const uint32_t* view, int viewW, int viewH,
                  const std::map<int, std::vector<uint8_t>>& icons) {

    for (int y = 0; y < viewH && y < kView2H; ++y) {
        for (int x = 0; x < viewW && x < kView2W; ++x) {
            canvas[y * kScreenW + x] = view[y * viewW + x];
        }
    }
    const bool message = hs.messageTicks >= 0 && !hs.message.empty();
    blitPic(canvas, pal, a.megaaltbar, kF2AltX, 0, false);
    if (hs.rightMode == 2) {
        blitPic(canvas, pal, a.megamorph, kF2InvX, 0, false);
    } else {
        blitPic(canvas, pal, a.megainven, kF2InvX, 0, false);
    }
    if (message) blitPic(canvas, pal, a.megcomm, 0, kF2CommY, false);

    drawCompass(canvas, pal, a, viewDir, kF2CompassX, kF2CompassY);

    updateShown(hs.shownPower, ps.power);
    updateShown(hs.shownHp, ps.form.hp);
    drawVBar(canvas, pal, a.blankmegabar, a.bluemegabar, kF2PowerX, kF2BarY, hs.shownPower, ps.maxPower);
    drawVBar(canvas, pal, a.blankmegabar, a.redmegabar, kF2HpX, kF2BarY, hs.shownHp, ps.form.maxHp);

    for (int h = 0; h < 2; ++h) drawHand(canvas, pal, a, ps, icons, h, kF2HandX[h], kF2HandY);
    drawSelectedHand(canvas, pal, ps, kF2HandX, kF2HandY);

    if (hs.rightMode == 2) {

        for (int n = 0; n < 6; ++n) {
            if (!hs.morphKnown[n]) continue;
            blitPic(canvas, pal, a.morph[n], kF2MorphX[n % 2], kF2MorphY + (n / 2) * kF2MorphStepY, true);
        }
    } else {
        drawBag(canvas, pal, ps, icons, kF2Bag);
    }

    if (message) drawText(canvas, pal, a.font, kMessageX, kMessageY, hs.message);
}
}

void composeFrame(uint32_t* canvas, const Palette& pal, const HudAssets& a, const PlayerState& ps,
                  int viewDir, HudState& hs, const uint32_t* view, int viewW, int viewH,
                  const std::map<int, std::vector<uint8_t>>& icons) {
    if (hs.form == 2) {
        composeForm2(canvas, pal, a, ps, viewDir, hs, view, viewW, viewH, icons);
    } else {
        composeForm1(canvas, pal, a, ps, viewDir, hs, view, viewW, viewH, icons);
    }
}

namespace {

void greyRect(uint32_t* canvas, const ScreenRect& r) {
    for (int y = std::max(0, r.y0); y <= std::min(kScreenH - 1, r.y1); ++y) {
        for (int x = std::max(0, r.x0); x <= std::min(kScreenW - 1, r.x1); ++x) {
            uint32_t c = canvas[y * kScreenW + x];
            const uint32_t lum = (((c >> 16) & 0xFF) + ((c >> 8) & 0xFF) + (c & 0xFF)) / 3;
            const uint32_t g = lum / 2;
            canvas[y * kScreenW + x] = (g << 16) | (g << 8) | g;
        }
    }
}

}

void composeOptions(uint32_t* canvas, const Palette& pal, const HudAssets& a,
                    const std::vector<ScreenRect>& greyed, bool confirming) {
    blitPic(canvas, pal, a.option, 0, 0, false);
    for (const ScreenRect& r : greyed) greyRect(canvas, r);
    if (confirming) {

        fillRect(canvas, pal, 104, 84, 215, 120, 0);
        outlineRect(canvas, pal, 104, 84, 215, 120, 15);
        drawText(canvas, pal, a.font, 112, 88, "New game?");
        const ScreenRect yes = confirmYesRect(), no = confirmNoRect();
        outlineRect(canvas, pal, yes.x0, yes.y0, yes.x1, yes.y1, 15);
        outlineRect(canvas, pal, no.x0, no.y0, no.x1, no.y1, 15);
        drawText(canvas, pal, a.font, yes.x0 + 6, yes.y0 + 3, "Yes");
        drawText(canvas, pal, a.font, no.x0 + 7, no.y0 + 3, "No");
    }
}
