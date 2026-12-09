
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "lib_archive.h"

constexpr uint8_t kDoorLocked = 0x01;
constexpr uint8_t kDoorOpen = 0x02;
constexpr uint8_t kDoorOpening = 0x04;
constexpr uint8_t kDoorClosed = 0x08;
constexpr uint8_t kDoorClosing = 0x10;

struct Door {
    int id = 0;
    int cellX = 0, cellY = 0;
    bool xDir = true;
    uint8_t state = 0;
    double width = 64.0;
    uint32_t picture = 0;
};

bool loadDoors(const LibArchive& lib, const std::string& dorName, std::vector<Door>& out, std::string* err);

bool doorBlocksBox(const Door& d, double x, double y, double half);

bool doorView(const Door& d, double px, double py, double rayX, double rayY, double* t, int* col);

std::string useDoors(std::vector<Door>& doors, int playerCellX, int playerCellY);

void stepDoors(std::vector<Door>& doors);
