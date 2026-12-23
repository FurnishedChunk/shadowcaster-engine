
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "events.h"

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

    int findByEditor(int id) const;

    void startObelisk(int idx, EventTable& events);

    void remove(int idx);
    void setEvents(EventTable* ev) { events_ = ev; }

    void createMorphObject(const Level& lv);
    int morphObject() const { return morph_; }
    void setHitFlag(int idx) { list_[idx].flags |= 0x10; }

    struct Saved {
        bool used = false;
        int pic = 0;
        int32_t X = 0, Y = 0, Z = 0;
        uint8_t dirs = 0;
        uint8_t flags = 0;
    };
    std::vector<Saved> saveState() const;
    void restoreState(const std::vector<Saved>& s);

    static EventHandler obeliskHandler();
    void* eventOwner() { return this; }

private:
    std::vector<Object> list_;
    Sprites* sprites_ = nullptr;
    Catalogs* cat_ = nullptr;
    EventTable* events_ = nullptr;
    int morph_ = -1;
    void loadPic(int pic);
    static void obeliskTick(Event& e, void* ctx);
};
