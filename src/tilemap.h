
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "lib_archive.h"

struct TileMap {
    static constexpr int kWidth = 32;
    static constexpr int kHeight = 32;

    bool indoor = false;
    std::vector<uint16_t> cells;
    std::vector<uint16_t> wallE;
    std::vector<uint16_t> wallG;
    std::vector<uint8_t> wallFloorE;
    std::vector<uint8_t> wallFloorG;
    std::vector<uint8_t> floorHeight;
    std::vector<uint16_t> ceilingValue;
    std::vector<uint8_t> ceilingHeight;

    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < kWidth && y < kHeight; }
    uint16_t at(int x, int y) const { return cells[y * kWidth + x]; }

    bool solid(int x, int y) const { return !inside(x, y) || at(x, y) == 1; }

    uint16_t northEdge(int x, int y) const { return inside(x, y) ? wallE[y * kWidth + x] : 0; }
    uint16_t westEdge(int x, int y) const { return inside(x, y) ? wallG[y * kWidth + x] : 0; }
    uint8_t bottomE(int x, int y) const {
        return inside(x, y) && y * kWidth + x < static_cast<int>(wallFloorE.size()) ? wallFloorE[y * kWidth + x] : 0;
    }

    double floorAt(int x, int y) const {
        return inside(x, y) && y * kWidth + x < static_cast<int>(floorHeight.size()) ? floorHeight[y * kWidth + x] : 0.0;
    }
    uint16_t ceilingValueAt(int x, int y) const {
        return inside(x, y) && y * kWidth + x < static_cast<int>(ceilingValue.size()) ? ceilingValue[y * kWidth + x] : 0;
    }

    double ceilingAt(int x, int y) const {
        return inside(x, y) && y * kWidth + x < static_cast<int>(ceilingHeight.size()) ? ceilingHeight[y * kWidth + x] : 200.0;
    }
    uint8_t bottomG(int x, int y) const {
        return inside(x, y) && y * kWidth + x < static_cast<int>(wallFloorG.size()) ? wallFloorG[y * kWidth + x] : 0;
    }
};

bool loadTileMap(const LibArchive& archive, const std::string& mapName, TileMap& out, std::string* err);

bool loadTileMapFile(const std::string& path, TileMap& out, std::string* err);

bool parseTileMap(const std::vector<uint8_t>& raw, const std::string& mapName, TileMap& out, std::string* err);
