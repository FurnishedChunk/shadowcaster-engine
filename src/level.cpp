#include "level.h"

#include <algorithm>

#include "castr.h"
#include "lib_archive.h"

static uint16_t rd16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }

bool Level::load(const LibArchive& lib, const std::string& levelName, std::string* err) {
    std::vector<uint8_t> m;
    if (!lib.read(levelName + ".map", m, err)) return false;
    if (m.size() < 13312) {
        if (err) *err = levelName + ".map is too small";
        return false;
    }
    name = levelName;
    for (int i = 0; i < 1024; ++i) {
        A[i] = rd16(&m[0x0000 + i * 2]);
        B[i] = m[0x0800 + i];
        C[i] = rd16(&m[0x0C00 + i * 2]);
        D[i] = m[0x1400 + i];
        E[i] = rd16(&m[0x1800 + i * 2]);
        F[i] = m[0x2000 + i];
        G[i] = rd16(&m[0x2400 + i * 2]);
        H[i] = m[0x2C00 + i];
        FL[i] = m[0x3000 + i];

        if (A[i] == 0) {
            A[i] = 1;
            C[i] = 1;
            B[i] = 0;
            D[i] = 200;
            FL[i] = 0x40;
        }
    }
    return true;
}

void Level::setFloorVars(const Catalogs& cat, int startflats) {
    static const char* names[12] = {"fanim_water", "fanim_bile",     "fanim_shock", "fanim_lava",
                                    "fanim_newlava", "fanim_lavaflow", "fanim_teleport", "fanim_acid",
                                    "fanim_quick",  "fanim_mud",       "fanim_newblood", "fanim_blood"};
    for (int i = 0; i < 12; ++i) {
        const int n = cat.find(names[i]);
        floorVar[i] = n < 0 ? -100000 : n - startflats;
    }
}

int Level::floorType(int x, int y) const {
    static const int types[12] = {3, 3, 11, 4, 4, 4, 6, 7, 8, 9, 3, 3};
    const int a = this->a(x, y);
    for (int i = 0; i < 12; ++i) {
        const int v = floorVar[i];
        const int span = (i == 6) ? 6 : 3;
        if (v <= a && a < v + span) return types[i];
    }
    return 1;
}

int Level::b(int x, int y) const {
    x = std::clamp(x, 0, 31);
    y = std::clamp(y, 0, 31);
    return B[y * 32 + x];
}

int Level::d(int x, int y) const {
    x = std::clamp(x, 0, 31);
    y = std::clamp(y, 0, 31);
    return D[y * 32 + x];
}

static int32_t mul16(int32_t a, int32_t b) { return static_cast<int32_t>((static_cast<int64_t>(a) * b) >> 16); }

static int32_t slopeHeight(const std::array<uint8_t, 1024>& layer, int shape, int32_t X, int32_t Y) {
    const int i = ((X >> 22) + (Y >> 22) * 32) & 1023;
    auto at = [&](int k) { return static_cast<int32_t>(layer[std::clamp(k, 0, 1023)]) << 16; };
    if (shape == 0) return at(i);
    int32_t b00 = at(i), b10 = at(i + 1), b01 = at(i + 32), b11 = at(i + 33);
    const int32_t u = (X & 0x3FFFFF) >> 6;
    const int32_t v = (Y & 0x3FFFFF) >> 6;
    if (shape == 1) {
        if (b00 == b10) return b00 + mul16(b01 - b00, v);
        return b00 + mul16(b10 - b00, u);
    }
    if (shape == 2) {
        if (u > v) b01 = b00 - (b10 - b00);
        else b10 = b00 + (b00 - b01);
    } else {
        if (0x10000 - v > u) b11 = b10 + (b10 - b00);
        else b00 = b10 - (b11 - b10);
    }
    const int32_t top = b00 + mul16(b10 - b00, u);
    const int32_t bottom = b01 + mul16(b11 - b01, u);
    return top + mul16(bottom - top, v);
}

int32_t Level::floorHeight(int32_t X, int32_t Y) const {
    const int i = ((X >> 22) + (Y >> 22) * 32) & 1023;
    return slopeHeight(B, FL[i] & 7, X, Y);
}

int32_t Level::ceilingHeight(int32_t X, int32_t Y) const {
    const int i = ((X >> 22) + (Y >> 22) * 32) & 1023;
    return slopeHeight(D, (FL[i] & 0x38) >> 3, X, Y);
}

bool Level::setTile(int x, int y, int kind, int value) {
    if (kind < 1 || kind > 4) return false;
    if (!inMap(x, y)) return true;
    std::array<uint16_t, 1024>* layer[4] = {&A, &C, &E, &G};
    (*layer[kind - 1])[y * 32 + x] = static_cast<uint16_t>(value);
    return true;
}

void Level::setFloorHeight(int x0, int x1, int y0, int y1, int h) {
    for (int x = x0; x <= x1; ++x)
        for (int y = y0; y <= y1; ++y) {
            const int i = y * 32 + x;
            if (i >= 0 && i < 1024) B[i] = static_cast<uint8_t>(h);
            else if (i >= 1024 && i < 2048) D[i - 1024] = static_cast<uint8_t>(h);
        }
}

void Level::addCeilingHeight(int x0, int x1, int y0, int y1, int h) {
    for (int x = x0; x <= x1; ++x)
        for (int y = y0; y <= y1; ++y) {
            const int i = y * 32 + x;
            if (i < 0 || i >= 1024) continue;
            if (h < 0 && -h > D[i]) h = -static_cast<int>(D[i]);
            D[i] = static_cast<uint8_t>(D[i] + h);
        }
}
