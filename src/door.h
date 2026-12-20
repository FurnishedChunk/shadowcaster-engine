
#pragma once
#include <cstdint>
#include <string>
#include <vector>

class LibArchive;
class Catalogs;
class EventTable;
class Collision;
struct Event;
using EventHandler = void (*)(Event& ev, void* ctx);
struct Level;
struct Player;

struct Door {
    int number = 0;
    int cx = 0, cy = 0;
    bool yDir = false;
    bool transparent = true;
    int pic = 0;
    int texValue = 0;
    int height = 0;
    double width = 64.0;
    uint8_t state = 0;
};

enum : uint8_t {
    kDoorLocked = 0x01, kDoorOpen = 0x02, kDoorOpening = 0x04, kDoorClosed = 0x08,
    kDoorClosing = 0x10, kDoorAlongX = 0x40, kDoorAlongY = 0x80,
};

class Doors {
public:

    bool load(const LibArchive& lib, Catalogs& cat, const std::string& levelName, int startwalls, Level& lv,
              std::string* err);
    int find(int cx, int cy) const;

    int findByEditor(int id) const;
    void setLocked(int idx, bool on) {
        if (on) list_[idx].state |= kDoorLocked;
        else list_[idx].state &= static_cast<uint8_t>(~kDoorLocked);
    }
    const std::vector<Door>& list() const { return list_; }

    bool use(int idx, const Player& player, const Collision& col, EventTable& events, const char** message);

    bool startOpen(int idx, EventTable& events, const char** message);
    bool startClose(int idx, EventTable& events);

    struct Saved {
        uint8_t state;
        double width;
    };
    std::vector<Saved> saveState() const;
    void restoreState(const std::vector<Saved>& s);

    static EventHandler openHandler();
    static EventHandler closeHandler();
    void* eventOwner(EventTable& events);

private:
    std::vector<Door> list_;
public:
    int32_t var84 = 0;
private:
    int firstdoor_ = -1;
};
