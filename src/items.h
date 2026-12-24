
#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>

class Catalogs;
class Collision;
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
    int throwW = 0;
    int throwD = 0;
    int throwH = 0;
};

struct MoveBox {
    int x0 = 0, x1 = 0, y0 = 0, y1 = 0, z0 = 0, z1 = 0;
    int w = 0, d = 0, h = 0;
    int32_t X = 0, Y = 0, Z = 0;
    void ends();
};

struct Item {
    int kind = 5;
    int type = -1;
    int editorId = 0;
    int map = -1;
    int charges = 0;
    int angle = 0;
    int32_t speed = 0;
    int32_t fall = 0;
    MoveBox box;
    bool dev = false;
    bool devFree = false;
    int sprite = -1;

    int32_t X = 0, Y = 0, Z = 0;
};

class Items {
public:
    static constexpr int kMax = 200;

    Items() {
        for (auto& f : inv_) for (int& v : f) v = -1;
        for (auto& f : hands_) for (int& v : f) v = -1;
    }

    void reset() {
        items_.clear();
        for (auto& f : inv_) for (int& v : f) v = -1;
        for (auto& f : hands_) for (int& v : f) v = -1;
        cursor_ = -1;
        cursorNumber = 0;
        var79 = var80 = 0;
    }

    bool loadTypes(const std::string& path, std::string* err);

    void leaveMap(const Sprites& sprites);

    void rebuildHeld(Catalogs& cat, Sprites& sprites);

    void enterMap(int mapNum, bool firstVisit, const std::string& levelName, const LibArchive& lib, Catalogs& cat,
                  Sprites& sprites, Collision& col, const Level& lv);

    struct PickResult { bool reached = false; bool took = false; };
    PickResult pickUp(int item, int playerCellX, int playerCellY, Sprites& sprites, Collision& col);

    bool pickable(int item) const;

    void drop(int item, int x, int y, Sprites& sprites, Collision& col, const Level& lv);

    int findByEditor(int id) const;

    struct Thrower { int32_t x, y, z, eye; int angle16; };
    bool throwItem(int item, const Thrower& p, int mx, int my, int viewW, int viewH, Sprites& sprites, Collision& col,
                   const Level& lv);

    void tick(Sprites& sprites, Collision& col, const Level& lv);

    int& slot(int form, int i) { return inv_[form][i]; }
    int& hand(int form, int i) { return hands_[form][i]; }
    int slot(int form, int i) const { return inv_[form][i]; }
    int hand(int form, int i) const { return hands_[form][i]; }

    int32_t cursorNumber = 0;
    int32_t var79 = 0;
    int32_t var80 = 0;
    void setItemStart(int pic) { itemStart_ = pic; }
    int32_t numberOf(int item) const { return handPic(item) - itemStart_; }

    int& cursorRef() { return cursor_; }
    int cursor() const { return cursor_; }

    int handPic(int item) const;
    int floorPic(int item) const;
    const ItemType* typeOf(int item) const;
    Item& at(int i) { return items_[i]; }
    const Item& at(int i) const { return items_[i]; }
    int count() const { return static_cast<int>(items_.size()); }
    int currentMap() const { return map_; }

    const std::vector<ItemType>& types() const { return types_; }

    int create(int t, Sprites& sprites, bool dev = true);

    int spawn(int id, int charges, int32_t X, int32_t Y, int32_t Z, Sprites& sprites, Collision& col);

    int clearHeld(int form);

private:
    std::vector<ItemType> types_;
    std::vector<Item> items_;
    int cursor_ = -1;
    int itemStart_ = 0;
    int inv_[7][8];
    int hands_[7][2];
    int map_ = -1;
    void newSprite(int item, Sprites& sprites);

    bool tryMove(MoveBox& b, int dir, int32_t speed, int32_t updown, const Collision& col, const Level& lv) const;
};
