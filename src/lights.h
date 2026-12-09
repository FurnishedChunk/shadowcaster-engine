
#pragma once

#include <cstdint>
#include <string>
#include <vector>

constexpr int kLightSteps = 59;
constexpr int kLightRowBytes = 256;
constexpr int kLightTableBytes = kLightSteps * kLightRowBytes;
constexpr int kShadeMaxDepth = 384;

bool loadLightTable(const std::string& dataDir, int lightKind, std::vector<uint8_t>& out, std::string* err);

int lightSegment(int i, int k);

constexpr int kLightRangeStart = 384;
