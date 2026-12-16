
#pragma once
#include <cstdint>
#include <string>
#include <vector>

class Catalogs;
class Animations;
struct Level;
class Doors;

struct View {
    double x = 0, y = 0, z = 0;
    int angle = 0;
};

class Renderer {
public:
    bool init(Catalogs& cat, int w, int h, std::string* err);

    void setLightType(int type);
    void setOutdoor(bool outdoor) { outdoor_ = outdoor; }
    void render(const Level& lv, const Animations& anim, const View& v);
    void setDoors(const Doors* doors) { doors_ = doors; }

    bool drawClippedBottomRow = false;

    int pickDoor(int col, int row) const;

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
        int door = -1, col = 0;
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
    const uint8_t* shade(double z) const;

    Catalogs* cat_ = nullptr;
    int W_ = 0, H_ = 0, cx_ = 0, cy_ = 0;
    std::vector<int> colAngle_;
    std::vector<double> colCos_, colRatio_, rowRatio_;
    std::vector<uint8_t> frame_;
    uint8_t pal_[768] = {};
    std::vector<uint8_t> lightTable_;
    int lightStages_ = 59;
    int lightK_ = 382;
    int lightType_ = 0;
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
};
