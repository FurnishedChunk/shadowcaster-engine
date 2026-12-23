
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class Catalogs;
class EventTable;
class GameRandom;
class Items;
struct Event;
using EventHandler = void (*)(Event& ev, void* ctx);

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
    void setItems(Items* items) { items_ = items; }

    void setOnEat(std::function<void(int, int)> f) { onEat_ = std::move(f); }

    void start();

    void frame(const HudPlayer& p, const std::vector<uint8_t>& view3d, int w, int h);

    void resetFace(GameRandom& rng);

    void faceTick(int form, GameRandom& rng);

    void message(const std::string& text, int mode, EventTable& events);

    bool click(int x, int y, int button, int& selectedHand, EventTable& events);

    void keyO(int x, int y, int form, EventTable& events);

    int region(int x, int y) const;

    void chooseCursor(int region, int selectedHand);
    void setCursorPic(int num) { cursorPic_ = num; }

    void resetCursorPic(int region) { cursorPic_ = cursor_ + region; }
    int lastRegion() const { return lastRegion_; }

    void drawCursor(std::vector<uint8_t>& screen, int mx, int my) const;

    void buttonFrame(int n, uint8_t color);

    void markGroup(int g) {
        if (g >= 0 && g < 14 && groups_[g].enabled) groups_[g].dirty = true;
    }
    float difficulty() const { return difficulty_; }
    int page() const { return page_; }
    int panel() const { return panel_; }

    void drawHandGroupsNow();

    void toggleForm();

    void enterSteps(int s, const std::function<void()>& show);

    void selectHand(int value, int& selectedHand);

    void eventsCleared() { timedEvent_ = nullptr; }

    static EventHandler timedHandler() { return &Hud::timedTick; }
    void adoptTimedEvent(Event* e, EventTable& events);
    const std::vector<uint8_t>& screen() const { return back_; }

    void blit3D(const std::vector<uint8_t>& view3d, int w, int h);
    void drawPicAt(int num, int x, int y) { drawPic(num, x, y, false); }
    void drawPicMasked(int num, int x, int y) { drawPic(num, x, y, true); }

    void setGroupEnabled(int g, bool on) { groups_[g].enabled = on; }
    void unmarkGroup(int g) { groups_[g].dirty = false; }

    void setShownHealth(int v) { shownHealth_ = v; }

    void setOnMorph(std::function<void(int)> f) { onMorph_ = std::move(f); }
    void drawGroupNow(int g, const HudPlayer& p);
    void drawGemNow(const HudPlayer& p) { drawGem(p); }

    void barsTick(const HudPlayer& p);

    void drawDirtyGroups(const HudPlayer& p);

    void setDead(bool d) { dead_ = d; }

    int faceX() const { return page_ == 2 ? 265 : 248; }
    int faceY() const { return 1; }

    void redrawPageAfterLoading();
    int step() const { return step_; }

    int renderW() const { return renderW_; }
    int renderH() const { return renderH_; }

    int viewX() const { return vl_; }
    int viewY() const { return vt_; }

    void setOnNewGame(std::function<void()> f) { onNewGame_ = std::move(f); }

    void openText(const std::string& text);
    void setOnTextClosed(std::function<void()> f) { onTextClosed_ = std::move(f); }
    bool textShown() const { return page_ == 3 || page_ == 4; }
    void setOnQuit(std::function<void()> f) { onQuit_ = std::move(f); }

    void setOnOpenOptions(std::function<void()> f) { onOpenOptions_ = std::move(f); }

    void setOnUp(std::function<void()> f) { onUp_ = std::move(f); }

    void setOnBand(std::function<void(int)> f) { onBand_ = std::move(f); }

    void openOptions(const std::function<const std::vector<uint8_t>&()>& renderThumb, int v20Sum);

    void returnFromOptions();

    void askQuit();

    void optionsKey(int ch, bool shift, bool ctrl, bool alt);

    void confirmKey(int ch);
    bool confirmOpen() const { return confirm_.open; }
    bool gameRunning() const { return gameRunning_; }
    bool viewShown() const { return viewShown_; }

    int viewLeft() const { return vl_; }
    int viewTop() const { return vt_; }
    int viewRight() const { return vr_; }
    int viewBottom() const { return vb_; }

