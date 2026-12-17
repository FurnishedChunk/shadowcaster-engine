
#pragma once
#include <cstdint>
#include <string>
#include <vector>

class Catalogs;
class EventTable;
class GameRandom;
struct Event;

struct HudPlayer {
    int form = 0;
    int health = 25, maxHealth = 25;
    int power = 25, maxPower = 25;
    int value20 = 0;
    int selectedHand = 0;
    bool canMorph[7] = {true, false, false, false, false, false, false};
    int angle8 = 0;
    int32_t eyeZ = 0;
    int cellB = 0, cellD = 0;
};

class Hud {
public:
    static constexpr int kW = 320, kH = 200;

    bool init(Catalogs& cat, std::string* err);

    void openPage1();

    void frame(const HudPlayer& p, const std::vector<uint8_t>& view3d, int w, int h);

    void resetFace(GameRandom& rng);

    void faceTick(int form, GameRandom& rng);

    void message(const std::string& text, int mode, EventTable& events);

    void eventsCleared() { timedEvent_ = nullptr; }
    const std::vector<uint8_t>& screen() const { return back_; }
    int viewX() const { return 8; }
    int viewY() const { return 16; }

private:
    struct Pic {
        int w = 0, h = 0, xo = 0, yo = 0;
        const uint8_t* px = nullptr;
    };
    Pic pic(int num) const;
    void drawPic(int num, int x, int y, bool transparent);
    void drawPart(int num, int sx, int sy, int w, int h, int x, int y);
    void fill(int x0, int y0, int x1, int y1, uint8_t c);
    void frameRect(int x0, int y0, int x1, int y1, uint8_t c);
    void putPx(int x, int y, uint8_t c);

    int textWidth(const std::string& s) const;
    void drawText(const std::string& s);
    void drawTextPass(const std::string& s, int x, int y, bool shadow);

    void drawGroup(int g, const HudPlayer& p);
    void drawBars(const HudPlayer& p);
    void drawCompass(int angle8);
    void drawGem(const HudPlayer& p);
    void drawFaceNumber(const HudPlayer& p);

    Catalogs* cat_ = nullptr;
    std::vector<uint8_t> back_ = std::vector<uint8_t>(kW * kH, 0);
    bool enabled_[14] = {}, dirty_[14] = {};

    int top_ = -1, compass_ = -1, manabar_ = -1, hpbar_ = -1, blankbar_ = -1, leftb_ = -1, rightb_ = -1;
    int inven_ = -1, bbar_ = -1, comm_ = -1, backdrop_ = -1, gem_ = -1, morphA_ = -1, morphB_ = -1, morphC_ = -1;
    int handIcons_[14] = {};
    int faces_[7][4] = {};
    int techs_[7][2] = {};
    int font_ = -1;

    int shownPower_ = -1, shownHealth_ = -1;
    int lastAngle_ = -1;

    int tx_ = 0, ty_ = 0, shadowType_ = 0;
    uint8_t shadowColor_ = 0;

    bool timedShown_ = false;
    Event* timedEvent_ = nullptr;
    EventTable* events_ = nullptr;
    std::string timedText_;
    static void timedTick(Event& e, void* ctx);

    int faceState_ = 0, faceWait_ = 0;
    const int* faceSeq_ = nullptr;
    void handleFace(int form, GameRandom& rng);
};
