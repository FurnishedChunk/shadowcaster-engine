
#pragma once

#include <cstdint>

enum PickKind : uint8_t {
    kPickNone = 0,
    kPickWall = 1,
    kPickFloor = 2,
    kPickCeiling = 3,
    kPickDoor = 4,
    kPickObject = 5,
};

struct PickPixel {
    uint8_t kind = kPickNone;
    int id = -1;
    float fx = 0, fy = 0;
};
