#include "controls.h"

#include <cmath>
#include <algorithm>

namespace {

struct Rect {
    int x0, y0, x1, y1;
    bool has(int x, int y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
};

constexpr Rect kF1Bag[8] = {{234, 75, 253, 93}, {261, 75, 280, 93}, {288, 75, 307, 93}, {234, 101, 253, 119},
                            {261, 101, 280, 119}, {288, 101, 307, 119}, {234, 127, 253, 145}, {261, 127, 280, 145}};
constexpr Rect kF2Bag[8] = {{265, 92, 283, 110}, {291, 92, 315, 110}, {265, 116, 283, 134}, {291, 116, 315, 134},
                            {265, 140, 283, 158}, {291, 140, 315, 158}, {265, 164, 283, 182}, {291, 164, 315, 182}};

constexpr Rect kF1Morph[6] = {{226, 159, 254, 177}, {257, 159, 285, 177}, {288, 159, 316, 177},
                              {226, 179, 254, 197}, {257, 179, 285, 197}, {288, 179, 316, 197}};

bool doorNear(const std::vector<Door>& doors, int cx, int cy) {
    for (const auto& d : doors) {
        const int dx = cx - d.cellX, dy = cy - d.cellY;
        if (dx * dx + dy * dy < 2) return true;
    }
    return false;
}

const ItemType* typeOf(const std::vector<ItemType>* types, int id) {
    if (!types) return nullptr;
    return findItemType(*types, id);
}

std::string nameOf(const Slot& s, const World& w) {
    if (s.empty()) return "";
    const ItemType* t = typeOf(w.types, s.type);
    return t ? t->name : "";
}

std::string powerText(const PlayerState& ps) {
    return "Remaining power: " + std::to_string(ps.power) + " of " + std::to_string(ps.maxPower) + " points.";
}

std::string healthText(const PlayerState& ps) {
    return "Remaining health: " + std::to_string(ps.form.hp) + " of " + std::to_string(ps.form.maxHp) + " points.";
}

void swapSlots(Slot& a, Slot& b) {
    std::swap(a, b);
}

std::string throwCursor(const PlayerState& ps) {
    if (ps.cursor.empty()) return "";
    return "Throwing items is not implemented yet.";
}

std::string pickUp(PlayerState& ps, int tag, const World& w) {
    if (!w.items || tag < 0 || tag >= static_cast<int>(w.items->size())) return "";
    auto& items = *w.items;
    const LevelItem li = items[tag];
    const int pcx = static_cast<int>(std::floor(w.player->x));
    const int pcy = static_cast<int>(std::floor(w.player->y));
    const int dx = li.cellX - pcx, dy = li.cellY - pcy;
    if (dx * dx + dy * dy >= 4) return "Item too far.";
    const ItemType* t = typeOf(w.types, li.typeId);
    if (!t) return "";
    ps.cursor = Slot{li.typeId, li.uses};
    if (li.count > 1) {
        items[tag].count -= 1;
    } else {
        items.erase(items.begin() + tag);
    }
    return t->name;
}

std::string putDown(PlayerState& ps, double fx, double fy, const World& w) {
    if (ps.cursor.empty() || !w.items) return "";
    LevelItem li;
    li.typeId = ps.cursor.type;
    li.uses = ps.cursor.uses;
    li.count = 1;
    li.cellX = static_cast<int>(std::floor(fx));
    li.cellY = static_cast<int>(std::floor(fy));
    li.offsetX = std::min(63, std::max(0, static_cast<int>((fx - li.cellX) * 64.0)));
    li.offsetY = std::min(63, std::max(0, static_cast<int>((fy - li.cellY) * 64.0)));
    w.items->push_back(li);
    ps.cursor = Slot{};
    return "";
}

std::string rightClickView(PlayerState& ps, const ViewPick& view, const World& w) {
    const int pcx = static_cast<int>(std::floor(w.player->x));
    const int pcy = static_cast<int>(std::floor(w.player->y));

    if (view.pix.kind == kPickDoor && w.doors && doorNear(*w.doors, pcx, pcy)) {
        return useDoors(*w.doors, pcx, pcy);
    }

    if (ps.cursor.empty() && view.pix.kind == kPickObject && view.tag >= 0) {
        return pickUp(ps, view.tag, w);
    }

    if (ps.selectedHand == 1 || ps.selectedHand == 2) {
        if (!w.types) return "";
        return useHandItem(ps, w.types->data(), static_cast<int>(w.types->size()), ps.selectedHand);
    }
    switch (view.pix.kind) {
        case kPickFloor:

            if (view.cell >= 7) return putDown(ps, view.pix.fx, view.pix.fy, w);
            return throwCursor(ps);
        case kPickWall: {

            const int ex = static_cast<int>(std::floor(view.pix.fx));
            const int ey = static_cast<int>(std::floor(view.pix.fy));
            const int dx = ex - pcx, dy = ey - pcy;
            if (dx * dx + dy * dy < 2) return "";
            return throwCursor(ps);
        }
        case kPickDoor:
        case kPickCeiling:
            return throwCursor(ps);
        default:
            return "";
    }
}

}

PartHit hitPart(const HudState& hs, int x, int y) {
    if (hs.form == 1) {
        if (Rect{304, 0, 314, 14}.has(x, y)) return {Part::Grow, 0};
        if (Rect{225, 0, 239, 14}.has(x, y)) return {Part::Shrink, 0};
        if (Rect{17, 5, 74, 11}.has(x, y)) return {Part::Power, 0};
        if (Rect{149, 5, 206, 11}.has(x, y)) return {Part::Health, 0};
        if (Rect{100, 3, 123, 11}.has(x, y)) return {Part::Compass, 0};
        if (Rect{248, 1, 295, 48}.has(x, y)) return {Part::Face, 0};
        if (Rect{288, 127, 307, 145}.has(x, y)) return {Part::InvList, 0};
        for (int i = 0; i < 8; ++i) if (kF1Bag[i].has(x, y)) return {Part::Bag, i};
        if (Rect{85, 163, 106, 183}.has(x, y)) return {Part::Hand, 0};
        if (Rect{117, 163, 138, 183}.has(x, y)) return {Part::Hand, 1};
        if (Rect{153, 163, 174, 183}.has(x, y)) return {Part::Tech, 0};
        if (Rect{185, 163, 206, 183}.has(x, y)) return {Part::Tech, 1};
        if (Rect{17, 163, 38, 183}.has(x, y)) return {Part::Option, 0};
        if (Rect{49, 163, 70, 183}.has(x, y)) return {Part::MapBtn, 0};
        for (int i = 0; i < 6; ++i) if (kF1Morph[i].has(x, y)) return {Part::Morph, i};
    } else {
        if (Rect{248, 0, 256, 14}.has(x, y)) return {Part::Shrink, 0};
        if (Rect{260, 5, 262, 44}.has(x, y)) return {Part::Power, 0};
        if (Rect{315, 5, 317, 44}.has(x, y)) return {Part::Health, 0};
        if (Rect{265, 1, 312, 48}.has(x, y)) return {Part::Face, 0};
        if (Rect{260, 53, 284, 61}.has(x, y)) return {Part::Compass, 0};
        if (Rect{291, 53, 315, 61}.has(x, y)) return {Part::InvList, 0};
        if (Rect{263, 65, 284, 85}.has(x, y)) return {Part::Hand, 0};
        if (Rect{291, 65, 312, 85}.has(x, y)) return {Part::Hand, 1};
        if (hs.rightMode == 2) {

            if (Rect{263, 90, 284, 110}.has(x, y)) return {Part::Tech, 0};
            if (Rect{291, 90, 312, 110}.has(x, y)) return {Part::Tech, 1};
            if (Rect{263, 115, 284, 135}.has(x, y)) return {Part::Option, 0};
            if (Rect{291, 115, 312, 135}.has(x, y)) return {Part::MapBtn, 0};
            if (x >= 258 && x <= 317 && y >= 139 && y <= 197) {
                const int col = std::min(1, (x - 258) / 29);
                const int row = std::min(2, (y - 139) / 19);
                return {Part::Morph, row * 2 + col};
            }
        } else {
            for (int i = 0; i < 8; ++i) if (kF2Bag[i].has(x, y)) return {Part::Bag, i};
        }
    }
    const ViewRect v = viewRect(hs);
    if (x >= v.x && x < v.x + v.w && y >= v.y && y < v.y + v.h) return {Part::View3D, 0};
    return {};
}

ViewRect viewRect(const HudState& hs) {
    ViewRect r;
    hudViewSize(hs, r.w, r.h);
    hudViewPos(hs, r.x, r.y);
    return r;
}

int viewCell(int w, int h, int px, int py) {
    const int col = px < w / 3 ? 0 : (px < w - w / 3 ? 1 : 2);
    const int row = py < h / 2 ? 0 : (py < h - h / 4 ? 1 : 2);
    return row * 3 + col + 1;
}

std::string leftClick(PlayerState& ps, HudState& hs, const PartHit& hit, const World& w) {
    switch (hit.part) {
        case Part::Grow:
            hudGrow(hs);
            return "";
        case Part::Shrink:
            hudShrink(hs);
            return "";
        case Part::Power:
            return powerText(ps);
        case Part::Health:
            return healthText(ps);
        case Part::Face:

            if (hs.form == 2) hs.rightMode = hs.rightMode == 1 ? 2 : 1;
            return "";
        case Part::Hand: {

            const int sel = hit.index + 1;
            ps.selectedHand = ps.selectedHand == sel ? 0 : sel;
            return "";
        }
        case Part::Bag:

            swapSlots(ps.bag[hit.index], ps.hands[1]);
            ps.selectedHand = 2;
            return nameOf(ps.hands[1], w);
        default:
            return "";
    }
}

std::string rightClick(PlayerState& ps, HudState& hs, const PartHit& hit, const ViewPick* view, const World& w) {
    (void)hs;
    switch (hit.part) {
        case Part::Face:

            if (!w.types) return "";
            return eatCursor(ps, w.types->data(), static_cast<int>(w.types->size()));
        case Part::Bag:

            swapSlots(ps.bag[hit.index], ps.cursor);
            return nameOf(ps.cursor, w);
        case Part::Hand:

            swapSlots(ps.hands[hit.index], ps.cursor);
            return nameOf(ps.cursor, w);
        case Part::Power:
            return powerText(ps);
        case Part::Health:
            return healthText(ps);
        case Part::View3D:
            if (!view || !w.player) return "";
            return rightClickView(ps, *view, w);
        default:
            return "";
    }
}
