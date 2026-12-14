
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct LibEntry {
    uint32_t size = 0;
    uint32_t offset = 0;
    std::string name;
};

class LibArchive {
public:
    bool open(const std::string& path, std::string* err);

    const LibEntry* find(const std::string& name) const;
    bool read(const std::string& name, std::vector<uint8_t>& out, std::string* err) const;
    const std::vector<LibEntry>& entries() const { return entries_; }

private:
    std::vector<uint8_t> data_;
    std::vector<LibEntry> entries_;
};

std::string lowerAZ(const std::string& s);
bool readWholeFile(const std::string& path, std::vector<uint8_t>& out);
