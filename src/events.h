
#pragma once
#include <array>
#include <cstdint>

struct Event;
using EventHandler = void (*)(Event& ev, void* ctx);

struct Event {
    int32_t kind = 0;
    int32_t count = 0;
    int32_t v09 = 0, v0D = 0, v11 = 0;
    int32_t v15 = 0;
    std::array<int32_t, 8> args{};
    EventHandler handler = nullptr;
    void* owner = nullptr;
};

class EventTable {
public:
    static constexpr int kMax = 400;

    Event* acquire();

    void release(Event* ev);

    void run(void* ctx);

    void clearAll();

    int used() const { return used_; }

    Event& at(int i) { return ev_[i]; }
    const Event& at(int i) const { return ev_[i]; }
    void setUsed(int n) { used_ = n; }

private:
    std::array<Event, kMax> ev_{};
    int used_ = 0;
};
