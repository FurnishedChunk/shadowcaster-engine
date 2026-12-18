
#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>

class Catalogs;
class LibArchive;
struct Level;
class Sprites;

struct ItemType {
    int id = 0;
    std::string name;
    int pic = 0;
    int floorOff = 0;
    int handOff = 0;
    int count = 0;
    int consume = 0;
    int use = 0;
    int power = 0;
    int flags = 0;
};

struct Item {
    bool used = false;
    int type = -1;
    int editorId = 0;
    int map = -1;
    int charges = 0;
    int cellX = 0, cellY = 0;
    int32_t posX = 0, posY = 0;
    int32_t z = 0;
    int sprite = -1;
};

class Items {
public:
    static constexpr int kMax = 200;

    bool loadTypes(const std::string& path, std::string* err);

    bool enterMap(int mapNum, const std::string& levelName, const LibArchive& lib, Catalogs& cat, Sprites& sprites,
                  const Level& lv, std::string* err);

    void placeFloor(int mapNum, Catalogs& cat, Sprites& sprites, const Level& lv);

    struct PickResult { bool reached = false; bool took = false; };
    PickResult pickUp(int item, int playerCellX, int playerCellY, Sprites& sprites);

    void drop(int item, int x, int y, int mapNum, Catalogs& cat, Sprites& sprites, const Level& lv);

    int& slot(int form, int i) { return inv_[form][i]; }
    int& hand(int form, int i) { return hands_[form][i]; }
    int slot(int form, int i) const { return inv_[form][i]; }
    int hand(int form, int i) const { return hands_[form][i]; }

    int& cursorRef() { return cursor_; }

    int handPic(int item) const;
    const ItemType* typeOf(int item) const;
    Item& at(int i) { return items_[i]; }
    const Item& at(int i) const { return items_[i]; }
    int count() const { return static_cast<int>(items_.size()); }
    int cursor() const { return cursor_; }

private:
    std::vector<ItemType> types_;
    std::vector<Item> items_;
    std::set<int> visited_;
    int cursor_ = -1;
    int inv_[7][8];
    int hands_[7][2];
public:
    Items() {
        for (auto& f : inv_) for (int& v : f) v = -1;
        for (auto& f : hands_) for (int& v : f) v = -1;
    }
private:
    void placeOne(int item, Catalogs& cat, Sprites& sprites, const Level& lv);
};
