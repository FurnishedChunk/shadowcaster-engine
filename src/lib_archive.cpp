#include "lib_archive.h"

#include <cstdio>
#include <cstring>

bool readWholeFile(const std::string& path, std::vector<uint8_t>& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (n < 0) { std::fclose(f); return false; }
    out.resize(static_cast<size_t>(n));
    const size_t got = n > 0 ? std::fread(out.data(), 1, out.size(), f) : 0;
    std::fclose(f);
    return got == out.size();
}

std::string lowerAZ(const std::string& s) {
    std::string r = s;
    for (char& c : r)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return r;
}

static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }

bool LibArchive::open(const std::string& path, std::string* err) {
    if (!readWholeFile(path, data_)) {
        if (err) *err = "cannot open file: " + path;
        return false;
    }
    if (data_.size() < 2) {
        if (err) *err = "file too small: " + path;
        return false;
    }

    const int16_t count = static_cast<int16_t>(data_[data_.size() - 2] | (data_[data_.size() - 1] << 8));
    const long long dirStart = static_cast<long long>(data_.size()) - 2 - static_cast<long long>(count) * 21;
    if (count <= 0 || dirStart < 0) {
        if (err) *err = "bad directory: " + path;
        return false;
    }
    entries_.clear();
    for (int i = 0; i < count; ++i) {
        const uint8_t* p = data_.data() + dirStart + i * 21;
        LibEntry e;
        e.size = rd32(p);
        e.offset = rd32(p + 4);
        char name[14] = {};
        std::memcpy(name, p + 8, 13);
        e.name = name;
        entries_.push_back(e);
    }
    return true;
}

const LibEntry* LibArchive::find(const std::string& name) const {
    const std::string key = lowerAZ(name);
    for (const auto& e : entries_)
        if (lowerAZ(e.name) == key) return &e;
    return nullptr;
}

bool LibArchive::read(const std::string& name, std::vector<uint8_t>& out, std::string* err) const {
    const LibEntry* e = find(name);
    if (!e) {
        if (err) *err = "not found in SHADOW.LIB: " + name;
        return false;
    }
    if (static_cast<uint64_t>(e->offset) + e->size > data_.size()) {
        if (err) *err = "entry out of range: " + name;
        return false;
    }
    out.assign(data_.begin() + e->offset, data_.begin() + e->offset + e->size);
    return true;
}
