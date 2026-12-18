#include "items.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

#include "castr.h"
#include "level.h"
#include "lib_archive.h"
#include "sprites.h"

namespace {
int32_t rd32(const uint8_t* p) {
    return static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24));
}
int16_t rd16(const uint8_t* p) { return static_cast<int16_t>(p[0] | (p[1] << 8)); }
uint16_t ru16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
constexpr size_t kTypeSize = 178;
constexpr size_t kItmSize = 42;
constexpr int kTypeMaxRecords = 67;
constexpr int kTypeSearch = 66;
}

bool Items::loadTypes(const std::string& path, std::string* err) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (err) *err = "Error opening file itemtype.nfo in LoadItems().";
        return false;
    }
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const size_t n = data.size() / kTypeSize;
    if (n > static_cast<size_t>(kTypeMaxRecords)) {
        if (err) *err = "Exceeded maximum number of archItems in LoadItems.";
        return false;
    }
    types_.clear();
    for (size_t i = 0; i < n; ++i) {
        const uint8_t* r = data.data() + i * kTypeSize;
        ItemType t;
        t.id = ru16(r + 0x00);
        std::string name;
        for (int k = 0; k < 20 && r[0x0C + k] != 0; ++k) name += static_cast<char>(r[0x0C + k]);
        t.name = name;
        t.pic = rd32(r + 0x34);
        t.count = rd32(r + 0x38);
        t.consume = rd32(r + 0x3C);
        t.floorOff = rd32(r + 0x92);
        t.handOff = rd32(r + 0x96);
        t.use = rd32(r + 0x9A);
        t.power = rd32(r + 0x9E) & 0xFF;
        t.flags = r[0x59];
        types_.push_back(t);
    }
    return true;
}

const ItemType* Items::typeOf(int item) const {
    if (item < 0 || item >= count()) return nullptr;
    const int t = items_[item].type;
    return t >= 0 && t < static_cast<int>(types_.size()) ? &types_[t] : nullptr;
}

bool Items::enterMap(int mapNum, const std::string& levelName, const LibArchive& lib, Catalogs& cat,
                     Sprites& sprites, const Level& lv, std::string* err) {
    (void)err;
    if (!visited_.count(mapNum)) {
        visited_.insert(mapNum);
        std::vector<uint8_t> data;
        if (lib.read(levelName + ".itm", data, nullptr)) {
            const size_t n = data.size() / kItmSize;
            for (size_t i = 0; i < n; ++i) {
                const uint8_t* r = data.data() + i * kItmSize;
                const int32_t typeId = rd32(r + 0x18);
                int t = -1;
                const int searchN = std::min<int>(kTypeSearch, static_cast<int>(types_.size()));
                for (int k = 0; k < searchN; ++k)
                    if (types_[k].id != 0 && types_[k].id == typeId) {
                        t = k;
                        break;
                    }
                if (t < 0) {
                    std::fprintf(stderr, "Didn't find item archetype %d in LoadCellItems.\n", typeId);
                    std::exit(1);
                }
                const int32_t num = rd32(r + 0x1C);
                for (int k = 0; k < num; ++k) {
                    if (static_cast<int>(items_.size()) >= kMax) {
                        std::fprintf(stderr, "Out of Specific Items. Please redim.\n");
                        std::exit(1);
                    }
                    Item it;
                    it.used = true;
                    it.type = t;
                    it.editorId = rd16(r + 0x00);
                    it.map = mapNum;
                    it.charges = rd32(r + 0x20);
                    it.cellX = rd32(r + 0x0C);
                    it.cellY = rd32(r + 0x10);
                    it.posX = rd16(r + 0x24);
                    it.posY = rd16(r + 0x26);
                    it.z = rd16(r + 0x28);
                    items_.push_back(it);
                }
            }
        }
    }
    placeFloor(mapNum, cat, sprites, lv);
    return true;
}

void Items::placeFloor(int mapNum, Catalogs& cat, Sprites& sprites, const Level& lv) {

    for (Item& it : items_) it.sprite = -1;
    for (int i = 0; i < count(); ++i)
        if (items_[i].map == mapNum) placeOne(i, cat, sprites, lv);
}

void Items::placeOne(int item, Catalogs& cat, Sprites& sprites, const Level& lv) {
    Item& it = items_[item];
    const ItemType* t = typeOf(item);
    if (!t) return;

    const int num = t->pic + t->floorOff;
    cat.get(num);
    sprites.markLoaded(num);
    const int idx = sprites.acquire();
    SpriteFrame& f = sprites.at(idx);
    f.pic = num;
    f.dirs = 0;
    f.angle = 0;
    f.owner = item;

    f.X = (it.cellX * 64 + it.posX) * 65536;
    f.Y = (it.cellY * 64 + it.posY) * 65536;
    f.Z = lv.floorHeight(f.X, f.Y) + it.z;
    it.sprite = idx;
}

Items::PickResult Items::pickUp(int item, int playerCellX, int playerCellY, Sprites& sprites) {
    PickResult r;
    Item& it = items_[item];
    const int dx = it.cellX - playerCellX, dy = it.cellY - playerCellY;
    r.reached = dx * dx + dy * dy < 4;
    if (!r.reached || cursor_ >= 0) return r;

    if (it.sprite >= 0) sprites.release(it.sprite);
    it.sprite = -1;
    it.map = -1;
    it.posX = it.posY = 0;
    it.z = 0;

    cursor_ = item;
    r.took = true;
    return r;
}

int Items::handPic(int item) const {
    const ItemType* t = typeOf(item);
    return t ? t->pic + t->handOff : -1;
}

void Items::drop(int item, int x, int y, int mapNum, Catalogs& cat, Sprites& sprites, const Level& lv) {
    Item& it = items_[item];
    it.map = mapNum;
    it.cellX = x >> 6;
    it.cellY = y >> 6;
    it.posX = x - it.cellX * 64;
    it.posY = y - it.cellY * 64;
    it.z = 0x9F00;
    if (it.sprite >= 0) sprites.release(it.sprite);
    placeOne(item, cat, sprites, lv);
}
