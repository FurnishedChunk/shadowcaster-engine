
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

class Catalogs;
class Collision;
class GameRandom;
struct Level;

class Swing {
public:

    struct World {
        int form = 0;
        int extra = 0;
        int32_t x = 0, y = 0, z = 0;
        int angle = 0;
        int boxW = 0, boxD = 0, boxH = 0;
        int mouseY = 0;
        int left = 0, top = 0, right = 0, bottom = 0;
        const Level* level = nullptr;
        Collision* col = nullptr;
        GameRandom* rng = nullptr;
        std::function<void(int monster, int power)> onMonster;
        std::function<void(int32_t value)> onWall;
    };

    void init(Catalogs& cat);

    void start(int kind, bool left, int mouseX);

    void tick(const World& w);

    void reset();
    void hide() { pic_ = -1; }
    bool active() const { return kind_ != 0; }

    void draw(std::vector<uint8_t>& view, int w, int h, bool advance);

private:
    struct Pic {
        int w = 0, h = 0;
        const uint8_t* px = nullptr;
    };
    Pic pic(int num) const;
    void place(int num, int sx = 0, int w = 0, int h = 0);
    void fists(const World& w);
    void human(const World& w);
    void beast(const World& w);
    void seek(const World& w, int reach, int power);
    void finish();
    void scaled(std::vector<uint8_t>& view, int W, int H, int num, int sx, int w, int h, int corner, int x, int y) const;

    Catalogs* cat_ = nullptr;
    int first_[7] = {-1, -1, -1, -1, -1, -1, -1};
    int topChop_ = -1, backChop_ = -1, openHand_ = -1, spark_ = -1;

    int kind_ = 0;
    int stage_ = 0;
    int wait_ = 0;
    int mouseX_ = 0;
    bool left_ = false;
    bool struck_ = false;
    bool fresh_ = true;
    int order_[5] = {-1, -1, -1, -1, -1};

    int pic_ = -1;
    int sx_ = 0, w_ = 0, h_ = 0;
    int handX_ = 0, handY_ = 0;
    bool flip_ = false;
    bool sparkOn_ = false;
    int sparkLeft_ = 0;
    int sparkX_ = 0, sparkY_ = 0;
};
