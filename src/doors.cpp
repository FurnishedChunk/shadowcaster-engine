#include "doors.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr size_t kDorRecordBytes = 52;
constexpr size_t kMaxDoors = 23;
constexpr double kWidthClosed = 64.0;
constexpr double kWidthOpen = 5.0;
constexpr double kDoorStep = 1.0;

uint32_t readU32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

struct Plate {
    double x0, x1, y0, y1;
};

Plate plateOf(const Door& d) {
    const double along = 63.0 / 64.0;
    const double thin0 = 31.0 / 64.0, thin1 = 32.0 / 64.0;
    const double cx = static_cast<double>(d.cellX), cy = static_cast<double>(d.cellY);
    if (d.xDir) return Plate{cx, cx + along, cy + thin0, cy + thin1};
    return Plate{cx + thin0, cx + thin1, cy, cy + along};
}

}

bool loadDoors(const LibArchive& lib, const std::string& dorName, std::vector<Door>& out, std::string* err) {
    const LibEntry* e = lib.find(dorName);
    if (!e) {
        if (err) *err = "not found in archive: " + dorName;
        return false;
    }
    std::vector<uint8_t> raw;
    if (!lib.read(*e, raw)) {
        if (err) *err = "read failed: " + dorName;
        return false;
    }
    out.clear();
    const size_t count = raw.size() / kDorRecordBytes;
    for (size_t i = 0; i < count && i < kMaxDoors; ++i) {
        const uint8_t* r = raw.data() + i * kDorRecordBytes;
        Door d;
        d.id = static_cast<int16_t>(r[0] | (r[1] << 8));
        d.xDir = r[0x0C] != 0;
        const bool closedAtStart = r[0x25] != 0;
        const bool locked = r[0x26] != 0;
        d.cellX = static_cast<int>(readU32(r + 0x28));
        d.cellY = static_cast<int>(readU32(r + 0x2C));
        d.state = 0;
        if (locked) d.state |= kDoorLocked;
        if (closedAtStart) {
            d.state |= kDoorClosed;
        } else {
            d.state |= kDoorOpen;
        }
        d.state |= d.xDir ? 0x40 : 0x80;
        d.width = kWidthClosed;
        d.picture = readU32(r + 0x21);
        out.push_back(d);
    }
    return true;
}

bool doorBlocksBox(const Door& d, double x, double y, double half) {
    if (d.state & kDoorOpen) return false;
    const Plate p = plateOf(d);
    const double lx = x - half, rx = x + half, ly = y - half, ry = y + half;
    return lx < p.x1 && rx > p.x0 && ly < p.y1 && ry > p.y0;
}

bool doorView(const Door& d, double px, double py, double rayX, double rayY, double* tOut, int* colOut) {

    double t = 0.0, local = 0.0;
    const double cx = static_cast<double>(d.cellX), cy = static_cast<double>(d.cellY);
    if (d.xDir) {
        if (rayY == 0.0) return false;
        t = (cy + 0.5 - py) / rayY;
        local = px + t * rayX - cx;
    } else {
        if (rayX == 0.0) return false;
        t = (cx + 0.5 - px) / rayX;
        local = py + t * rayY - cy;
    }
    const double widthCells = d.width / 64.0;
    if (t <= 0.0 || local < 0.0 || local > widthCells) return false;

    int col = static_cast<int>(local * 64.0 + (64.0 - d.width));
    col = std::min(std::max(col, 0), 63);
    *tOut = t;
    *colOut = col;
    return true;
}

std::string useDoors(std::vector<Door>& doors, int playerCellX, int playerCellY) {
    for (auto& d : doors) {
        const int dx = playerCellX - d.cellX, dy = playerCellY - d.cellY;
        if (dx * dx + dy * dy >= 2) continue;
        if (!(d.state & kDoorOpen) && (d.state & kDoorClosed)) {
            if (d.state & kDoorOpening) return "";
            if (d.state & kDoorLocked) return "It's locked.";
            d.state |= kDoorOpening;
            return "";
        }
        if (d.state & kDoorOpen) {

            if (playerCellX == d.cellX && playerCellY == d.cellY) return "";
            if (!(d.state & kDoorClosing)) d.state |= kDoorClosing;
            return "";
        }
        return "";
    }
    return "";
}

void stepDoors(std::vector<Door>& doors) {
    for (auto& d : doors) {
        if (d.state & kDoorOpening) {
            d.width -= kDoorStep;
            if (d.width <= kWidthOpen) {
                d.width = kWidthOpen;
                d.state |= kDoorOpen;
                d.state &= static_cast<uint8_t>(~(kDoorClosed | kDoorOpening));
            }
        }
        if (d.state & kDoorClosing) {
            d.width += kDoorStep;
            if (d.width >= kWidthClosed) {
                d.width = kWidthClosed;
                d.state |= kDoorClosed;
                d.state &= static_cast<uint8_t>(~(kDoorOpen | kDoorClosing));
            }
        }
    }
}
