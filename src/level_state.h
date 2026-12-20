
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

class ChunkFile {
public:
    static constexpr uint16_t kVersion = 1;

    struct Writer {
        std::vector<uint8_t> data;
        void u8(uint8_t v) { data.push_back(v); }
        void u16(uint16_t v) {
            u8(static_cast<uint8_t>(v));
            u8(static_cast<uint8_t>(v >> 8));
        }
        void i32(int32_t v) {
            const uint32_t u = static_cast<uint32_t>(v);
            for (int i = 0; i < 4; ++i) u8(static_cast<uint8_t>(u >> (8 * i)));
        }
        void f64(double v);
        void bytes(const void* p, size_t n) {
            const uint8_t* b = static_cast<const uint8_t*>(p);
            data.insert(data.end(), b, b + n);
        }
    };
    struct Reader {
        const std::vector<uint8_t>* data = nullptr;
        size_t pos = 0;
        bool ok = true;
        bool need(size_t n) {
            if (!data || pos + n > data->size()) ok = false;
            return ok;
        }
        uint8_t u8() { return need(1) ? (*data)[pos++] : 0; }
        uint16_t u16() {
            const uint16_t lo = u8();
            return static_cast<uint16_t>(lo | (u8() << 8));
        }
        int32_t i32() {
            uint32_t v = 0;
            for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(u8()) << (8 * i);
            return static_cast<int32_t>(v);
        }
        double f64();
        void bytes(void* p, size_t n) {
            if (!need(n)) return;
            std::copy(data->begin() + pos, data->begin() + pos + n, static_cast<uint8_t*>(p));
            pos += n;
        }
    };

    void put(const std::string& tag, uint16_t version, const Writer& w);
    bool has(const std::string& tag) const { return chunks_.count(tag) != 0; }

    bool get(const std::string& tag, Reader& r, uint16_t* version = nullptr) const;

    bool write(const std::string& path, std::string* err) const;
    bool read(const std::string& path, std::string* err);

private:
    struct Chunk {
        uint16_t version = 0;
        std::vector<uint8_t> data;
    };
    std::map<std::string, Chunk> chunks_;
    std::vector<std::string> order_;
};

class LevelStates {
public:
    std::array<uint8_t, 27> visited{};

    void setFolder(const std::string& dir) { folder_ = dir; }
    std::string pathFor(const std::string& levelName) const;

    void forgetOldAreas(int currentMap, const std::vector<std::string>& namesByNumber);

    void resetAll(const std::vector<std::string>& namesByNumber);
    bool visitedMap(int n) const { return n >= 0 && n < 27 && visited[n] != 0; }

private:
    std::string folder_;
};