private:
    struct Pic {
        int w = 0, h = 0, xo = 0, yo = 0;
        const uint8_t* px = nullptr;
    };

    enum Act {
        kNone, kViewSize, kHand, kFaceToggle, kUse3D, kBar, kSlot, kHandSwap, kEat,
        kOptions,
        kUp,
        kBand,
        kMorph,
        kText,
        kOptSound, kOptMusic, kOptReturn, kOptQuit, kOptNewGame, kOptDiff, kOptDiffPick
    };
    struct Button {
        int x0, y0, x1, y1;
        int num;
        int left, right;
    };
    struct Group {
        bool enabled = false, dirty = false;
        int x0 = 0, y0 = 0, x1 = -1, y1 = -1;
        std::vector<Button> b;
    };

    Pic pic(int num) const;
    void drawPic(int num, int x, int y, bool transparent);
    void drawPart(int num, int sx, int sy, int w, int h, int x, int y);
    void fill(int x0, int y0, int x1, int y1, uint8_t c);
    void frameRect(int x0, int y0, int x1, int y1, uint8_t c);
    void drawBorder(int x0, int y0, int x1, int y1);
    void putPx(int x, int y, uint8_t c);

    int textWidth(const std::string& s) const;
    void drawText(const std::string& s);
    void drawTextPass(const std::string& s, int x, int y, bool shadow);

    void setupGroups();
    void hline(int x, int y, int len, uint8_t c);
    void vline(int x, int y, int len, uint8_t c);
    void optFrame(int n, uint8_t c);
    void drawV20Sum(int sum);
    void openConfirm(std::function<void(bool)> done);
    void optMessage(const std::string& a, const std::string& b);
    void drawSnapshot();
    void drawDifficulty();
    void drawSlotText();
    void closeConfirm(bool yes);
    void openPage(int page);
    void setView(int w, int h);
    void changeViewSize(int dir);
    void faceToggle();
    void markHandGroups();
    void markSlotGroups();
    void swapSlotHand2(int slot, int& selectedHand, EventTable& events);
    void swapWithCursor(int& ref, bool isHand, EventTable& events);
    void drawInvItem(int item, const Button& b);
    void drawShadow(int num, int x, int y, uint8_t c);
    int handPicFor(const HudPlayer& p, int i) const;
    void putMessage(const std::string& text, int mode);
    void drawGroup(int g, const HudPlayer& p);
    void drawBars(const HudPlayer& p);
    void drawMegaBars(int power, int health, const HudPlayer& p);
    void drawCompassAt(int angle8, int x, int y);
    void drawGem(const HudPlayer& p);
    void drawFaceNumber(const HudPlayer& p);
    void drawMegaHands(const HudPlayer& p, int g);

    Catalogs* cat_ = nullptr;
    std::vector<uint8_t> back_ = std::vector<uint8_t>(kW * kH, 0);
    Group groups_[14];
    int page_ = 1;
    int step_ = 7;
    int panel_ = 2;
    int savedPanel_ = 2;
    bool msgShrunk_ = false;

    int vl_ = 8, vt_ = 16, vr_ = 216, vb_ = 156;
    int renderW_ = 208, renderH_ = 140;

    int top_ = -1, compass_ = -1, manabar_ = -1, hpbar_ = -1, blankbar_ = -1, leftb_ = -1, rightb_ = -1;
    int inven_ = -1, bbar_ = -1, comm_ = -1, backdrop_ = -1, gem_ = -1, morphA_ = -1, morphB_ = -1, morphC_ = -1;
    int megaaltbar_ = -1, megcomm_ = -1, megamorph_ = -1, megainven_ = -1;
    int redmegabar_ = -1, bluemegabar_ = -1, blankmegabar_ = -1;
    int handIcons_[14] = {};
    int faces_[7][4] = {};
    int techs_[7][2] = {};
    int font_ = -1;
    int cursor_ = -1, cspell_ = -1, cability_ = -1, chand_ = -1;
    int cursorPic_ = -1, lastRegion_ = -1;
    Items* items_ = nullptr;
    std::function<void(int, int)> onEat_;
    std::function<void()> onNewGame_, onQuit_, onOpenOptions_, onUp_, onTextClosed_;

    std::string text_;
    int textLeft_ = 0;
    bool textMore_ = false;
    int maintalk_ = -1;
    void drawTextPage();
    void advanceText();
    std::function<void(int)> onBand_;
    std::function<void(int)> onMorph_;
    int option_ = -1, savShaded_ = -1, retShaded_ = -1;
    bool dead_ = false;
    bool gameRunning_ = true, viewShown_ = true;
    int prevPage_ = 1;
    int savedStep_ = 7;
    bool diffOpen_ = false;

    float difficulty_ = 1.0f, diffSaved_ = 1.0f;

    bool soundOn_ = false, musicOn_ = false, soundLocked_ = true, musicLocked_ = true;
    std::vector<uint8_t> snapshot_;
    struct Confirm {
        bool open = false;
        std::vector<uint8_t> saved;
        std::function<void(bool)> done;
    } confirm_;

    static constexpr int kSlotRect[8][4] = {{234, 75, 253, 93},   {261, 75, 280, 93},   {288, 75, 307, 93},
                                            {234, 101, 253, 119}, {261, 101, 280, 119}, {288, 101, 307, 119},
                                            {234, 127, 253, 145}, {261, 127, 280, 145}};

    int shownPower_ = -1, shownHealth_ = -1;
    int lastAngle_ = -1;

    HudPlayer last_;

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
