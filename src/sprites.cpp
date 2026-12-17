#include "sprites.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

void Sprites::clear() {
    free_.clear();
    for (int i = kMax - 1; i >= 0; --i) free_.push_back(i);
    used_.clear();
    for (auto& f : frames_) f = SpriteFrame{};
    loaded_.clear();
}

int Sprites::acquire() {
    if (free_.empty()) {
        std::fprintf(stderr, "GetSprite: Out of spots in scaleobjlist!\n");
        std::exit(1);
    }
    const int idx = free_.back();
    free_.pop_back();
    frames_[idx] = SpriteFrame{};
    used_.push_back(idx);
    return idx;
}

void Sprites::release(int idx) {
    auto it = std::find(used_.begin(), used_.end(), idx);
    if (it != used_.end()) used_.erase(it);
    free_.push_back(idx);
}
