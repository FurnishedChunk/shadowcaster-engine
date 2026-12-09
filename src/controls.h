
#pragma once

#include <string>
#include <vector>

#include "doors.h"
#include "hud.h"
#include "items.h"
#include "pick.h"
#include "player.h"
#include "raycaster.h"
#include "tilemap.h"

enum class Part { None, View3D, Face, Bag, Hand, Power, Health, Grow, Shrink, Morph, Tech, Option, MapBtn, InvList, Compass };

struct PartHit {
    Part part = Part::None;
    int index = -1;
};

PartHit hitPart(const HudState& hs, int x, int y);

struct ViewRect {
    int x = 0, y = 0, w = 0, h = 0;
};
ViewRect viewRect(const HudState& hs);

int viewCell(int w, int h, int px, int py);

struct ViewPick {
    PickPixel pix;
    int tag = -1;
    int cell = 0;
};

struct World {
    const Player* player = nullptr;
    std::vector<Door>* doors = nullptr;
    std::vector<LevelItem>* items = nullptr;
    const std::vector<ItemType>* types = nullptr;
};

std::string leftClick(PlayerState& ps, HudState& hs, const PartHit& hit, const World& w);

std::string rightClick(PlayerState& ps, HudState& hs, const PartHit& hit, const ViewPick* view, const World& w);
