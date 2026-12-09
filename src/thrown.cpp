
#include "thrown.h"

#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kUnitsPerCell = 64.0;

bool blocked(const ThrownItem& f, double nx, double ny, double nz, const TileMap& map, const std::vector<Door>& doors) {
    const double half = f.size / 2.0 / kUnitsPerCell;
    if (!canOccupy(map, nx / kUnitsPerCell, ny / kUnitsPerCell, half, &doors)) return true;
    const int cx = static_cast<int>(std::floor(nx / kUnitsPerCell));
    const int cy = static_cast<int>(std::floor(ny / kUnitsPerCell));

    if (nz - f.size < map.floorAt(cx, cy)) return true;

    if (nz + f.size / 2.0 >= map.ceilingAt(cx, cy)) return true;
    return false;
}
}

void startThrow(ThrownItem& f, const Slot& item, int hand, double playerX, double playerY, double playerAngle,
                  const TileMap& map, double eyeOffset) {
    f.pending = false;
    f.active = true;
    f.item = item;
    f.hand = hand;
    f.stage = 0;
    f.steps = 0;
    f.stepLimit = 11;
    f.count = 9;
    f.frame = 0;
    f.pic = 0;
    f.flying = true;
    f.stopped = false;
    f.x = playerX * kUnitsPerCell;
    f.y = playerY * kUnitsPerCell;

    f.z = map.floorAt(static_cast<int>(std::floor(playerX)), static_cast<int>(std::floor(playerY))) + eyeOffset / 2.0 + f.size;
    f.angle = playerAngle;
    f.pitch = 0.0;
    f.speed = 3.0;
    f.size = 10;
}

bool stepThrow(ThrownItem& f, const TileMap& map, const std::vector<Door>& doors) {
    if (!f.active) return false;
    if (f.stage >= 2) return true;

    if (f.flying) {

        if (f.count < 1) {
            f.frame = f.frame >= 3 ? 0 : f.frame + 1;
            f.steps += 1;
            f.pic = f.frame;
            f.count = 5;
        } else {
            f.count -= 1;
        }

        const double nx = f.x + std::cos(f.angle) * f.speed;
        const double ny = f.y + std::sin(f.angle) * f.speed;
        const double nz = f.z + f.pitch;
        const bool hit = blocked(f, nx, ny, nz, map, doors);

        if (!hit && f.steps < f.stepLimit) {
            f.x = nx;
            f.y = ny;
            f.z = nz;
            return false;
        }

        f.flying = false;
        f.stopped = true;
        f.frame = 5;
        f.count = 5;
        f.pic = 4;
        if (f.steps == f.stepLimit) {
            f.count = 0;
            f.pic = 3;
        }
        return false;
    }

    if (f.stopped) {

        if (f.count >= 1) {
            f.count -= 1;
            return false;
        }
        f.frame += 1;
        if (f.frame <= 4) return false;

        f.stopped = false;
        f.flying = true;
        f.angle += kPi;
        f.pitch = -f.pitch;
        f.frame = 0;
        f.pic = 0;

        f.stepLimit = f.steps;
        f.steps = 0;
        f.stage += 1;
        if (f.stage >= 2) {
            f.flying = false;
            return true;
        }
        return false;
    }
    return false;
}
