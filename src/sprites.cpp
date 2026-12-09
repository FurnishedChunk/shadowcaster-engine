#include "sprites.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace {

constexpr size_t kOjtRecordBytes = 57;
constexpr size_t kMaxObjects = 85;
constexpr double kMinDepth = 1.0;
constexpr double kMaxDepth = 384.0;

uint32_t readU32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

int16_t readI16(const uint8_t* p) {
    return static_cast<int16_t>(static_cast<uint16_t>(p[0] | (p[1] << 8)));
}

bool isColumnPicture(const std::vector<uint8_t>& bytes) {
    if (bytes.size() < 4) return false;
    const int cols = readI16(bytes.data() + 2);
    return cols > 0 && 4 + 2 * static_cast<size_t>(cols) <= bytes.size();
}

}

int viewDirection(double angle) {
    const double kTwoPi = 2.0 * 3.14159265358979323846;
    int a = static_cast<int>(std::lround(-angle / kTwoPi * 256.0));
    return ((a % 256) + 256) % 256;
}

bool loadLevelSprites(const std::string& dataDir, const std::string& levelName,
                      std::vector<MapObject>& objs, SpriteSet& set, std::string* err) {
    objs.clear();
    set.byPic.clear();
    LibArchive lib;
    if (!lib.open((std::filesystem::path(dataDir) / "SHADOW.LIB").string(), err)) return false;
    const LibEntry* e = lib.find(levelName + ".ojt");
    if (!e) return true;
    std::vector<uint8_t> raw;
    if (!lib.read(*e, raw)) {
        if (err) *err = "cannot read object list: " + levelName + ".ojt";
        return false;
    }
    ResourcePack hd, cd;
    if (!hd.open((std::filesystem::path(dataDir) / "HD_CASTR.DAT").string(), err)) return false;
    if (!cd.open((std::filesystem::path(dataDir) / "CD_CASTR.DAT").string(), err)) return false;

    const uint32_t hdCount = static_cast<uint32_t>(hd.resources().size());

    const size_t count = std::min(raw.size() / kOjtRecordBytes, kMaxObjects);
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* r = raw.data() + i * kOjtRecordBytes;
        MapObject o;
        o.flags = r[0x0C];
        o.heightMode = r[0x0D];
        o.pic = readU32(r + 0x22) & 0xFFFF;
        o.dirCount = r[0x34];
        const double cellX = r[0x32], cellY = r[0x33];
        o.cellX = cellX;
        o.cellY = cellY;
        o.x = cellX * 64.0 + readI16(r + 0x35);
        o.y = cellY * 64.0 + readI16(r + 0x37);

        if (o.heightMode == 0) {
            o.z = 0.0;
        } else if (o.heightMode == 3) {
            o.z = static_cast<double>(readU32(r + 0x2E));
        } else {
            continue;
        }

        const uint32_t n = o.dirCount == 8 ? 8 : 1;
        bool ok = true;
        for (uint32_t k = 0; k < n && ok; ++k) {
            const uint32_t pic = o.pic + k;
            if (set.byPic.count(pic)) continue;
            if (pic < hdCount) { ok = false; break; }
            const uint32_t cdIndex = pic - hdCount;
            if (cdIndex >= cd.resources().size()) { ok = false; break; }
            std::vector<uint8_t> bytes;
            if (!cd.read(cd.resources()[cdIndex], bytes)) {
                if (err) *err = "cannot read object picture: " + std::to_string(pic);
                return false;
            }
            if (!isColumnPicture(bytes)) { ok = false; break; }
            set.byPic[pic] = std::move(bytes);
        }
        if (ok) objs.push_back(o);
    }
    return true;
}

