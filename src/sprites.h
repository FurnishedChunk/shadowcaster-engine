
#pragma once
#include <cstdint>
#include <set>
#include <vector>

struct SpriteFrame {
    int32_t X = 0, Y = 0, Z = 0;
    int pic = 0;
    uint8_t dirs = 0;
    int32_t angle = 0;
    int owner = -1;
};

class Sprites {
public:
    static constexpr int kMax = 256;

    void clear();

    int acquire();

    void release(int idx);
    SpriteFrame& at(int idx) { return frames_[idx]; }
    const SpriteFrame& at(int idx) const { return frames_[idx]; }

    const std::vector<int>& used() const { return used_; }
    bool hasFree() const { return !free_.empty(); }

    void markLoaded(int pic) { loaded_.insert(pic); }
    bool isLoaded(int pic) const { return loaded_.count(pic) != 0; }

private:
    SpriteFrame frames_[kMax];
    std::vector<int> free_;
    std::vector<int> used_;
    std::set<int> loaded_;
};
