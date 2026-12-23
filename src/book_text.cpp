#include "book_text.h"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "lib_archive.h"

namespace {
bool readGameFile(const std::string& dir, const std::string& lower, std::vector<uint8_t>& out) {
    std::string upper = lower;
    for (char& c : upper)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    const std::string base = dir.empty() || dir.back() == '/' || dir.back() == '\\' ? dir : dir + "/";
    return readWholeFile(base + upper, out) || readWholeFile(base + lower, out);
}
}

bool loadBookTexts(const std::string& dataDir, BookTexts& out) {
    std::vector<uint8_t> d;
    if (!readGameFile(dataDir, "raven.exe", d)) return false;

    static const std::string kKey = "THE BOOK OF CREDITS:";
    const auto it = std::search(d.begin(), d.end(), kKey.begin(), kKey.end());
    if (it == d.end() || std::search(it + 1, d.end(), kKey.begin(), kKey.end()) != d.end()) return false;

    size_t p = static_cast<size_t>(it - d.begin());
    while (p > 0 && d[p - 1] != 0) --p;
    BookTexts texts;
    for (std::string& s : texts) {
        for (; p < d.size() && d[p] != 0; ++p) {
            if ((d[p] < 0x20 || d[p] > 0x7E) && d[p] != '\t') return false;
            s += static_cast<char>(d[p]);
        }
        ++p;

        if (s.size() < 295 || s.size() > 400) return false;
    }
    out = texts;
    return true;
}
