
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "assets.h"
#include "items.h"
#include "pick.h"
#include "raycaster.h"
#include "tilemap.h"

struct MapObject {
    uint32_t pic = 0;
    uint8_t flags = 0;
    uint8_t heightMode = 0;
    uint8_t dirCount = 0;
    int cellX = 0, cellY = 0;
    double x = 0, y = 0;
    double z = 0;
};

struct SpriteSet {
    std::map<uint32_t, std::vector<uint8_t>> byPic;

    const std::vector<uint8_t>* get(uint32_t pic) const {
        auto it = byPic.find(pic);
        return it != byPic.end() ? &it->second : nullptr;
    }
};

bool loadLevelSprites(const std::string& dataDir, const std::string& levelName,
                      std::vector<MapObject>& objs, SpriteSet& set, std::string* err);

constexpr uint32_t kHdItemKeyBase = 0x40000000u;
bool loadItemPictures(const std::string& dataDir, const std::vector<struct ItemType>& types,
                      SpriteSet& floorSet, std::map<int, std::vector<uint8_t>>& icons, std::string* err);

int viewDirection(double angle);

void drawSprites(uint32_t* pixels, int w, int h, const Palette* pal, const TileMap& map, const Player& player,
                 const std::vector<MapObject>& objs, const SpriteSet& set,
                 const std::vector<double>& wallDepth, std::vector<PickPixel>* pick = nullptr);
