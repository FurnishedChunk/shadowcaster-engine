
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct LibEntry {
    std::string name;
    uint32_t offset = 0;
    uint32_t size = 0;
};

class LibArchive {
public:

    bool open(const std::string& path, std::string* err);

    const LibEntry* find(const std::string& name) const;
    bool read(const LibEntry& entry, std::vector<uint8_t>& out) const;
    const std::vector<LibEntry>& entries() const { return entries_; }

private:
    std::vector<uint8_t> data_;
    std::vector<LibEntry> entries_;
};
