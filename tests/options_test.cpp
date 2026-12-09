
#include "menu.h"

#include <cstdio>

namespace {
int fails = 0;
void expect(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++fails;
}

const OptionButtonInfo* find(OptionButton b) {
    for (const OptionButtonInfo& i : optionButtons()) if (i.which == b) return &i;
    return nullptr;
}
}

int main() {

    int enabled = 0;
    for (const OptionButtonInfo& i : optionButtons()) if (i.enabled) ++enabled;
    expect(enabled == 2, "exactly two buttons enabled");
    expect(find(OptionButton::NewGame)->enabled && find(OptionButton::Back)->enabled, "new game and back enabled");
    expect(!find(OptionButton::Load)->enabled, "load (resume) is greyed out");

    expect(find(OptionButton::NewGame)->rect.contains(86, 9) && find(OptionButton::NewGame)->rect.contains(141, 26),
           "new game rect (86,9)-(141,26) inclusive");
    expect(!find(OptionButton::NewGame)->rect.contains(142, 26), "new game rect ends at 141");

    OptionsMenu m;
    expect(optionsClick(m, 100, 15) == OptionsAction::None && !m.open, "click ignored while closed");

    openOptions(m);
    expect(m.open, "open sets open");
    expect(optionsClick(m, 100, 60) == OptionsAction::Close && !m.open, "back button closes the screen");

    openOptions(m);
    expect(optionsClick(m, 100, 85) == OptionsAction::None && m.open && !m.confirming, "greyed load ignored");
    expect(optionsClick(m, 100, 110) == OptionsAction::None && m.open, "greyed save ignored");

    expect(optionsClick(m, 100, 15) == OptionsAction::None && m.confirming, "new game asks for confirmation");
    expect(optionsClick(m, 130, 120) == OptionsAction::None && m.confirming, "click outside yes/no ignored");
    expect(optionsClick(m, 130, 107) == OptionsAction::NewGame && !m.open && !m.confirming,
           "yes (123..154, 101..113) starts the new game and closes");

    openOptions(m);
    optionsClick(m, 100, 15);
    expect(optionsClick(m, 185, 107) == OptionsAction::None && m.open && !m.confirming, "no cancels the confirmation");

    openOptions(m);
    optionsClick(m, 100, 15);
    expect(optionsKey(m, OptionsKey::Back) == OptionsAction::None && m.open && !m.confirming, "Esc cancels confirmation only");
    expect(optionsKey(m, OptionsKey::Back) == OptionsAction::Close && !m.open, "Esc closes when not confirming");

    openOptions(m);
    optionsClick(m, 100, 15);
    expect(optionsKey(m, OptionsKey::Yes) == OptionsAction::NewGame && !m.open, "Y starts the new game");

    openOptions(m);
    optionsClick(m, 100, 15);
    expect(optionsKey(m, OptionsKey::No) == OptionsAction::None && m.open && !m.confirming, "N cancels confirmation");

    openOptions(m);
    expect(optionsKey(m, OptionsKey::Yes) == OptionsAction::None && m.open, "Y does nothing without confirmation");

    std::printf("fails=%d\n", fails);
    return fails == 0 ? 0 : 1;
}
