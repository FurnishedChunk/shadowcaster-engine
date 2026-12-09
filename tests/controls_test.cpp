
#include "controls.h"
#include "hud.h"

#include <cstdio>

namespace {
int fails = 0;
void expect(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++fails;
}
}

int main() {
    HudState hs;
    expect(hs.segment == 7 && hs.form == 1, "start: segment 7, form 1");

    ViewRect r = viewRect(hs);
    expect(r.x == 8 && r.y == 16 && r.w == 208 && r.h == 140, "segment 7 view rect is (8,16) 208x140");

    expect(hitPart(hs, 304, 5).part == Part::Grow, "grow button at (304..314, 0..14)");
    expect(hitPart(hs, 230, 5).part == Part::Shrink, "shrink button at (225..239, 0..14)");
    expect(hitPart(hs, 240, 30).part == Part::None, "empty point on the right board is None");
    expect(hitPart(hs, 234, 75).part == Part::Bag && hitPart(hs, 234, 75).index == 0, "bag slot 0 at (234,75)");
    expect(hitPart(hs, 261, 127).part == Part::Bag && hitPart(hs, 261, 127).index == 7, "bag slot 7 at (261,127)");
    expect(hitPart(hs, 90, 170).part == Part::Hand && hitPart(hs, 90, 170).index == 0, "hand 1 at (85..106, 163..183)");
    expect(hitPart(hs, 120, 170).part == Part::Hand && hitPart(hs, 120, 170).index == 1, "hand 2 at (117..138, 163..183)");
    expect(hitPart(hs, 100, 100).part == Part::View3D, "3D view is View3D");

    expect(viewCell(208, 140, 10, 10) == 1, "cell 1 top-left");
    expect(viewCell(208, 140, 100, 10) == 2, "cell 2 top-middle");
    expect(viewCell(208, 140, 200, 10) == 3, "cell 3 top-right");
    expect(viewCell(208, 140, 10, 130) == 7, "cell 7 bottom-left");
    expect(viewCell(208, 140, 100, 130) == 8, "cell 8 bottom-middle");
    expect(viewCell(208, 140, 200, 130) == 9, "cell 9 bottom-right");

    hudShrink(hs);
    expect(hs.segment == 6 && hs.form == 1, "shrink from 7 gives 6");
    hudGrow(hs);
    expect(hs.segment == 7, "grow from 6 gives 7");
    hudGrow(hs);
    expect(hs.segment == 8 && hs.form == 2, "grow from 7 gives 8 (form 2)");
    hudGrow(hs);
    expect(hs.segment == 8, "grow in form 2 does nothing");
    hudShrink(hs);
    expect(hs.segment == 7 && hs.form == 1, "shrink from form 2 returns to 7");
    hudToggleForm(hs);
    expect(hs.segment == 8 && hs.form == 2, "Tab from form 1 goes to form 2");
    hudToggleForm(hs);
    expect(hs.segment == 7 && hs.form == 1, "Tab from form 2 goes to form 1");
    hudSetSegment(hs, 0);
    hudShrink(hs);
    expect(hs.segment == 0, "shrink at 0 stays 0");
    r = viewRect(hs);
    expect(r.w == 96 && r.h == 65 && r.x == 64 && r.y == 53, "segment 0 view is 96x65 at (64,53)");

    hudSetSegment(hs, 8);
    r = viewRect(hs);
    expect(r.x == 0 && r.y == 0 && r.w == 248 && r.h == 200, "form 2 view is (0,0) 248x200");
    expect(hitPart(hs, 270, 70).part == Part::Hand && hitPart(hs, 270, 70).index == 0, "form 2 hand 1 at (263..284, 65..85)");
    expect(hitPart(hs, 270, 100).part == Part::Bag && hitPart(hs, 270, 100).index == 0, "form 2 bag 0 at (265..283, 92..110)");
    expect(hitPart(hs, 252, 5).part == Part::Shrink, "form 2 shrink at (248..256, 0..14)");

    std::printf("fails=%d\n", fails);
    return fails == 0 ? 0 : 1;
}
