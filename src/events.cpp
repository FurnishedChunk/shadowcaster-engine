#include "events.h"

#include <cstdio>
#include <cstdlib>

Event* EventTable::acquire() {
    if (used_ >= kMax) {
        std::fprintf(stderr, "Out of events. Please redim MAXEVENTS.\n");
        std::exit(1);
    }
    ++used_;

    for (int i = 0; i < used_ && i < kMax; ++i) {
        if (ev_[i].kind == 0) {
            ev_[i].kind = 2;
            return &ev_[i];
        }
    }
    return nullptr;
}

void EventTable::release(Event* ev) {
    int seen = 0;
    for (int i = 0; i < kMax && seen < used_; ++i) {
        if (ev_[i].kind == 0) continue;
        ++seen;
        if (&ev_[i] == ev) {
            ev_[i].kind = 0;
            ev_[i].count = 0;
            ev_[i].v15 = 0;
            ev_[i].owner = nullptr;
            break;
        }
    }
    if (used_ > 0) --used_;
}

void EventTable::run(void* ctx) {
    int seen = 0;
    for (int i = 0; i < kMax; ++i) {
        if (seen >= used_) break;
        if (ev_[i].kind == 0) continue;
        ++seen;
        if (ev_[i].handler) ev_[i].handler(ev_[i], ctx);
    }
}

void EventTable::clearAll() {
    for (Event& e : ev_) {
        e.kind = 0;
        e.count = 0;
        e.v15 = 0;
        e.owner = nullptr;
    }
    used_ = 0;
}
