
#pragma once
#include <cstdint>
#include <string>
#include <vector>

class LibArchive;
class Catalogs;
class EventTable;
class Collision;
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
    const std::vector<Door>& list() const { return list_; }

    bool use(int idx, const Player& player, const Collision& col, EventTable& events, const char** message);

    bool startOpen(int idx, EventTable& events, const char** message);
    bool startClose(int idx, EventTable& events);

private:
    std::vector<Door> list_;
    int firstdoor_ = -1;
};
