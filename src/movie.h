
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct MovieHost {

    std::function<uint32_t()> now;

    std::function<void(const uint8_t* screen, const uint8_t* pal)> show;

    std::function<bool(bool endingOnly)> skipPressed;

    std::function<void()> idle;
};

class Movie {
public:

    bool play(const std::vector<uint8_t>& file, const MovieHost& host, const uint8_t* startPal, std::string* err,
              bool ending = false);

    bool skipped() const { return skipped_; }

private:
    bool skipped_ = false;
};

void movieLzss(const uint8_t* src, size_t n, std::vector<uint8_t>& out, size_t want);
