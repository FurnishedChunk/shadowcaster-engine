
#include <cstdio>
#include <cstdlib>
#include <string>

#include "items.h"
#include "lib_archive.h"
#include "player.h"

static int fails = 0;
static void expect(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++fails;
}

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : "/mnt/user-data/uploads/SHADOWCD";
    std::string err;
    LibArchive lib;
    if (!lib.open(dir + "/SHADOW.LIB", &err)) { std::printf("open: %s\n", err.c_str()); return 1; }

    std::vector<ItemType> types;
    expect(loadItemTypes(lib, types, &err), "itemtype.nfo loads");
    expect(types.size() == 66, "66 item types");
    const ItemType* fire = findItemType(types, 2);
    expect(fire && fire->name == "FIRE WAND" && fire->useCode == 2 && fire->startUses == 100 && fire->costPerUse == 8,
           "type 2 is FIRE WAND (use 2, 100 uses, 8 per use)");
    const ItemType* potion = findItemType(types, 45);
    expect(potion && potion->name == "HEALTH POTION" && potion->useCode == 13 && potion->tier == 1 &&
           potion->startUses == 6 && potion->costPerUse == 1 && (potion->flags & 0x08),
           "type 45 is HEALTH POTION (use 13, tier 1, 6 uses, 1 per use, keep flag)");
    const ItemType* tablet = findItemType(types, 6);
    expect(tablet && tablet->name == "FIRE TABLET", "type 6 is FIRE TABLET (not the potion)");

    std::vector<LevelItem> items;
    expect(loadLevelItems(lib, "ruinsa", items, &err), "ruinsa.itm loads");
    expect(items.size() == 8, "ruinsa has 8 items");
    expect(items[2].cellX == 2 && items[2].cellY == 1 && items[2].typeId == 2 && items[2].uses == 40,
           "item 2 at (2,1) is FIRE WAND with 40 uses");

    PlayerState p;
    startPlayer(p);
    expect(p.form.maxHp == 25 && p.form.hp == 25 && p.form.nextExp == 75 && p.form.strength == 2 && p.power == 25,
           "start values: 25 hp, next level 75, strength 2, power 25");
    expect(p.hands[0].empty() && p.hands[1].empty(), "start with empty hands");

    p.form.hp = 10;
    for (int i = 0; i < 6; ++i) pickUpItem(p, *potion, potion->startUses);
    p.selectedHand = 1;
    for (int i = 0; i < 6; ++i) useHandItem(p, types.data(), 66, 1);
    expect(p.hands[0].type == potion->id && p.hands[0].uses == 0,
           "after 6 uses the potion stays with 0 uses (keep flag 0x08)");
    p.hands[0].type = potion->id;
    p.hands[0].uses = 0;
    expect(useHandItem(p, types.data(), 66, 1) == "Item Out of Power", "empty potion says Out of Power");

    PlayerState q;
    startPlayer(q);
    q.form.hp = 10;
    pickUpItem(q, *potion, 6);
    q.effects.push_back(Effect{Effect::Health, 0, 1 * 105});
    int healed = 0;
    for (int t = 0; t < 105; ++t) { tickPlayer(q); }
    healed = q.form.hp - 10;
    expect(healed == 3, "health effect tier 1 heals 3 over 105 ticks");

    PlayerState s;
    startPlayer(s);
    const ItemType* strength0 = findItemType(types, 44);
    pickUpItem(s, *strength0, 10);
    s.selectedHand = 1;
    const ItemType* strength = findItemType(types, 44);
    expect(strength && strength->useCode == 31, "type 44 is STRENGTH POTION (use 31)");
    useHandItem(s, types.data(), 66, 1);
    expect(s.form.strength == 12, "strength potion gives +10");
    for (int t = 0; t < 6300; ++t) tickPlayer(s);
    expect(s.form.strength == 2, "strength returns after 6300 ticks");

    PlayerState e;
    startPlayer(e);
    addExperience(e, 80);
    expect(e.form.level == 2 && e.form.maxHp == 50, "80 exp gives level 2 with 50 max hp");
    expect(e.form.nextExp == 75 + 150, "next level needs cumulative 225");

    PlayerState full;
    startPlayer(full);
    for (int i = 0; i < 10; ++i) pickUpItem(full, *potion, 6);
    expect(!pickUpItem(full, *potion, 6), "11th item cannot be picked up (2 hands + 8 bag)");

    std::printf("fails=%d\n", fails);
    return fails ? 1 : 0;
}
