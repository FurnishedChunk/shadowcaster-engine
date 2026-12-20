
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class LibArchive;
class EventTable;
struct Event;

class Scripts {
public:
    struct Cond {
        int lhs = 0;
        bool rhsConst = false;
        int32_t rhsValue = 0;
        int rhs = 0;
        int op = 0;
    };
    struct Action {
        int cmd = 0;
        std::vector<int32_t> args;
    };
    struct Script {
        std::vector<Cond> conds;
        std::vector<Action> acts;
        uint8_t mark = 0;
    };

    std::function<int32_t(int)> readVar;
    std::function<void(int, int32_t)> writeVar;
    std::function<bool(int, const std::vector<int32_t>&, Event&)> command;

    bool load(const LibArchive& lib, const std::string& levelName, EventTable& events, bool registerEach,
              std::string* err);

    void clearCounters() { counters_.fill(0); }

    void clearVars() { vars_.fill(0); }

    int32_t get(int n) const;
    void set(int n, int32_t v);

    const std::vector<Script>& list() const { return list_; }

private:
    static void eventHandler(Event& e, void* ctx);
    static void counterHandler(Event& e, void* ctx);
    void run(Event& e);
    bool builtin(int cmd, const std::vector<int32_t>& args);

    std::vector<Script> list_;
    std::array<int32_t, 59> vars_{};
    std::array<int32_t, 5> counters_{};
    EventTable* events_ = nullptr;
};
