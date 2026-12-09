#include "resource_pack.h"

#include <fstream>
#include <iterator>

namespace {

uint32_t u32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

constexpr size_t kRecordSize = 12;

}

bool ResourcePack::open(const std::string& path, std::string* err) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (err) *err = "cannot open file: " + path;
        return false;
    }
    data_.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    res_.clear();

    if (data_.size() < 6) {
        if (err) *err = "file too small: " + path;
        return false;
    }
    const size_t count = static_cast<size_t>(data_[0]) | (static_cast<size_t>(data_[1]) << 8);
    const size_t reg = u32(data_.data() + 2);
    if (count == 0 || reg + count * kRecordSize > data_.size()) {
        if (err) *err = "record area out of range: " + path;
        return false;
    }

    res_.reserve(count);
    for (size_t k = 0; k < count; ++k) {
        const uint8_t* rec = data_.data() + reg + k * kRecordSize;
        PackResource r;
        r.offset = u32(rec);
        r.size = u32(rec + 4);
        const uint32_t info = u32(rec + 8);
        r.flags = static_cast<uint16_t>(info >> 16);
        const size_t nameOff = info & 0xffff;
        if (nameOff >= count * kRecordSize && reg + nameOff < data_.size()) {
            const char* s = reinterpret_cast<const char*>(data_.data() + reg + nameOff);
            const size_t maxLen = data_.size() - (reg + nameOff);
            size_t len = 0;
            while (len < maxLen && s[len] != '\0') ++len;
            r.name.assign(s, len);
        }
        if (static_cast<uint64_t>(r.offset) + r.size > reg) {
            if (err) *err = "entry data out of range: " + path;
            return false;
        }
        res_.push_back(std::move(r));
    }
    return true;
}

const PackResource* ResourcePack::find(const std::string& name) const {
    for (const auto& r : res_) {
        if (!r.name.empty() && r.name == name) return &r;
    }
    return nullptr;
}

bool ResourcePack::read(const PackResource& r, std::vector<uint8_t>& out) const {
    if (static_cast<uint64_t>(r.offset) + r.size > data_.size()) return false;
    out.assign(data_.begin() + r.offset, data_.begin() + r.offset + r.size);
    return true;
}
