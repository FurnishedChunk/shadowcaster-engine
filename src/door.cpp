#include "door.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "castr.h"
#include "collide.h"
#include "events.h"
#include "level.h"
#include "lib_archive.h"
#include "player.h"

namespace {
int32_t rd32(const uint8_t* p) { return static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24)); }
int16_t rd16(const uint8_t* p) { return static_cast<int16_t>(p[0] | (p[1] << 8)); }

struct DoorTickCtx {
    Doors* doors;
    EventTable* events;
};

void openTick(Event& e, void*) {
    auto* c = static_cast<DoorTickCtx*>(e.owner);
    Door& d = const_cast<Door&>(c->doors->list()[e.v15]);
    if (d.state & kDoorOpening) d.width -= 1.0;
    if (d.width <= 5.0) {
        d.width = 5.0;
        d.state = static_cast<uint8_t>((d.state | kDoorOpen) & ~(kDoorClosed | kDoorOpening));
        c->events->release(&e);
    }
}

void closeTick(Event& e, void*) {
    auto* c = static_cast<DoorTickCtx*>(e.owner);
    Door& d = const_cast<Door&>(c->doors->list()[e.v15]);
    if (d.state & kDoorClosing) d.width += 1.0;
    if (d.width >= 64.0) {
        d.width = 64.0;
        d.state = static_cast<uint8_t>((d.state | kDoorClosed) & ~(kDoorOpen | kDoorClosing));
        c->events->release(&e);
    }
}

DoorTickCtx g_ctx{};
}

bool Doors::load(const LibArchive& lib, Catalogs& cat, const std::string& levelName, int startwalls, Level& lv,
                 std::string* err) {
    list_.clear();
    firstdoor_ = cat.find("firstdoor");
    std::vector<uint8_t> data;
    if (!lib.read(levelName + ".dor", data, nullptr)) return true;
    if (firstdoor_ < 0) {
        if (err) *err = "not found in the catalogs: firstdoor";
        return false;
    }
    const size_t n = data.size() / 52;
    for (size_t i = 0; i < n; ++i) {
        if (list_.size() >= 23) {
            std::fprintf(stderr, "Out of Doors. Please redim.\n");
            std::exit(1);
        }
        const uint8_t* r = data.data() + i * 52;
        Door d;
        d.number = rd16(r + 0x00);
        d.yDir = r[0x0C] == 0;
        d.pic = rd32(r + 0x21);
        d.cx = rd32(r + 0x28);
        d.cy = rd32(r + 0x2C);
        const bool startsClosed = r[0x25] != 0;
        const bool locked = r[0x26] != 0;

        const int item = firstdoor_ + d.pic;
        const std::vector<uint8_t>* pic = cat.get(item);
        const size_t size = pic ? pic->size() : 0;
        d.height = size >= 130 ? static_cast<int>((size - 130) / 64) : 0;
        d.texValue = item - startwalls;
        d.width = 64.0;
        d.state = static_cast<uint8_t>((locked ? kDoorLocked : 0) | (startsClosed ? kDoorClosed : kDoorOpen) |
                                       (d.yDir ? kDoorAlongY : kDoorAlongX));
        d.transparent = true;
        if (Level::inMap(d.cx, d.cy)) lv.FL[d.cy * 32 + d.cx] |= 0x80;
        list_.push_back(d);
    }
    return true;
}

int Doors::find(int cx, int cy) const {
    for (size_t i = 0; i < list_.size(); ++i)
        if (list_[i].cx == cx && list_[i].cy == cy) return static_cast<int>(i);
    return -1;
}

bool Doors::startOpen(int idx, EventTable& events, const char** message) {
    Door& d = list_[idx];
    if ((d.state & kDoorClosed) && !(d.state & (kDoorLocked | kDoorOpening))) {
        d.state |= kDoorOpening;
        Event* e = events.acquire();
        if (e) {
            e->kind = 7;
            e->count = 0;
            e->v09 = 0;
            e->v0D = 0;
            e->v15 = idx;
            g_ctx = {this, &events};
            e->owner = &g_ctx;
            e->handler = openTick;
        }

        return true;
    }

    if ((d.state & kDoorLocked) && !(d.state & kDoorOpening) && d.pic != 11 && d.pic != 12) {
        if (message) *message = "It's locked.";
    }
    return false;
}

bool Doors::startClose(int idx, EventTable& events) {
    Door& d = list_[idx];
    if (!(d.state & kDoorOpen) || (d.state & kDoorClosing)) return false;
    d.state |= kDoorClosing;
    Event* e = events.acquire();
    if (e) {
        e->kind = 7;
        e->count = 0;
        e->v09 = 0;
        e->v0D = 0;
        e->v15 = idx;
        g_ctx = {this, &events};
        e->owner = &g_ctx;
        e->handler = closeTick;
    }

    return true;
}

bool Doors::use(int idx, const Player& player, const Collision& col, EventTable& events, const char** message) {
    const Door& d = list_[idx];
    const int px = player.x >> 22, py = player.y >> 22;
    const int dx = px - d.cx, dy = py - d.cy;
    if (dx * dx + dy * dy >= 2) return false;

    var84 = d.number;
    if (!(d.state & kDoorOpen)) {
        if (!(d.state & kDoorClosed)) return false;
        startOpen(idx, events, message);
        return true;
    }

    if (col.hasOtherThings(d.cx, d.cy)) return false;
    if (px == d.cx && py == d.cy) return false;
    startClose(idx, events);
    return true;
}

int Doors::findByEditor(int id) const {
    for (size_t i = 0; i < list_.size(); ++i)
        if (list_[i].number == id) return static_cast<int>(i);
    char buf[80];
    std::snprintf(buf, sizeof buf, "Door Editor ID %d exceeds number of DOORS in game.", id);
    std::fprintf(stderr, "%s\n", buf);
    std::exit(1);
}

std::vector<Doors::Saved> Doors::saveState() const {
    std::vector<Saved> v;
    for (const Door& d : list_) v.push_back({d.state, d.width});
    return v;
}

void Doors::restoreState(const std::vector<Saved>& s) {
    for (size_t i = 0; i < list_.size() && i < s.size(); ++i) {
        list_[i].state = s[i].state;
        list_[i].width = s[i].width;
    }
}

EventHandler Doors::openHandler() { return openTick; }
EventHandler Doors::closeHandler() { return closeTick; }

void* Doors::eventOwner(EventTable& events) {
    g_ctx = {this, &events};
    return &g_ctx;
}
