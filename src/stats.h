
#pragma once
#include <cstdint>
#include <functional>
#include <string>

class EventTable;
struct Event;
using EventHandler = void (*)(Event& ev, void* ctx);
class GameRandom;
class Hud;
class Renderer;
class Items;
class Sprites;

class PlayerStats {
public:

    struct Form {
        int strength = 0;
        int unused08 = 0;
        int defense = 0;
        int ac = 0;
        int health = 0;
        int level = 0;
        int exp = 0;
        int v20 = 0;
        int baseStrength = 0;
        int baseUnused08 = 0;
        int maxHealth = 0;
        int nextExp = 0;
        uint8_t baseDefense[10] = {};
    };

    Form f[7];
    int form = 0;
    int power = 0;
    int maxPower = 0;
    bool canMorph[7] = {};
    int percent = 0;
    int powerRegen = 0;
    int healthRegen = 0;
    int drain = 0;
    int strengthTicks = 0;
    bool strengthOn = false;
    bool light = false;
    bool dead = false;
    bool morphing = false;

    std::function<void()> onRanOutOfPower;
    int mult1 = 100, mult2 = 100;

    bool eatIgnoresHand = false;

    void setRenderer(Renderer* r) { renderer_ = r; }
    int32_t lastUse = 0;

    void allowMorph(int n);
    static EventHandler healthHandler() { return &PlayerStats::healthEvent; }
    static EventHandler powerHandler() { return &PlayerStats::powerEvent; }
    static EventHandler lightHandler() { return &PlayerStats::lightEvent; }

    void enterByScript();
    uint8_t skillFlags = 0;
    uint8_t flag674CC = 0;
    int32_t cat674CD = 0;
    void attach(Hud* hud, Items* items, EventTable* events, Sprites* sprites, const int* selectedHand) {
        hud_ = hud, items_ = items, events_ = events, sprites_ = sprites, selectedHand_ = selectedHand;
    }

    void newGame(GameRandom& rng);

    bool setForm(int n, GameRandom& rng);

    bool monsterHit(int kinds, int32_t least, int32_t most, int aim, GameRandom& rng);

    void syncPercent();

    void tick();

    void addExp(int e, float difficulty);

    bool use(int useType, int x, int y, int selectedHand);

    void eat(int x, int y, int selectedHand);

    void useHand(int x, int y, int selectedHand);

private:
    Hud* hud_ = nullptr;
    Renderer* renderer_ = nullptr;
    Items* items_ = nullptr;
    EventTable* events_ = nullptr;
    Sprites* sprites_ = nullptr;
    const int* selectedHand_ = nullptr;
    void message(const std::string& s);
    bool gainExp(int n, int score, int exp);
    void strengthEffect(bool on);
    int spellLevel(int useType, int selectedHand) const;
    static void healthEvent(Event& e, void* ctx);
    static void powerEvent(Event& e, void* ctx);
    static void lightEvent(Event& e, void* ctx);
};
