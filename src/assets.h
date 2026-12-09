
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "resource_pack.h"

struct Palette {
    uint8_t rgb[256][3] = {};
};

struct WallTexture {
    int height = 0;
    std::vector<uint8_t> px;

    uint8_t at(int col, int row) const { return px[static_cast<size_t>(col) * height + row]; }
};

struct WallSet {
    std::map<uint16_t, WallTexture> byValue;
    const WallTexture* override = nullptr;

    const WallTexture* get(uint16_t v) const {
        if (override) return override;
        auto it = byValue.find(v);
        return it != byValue.end() ? &it->second : nullptr;
    }
};

struct FlatSet {
    std::map<uint16_t, std::vector<uint8_t>> byValue;

    const std::vector<uint8_t>* get(uint16_t v) const {
        auto it = byValue.find(v);
        return it != byValue.end() ? &it->second : nullptr;
    }
};

bool loadFlatTexture(const ResourcePack& cd, uint16_t value, std::vector<uint8_t>& out, std::string* err);

bool loadPalette(const ResourcePack& hd, Palette& out, std::string* err);

bool loadDoorTexture(const ResourcePack& cd, uint32_t picture, WallTexture& out, std::string* err);

bool loadWallTexture(const ResourcePack& cd, const std::string& name, WallTexture& out, std::string* err);
