
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class Console {
public:
    std::function<void(const std::vector<std::string>& words)> onCommand;

    bool isOpen() const { return open_; }
    void open() { open_ = true, scroll_ = 0; }
    void close() { open_ = false; }

    void print(const std::string& s);

    static constexpr char kMark = '\x01';
    void printMarked(const std::string& s);
    void clear() { lines_.clear(), scroll_ = 0; }

    void type(char c);

    void paste(const std::string& text);
    void backspace();
    void enter();
    void historyUp();
    void historyDown();
    void page(int dir, int screenH);

    void draw(std::vector<uint8_t>& rgb, int w, int h) const;

private:
    static constexpr size_t kMaxLines = 400, kMaxInput = 48;
    static int rows(int h) { return (h / 2 - 14) / 9; }
    std::vector<std::string> lines_;
    std::vector<std::string> history_;
    size_t histPos_ = 0;
    std::string input_;
    int scroll_ = 0;
    bool open_ = false;
};
