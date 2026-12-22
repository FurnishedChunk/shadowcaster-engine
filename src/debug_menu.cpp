#include "debug_menu.h"

#include <algorithm>
#include <cctype>

namespace {

struct Glyph { char c; uint8_t rows[7]; };
const Glyph kFont[] = {
    {' ', {0, 0, 0, 0, 0, 0, 0}},
    {'A', {14, 17, 17, 31, 17, 17, 17}}, {'B', {30, 17, 17, 30, 17, 17, 30}}, {'C', {14, 17, 16, 16, 16, 17, 14}},
    {'D', {30, 17, 17, 17, 17, 17, 30}}, {'E', {31, 16, 16, 30, 16, 16, 31}}, {'F', {31, 16, 16, 30, 16, 16, 16}},
    {'G', {14, 17, 16, 23, 17, 17, 15}}, {'H', {17, 17, 17, 31, 17, 17, 17}}, {'I', {14, 4, 4, 4, 4, 4, 14}},
    {'J', {7, 2, 2, 2, 2, 18, 12}}, {'K', {17, 18, 20, 24, 20, 18, 17}}, {'L', {16, 16, 16, 16, 16, 16, 31}},
    {'M', {17, 27, 21, 21, 17, 17, 17}}, {'N', {17, 17, 25, 21, 19, 17, 17}}, {'O', {14, 17, 17, 17, 17, 17, 14}},
    {'P', {30, 17, 17, 30, 16, 16, 16}}, {'Q', {14, 17, 17, 17, 21, 18, 13}}, {'R', {30, 17, 17, 30, 20, 18, 17}},
    {'S', {15, 16, 16, 14, 1, 1, 30}}, {'T', {31, 4, 4, 4, 4, 4, 4}}, {'U', {17, 17, 17, 17, 17, 17, 14}},
    {'V', {17, 17, 17, 17, 17, 10, 4}}, {'W', {17, 17, 17, 21, 21, 21, 10}}, {'X', {17, 17, 10, 4, 10, 17, 17}},
    {'Y', {17, 17, 10, 4, 4, 4, 4}}, {'Z', {31, 1, 2, 4, 8, 16, 31}},
    {'0', {14, 17, 19, 21, 25, 17, 14}}, {'1', {4, 12, 4, 4, 4, 4, 14}}, {'2', {14, 17, 1, 2, 4, 8, 31}},
    {'3', {30, 1, 1, 14, 1, 1, 30}}, {'4', {2, 6, 10, 18, 31, 2, 2}}, {'5', {31, 16, 30, 1, 1, 17, 14}},
    {'6', {6, 8, 16, 30, 17, 17, 14}}, {'7', {31, 1, 2, 4, 8, 8, 8}}, {'8', {14, 17, 17, 14, 17, 17, 14}},
    {'9', {14, 17, 17, 15, 1, 2, 12}},
    {':', {0, 4, 4, 0, 4, 4, 0}}, {'.', {0, 0, 0, 0, 0, 12, 12}}, {'-', {0, 0, 0, 31, 0, 0, 0}},
    {'/', {1, 1, 2, 4, 8, 16, 16}}, {'(', {2, 4, 8, 8, 8, 4, 2}}, {')', {8, 4, 2, 2, 2, 4, 8}},
    {'[', {14, 8, 8, 8, 8, 8, 14}}, {']', {14, 2, 2, 2, 2, 2, 14}}, {'>', {8, 4, 2, 1, 2, 4, 8}},
    {'<', {2, 4, 8, 16, 8, 4, 2}}, {',', {0, 0, 0, 0, 12, 4, 8}}, {'_', {0, 0, 0, 0, 0, 0, 31}},
    {'=', {0, 0, 31, 0, 31, 0, 0}}, {'+', {0, 4, 4, 31, 4, 4, 0}}, {'!', {4, 4, 4, 4, 4, 0, 4}},
    {'?', {14, 17, 1, 2, 4, 0, 4}}, {'\'', {4, 4, 8, 0, 0, 0, 0}}, {'*', {0, 21, 14, 31, 14, 21, 0}},
    {'%', {24, 25, 2, 4, 8, 19, 3}},
};

const Glyph* glyph(char c) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (const Glyph& g : kFont)
        if (g.c == c) return &g;
    return &kFont[0];
}

void put(std::vector<uint8_t>& rgb, int w, int h, int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    uint8_t* p = &rgb[(static_cast<size_t>(y) * w + x) * 3];
    p[0] = r;
    p[1] = g;
    p[2] = b;
}

}

void devText(std::vector<uint8_t>& rgb, int w, int h, int x, int y, const std::string& s, uint8_t r, uint8_t g,
             uint8_t b) {
    for (char c : s) {
        const Glyph* gl = glyph(c);
        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (gl->rows[row] & (16 >> col)) put(rgb, w, h, x + col, y + row, r, g, b);
        x += 6;
    }
}

void DebugMenu::draw(std::vector<uint8_t>& rgb, int w, int h) const {
    if (!open_) return;

    for (auto& v : rgb) v = static_cast<uint8_t>(v / 3);
    int y = 4;
    devText(rgb, w, h, 4, y, "DEBUG OPTIONS (F11)", 255, 255, 120);
    y += 12;
    for (size_t i = 0; i < items_.size(); ++i) {
        const bool on = items_[i].value && *items_[i].value;
        const bool sel = static_cast<int>(i) == sel_;
        const std::string line = std::string(sel ? "> " : "  ") + items_[i].label + ": " + (on ? "ON" : "OFF");
        devText(rgb, w, h, 4, y, line, sel ? 255 : 200, sel ? 255 : 200, sel ? 255 : 200);
        y += 10;
    }
    y += 4;
    devText(rgb, w, h, 4, y, "UP/DOWN: SELECT", 160, 160, 160);
    devText(rgb, w, h, 4, y + 9, "ENTER/LEFT/RIGHT: CHANGE", 160, 160, 160);
    devText(rgb, w, h, 4, y + 18, "F11/ESC: CLOSE", 160, 160, 160);
}
