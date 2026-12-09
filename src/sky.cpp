#include "sky.h"

#include <algorithm>

#include "resource_pack.h"
#include "rle0.h"

namespace {

bool readSkyPic(const ResourcePack& pack, const char* name, std::vector<uint8_t>& out, std::string* err) {
    const PackResource* res = pack.find(name);
    if (!res) {
        if (err) *err = std::string("sky picture not found: ") + name;
        return false;
    }
    std::vector<uint8_t> raw, dec;
    if (!pack.read(*res, raw)) {
        if (err) *err = std::string("cannot read sky picture: ") + name;
        return false;
    }
    const std::vector<uint8_t>* src = &raw;
    if (res->flags == 1) {
        if (!rle0Decode(raw, dec, err)) return false;
        src = &dec;
    }
    const size_t need = 8 + static_cast<size_t>(SkyPics::kW) * SkyPics::kH;
    if (src->size() < need) {
        if (err) *err = std::string("sky picture too short: ") + name;
        return false;
    }
    out.assign(src->begin() + 8, src->begin() + static_cast<long>(need));
    return true;
}
}

bool loadSkyPics(const std::string& dataDir, SkyPics& out, std::string* err) {
    ResourcePack hd;
    if (!hd.open(dataDir + "/HD_CASTR.DAT", err)) return false;
    return readSkyPic(hd, "sky", out.left, err) && readSkyPic(hd, "sky1", out.right, err);
}

void drawSky(uint32_t* pixels, int w, int h, const Palette& pal, const SkyPics& sky, int dir) {
    if (sky.left.empty() || sky.right.empty()) return;

    const int P = 2 * (255 - (dir & 255));

    const int rows = std::min(SkyPics::kH, h);
    const int srcTop = SkyPics::kH - rows;
    for (int x = 0; x < w; ++x) {
        const int p = (P + x) % 511;
        for (int y = 0; y < rows; ++y) {
            const int sy = srcTop + y;
            const uint8_t idx = p < 255 ? sky.left[sy * SkyPics::kW + p]
                                        : sky.right[sy * SkyPics::kW + (p - 255)];
            const uint8_t* c = pal.rgb[idx];
            pixels[y * w + x] = (static_cast<uint32_t>(c[0]) << 16) | (static_cast<uint32_t>(c[1]) << 8) | c[2];
        }
    }
}

void drawFog(uint32_t* pixels, int w, int h, const Palette& pal, uint8_t index) {
    const int rows = std::min(SkyPics::kH, h);
    const uint8_t* c = pal.rgb[index];
    const uint32_t px = (static_cast<uint32_t>(c[0]) << 16) | (static_cast<uint32_t>(c[1]) << 8) | c[2];
    std::fill(pixels, pixels + static_cast<size_t>(rows) * w, px);
}

LevelLight levelLight(const std::string& name) {

    static const struct { const char* name; int kind; } kKinds[] = {
        {"ruinsb", 1}, {"ruinawat", 2}, {"ruinbwat", 2}, {"watercan", 2}, {"waterobe", 2}, {"vestebld", 4},
    };
    LevelLight out{false, 0};
    if (name == "ruinsa" || name == "ruinsb") out.outdoor = true;
    for (const auto& k : kKinds) {
        if (name == k.name) out.lightKind = k.kind;
    }
    return out;
}

uint8_t fillForLight(int lightKind) {

    switch (lightKind) {
        case 1: return 13;
        case 2: return 138;
        case 4: return 0x52;
        case 5: return 117;
        default: return 1;
    }
}
