#include "scripts.h"

#include <cstdio>
#include <cstdlib>

#include "events.h"
#include "lib_archive.h"

namespace {

[[noreturn]] void die(const char* text) {
    std::fprintf(stderr, "%s\n", text);
    std::exit(1);
}

bool hasVar(int n) {
    if (n < 0 || n > 100) return false;
    if (n == 64) return false;
    if (n >= 91 && n <= 99) return false;
    return true;
}

void lookUp(int n) {
    if (n > 100) {
        char buf[64];
        std::snprintf(buf, sizeof buf, "Look Up Cond - Bad Condition Value: %d.", n);
        die(buf);
    }
    if (n != 65 && !hasVar(n)) die("Invalid Script Data Encountered.");
}
}

bool Scripts::load(const LibArchive& lib, const std::string& levelName, EventTable& events, bool registerEach,
                   std::string* err) {
    list_.clear();
    events_ = &events;
    std::vector<uint8_t> d;
    if (!lib.read(levelName + ".scr", d, err)) return false;
    size_t p = 0;
    auto u8 = [&]() -> int { return p < d.size() ? d[p++] : 0; };
    auto u16 = [&]() -> int {
        const int lo = u8();
        return lo | (u8() << 8);
    };
    auto i32 = [&]() -> int32_t {
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(u8()) << (8 * i);
        return static_cast<int32_t>(v);
    };

    if (p + 2 > d.size()) return true;
    int v = u16();
    while (true) {
        Script s;

        while ((v & 0x8000) == 0) {
            Cond c;
            c.lhs = v;
            lookUp(c.lhs);
            const int op = u8();
            if ((op & 0x7F) > 6) die("Invalid Script Data Encountered");
            c.op = op & 0x7F;
            c.rhsConst = (op & 0x80) != 0;
            if (c.rhsConst) {
                c.rhsValue = i32();
            } else {
                c.rhs = u16();
                lookUp(c.rhs);
            }
            s.conds.push_back(c);
            v = u16();
        }

        int b0 = 0, b1 = 0;
        while (true) {
            Action a;
            a.cmd = v & 0x7FFF;
            if (a.cmd - 1 > 43) die("ERROR (Look Up Func) - Bad Funcition Value.");
            const int argc = u8();
            for (int i = 0; i < argc; ++i) a.args.push_back(i32());
            s.acts.push_back(std::move(a));

            b0 = u8();
            b1 = u8();
            v = b0 | (b1 << 8);
            if ((v & 0x8000) == 0) break;
        }

        s.mark = static_cast<uint8_t>(b0);
        list_.push_back(std::move(s));
        const int num = static_cast<int>(list_.size()) - 1;
        if (registerEach) {

            Event* e = events.acquire();
            if (e) {
                e->kind = 5;
                e->count = 0;
                e->v09 = num;
                e->owner = this;
                e->handler = &Scripts::eventHandler;
            }
        }
        if (p >= d.size()) break;

        v = b1 + u8();
    }
    return true;
}

int32_t Scripts::get(int n) const {
    if (n >= 0 && n <= 58) return vars_[n];
    if (n >= 73 && n <= 77) return counters_[n - 73];
    return readVar ? readVar(n) : 0;
}

void Scripts::set(int n, int32_t v) {
    if (n >= 0 && n <= 58) {
        vars_[n] = v;
        return;
    }
    if (n >= 73 && n <= 77) {
        counters_[n - 73] = v;
        return;
    }
    if (writeVar) writeVar(n, v);
}

void Scripts::eventHandler(Event& e, void* ) {
    static_cast<Scripts*>(e.owner)->run(e);
}

void Scripts::run(Event& e) {
    const int num = e.v09;
    if (num < 0 || num >= static_cast<int>(list_.size())) return;

    const Script s = list_[num];

    for (const Cond& c : s.conds) {
        const int32_t l = get(c.lhs);
        const int32_t r = c.rhsConst ? c.rhsValue : get(c.rhs);
        bool ok = true;
        switch (c.op) {
            case 1: ok = l >= r; break;
            case 2: ok = l <= r; break;
            case 3: ok = l == r; break;
            case 4: ok = l != r; break;
            default: break;
        }
        if (!ok) return;
    }

    for (const Action& a : s.acts) {
        if (a.cmd == 10) {

            if (command) command(10, a.args, e);
            return;
        }
        if (a.cmd == 41) {

            events_->release(&e);
            if (command) command(41, a.args, e);
            return;
        }
        if (!builtin(a.cmd, a.args) && command) command(a.cmd, a.args, e);
    }
    if (s.mark == 255) events_->release(&e);
}

bool Scripts::builtin(int cmd, const std::vector<int32_t>& a) {
    auto arg = [&](size_t i) -> int32_t { return i < a.size() ? a[i] : 0; };
    switch (cmd) {
        case 0:
            set(arg(0), get(arg(0)) + arg(1));
            return true;
        case 1:
            set(arg(0), arg(1) + arg(2));
            return true;
        case 2:
        case 3:
            set(arg(0), arg(1));
            return true;
        case 21: {
            const int n = arg(0);
            if (n < 1 || n > 5) return true;
            if (counters_[n - 1] == 0) {
                Event* e = events_->acquire();
                if (e) {
                    e->kind = 9;
                    e->count = 0;
                    e->v15 = n;
                    e->owner = this;
                    e->handler = &Scripts::counterHandler;
                }
                counters_[n - 1] = 0;
            } else {
                counters_[n - 1] = 0;
            }
            return true;
        }
        case 22: {
            const int n = arg(0);
            if (n >= 1 && n <= 5) counters_[n - 1] = 0;
            return true;
        }
        default:
            return false;
    }
}

void Scripts::counterHandler(Event& e, void* ) {
    Scripts* s = static_cast<Scripts*>(e.owner);
    const int n = e.v15;
    if (n >= 1 && n <= 5) ++s->counters_[n - 1];
}

void Scripts::saveLevel(std::vector<int32_t>& v5, std::vector<int32_t>& v6) const {
    v5.clear();
    v5.push_back(d42b4_);
    for (int i = 0; i <= 18; ++i) v5.push_back(vars_[i]);
    v6.assign(counters_.begin(), counters_.end());
}

void Scripts::restoreLevel(const std::vector<int32_t>& v5, const std::vector<int32_t>& v6) {
    if (v5.size() >= 20) {
        d42b4_ = v5[0];
        for (int i = 0; i <= 18; ++i) vars_[i] = v5[1 + i];
    }
    for (size_t i = 0; i < counters_.size() && i < v6.size(); ++i) counters_[i] = v6[i];
}
