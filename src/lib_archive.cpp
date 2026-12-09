#include "lib_archive.h"

#include <cstring>
#include <fstream>
#include <iterator>

namespace {

constexpr size_t kEntrySize = 21;
constexpr size_t kNameSize = 13;

bool isPrintableName(const uint8_t* p) {
    size_t n = 0;
    while (n < kNameSize && p[n] != 0) {
        if (p[n] < 0x20 || p[n] >= 0x7f) return false;
        ++n;
    }
    return n > 0;
}

uint32_t readU32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

}

bool LibArchive::open(const std::string& path, std::string* err) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (err) *err = "cannot open file: " + path;
        return false;
    }
    data_.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    entries_.clear();

    if (data_.size() < 2) {
        if (err) *err = "file too small: " + path;
        return false;
    }

    const size_t count = static_cast<uint16_t>(data_[data_.size() - 2]) |
                         (static_cast<size_t>(static_cast<uint16_t>(data_[data_.size() - 1])) << 8);
    const size_t tableBytes = count * kEntrySize;
    if (tableBytes + 2 > data_.size()) {
        if (err) *err = "directory does not fit in file: " + path;
        return false;
    }
    const size_t dirStart = data_.size() - 2 - tableBytes;

    for (size_t i = 0; i < count; ++i) {
        const uint8_t* rec = data_.data() + dirStart + i * kEntrySize;
        const uint8_t* nameField = rec + 8;
        if (!isPrintableName(nameField)) {
            if (err) *err = "entry with invalid name (count " + std::to_string(count) + ")";
            entries_.clear();
            return false;
        }
        LibEntry e;
        e.name = std::string(reinterpret_cast<const char*>(nameField), std::strlen(reinterpret_cast<const char*>(nameField)));
        e.size = readU32(rec);
        e.offset = readU32(rec + 4);
        if (static_cast<uint64_t>(e.offset) + e.size > data_.size()) {
            if (err) *err = "data is outside the file: " + e.name;
            entries_.clear();
            return false;
        }
        entries_.push_back(e);
    }
    if (entries_.empty()) {
        if (err) *err = "directory is empty: " + path;
        return false;
    }
    return true;
}

const LibEntry* LibArchive::find(const std::string& name) const {
    for (const auto& e : entries_) {
        if (e.name == name) return &e;
    }
    return nullptr;
}

bool LibArchive::read(const LibEntry& entry, std::vector<uint8_t>& out) const {
    if (static_cast<uint64_t>(entry.offset) + entry.size > data_.size()) return false;
    out.assign(data_.begin() + entry.offset, data_.begin() + entry.offset + entry.size);
    return true;
}
