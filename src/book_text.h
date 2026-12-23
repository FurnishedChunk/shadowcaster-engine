
#pragma once
#include <array>
#include <string>

constexpr int kFirstBookText = 15, kBookTexts = 6;
using BookTexts = std::array<std::string, kBookTexts>;

bool loadBookTexts(const std::string& dataDir, BookTexts& out);
