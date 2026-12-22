
#pragma once
#include <cstdint>
#include <string>
#include <vector>

class Catalogs;
class Animations;
struct Level;
class Doors;
class Sprites;

struct View {
    double x = 0, y = 0, z = 0;
    int angle = 0;
};

constexpr int kPickSprite = 1 << 20;

class Renderer {
public:
    bool init(Catalogs& cat, int w, int h, std::string* err);
    void resize(int w, int h);

    void setLightType(int type);
    void setOutdoor(bool outdoor) { outdoor_ = outdoor; }
    bool outdoor() const { return outdoor_; }

    int viewDist() const { return viewDist_; }
    int viewTarget() const { return viewTarget_; }
    void setViewTarget(int t) { viewTarget_ = t; }
    void setViewDist(int v);

    void buildLightTable(int v) { lightK_ = (v * 0x17F00 + 0x10000) >> 16; }
    void stepViewDist();
    void render(const Level& lv, const Animations& anim, const View& v);
    void setDoors(const Doors* doors) { doors_ = doors; }
    void setSprites(const Sprites* sprites) { sprites_ = sprites; }

    bool drawClippedBottomRow = false;

    int pickDoor(int col, int row) const;

    struct Pick {
        int kind = 0;
        int door = -1;
        int frame = -1;

        int x = 0, y = 0;
        int wallX = 0, wallY = 0;
        int edge = 0;
    };
    Pick pick(int col, int row) const;
    int pickWallX() const { return pickWallX_; }
    int pickWallY() const { return pickWallY_; }

    int width() const { return W_; }
    int height() const { return H_; }
    const std::vector<uint8_t>& pixels() const { return frame_; }
    const uint8_t* palette() const { return pal_; }
    int startwalls = 0, endwalls = 0, startflats = 0, endflats = 0;

private:
    struct Corner { int frame = -1; double s = 0, z = 0, hf = 0, hc = 0; int x = 0, yf = 0, yc = 0; };
    struct Range { int cx, cy, l, r; };
    struct Span {
        uint32_t key;
        int kind = 0;
        const std::vector<uint8_t>* pic = nullptr;
        int32_t sprD = 0, sprLat = 0, sprZr = 0;
        int door = -1, col = 0;
        int frame = -1;
        const uint8_t* colData = nullptr;
        size_t colRows = 0;
        double z = 0, topRel = 0, botNeg = 0;
        bool slope;
        const uint8_t* tex;
        int row, c0, c1;
        double zl, zr;
        int shadeZ;
    };
    struct PV { double s, h, z; int x, y; };

    Corner& corner(const Level& lv, int i, int j);
    bool edgeVisible(Corner& P, Corner& Q);
    void processCell(const Level& lv, const Animations& anim, const Range& rg, std::vector<Range>& next);
    void drawWall(const Level& lv, const Animations& anim, int edge, int x, int y, int value, int c0, int c1);
    void addFace(const Level& lv, const Animations& anim, const Range& rg, bool ceiling);
    void addPolygon(std::vector<PV> poly, const Range& rg, bool ceiling, bool slope, double planeH,
                    const double* plane, const uint8_t* tex);
    void drawSpan(const Span& sp);
    void renderDoor(const Level& lv, const Animations& anim, const Range& rg);
    void drawDoorColumn(const Span& sp);
    void collectSprites();
    void drawSprite(const Span& sp);
    bool spriteHit(const Span& sp, int col, int row) const;
    const uint8_t* shade(double z) const;

    Catalogs* cat_ = nullptr;
    int W_ = 0, H_ = 0, cx_ = 0, cy_ = 0;
    std::vector<int> colAngle_;
    std::vector<double> colCos_, colRatio_, rowRatio_;
    std::vector<uint8_t> frame_;
    uint8_t pal_[768] = {};
    std::vector<uint8_t> lightTable_;
    int lightStages_ = 59;
    int lightK_ = 384;
    int viewDist_ = 0, viewTarget_ = 0;
    int lightType_ = 0;
public:
    int lightType() const { return lightType_; }
private:
    uint8_t fillColor_ = 1;
    bool outdoor_ = true;
    int lightsItem_ = -1, skyItem_ = -1, sky1Item_ = -1, fogItem_ = -1, fog1Item_ = -1;
    int skyLeft_ = -1, skyRight_ = -1;

    View v_;
    double cosA_ = 1, sinA_ = 0;
    int A8192_ = 0;
    int frameNo_ = 0;
    Corner corners_[33 * 33];
    std::vector<Span> spans_;
    const Doors* doors_ = nullptr;
    const Sprites* sprites_ = nullptr;
    std::vector<double> wallDepth_;
    std::vector<int> wallCellX_, wallCellY_, wallEdge_;
    std::vector<int> wallTexCol_, wallTop_;
    mutable int pickWallX_ = 0, pickWallY_ = 0, pickEdge_ = 0;
    mutable int pointX_ = 0, pointY_ = 0;
    int32_t cos256f_[256] = {}, sin256f_[256] = {};
};
