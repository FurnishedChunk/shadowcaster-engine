
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "assets.h"
#include "menu.h"
#include "player.h"
#include "resource_pack.h"

struct HudPic {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
    bool ok() const { return w > 0 && h > 0; }
};

struct HudAssets {
    HudPic top, leftb, rightb, bbar, comm, inven, backdrop, compass, manabar, hpbar, blankbar;
    HudPic human[2];
    std::vector<HudPic> handIcons;
    std::vector<uint8_t> font;

    HudPic megaaltbar, megainven, megamorph, megcomm;
    HudPic bluemegabar, redmegabar, blankmegabar;
    HudPic morph[6];
    HudPic option;
};

bool loadHudAssets(const std::string& dataDir, HudAssets& out, std::string* err);

void composeOptions(uint32_t* canvas, const Palette& pal, const HudAssets& a,
                    const std::vector<ScreenRect>& greyed, bool confirming);

struct HudState {
    int shownPower = -1;
    int shownHp = -1;
    int messageTicks = -1;
    std::string message;
    int segment = 7;
    int form = 1;
    int rightMode = 1;
    bool morphKnown[6] = {};
};

void hudSetSegment(HudState& hs, int segment);

void hudGrow(HudState& hs);
void hudShrink(HudState& hs);

void hudToggleForm(HudState& hs);

void hudViewPos(const HudState& hs, int& x, int& y);

void hudViewSize(const HudState& hs, int& w, int& h);

bool hudFaceHit(const HudState& hs, int x, int y);

void hudSetMessage(HudState& hs, const std::string& text);

void hudTick(HudState& hs);

void composeFrame(uint32_t* canvas, const Palette& pal, const HudAssets& a, const PlayerState& ps,
                  int viewDir, HudState& hs, const uint32_t* view, int viewW, int viewH,
                  const std::map<int, std::vector<uint8_t>>& icons);

constexpr int kScreenW = 320;
constexpr int kScreenH = 200;
constexpr int kViewW = 208;
constexpr int kViewH = 140;
constexpr int kViewX = 8;
constexpr int kViewY = 16;
constexpr int kView2W = 248;
constexpr int kView2H = 200;
