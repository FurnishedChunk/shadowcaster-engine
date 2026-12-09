#include "rle0.h"

bool rle0Decode(const std::vector<uint8_t>& in, std::vector<uint8_t>& out, std::string* err) {
    if (in.size() < 8 || in[0] != 'R' || in[1] != 'L' || in[2] != 'E' || in[3] != '0') {
        if (err) *err = "missing RLE0 header";
        return false;
    }
    const size_t want = static_cast<size_t>(in[4]) | (static_cast<size_t>(in[5]) << 8) |
                        (static_cast<size_t>(in[6]) << 16) | (static_cast<size_t>(in[7]) << 24);
    if (want > (64u << 20)) {
        if (err) *err = "decoded size is too large";
        return false;
    }
    out.clear();
    out.reserve(want);

    size_t i = 8;
    while (i < in.size() && out.size() < want) {
        const uint8_t c = in[i++];
        const size_t n = c >> 1;
        if (c & 1) {
            if (i + n > in.size()) {
                if (err) *err = "literal runs past the input";
                return false;
            }
            out.insert(out.end(), in.begin() + i, in.begin() + i + n);
            i += n;
        } else {
            if (i >= in.size()) {
                if (err) *err = "missing repeat value";
                return false;
            }
            out.insert(out.end(), n, in[i++]);
        }
    }
    if (out.size() < want) {
        if (err) *err = "decoded output is too short";
        return false;
    }
    out.resize(want);
    return true;
}
