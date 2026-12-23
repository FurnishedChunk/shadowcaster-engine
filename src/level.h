
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

class LibArchive;
class Catalogs;

struct Level {
    std::string name;
    std::array<uint16_t, 1024> A{}, C{}, E{}, G{}, FL{};
    std::array<uint8_t, 1024> B{}, D{}, F{}, H{};

    int floorVar[12] = {};

    bool load(const LibArchive& lib, const std::string& levelName, std::string* err);
    void setFloorVars(const Catalogs& cat, int startflats);

    bool setTile(int x, int y, int kind, int value);

    void setFloorHeight(int x0, int x1, int y0, int y1, int h);

    void addCeilingHeight(int x0, int x1, int y0, int y1, int h);

    static bool inMap(int x, int y) { return x >= 0 && y >= 0 && x < 32 && y < 32; }
    uint16_t a(int x, int y) const { return inMap(x, y) ? A[y * 32 + x] : 0; }
    uint16_t c(int x, int y) const { return inMap(x, y) ? C[y * 32 + x] : 0; }
    uint16_t e(int x, int y) const { return inMap(x, y) ? E[y * 32 + x] : 0; }
    uint16_t g(int x, int y) const { return inMap(x, y) ? G[y * 32 + x] : 0; }
    uint16_t fl(int x, int y) const { return inMap(x, y) ? FL[y * 32 + x] : 0; }
    int b(int x, int y) const;
    int d(int x, int y) const;
    int f(int x, int y) const { return inMap(x, y) ? F[y * 32 + x] : 0; }
    int h(int x, int y) const { return inMap(x, y) ? H[y * 32 + x] : 0; }
    bool solid(int x, int y) const { return !inMap(x, y) || A[y * 32 + x] == 1; }

    int32_t floorHeight(int32_t X, int32_t Y) const;
    int32_t ceilingHeight(int32_t X, int32_t Y) const;

    int floorType(int x, int y) const;
};
