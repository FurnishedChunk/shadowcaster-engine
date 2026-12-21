#include "movie.h"

#include <algorithm>
#include <cstring>

namespace {
constexpr int kW = 320, kH = 200, kSize = kW * kH;

int16_t rd16(const uint8_t* p) { return static_cast<int16_t>(p[0] | (p[1] << 8)); }
uint16_t ru16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
int32_t rd32(const uint8_t* p) {
    return static_cast<int32_t>(static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
                                (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24));
}

struct Reader {
    const uint8_t* p;
    const uint8_t* end;
    bool ok() const { return p < end; }
    uint8_t u8() { return p < end ? *p++ : 0; }
};

int putItem(Reader& r, uint8_t* place, int y, int x) {
    const int8_t n = static_cast<int8_t>(r.u8());
    if (n > 0) {
        const uint8_t v = r.u8();
        for (int i = 0; i < n; ++i)
            if (y >= 0 && y < kH && x + i >= 0 && x + i < kW) place[y * kW + x + i] = v;
        return n;
    }
    const int m = -n;
    for (int i = 0; i < m; ++i) {
        const uint8_t v = r.u8();
        if (y >= 0 && y < kH && x + i >= 0 && x + i < kW) place[y * kW + x + i] = v;
    }
    return m;
}
}

void movieLzss(const uint8_t* src, size_t n, std::vector<uint8_t>& out, size_t want) {
    out.clear();
    uint8_t win[4096];
    std::memset(win, 0x20, sizeof win);
    int wp = 0xFEE;
    size_t i = 0;
    while (i < n && out.size() < want) {
        const uint8_t flags = src[i++];
        for (int bit = 0; bit < 8 && i < n && out.size() < want; ++bit) {
            if (flags & (1 << bit)) {
                const uint8_t v = src[i++];
                out.push_back(v);
                win[wp] = v;
                wp = (wp + 1) & 0xFFF;
            } else {
                if (i + 1 >= n) return;
                const uint8_t b0 = src[i++], b1 = src[i++];
                const int pos = b0 | ((b1 & 0xF0) << 4);
                const int len = (b1 & 0x0F) + 3;
                for (int k = 0; k < len; ++k) {
                    const uint8_t v = win[(pos + k) & 0xFFF];
                    out.push_back(v);
                    win[wp] = v;
                    wp = (wp + 1) & 0xFFF;
                }
            }
        }
    }
}

