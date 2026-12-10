
#pragma once

#include "sky.h"

#include <cstdint>
#include <string>

#include <map>
#include <vector>

#include "assets.h"
#include "doors.h"
#include "pick.h"
#include "tilemap.h"

struct Player {
    double x = 0.0;
    double y = 0.0;
    double angle = 0.0;
    double eyeOffset = 38.0;
};

Player fixedStartPlayer();

constexpr double kEyeOffset = 38.0;
constexpr double kCeilingMargin = 12.42;

double eyeHeight(const TileMap& map, const Player& player);

constexpr double kPlayerHalf = 17.0 / 64.0;

bool canOccupy(const TileMap& map, double x, double y, double half, const std::vector<Door>* doors = nullptr);

struct RayHit {
    int side = 0;
    uint16_t edgeValue = 0;
    int edgeX = 0, edgeY = 0;
    double perpDist = 1.0;
};

constexpr double kFovPlane = 1.0;

RayHit castRay(const TileMap& map, double px, double py, double rayX, double rayY);

std::string describeCenterHit(const TileMap& map, const Player& player);

void renderFrame(const TileMap& map, const Player& player, uint32_t* pixels, int w, int h,
                 const Palette* pal = nullptr, const WallSet* walls = nullptr,
                 const std::vector<Door>* doors = nullptr, const FlatSet* flats = nullptr,
                 const std::map<uint32_t, WallTexture>* doorArts = nullptr,
                 const SkyStyle* style = nullptr,
                 std::vector<double>* depthOut = nullptr,
                 std::vector<PickPixel>* pick = nullptr,
                 const std::vector<uint8_t>* light = nullptr,
                 int lightRange = 384,
                 bool hideUntextured = false);
