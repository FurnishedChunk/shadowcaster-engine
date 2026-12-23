#include "console.h"

#include <algorithm>
#include <cctype>

#include "debug_menu.h"
#include "version.h"

void Console::print(const std::string& s) {
    constexpr size_t kWrap = 52;
    size_t p = 0;
    do {
        size_t n = std::min(kWrap, s.size() - p);
        if (p + n < s.size()) {
            const size_t sp = s.rfind(' ', p + n);
            if (sp != std::string::npos && sp > p) n = sp - p;
        }
        lines_.push_back(s.substr(p, n));
        p += n;
        while (p < s.size() && s[p] == ' ') ++p;
    } while (p < s.size());
    if (lines_.size() > kMaxLines) lines_.erase(lines_.begin(), lines_.end() - kMaxLines);
    scroll_ = 0;
}

void Console::printMarked(const std::string& s) {
    lines_.push_back(s);
    if (lines_.size() > kMaxLines) lines_.erase(lines_.begin(), lines_.end() - kMaxLines);
    scroll_ = 0;
}

void Console::type(char c) {
    if (c < 0x20 || c > 0x7E || input_.size() >= kMaxInput) return;
    input_ += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
}

void Console::paste(const std::string& text) {
    for (size_t i = 0; i < text.size() && i < 4000; ++i) {
        const char c = text[i];
        if (c == '\n') enter();
        else type(c == '\t' ? ' ' : c);
    }
}

void Console::backspace() {
    if (!input_.empty()) input_.pop_back();
}

void Console::enter() {
    std::vector<std::string> words;
    std::string w;
    for (char c : input_ + " ") {
        if (c != ' ') {
            w += c;
        } else if (!w.empty()) {
            words.push_back(w);
            w.clear();
        }
    }
    if (words.empty()) {
        input_.clear();
        return;
    }
    if (history_.empty() || history_.back() != input_) history_.push_back(input_);
    histPos_ = history_.size();
    print("> " + input_);
    input_.clear();
    if (onCommand) onCommand(words);
}

void Console::historyUp() {
    if (histPos_ == 0) return;
    input_ = history_[--histPos_];
}

void Console::historyDown() {
    if (histPos_ >= history_.size()) return;
    ++histPos_;
    input_ = histPos_ < history_.size() ? history_[histPos_] : "";
}

void Console::page(int dir, int screenH) {
    const int n = rows(screenH);
    const int top = std::max(0, static_cast<int>(lines_.size()) - n);
    scroll_ = std::clamp(scroll_ + dir * (n - 1), 0, top);
}

void Console::draw(std::vector<uint8_t>& rgb, int w, int h) const {
    if (!open_) return;
    const int half = h / 2;
    for (size_t i = 0; i < static_cast<size_t>(half) * w * 3 && i < rgb.size(); ++i) rgb[i] = rgb[i] / 5;
    for (int x = 0; x < w; ++x) {
        uint8_t* p = &rgb[(static_cast<size_t>(half) * w + x) * 3];
        p[0] = 200, p[1] = 160, p[2] = 60;
    }
    const int n = rows(h);
    const int end = static_cast<int>(lines_.size()) - scroll_;
    int y = 3;
    for (int i = std::max(0, end - n); i < end; ++i, y += 9) {
        if (lines_[i].compare(0, 2, "> ") == 0) {
            devText(rgb, w, h, 4, y, lines_[i], 255, 255, 120);
            continue;
        }

        int x = 4;
        bool mark = false;
        size_t p = 0;
        while (p <= lines_[i].size()) {
            const size_t q = std::min(lines_[i].find(kMark, p), lines_[i].size());
            const std::string part = lines_[i].substr(p, q - p);
            devText(rgb, w, h, x, y, part, mark ? 90 : 205, mark ? 230 : 205, mark ? 255 : 205);
            x += static_cast<int>(part.size()) * 6;
            mark = !mark;
            p = q + 1;
        }
    }
    devText(rgb, w, h, 4, half - 10, "] " + input_ + "_", 255, 255, 255);

    const std::string right = scroll_ > 0 ? "MORE" : SCENGINE_NAME " - v" SCENGINE_VERSION;
    const int rx = w - 4 - static_cast<int>(right.size()) * 6;
    if (4 + static_cast<int>(input_.size() + 4) * 6 < rx) devText(rgb, w, h, rx, half - 10, right, 200, 160, 60);
}
