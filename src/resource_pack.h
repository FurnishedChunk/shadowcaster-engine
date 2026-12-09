
#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct PackResource {
    uint32_t offset = 0;
    uint32_t size = 0;
    uint16_t flags = 0;
    std::string name;
};

class ResourcePack {
public:
    bool open(const std::string& path, std::string* err);

    const PackResource* find(const std::string& name) const;
    bool read(const PackResource& r, std::vector<uint8_t>& out) const;
    const std::vector<PackResource>& resources() const { return res_; }

private:
    std::vector<uint8_t> data_;
    std::vector<PackResource> res_;
};
