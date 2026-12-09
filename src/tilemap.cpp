#include "tilemap.h"

#include <fstream>
#include <iterator>

namespace {
constexpr size_t kLayerCount = TileMap::kWidth * TileMap::kHeight;
constexpr size_t kLayerABytes = 0x0000;
constexpr size_t kLayerEBytes = 0x1800;
constexpr size_t kLayerGBytes = 0x2400;
constexpr size_t kLayerFBytes = 0x2000;
constexpr size_t kLayerHBytes = 0x2C00;
constexpr size_t kLayerBBytes = 0x0800;
constexpr size_t kLayerCBytes = 0x0C00;
constexpr size_t kLayerDBytes = 0x1400;
}

bool loadTileMap(const LibArchive& archive, const std::string& mapName, TileMap& out, std::string* err) {
    const LibEntry* e = archive.find(mapName);
    if (!e) {
        if (err) *err = "not found in archive: " + mapName;
        return false;
    }
    std::vector<uint8_t> raw;
    if (!archive.read(*e, raw)) {
        if (err) *err = "read failed: " + mapName;
        return false;
    }
    return parseTileMap(raw, mapName, out, err);
}

bool loadTileMapFile(const std::string& path, TileMap& out, std::string* err) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (err) *err = "cannot open file: " + path;
        return false;
    }
    std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return parseTileMap(raw, path, out, err);
}

bool parseTileMap(const std::vector<uint8_t>& raw, const std::string& mapName, TileMap& out, std::string* err) {
    if (raw.size() < kLayerHBytes + kLayerCount) {
        if (err) *err = "map data too short: " + mapName;
        return false;
    }
    auto readLayer = [&](size_t offset, std::vector<uint16_t>& dst) {
        dst.resize(kLayerCount);
        for (size_t i = 0; i < kLayerCount; ++i) {
            const uint8_t* p = raw.data() + offset + i * 2;
            dst[i] = static_cast<uint16_t>(p[0] | (p[1] << 8));
        }
    };
    readLayer(kLayerABytes, out.cells);
    readLayer(kLayerEBytes, out.wallE);
    readLayer(kLayerGBytes, out.wallG);
    auto readBytes = [&](size_t offset, std::vector<uint8_t>& dst) {
        dst.assign(raw.begin() + offset, raw.begin() + offset + kLayerCount);
    };
    readBytes(kLayerFBytes, out.wallFloorE);
    readBytes(kLayerHBytes, out.wallFloorG);
    readBytes(kLayerBBytes, out.floorHeight);
    readLayer(kLayerCBytes, out.ceilingValue);
    readBytes(kLayerDBytes, out.ceilingHeight);
    for (auto& v : out.cells) {
        if (v == 0) v = 1;
    }
    return true;
}
