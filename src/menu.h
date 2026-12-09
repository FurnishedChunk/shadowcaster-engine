
#pragma once

#include <vector>

struct ScreenRect {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool contains(int x, int y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
};

enum class OptionButton { Load, Save, Back, Sound, Music, Quit, NewGame, Brightness };

struct OptionButtonInfo {
    OptionButton which;
    ScreenRect rect;
    bool enabled;
};

const std::vector<OptionButtonInfo>& optionButtons();

ScreenRect confirmYesRect();
ScreenRect confirmNoRect();

struct OptionsMenu {
    bool open = false;
    bool confirming = false;
};

enum class OptionsAction { None, Close, NewGame };

enum class OptionsKey { Back, Yes, No };

void openOptions(OptionsMenu& m);

OptionsAction optionsClick(OptionsMenu& m, int x, int y);

OptionsAction optionsKey(OptionsMenu& m, OptionsKey key);
