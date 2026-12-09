#include "assets.h"

#include "rle0.h"

namespace {
constexpr int kWallWidth = 64;
constexpr size_t kWallHeader = 130;
}

bool loadPalette(const ResourcePack& hd, Palette& out, std::string* err) {
    const PackResource* r = hd.find("palette");
    if (!r) {
        if (err) *err = "palette not found";
        return false;
    }
    std::vector<uint8_t> raw, rgb;
    if (!hd.read(*r, raw) || !rle0Decode(raw, rgb, err)) {
        if (err && err->empty()) *err = "cannot read palette";
        return false;
    }
    if (rgb.size() != 768) {
        if (err) *err = "palette size is not 768 bytes";
        return false;
    }
    for (int i = 0; i < 256; ++i) {
        for (int c = 0; c < 3; ++c) {
            unsigned v = rgb[i * 3 + c];
            if (v > 63) v = 63;
            out.rgb[i][c] = static_cast<uint8_t>(v * 255 / 63);
        }
    }
    return true;
}

namespace {

bool readColumnTexture(const ResourcePack& cd, const PackResource& r, WallTexture& out, std::string* err) {
    if (r.size <= kWallHeader || (r.size - kWallHeader) % kWallWidth != 0) {
        if (err) *err = "wall/door picture size is unexpected";
        return false;
    }
    std::vector<uint8_t> raw;
    if (!cd.read(r, raw)) {
        if (err) *err = "cannot read wall/door pictures";
        return false;
    }
    out.height = static_cast<int>((r.size - kWallHeader) / kWallWidth);
    out.px.assign(raw.begin() + kWallHeader, raw.end());
    return true;
}
}

bool loadWallTexture(const ResourcePack& cd, const std::string& name, WallTexture& out, std::string* err) {
    const PackResource* r = nullptr;
    if (!name.empty() && name.find_first_not_of("0123456789") == std::string::npos) {

        const auto& all = cd.resources();
        size_t base = all.size();
        for (size_t k = 0; k < all.size(); ++k) {
            if (all[k].name == "startwalls") { base = k; break; }
        }
        const size_t idx = base + static_cast<size_t>(std::stoul(name));
        if (base < all.size() && idx < all.size()) r = &all[idx];
    } else {
        r = cd.find(name);
    }
    if (!r) {
        if (err) *err = "wall picture not found: " + name;
        return false;
    }
    if (!readColumnTexture(cd, *r, out, err)) {
        if (err) *err += ": " + name;
        return false;
    }
    return true;
}

bool loadDoorTexture(const ResourcePack& cd, uint32_t picture, WallTexture& out, std::string* err) {
    const auto& all = cd.resources();
    size_t base = all.size();
    for (size_t k = 0; k < all.size(); ++k) {
        if (all[k].name == "firstdoor") { base = k; break; }
    }
    const size_t idx = base + picture;
    if (base >= all.size() || idx >= all.size()) {
        if (err) *err = "door picture not found: " + std::to_string(picture);
        return false;
    }
    return readColumnTexture(cd, all[idx], out, err);
}

bool loadFlatTexture(const ResourcePack& cd, uint16_t value, std::vector<uint8_t>& out, std::string* err) {
    const auto& all = cd.resources();
    size_t base = all.size();
    for (size_t k = 0; k < all.size(); ++k) {
        if (all[k].name == "startflats") { base = k; break; }
    }
    const size_t idx = base + value;
    if (base >= all.size() || idx >= all.size()) {
        if (err) *err = "floor picture not found: " + std::to_string(value);
        return false;
    }
    const PackResource& r = all[idx];
    if (r.size != 4096) {
        if (err) *err = "floor picture size is not 4096: " + std::to_string(value);
        return false;
    }
    return cd.read(r, out);
}