void drawSprites(uint32_t* pixels, int w, int h, const Palette* pal, const TileMap& map, const Player& player,
                 const std::vector<MapObject>& objs, const SpriteSet& set,
                 const std::vector<double>& wallDepth, std::vector<PickPixel>* pick) {
    if (!pal || objs.empty()) return;
    const double dirX = std::cos(player.angle);
    const double dirY = std::sin(player.angle);
    const double f = (w / 2.0) / kFovPlane;
    const int viewDir = viewDirection(player.angle);
    const double eyeZ = eyeHeight(map, player);

    std::vector<const MapObject*> order;
    for (const auto& o : objs) order.push_back(&o);
    std::sort(order.begin(), order.end(), [&](const MapObject* a, const MapObject* b) {
        const double da = (a->x / 64.0 - player.x) * dirX + (a->y / 64.0 - player.y) * dirY;
        const double db = (b->x / 64.0 - player.x) * dirX + (b->y / 64.0 - player.y) * dirY;
        return da > db;
    });

    for (const MapObject* o : order) {
        const double relX = o->x / 64.0 - player.x;
        const double relY = o->y / 64.0 - player.y;
        if (std::fabs(relX * 64.0) > kMaxDepth || std::fabs(relY * 64.0) > kMaxDepth) continue;
        const double depthC = relX * dirX + relY * dirY;
        const double depthU = depthC * 64.0;
        if (depthU < kMinDepth || depthU > kMaxDepth) continue;
        const double latC = -relX * dirY + relY * dirX;
        const double scale = f / depthU;
        const int oid = static_cast<int>(o - objs.data());

        uint32_t pic = o->pic;
        if (o->dirCount == 8) pic += static_cast<uint32_t>(((viewDir - 0 + 128) / 32) & 7);
        const std::vector<uint8_t>* pic_data = set.get(pic);
        if (!pic_data || pic_data->size() < 4) continue;
        const uint8_t* p = pic_data->data();
        const size_t size = pic_data->size();
        const int ref = readI16(p);
        const int cols = readI16(p + 2);

        const double objZ = o->heightMode == 0 ? map.floorAt(o->cellX, o->cellY) + 2.0 : o->z;
        const double zRel = objZ - eyeZ;
        const double left = latC * 64.0 - ref;
        const double x0 = w / 2.0 + left * scale;
        const double x1 = x0 + cols * scale;
        const int xStart = std::max(0, static_cast<int>(std::floor(x0)));
        const int xEnd = std::min(w - 1, static_cast<int>(std::floor(x1)));
        for (int x = xStart; x <= xEnd; ++x) {
            if (wallDepth[x] < depthC) continue;
            const int k = static_cast<int>(std::floor((x + 0.5 - x0) / scale));
            if (k < 0 || k >= cols) continue;
            const size_t offPos = 4 + 2 * static_cast<size_t>(k);
            if (offPos + 2 > size) continue;
            const uint16_t off = static_cast<uint16_t>(p[offPos] | (p[offPos + 1] << 8));
            if (off == 0 || static_cast<size_t>(off) + 2 > size) continue;
            const uint8_t* col = p + off;
            const int top = col[0];
            const int bottom = col[1];
            if (top < bottom) continue;
            const int npx = top - bottom + 1;
            if (static_cast<size_t>(off) + 2 + static_cast<size_t>(npx) > size) continue;
            const double yTop = h / 2.0 - (zRel + top) * scale;
            const double yBot = h / 2.0 - (zRel + bottom) * scale;
            const int yStart = std::max(0, static_cast<int>(std::ceil(yTop)));
            const int yEnd = std::min(h - 1, static_cast<int>(std::floor(yBot)));
            for (int y = yStart; y <= yEnd; ++y) {
                const int idx = static_cast<int>(std::floor((y + 0.5 - yTop) / scale));
                if (idx < 0 || idx >= npx - 1) continue;
                const uint8_t c = col[2 + idx];
                if (c == 0) continue;
                const uint8_t* rgb = pal->rgb[c];
                pixels[y * w + x] = 0xff000000u | (static_cast<uint32_t>(rgb[0]) << 16) |
                                    (static_cast<uint32_t>(rgb[1]) << 8) | rgb[2];
                if (pick) (*pick)[y * w + x] = PickPixel{kPickObject, oid, 0.0f, 0.0f};
            }
        }
    }
}

bool loadItemPictures(const std::string& dataDir, const std::vector<ItemType>& types,
                      SpriteSet& floorSet, std::map<int, std::vector<uint8_t>>& icons, std::string* err) {
    ResourcePack hd;
    if (!hd.open((std::filesystem::path(dataDir) / "HD_CASTR.DAT").string(), err)) return false;
    const auto& all = hd.resources();
    for (const auto& t : types) {

        if (t.floorPic > 0 && static_cast<size_t>(t.floorPic) < all.size()) {
            const uint32_t key = kHdItemKeyBase + static_cast<uint32_t>(t.floorPic);
            if (!floorSet.byPic.count(key)) {
                std::vector<uint8_t> bytes;
                if (!hd.read(all[t.floorPic], bytes)) {
                    if (err) *err = "cannot read floor item picture: " + std::to_string(t.floorPic);
                    return false;
                }
                floorSet.byPic[key] = std::move(bytes);
            }
        }

        if (t.invPic > 0 && static_cast<size_t>(t.invPic) < all.size() && !icons.count(t.id)) {
            std::vector<uint8_t> bytes;
            if (!hd.read(all[t.invPic], bytes)) {
                if (err) *err = "cannot read inventory picture: " + std::to_string(t.invPic);
                return false;
            }
            if (bytes.size() >= 8 + 380) {
                icons[t.id].assign(bytes.begin() + 8, bytes.begin() + 8 + 380);
            }
        }
    }
    return true;
}
