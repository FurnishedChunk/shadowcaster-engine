
#pragma once
#include <cstdint>
#include <string>
#include <vector>

class LibArchive;
class Catalogs;
class Sprites;
struct Level;

struct Object {
    int number = 0;
    int cx = 0, cy = 0;
    uint8_t flags = 0;
    uint8_t zMode = 0;
    uint8_t w = 0, d = 0, h = 0;
    int sprite = -1;
};

class Objects {
public:
    static constexpr int kMax = 85;

    bool load(const LibArchive& lib, Catalogs& cat, const std::string& levelName, const Level& lv,
              Sprites& sprites, std::string* err);
    const std::vector<Object>& list() const { return list_; }
    const Sprites* sprites() const { return sprites_; }

private:
    std::vector<Object> list_;
    const Sprites* sprites_ = nullptr;
};
