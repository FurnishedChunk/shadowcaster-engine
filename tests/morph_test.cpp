
#include <cstdio>
#include <string>

#include "player.h"

static int fails = 0;
static void expectInt(long got, long want, const char* what) {
    if (got != want) { std::printf("FAIL %s: got %ld want %ld\n", what, got, want); ++fails; }
}
static void expectStr(const std::string& got, const std::string& want, const char* what) {
    if (got != want) { std::printf("FAIL %s: got '%s' want '%s'\n", what, got.c_str(), want.c_str()); ++fails; }
}

int main() {
    PlayerState p;
    startPlayer(p);

    const int nextExp[7] = {75, 50, 200, 500, 1200, 3200, 8000};
    for (int i = 0; i < 7; ++i) expectInt(p.stored[i].nextExp, nextExp[i], "nextExp");
    expectInt(p.stored[2].level, 2, "form 2 level");
    expectInt(p.stored[2].maxHp, 20, "form 2 maxHp");
    expectInt(p.stored[6].maxHp, 300, "form 6 maxHp");
    expectInt(p.stored[6].strength, 12, "form 6 strength");
    expectInt(p.power, 25, "start power");

    const int h[7] = {38, 38, 20, 32, 32, 38, 51};
    for (int i = 0; i < 7; ++i) expectInt(formBoxHeight(i), h[i], "box height");

    expectStr(startMorph(p, 3, true), "", "no mark: no message");
    expectInt(p.formIndex, 0, "no mark: still human");

    grantForm(p, 6);
    expectStr(startMorph(p, 6, true), "", "morph to 6");
    expectInt(p.formIndex, 6, "form 6");
    expectInt(p.power, 19, "power after morph");
    expectInt(p.morphCountdown, 2880, "countdown");
    expectInt(p.form.level, 6, "active form level");

    grantForm(p, 3);
    startMorph(p, 3, true);
    expectInt(p.formIndex, 0, "non-human: goes back to human");

    p.power = 13;
    expectStr(startMorph(p, 6, true), "You haven't enough power.", "not enough power");
    expectInt(p.formIndex, 0, "failed morph keeps form");
    expectInt(p.power, 13, "failed morph keeps power");
    p.power = 14;
    startMorph(p, 6, true);
    expectInt(p.formIndex, 6, "exact power ok");
    expectInt(p.power, 8, "power 14 - 6");
    startMorph(p, 0, true);

    p.power = 25;
    expectStr(startMorph(p, 6, false), "Not Enough room to morph.", "no headroom");
    expectInt(p.formIndex, 0, "no headroom: stays");

    PlayerState q;
    startPlayer(q);
    q.hands[0].type = 5; q.hands[0].uses = 3;
    q.bag[2].type = 9; q.bag[2].uses = 1;
    q.cursor.type = 7;
    grantForm(q, 1);
    startMorph(q, 1, true);
    expectInt(q.hands[0].type, -1, "form 1 hand empty");
    expectInt(q.bag[2].type, -1, "form 1 bag empty");
    expectInt(q.cursor.type, 7, "cursor kept");
    q.hands[1].type = 11;
    startMorph(q, 0, true);
    expectInt(q.hands[0].type, 5, "human hand restored");
    expectInt(q.bag[2].type, 9, "human bag restored");
    expectInt(q.hands[1].type, -1, "human hand 2 empty");
    startMorph(q, 1, true);
    expectInt(q.hands[1].type, 11, "form 1 hand 2 restored");

    PlayerState r;
    startPlayer(r);
    r.form.hp = 7;
    grantForm(r, 1);
    expectInt(r.stored[1].hp, 10, "sync rounds up at 50 or more");
    r.form.hp = 8;
    grantForm(r, 1);
    expectInt(r.stored[1].hp, 11, "sync rounds down below 50");

    PlayerState d;
    startPlayer(d);
    grantForm(d, 6);
    startMorph(d, 6, true);
    for (int t = 0; t < 2879; ++t) tickPlayer(d);
    expectInt(d.power, 19, "no drain before 2880");
    tickPlayer(d);
    expectInt(d.power, 11, "drain 8 at 2880");

    d.power = 7;
    std::string last;
    for (int t = 0; t < 2880; ++t) for (const auto& m : tickPlayer(d)) last = m;
    expectStr(last, "You ran out of power.", "ran out of power");
    expectInt(d.formIndex, 0, "back to human");
    expectInt(d.dead, 0, "not dead");

    PlayerState e;
    startPlayer(e);
    grantForm(e, 6);
    startMorph(e, 6, true);
    e.power = 0;
    auto blocked = [](int) { return false; };
    for (int t = 0; t < 2880; ++t) tickPlayer(e, blocked);
    expectInt(e.formIndex, 0, "death: returns to human");
    expectInt(e.dead, 1, "death: dead flag");

    PlayerState g;
    startPlayer(g);
    grantForm(g, 3);
    startMorph(g, 3, true);
    g.form.hp = 10;
    const int power0 = g.power;
    for (int t = 0; t < 2800; ++t) tickPlayer(g);
    expectInt(g.form.hp, 10, "form 3: no natural health regen");
    expectInt(g.power, power0, "form 3: no natural power regen");

    std::printf("fails=%d\n", fails);
    return fails;
}
