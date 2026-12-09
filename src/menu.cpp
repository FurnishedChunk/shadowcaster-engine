#include "menu.h"

const std::vector<OptionButtonInfo>& optionButtons() {
    static const std::vector<OptionButtonInfo> buttons = {
        {OptionButton::Load,       {86, 77, 141, 95},   false},
        {OptionButton::Save,       {86, 100, 145, 122}, false},
        {OptionButton::Back,       {86, 54, 135, 72},   true},
        {OptionButton::Sound,      {91, 130, 136, 147}, false},
        {OptionButton::Music,      {91, 152, 136, 179}, false},
        {OptionButton::Quit,       {86, 31, 135, 49},   false},
        {OptionButton::NewGame,    {86, 9, 141, 26},    true},
        {OptionButton::Brightness, {92, 175, 131, 190}, false},
    };
    return buttons;
}

ScreenRect confirmYesRect() { return {123, 101, 154, 113}; }
ScreenRect confirmNoRect() { return {170, 101, 201, 113}; }

void openOptions(OptionsMenu& m) {
    m.open = true;
    m.confirming = false;
}

OptionsAction optionsClick(OptionsMenu& m, int x, int y) {
    if (!m.open) return OptionsAction::None;
    if (m.confirming) {

        if (confirmYesRect().contains(x, y)) {
            m.confirming = false;
            m.open = false;
            return OptionsAction::NewGame;
        }
        if (confirmNoRect().contains(x, y)) {
            m.confirming = false;
            return OptionsAction::None;
        }
        return OptionsAction::None;
    }
    for (const OptionButtonInfo& b : optionButtons()) {
        if (!b.rect.contains(x, y)) continue;
        if (!b.enabled) return OptionsAction::None;
        if (b.which == OptionButton::Back) {
            m.open = false;
            return OptionsAction::Close;
        }
        if (b.which == OptionButton::NewGame) {
            m.confirming = true;
            return OptionsAction::None;
        }
        return OptionsAction::None;
    }
    return OptionsAction::None;
}

OptionsAction optionsKey(OptionsMenu& m, OptionsKey key) {
    if (!m.open) return OptionsAction::None;
    if (m.confirming) {
        if (key == OptionsKey::Yes) {
            m.confirming = false;
            m.open = false;
            return OptionsAction::NewGame;
        }
        if (key == OptionsKey::No || key == OptionsKey::Back) m.confirming = false;
        return OptionsAction::None;
    }
    if (key == OptionsKey::Back) {
        m.open = false;
        return OptionsAction::Close;
    }
    return OptionsAction::None;
}
