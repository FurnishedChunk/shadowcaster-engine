#include "castr.h"

#include <cstring>

#include "lib_archive.h"

static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
static uint16_t rd16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }

bool decodeRle0(const uint8_t* src, size_t n, std::vector<uint8_t>& out) {
    if (n < 8 || std::memcmp(src, "RLE0", 4) != 0) return false;
    const uint32_t outSize = rd32(src + 4);
    out.clear();
    out.reserve(outSize);
    size_t i = 8;
    while (i < n) {
        const uint8_t c = src[i++];
        if (c == 0) break;
        const int count = c >> 1;
        if (c & 1) {
            for (int k = 0; k < count && i < n; ++k) out.push_back(src[i++]);
        } else {
            if (i >= n) break;
            const uint8_t v = src[i++];
            for (int k = 0; k < count; ++k) out.push_back(v);
        }
    }
    return true;
}

bool Catalogs::Cat::open(const std::string& path, std::string* err) {
    if (!readWholeFile(path, file) || file.size() < 10) {
        if (err) *err = "cannot open file: " + path;
        return false;
    }
    const uint16_t count = rd16(file.data());
    areaPos = rd32(file.data() + 2);
    if (static_cast<uint64_t>(areaPos) + 12ull * count > file.size()) {
        if (err) *err = "bad catalog: " + path;
        return false;
    }
    records.resize(count);
    for (uint16_t i = 0; i < count; ++i) {
        const uint8_t* p = file.data() + areaPos + i * 12;
        records[i] = Record{rd32(p), rd32(p + 4), rd16(p + 8), rd16(p + 10)};
    }
    return true;
}

std::string Catalogs::Cat::name(const Record& r) const {
    std::string s;
    for (size_t i = areaPos + r.namePos; i < file.size() && file[i]; ++i) s.push_back(static_cast<char>(file[i]));
    return s;
}

bool Catalogs::open(const std::string& hdPath, const std::string& cdPath, std::string* err) {
    if (!hd_.open(hdPath, err) || !cd_.open(cdPath, err)) return false;
    cache_.assign(total(), {});
    loaded_.assign(total(), 0);
    return true;
}

int Catalogs::find(const std::string& name) const {
    const std::string key = lowerAZ(name);
    for (size_t i = 0; i < hd_.records.size(); ++i)
        if (hd_.records[i].namePos != 0 && lowerAZ(hd_.name(hd_.records[i])) == key) return static_cast<int>(i);
    for (size_t i = 0; i < cd_.records.size(); ++i)
        if (cd_.records[i].namePos != 0 && lowerAZ(cd_.name(cd_.records[i])) == key)
            return static_cast<int>(hd_.records.size() + i);
    return -1;
}

const Catalogs::Record* Catalogs::rec(int num, const Cat** cat) const {
    if (num < 0) return nullptr;
    if (num < static_cast<int>(hd_.records.size())) { *cat = &hd_; return &hd_.records[num]; }
    num -= static_cast<int>(hd_.records.size());
    if (num < static_cast<int>(cd_.records.size())) { *cat = &cd_; return &cd_.records[num]; }
    return nullptr;
}

bool Catalogs::getRaw(int num, std::vector<uint8_t>& out) const {
    const Cat* cat = nullptr;
    const Record* r = rec(num, &cat);
    if (!r || static_cast<uint64_t>(r->pos) + r->size > cat->file.size()) return false;
    out.assign(cat->file.begin() + r->pos, cat->file.begin() + r->pos + r->size);
    return true;
}

const std::vector<uint8_t>* Catalogs::get(int num) {
    if (num == extraNumber()) return extra_.empty() ? nullptr : &extra_;
    if (num < 0 || num >= total()) return nullptr;
    if (loaded_[num]) return cache_[num].empty() ? nullptr : &cache_[num];
    loaded_[num] = 1;
    const Cat* cat = nullptr;
    const Record* r = rec(num, &cat);
    std::vector<uint8_t> raw;
    if (!r || !getRaw(num, raw)) return nullptr;
    if (r->compression == 0) {
        cache_[num].swap(raw);
    } else if (r->compression == 1) {
        if (!decodeRle0(raw.data(), raw.size(), cache_[num])) cache_[num].clear();
    }
    return cache_[num].empty() ? nullptr : &cache_[num];
}
