
#pragma once
#include <cstdint>
#include <string>
#include <vector>

void devText(std::vector<uint8_t>& rgb, int w, int h, int x, int y, const std::string& s, uint8_t r, uint8_t g,
             uint8_t b);

class DebugMenu {
public:
    struct Item {
        std::string label;
        bool* value;
    };

    void add(const std::string& label, bool* value) { items_.push_back({label, value}); }
    bool isOpen() const { return open_; }
    void toggleOpen() { open_ = !open_; }
    void close() { open_ = false; }
    void up() { if (!items_.empty()) sel_ = (sel_ + static_cast<int>(items_.size()) - 1) % static_cast<int>(items_.size()); }
    void down() { if (!items_.empty()) sel_ = (sel_ + 1) % static_cast<int>(items_.size()); }
    void flip() { if (!items_.empty() && items_[sel_].value) *items_[sel_].value = !*items_[sel_].value; }

    void draw(std::vector<uint8_t>& rgb, int w, int h) const;

private:
    std::vector<Item> items_;
    int sel_ = 0;
    bool open_ = false;
};
