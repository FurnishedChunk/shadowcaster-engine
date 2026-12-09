
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "assets.h"

struct SkyPics {
    static constexpr int kW = 256, kH = 100;
    std::vector<uint8_t> left;
    std::vector<uint8_t> right;
};

bool loadSkyPics(const std::string& dataDir, SkyPics& out, std::string* err);

void drawSky(uint32_t* pixels, int w, int h, const Palette& pal, const SkyPics& sky, int dir);

void drawFog(uint32_t* pixels, int w, int h, const Palette& pal, uint8_t index);

struct SkyStyle {
    bool outdoor = true;
    int lightKind = 0;
    uint8_t fill = 1;
    const SkyPics* pics = nullptr;
    int dir = 0;
};

struct LevelLight {
    bool outdoor;
    int lightKind;
};
LevelLight levelLight(const std::string& name);

uint8_t fillForLight(int lightKind);
