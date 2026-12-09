#include "lights.h"

#include <algorithm>

#include "resource_pack.h"

namespace {

const char* lightName(int kind) {
    static const char* const kNames[6] = {"lights", "foglites", "aqualite", "lights", "bloodlite", "bilelite"};
    return (kind >= 0 && kind < 6) ? kNames[kind] : nullptr;
}
}

bool loadLightTable(const std::string& dataDir, int lightKind, std::vector<uint8_t>& out, std::string* err) {
    const char* name = lightName(lightKind);
    if (!name) {
        if (err) *err = "unknown light kind: " + std::to_string(lightKind);
        return false;
    }
    ResourcePack hd;
    if (!hd.open(dataDir + "/HD_CASTR.DAT", err)) return false;
    const PackResource* res = hd.find(name);
    if (!res) {
        if (err) *err = std::string("light table not found: ") + name;
        return false;
    }
    std::vector<uint8_t> raw;
    if (!hd.read(*res, raw)) {
        if (err) *err = std::string("cannot read light table: ") + name;
        return false;
    }
    if (static_cast<int>(raw.size()) != kLightTableBytes) {
        if (err) *err = std::string("light table size is not 15104: ") + name;
        return false;
    }
    if (lightKind == 3) {

        const PackResource* gm = hd.find("goldmask");
        std::vector<uint8_t> mask;
        if (!gm || !hd.read(*gm, mask) || mask.size() < 256) {
            if (err) *err = "goldmask not found or too short";
            return false;
        }
        for (auto& b : raw) b = mask[b];
    }
    out = std::move(raw);
    return true;
}

int lightSegment(int i, int k) {
    if (k <= 0) return 0;
    const int seg = (kLightSteps * i) / k;
    return std::min(seg, kLightSteps - 1);
}
