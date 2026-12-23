
#pragma once
#include <cstdint>
#include <string>
#include <vector>

class Catalogs {
public:
    bool open(const std::string& hdPath, const std::string& cdPath, std::string* err);

    int find(const std::string& name) const;

    const std::vector<uint8_t>* get(int num);

    bool getRaw(int num, std::vector<uint8_t>& out) const;

    int extraNumber() const { return total(); }
    void setExtra(const std::vector<uint8_t>& pic) { extra_ = pic; }
    int total() const { return static_cast<int>(hd_.records.size() + cd_.records.size()); }

private:
    struct Record { uint32_t pos, size; uint16_t namePos, compression; };
    struct Cat {
        std::vector<uint8_t> file;
        uint32_t areaPos = 0;
        std::vector<Record> records;
        bool open(const std::string& path, std::string* err);
        std::string name(const Record& r) const;
    };
    const Record* rec(int num, const Cat** cat) const;
    Cat hd_, cd_;
    std::vector<std::vector<uint8_t>> cache_;
    std::vector<uint8_t> loaded_;
    std::vector<uint8_t> extra_;
};

bool decodeRle0(const uint8_t* src, size_t n, std::vector<uint8_t>& out);
