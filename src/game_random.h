
#pragma once
#include <cstdint>

class GameRandom {
public:

    int next() {
        state_ = state_ * 0x41C64E6Du + 0x3039u;
        return static_cast<int>((state_ >> 16) & 0x7FFF);
    }

private:
    uint32_t state_ = 1;
};
