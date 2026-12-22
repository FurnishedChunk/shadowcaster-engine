
#pragma once
#include <cstdint>

struct Level;
class Collision;

struct Player {

    int32_t x = 0, y = 0, z = 0;
    int32_t angle = 0;

    int state = 2;
    int32_t fwdMax = 0x30000, accel = 0, turnMax = 0x17F, backSpeed = 0x10000;
    int32_t eye = 38 << 16;

    int32_t shakeX = 0, shakeY = 0, shakeZ = 0;
    int shakeK = 0;
    int shakeLen = 32;
    int shakeCount = 0;

    int swayY = 0, swayYDir = 1, swayX = 0, swayXDir = 1;

    void shakeStepFly();

    void shakeStepHalf(bool lava = false);

    static const int kFormBox[7][3];
    int form = 0;
    void setForm(int n);
    int32_t formEye() const { return kFormBox[form][2] << 16; }

    int boxW = 35, boxD = 35, boxH = 38;

    bool fwd = false, back = false, strafeL = false, strafeR = false, turnL = false, turnR = false;

    int32_t speed = 0;
    int32_t moveDir = 0;
    int32_t turnAmount = 0;
    int jump = 0;
    int hold = 0;
    int fall = 0;
    bool airborne = false;
    int prevFloorType = 0;
    bool noclip = false;
    const Collision* col = nullptr;
    int lastStepDir = 0;
    const char* message = nullptr;

    void (*onStep)(void* ctx) = nullptr;
    void* onStepCtx = nullptr;

    void (*onWater)(void* ctx) = nullptr;

    void (*onShock)(void* ctx) = nullptr;
    uint8_t inWater = 0;

    void placeAtCell(const Level& lv, int cellX, int cellY, int dir256);
    void enterMap(int mapNumber);
    void stateStep(const Level& lv) { stateTick(lv); }
    void moveStep(const Level& lv);
    void perFrame(const Level& lv);
    void setState2();
    void setState8();
    void setState10();
    void setState80();
    void setStateSurface();
    void setState40();

    bool step(const Level& lv, int dir256, int32_t spd, int32_t dz = 0);

private:
    bool slide(const Level& lv, int32_t dx, int32_t dy, int32_t dz);
    bool fits(const Level& lv, int32_t X, int32_t Y, int32_t Z) const;
    void vertical(const Level& lv);
    void stateTick(const Level& lv);
    void hoverHeight(const Level& lv);
    void shakeStep(const int8_t (*table)[2]);
};
