
#pragma once

#include <cstdint>
#include <string>
#include <vector>

bool rle0Decode(const std::vector<uint8_t>& in, std::vector<uint8_t>& out, std::string* err);
