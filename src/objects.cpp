#include "objects.h"

#include <cstdio>
#include <cstdlib>

#include "castr.h"
#include "level.h"
#include "lib_archive.h"
#include "sprites.h"

namespace {
int32_t rd32(const uint8_t* p) {
    return static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24));
}
int16_t rd16(const uint8_t* p) { return static_cast<int16_t>(p[0] | (p[1] << 8)); }
}

bool Objects::load(const LibArchive& lib, Catalogs& cat, const std::string& levelName, const Level& lv,
                   Sprites& sprites, std::string* err) {
    (void)err;
    list_.clear();
    sprites_ = &sprites;
    std::vector<uint8_t> data;
    if (!lib.read(levelName + ".ojt", data, nullptr)) return true;
    const size_t n = data.size() / 57;
    for (size_t i = 0; i < n; ++i) {
        if (list_.size() >= kMax) {
            std::fprintf(stderr, "Maximum number of objects exceeded in %s.ojt.\n", levelName.c_str());
            std::exit(1);
        }
        const uint8_t* r = data.data() + i * 57;
        const int pic = rd32(r + 0x22) & 0xFFFF;
        const int cx = r[0x32], cy = r[0x33];
        const uint8_t w = static_cast<uint8_t>(rd32(r + 0x26) & 0xFF);
        const uint8_t h = static_cast<uint8_t>(rd32(r + 0x2A) & 0xFF);
        const uint8_t zMode = r[0x0D];
        const uint8_t dirs = r[0x34];
        const uint8_t flags = r[0x0C];

        cat.get(pic);
        sprites.markLoaded(pic);
        for (int k = 0; k < dirs; ++k) {
            cat.get(pic + k);
            sprites.markLoaded(pic + k);
        }

        Object o;
        o.sprite = sprites.acquire();
        o.flags = flags;
        o.zMode = zMode;
        o.w = w;
        o.d = w;
        o.h = h;
        o.cx = cx;
        o.cy = cy;
        SpriteFrame& f = sprites.at(o.sprite);

        f.X = (cx * 64 + 32) * 65536;
        f.Y = (cy * 64 + 32) * 65536;
        const int32_t fh = lv.floorHeight(f.X, f.Y);
        const int32_t ch = lv.ceilingHeight(f.X, f.Y);
        const int32_t hh = static_cast<int32_t>(h) * 65536;
        switch (zMode) {
            case 0: f.Z = fh + 2 * 65536; break;
            case 1: f.Z = ch - hh - 0x9F00; break;
            case 2: f.Z = ch - (ch - fh) / 2 - hh / 2; break;
            default: break;
        }
        f.pic = pic;
        f.dirs = dirs;

        f.X = (cx * 64 + rd16(r + 0x35)) * 65536;
        f.Y = (cy * 64 + rd16(r + 0x37)) * 65536;
        if (zMode == 3) f.Z = rd32(r + 0x2E) * 65536;
        o.number = rd16(r + 0x00);
        list_.push_back(o);
    }
    return true;
}
