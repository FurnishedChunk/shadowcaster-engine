#include "level_state.h"

#include <cstdio>
#include <cstring>
#include <filesystem>

void ChunkFile::Writer::f64(double v) {
    uint64_t u = 0;
    std::memcpy(&u, &v, 8);
    for (int i = 0; i < 8; ++i) u8(static_cast<uint8_t>(u >> (8 * i)));
}

double ChunkFile::Reader::f64() {
    uint64_t u = 0;
    for (int i = 0; i < 8; ++i) u |= static_cast<uint64_t>(u8()) << (8 * i);
    double v = 0;
    std::memcpy(&v, &u, 8);
    return v;
}

void ChunkFile::put(const std::string& tag, uint16_t version, const Writer& w) {
    if (!chunks_.count(tag)) order_.push_back(tag);
    chunks_[tag] = {version, w.data};
}

bool ChunkFile::get(const std::string& tag, Reader& r, uint16_t* version) const {
    auto it = chunks_.find(tag);
    if (it == chunks_.end()) return false;
    r.data = &it->second.data;
    r.pos = 0;
    r.ok = true;
    if (version) *version = it->second.version;
    return true;
}

bool ChunkFile::write(const std::string& path, std::string* err) const {
    Writer w;
    w.bytes("SCEL", 4);
    w.u16(kVersion);
    for (const std::string& tag : order_) {
        const Chunk& c = chunks_.at(tag);
        char name[4] = {' ', ' ', ' ', ' '};
        std::memcpy(name, tag.data(), std::min<size_t>(4, tag.size()));
        w.bytes(name, 4);
        w.u16(c.version);
        w.i32(static_cast<int32_t>(c.data.size()));
        w.bytes(c.data.data(), c.data.size());
    }
    w.bytes("END ", 4);
    w.u16(0);
    w.i32(0);
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        if (err) *err = "Cannot write " + path;
        return false;
    }
    const bool ok = std::fwrite(w.data.data(), 1, w.data.size(), f) == w.data.size();
    std::fclose(f);
    if (!ok && err) *err = "Cannot write " + path;
    return ok;
}

bool ChunkFile::read(const std::string& path, std::string* err) {
    chunks_.clear();
    order_.clear();
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        if (err) *err = "Cannot read " + path;
        return false;
    }
    std::vector<uint8_t> d;
    uint8_t buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + n);
    std::fclose(f);
    Reader r;
    r.data = &d;
    char magic[4] = {};
    r.bytes(magic, 4);
    const uint16_t ver = r.u16();
    if (!r.ok || std::memcmp(magic, "SCEL", 4) != 0 || ver != kVersion) {
        if (err) *err = "Bad level state file " + path;
        return false;
    }
    while (r.ok) {
        char name[4] = {};
        r.bytes(name, 4);
        const uint16_t cv = r.u16();
        const int32_t len = r.i32();
        if (!r.ok || len < 0) break;
        const std::string tag(name, 4);
        if (tag == "END ") return true;
        if (!r.need(static_cast<size_t>(len))) break;
        Chunk c;
        c.version = cv;
        c.data.assign(d.begin() + r.pos, d.begin() + r.pos + len);
        r.pos += len;
        if (!chunks_.count(tag)) order_.push_back(tag);
        chunks_[tag] = std::move(c);
    }
    if (err) *err = "Broken level state file " + path;
    return false;
}

std::string LevelStates::pathFor(const std::string& levelName) const {
    return folder_ + levelName + ".lvs";
}

void LevelStates::forgetOldAreas(int cur, const std::vector<std::string>& names) {

    static const struct {
        int from;
        std::vector<int> to;
    } kTable[] = {{6, {1, 2, 3, 4, 5}}, {7, {6}},          {14, {11, 12, 13}},     {15, {14}},  {16, {15}},
                  {20, {16, 17, 18, 19}}, {22, {7, 20, 21}}, {24, {22, 23}}, {26, {24, 25}}};
    for (const auto& row : kTable) {
        if (row.from != cur) continue;
        for (int n : row.to) {
            if (n >= 0 && n < static_cast<int>(names.size()) && !names[n].empty()) {
                std::error_code ec;
                std::filesystem::remove(pathFor(names[n]), ec);
            }
            if (n >= 0 && n < 27) visited[n] = 0;
        }
    }
}

void LevelStates::resetAll(const std::vector<std::string>& names) {
    for (size_t n = 0; n < names.size(); ++n) {
        if (names[n].empty()) continue;
        std::error_code ec;
        std::filesystem::remove(pathFor(names[n]), ec);
    }
    visited.fill(0);
}