bool Movie::play(const std::vector<uint8_t>& file, const MovieHost& host, const uint8_t* startPal, std::string* err,
                 bool ending) {
    skipped_ = false;
    if (file.size() < 64 || ru16(file.data()) != 0x105) {
        if (err) *err = "Not a valid CA file....";
        return false;
    }
    const int headerLen = ru16(file.data() + 6);
    int baseLen = headerLen;
    int frameLen = baseLen;

    std::vector<uint8_t> places[2];
    for (auto& pl : places) pl.assign(kSize, 0);
    std::vector<std::array<uint8_t, 768>> pals(256);
    for (auto& p : pals) p.fill(0);
    std::vector<uint8_t> screen(kSize, 0);

    std::array<uint8_t, 768> work{};
    std::array<uint8_t, 768> shown{};
    std::copy(startPal, startPal + 768, shown.begin());
    auto outPal = [&](const std::array<uint8_t, 768>& pal) {
        shown = pal;
        host.show(screen.data(), shown.data());
    };
    std::vector<int> overlay;
    size_t marks[10] = {};
    bool markSet[10] = {};
    int counters[10] = {};
    bool counterSet[10] = {};
    bool changed = false;

    auto showScreen = [&]() {

        if (!changed) return;
        changed = false;
        if (overlay.empty()) return;
        if (overlay.size() == 1) {
            screen = places[overlay[0] & 1];
        } else {

            for (int idx : overlay) {
                const std::vector<uint8_t>& src = places[idx & 1];
                for (int k = 0; k < kSize; ++k)
                    if (src[k]) places[0][k] = src[k];
            }
            screen = places[0];
        }
        host.show(screen.data(), shown.data());
    };

    auto waitUntil = [&](uint32_t until) {
        while (static_cast<int32_t>(host.now() - until) < 0) {
            if (host.skipPressed(false)) return false;
            host.idle();
        }
        return true;
    };

    size_t p = 64;
    while (p + 6 <= file.size()) {
        const int type = ru16(file.data() + p);
        const uint32_t len = static_cast<uint32_t>(rd32(file.data() + p + 2));
        const size_t body = p + 6;
        if (body + len > file.size()) break;
        size_t next = body + len;
        Reader r{file.data() + body, file.data() + body + len};
        const uint32_t start = host.now();
        bool waitFrame = false;

        switch (type) {
            case 1: {
                uint8_t* place = places[r.u8() & 1].data();
                const int x0 = rd16(r.p), y0 = rd16(r.p + 2), x1 = rd16(r.p + 4), y1 = rd16(r.p + 6);
                r.p += 8;
                for (int y = y0; y < y1 && r.ok(); ++y) {
                    int x = x0;
                    while (x < x1 && r.ok()) {
                        const int w = putItem(r, place, y, x);
                        if (w == 0 && !r.ok()) break;
                        x += w;
                    }
                }
                changed = true;
                waitFrame = true;
                break;
            }
            case 2: {
                const int32_t s = rd32(r.p);
                r.p += 4;
                std::vector<uint8_t> unpacked;
                Reader q = r;
                if (s > 0) {
                    movieLzss(r.p, static_cast<size_t>(r.end - r.p), unpacked, static_cast<size_t>(s));
                    if (unpacked.size() > static_cast<size_t>(s)) unpacked.resize(static_cast<size_t>(s));
                    q = Reader{unpacked.data(), unpacked.data() + unpacked.size()};
                }
                uint8_t* place = places[q.u8() & 1].data();
                const int row0 = rd16(q.p), rows = rd16(q.p + 2);
                q.p += 4;
                for (int y = row0; y < row0 + rows && q.ok(); ++y) {
                    int pcount = q.u8();
                    int x = 0;
                    if (pcount & 0x80) {
                        x = 256;
                        pcount -= 0x80;
                    }
                    for (int c = 0; c < pcount && q.ok(); ++c) {
                        x += q.u8();
                        const int items = q.u8();
                        for (int k = 0; k < items && q.ok(); ++k) x += putItem(q, place, y, x);
                    }
                }
                if (rows != 0) changed = true;
                waitFrame = true;
                break;
            }
            case 3: {
                uint8_t* place = places[r.u8() & 1].data();
                const size_t rest = static_cast<size_t>(r.end - r.p);
                if (rest == static_cast<size_t>(kSize)) {
                    std::memcpy(place, r.p, kSize);
                } else {
                    std::vector<uint8_t> unpacked;
                    movieLzss(r.p, rest, unpacked, kSize);
                    std::memcpy(place, unpacked.data(), std::min<size_t>(unpacked.size(), kSize));
                }
                changed = true;
                waitFrame = true;
                break;
            }
            case 4: {
                std::array<uint8_t, 768>& pal = pals[r.u8()];
                const int groups = r.u8();
                int idx = 0;
                for (int g = 0; g < groups && r.ok(); ++g) {
                    idx += r.u8();
                    int count = r.u8();
                    if (count == 0) count = 256;
                    for (int c = 0; c < count; ++c, ++idx)
                        for (int k = 0; k < 3; ++k) {
                            const uint8_t v = r.u8();
                            if (idx < 256) pal[idx * 3 + k] = v;
                        }
                }
                break;
            }
            case 22:
                outPal(pals[r.u8()]);
                break;
            case 32:
                work.fill(0);
                outPal(work);
                if (!overlay.empty()) std::fill(places[overlay[0] & 1].begin(), places[overlay[0] & 1].end(), 0);
                changed = true;
                waitFrame = true;
                break;
            case 33: {
                const std::array<uint8_t, 768>& tgt = pals[r.u8()];
                for (int step = 0; step < 64; ++step) {
                    bool any = false;
                    for (int k = 0; k < 768; ++k)
                        if (work[k] < tgt[k]) {
                            ++work[k];
                            any = true;
                        }
                    if (!any) break;
                    outPal(work);
                }
                break;
            }
            case 34: {
                const int n = r.u8();
                work = n == 0 ? shown : pals[n];
                for (int step = 0; step < 32; ++step) {

                    bool lowered = false;
                    for (int k = 0; k < 768; ++k) {
                        if (work[k] <= 1) work[k] = 0;
                        if (work[k] > 0) {
                            work[k] = static_cast<uint8_t>(work[k] - 2);
                            lowered = true;
                        }
                    }
                    if (!lowered) break;
                    outPal(work);
                }
                break;
            }
            case 35:
                baseLen = r.u8();
                frameLen = baseLen;
                waitFrame = true;
                break;
            case 25: {
                const int n = r.u8();
                if (!waitUntil(start + static_cast<uint32_t>(frameLen * n))) {
                    skipped_ = true;
                    return true;
                }
                break;
            }
            case 23: {
                const int id = r.u8();
                if (id < 10) {
                    marks[id] = next;
                    markSet[id] = true;
                }
                break;
            }
            case 24: {
                const int id = r.u8(), c = r.u8();
                if (id < 10) {
                    if (!counterSet[id]) {
                        counters[id] = c;
                        counterSet[id] = true;
                    }
                    if (counters[id] > 0 && markSet[id]) {
                        --counters[id];
                        next = marks[id];
                    }
                }
                break;
            }
            case 21: {
                const int n = r.u8();
                for (int k = 0; k < n; ++k) overlay.push_back(r.u8());
                break;
            }
            case 16:
                waitFrame = true;
                break;
            case 17:
                waitFrame = true;
                break;
            case 18:
            case 19:
            case 20:
                break;
            default:
                break;
        }

        if (waitFrame) {
            if (!waitUntil(start + static_cast<uint32_t>(frameLen))) {
                skipped_ = true;
                return true;
            }
            frameLen = baseLen;
            showScreen();
            if (host.skipPressed(ending)) {
                skipped_ = true;
                return true;
            }
        }
        p = next;
    }
    (void)headerLen;
    return true;
}
