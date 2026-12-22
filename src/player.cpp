#include "player.h"

#include <algorithm>
#include <cmath>

#include "collide.h"
#include "level.h"

namespace {
constexpr double kPi = 3.14159265358979323846;
int32_t cos256(int a) { return static_cast<int32_t>(std::lround(std::cos((a & 255) * 2 * kPi / 256) * 65536)); }
int32_t sin256(int a) { return static_cast<int32_t>(std::lround(std::sin((a & 255) * 2 * kPi / 256) * 65536)); }
int32_t mul16(int32_t a, int32_t b) { return static_cast<int32_t>((static_cast<int64_t>(a) * b) >> 16); }
constexpr int32_t kWorldMax = 0x7C00000;
}

void Player::placeAtCell(const Level& lv, int cellX, int cellY, int dir256) {

    x = (cellX * 64 + 32) << 16;
    y = (cellY * 64 + 32) << 16;
    if (dir256 < 256) angle = dir256 * 256;
    z = lv.floorHeight(x, y);
    speed = 0;
    jump = hold = fall = 0;
    airborne = false;
}

static const int8_t kShakeA[16][2] = {{4, 2}, {3, 3}, {3, 4}, {2, 5}, {2, 6}, {3, 7}, {4, 8}, {4, 9},
                                      {4, 8}, {3, 7}, {3, 6}, {2, 5}, {2, 4}, {3, 3}, {3, 2}, {4, 1}};
static const int8_t kShakeB[16][2] = {{4, -4}, {4, -3}, {4, -2}, {4, -1}, {4, 0}, {4, 1}, {4, 2}, {4, 3},
                                      {4, 4},  {4, 3},  {4, 2},  {4, 1},  {4, 0}, {4, -1}, {4, -2}, {4, -3}};

void Player::shakeStepHalf(bool lava) {
    if (lava ? shakeCount >= 0 : shakeCount > 0) {
        --shakeCount;
        return;
    }
    const int8_t* pair = kShakeA[shakeK & 15];
    shakeZ = pair[1] * 0x9F00 / 2;
    shakeCount = pair[0] * 4;
    if (++shakeK == shakeLen) shakeK = 0;
}

void Player::shakeStep(const int8_t (*table)[2]) {
    if (shakeCount > 0) {
        --shakeCount;
        return;
    }
    const int8_t* pair = table[shakeK & 15];
    shakeZ = pair[1] * 0x9F00;
    shakeCount = pair[0];
    if (++shakeK == shakeLen) shakeK = 0;
}

void Player::shakeStepFly() {
    if (shakeCount > 0) {
        --shakeCount;
        return;
    }
    const int8_t* pair = kShakeB[shakeK & 15];
    shakeZ = pair[1] * 0x9F00 / 2;
    shakeCount = pair[0] * 4;
    if (++shakeK == shakeLen) shakeK = 0;
}

void Player::hoverHeight(const Level& lv) {
    const int32_t top = lv.ceilingHeight(x, y) - 0xC6C00;
    if (z > top) z = top;
    if (lv.floorHeight(x, y) > z) z += 0x9F00;
}

void Player::stateTick(const Level& lv) {
    if (state == 2) {
        vertical(lv);
    } else if (state == 8) {
        vertical(lv);
        shakeStep(kShakeA);

        if (swayYDir != 0) { if (++swayY >= 12) swayYDir = 0; }
        else { if (--swayY <= -12) swayYDir = 1; }
        if (swayXDir != 0) { if (--swayX <= -32) swayXDir = 0; }
        else { if (++swayX >= 32) swayXDir = 1; }
        shakeX = swayX * 2048;
        shakeY = swayY * 2048;
    } else if (state == 0x10) {
        shakeStep(kShakeB);
        hoverHeight(lv);
    } else if (state == 0x80) {
        shakeStepFly();
        hoverHeight(lv);
    } else if (state == 0x40) {

        if (onWater) onWater(onStepCtx);
        shakeStep(kShakeB);
        hoverHeight(lv);

    }
}

const int Player::kFormBox[7][3] = {{35, 35, 38}, {35, 35, 38}, {35, 35, 20}, {35, 35, 32},
                                    {35, 35, 32}, {35, 35, 38}, {35, 35, 51}};

void Player::setForm(int n) {
    if (n < 0 || n > 6) return;
    form = n;
    boxW = kFormBox[n][0];
    boxD = kFormBox[n][1];
    boxH = kFormBox[n][2];
}

void Player::setState2() {

    state = 2;
    turnMax = 0x17F;
    eye = formEye();
    if (form == 3) return;
    shakeLen = 8;
    shakeK = 0;

    if (form == 2 || form == 5) shakeX = shakeY = shakeZ = 0;
    fwdMax = form == 6 ? 0x10000 : 0x30000;

    if (form == 6) accel = 0x400;
    else if (form == 0 || form == 1 || form == 4) accel = 0x800;
}

void Player::setState8() {

    state = 8;
    shakeLen = 16;
    shakeK = 0;
    shakeX = shakeY = shakeZ = 0;
    fwdMax = 0x10000;
    accel = 0x400;
    turnMax = 0x17F;
    eye = 6 << 16;
}

void Player::setState10() {

    state = 0x10;
    shakeLen = 16;
    shakeK = 0;
    shakeX = shakeY = shakeZ = 0;
    fwdMax = 0x40000;
    accel = 0x800;
    turnMax = 0x17F;
    backSpeed = 0x10000;
    eye = formEye();
}

void Player::setState80() {

    state = 0x80;
    shakeLen = 16;
    shakeK = 0;
    shakeX = shakeY = shakeZ = 0;
    fwdMax = 0x8000;
    accel = 0x2AA;
    turnMax = 0x47D;
    backSpeed = 0x8000;
    eye = formEye();
}

void Player::setState40() {

    state = 0x40;
    shakeLen = 16;
    shakeK = 0;
    shakeX = shakeY = shakeZ = 0;
    fwdMax = 0x40000;
    turnMax = 0x17F;
    eye = formEye();
}

void Player::setStateSurface() {
    if (form == 3) setState80();
    else if (form == 5) setState10();
    else setState8();
}

void Player::enterMap(int mapNumber) {

    if (mapNumber == 3 || mapNumber == 5 || mapNumber == 17 || mapNumber == 19 || mapNumber == 23 ||
        (mapNumber == 25 && state == 0x40)) {
        setState40();
        inWater = 1;
    } else {
        inWater = 0;
        if (form == 3) setState80();
        else if (form == 5) setState10();
        else setState2();
    }
    prevFloorType = 0;
}

void Player::perFrame(const Level& lv) {
    if (airborne) return;
    const int ft = lv.floorType(x >> 22, y >> 22);
    if (ft == prevFloorType) return;
    prevFloorType = ft;
    if (state == 2 || state == 8) {
        if (ft == 3 || ft == 7 || ft == 8) {
            setState8();
            if (onWater) onWater(onStepCtx);
        } else {
            setState2();
            if (ft == 11 && onShock) onShock(onStepCtx);
        }
    } else if (state == 0x10 || state == 0x80) {

        if ((ft >= 1 && ft <= 5) || (ft >= 7 && ft <= 9)) {
            if (state == 0x10) setState10();
            else setState80();
        }
    }
}

bool Player::fits(const Level& lv, int32_t X, int32_t Y, int32_t Z) const {
    if (!col) return true;
    return !col->hits(lv, X, Y, makeBox(X, Y, Z, boxW, boxD, boxH));
}

bool Player::slide(const Level& lv, int32_t dx, int32_t dy, int32_t dz) {
    if (noclip) {
        x = std::clamp(x + dx, 0x10000, kWorldMax - 1);
        y = std::clamp(y + dy, 0x10000, kWorldMax - 1);
        z += dz;
        return true;
    }

    if (fits(lv, x + dx, y + dy, z + dz)) { x += dx; y += dy; z += dz; return true; }
    if (fits(lv, x, y + dy, z + dz)) { y += dy; z += dz; return true; }
    if (fits(lv, x + dx, y, z + dz)) { x += dx; z += dz; return true; }
    return false;
}

bool Player::step(const Level& lv, int dir256, int32_t spd, int32_t dz) {
    const int32_t dx = mul16(spd, cos256(dir256));
    const int32_t dy = -mul16(spd, sin256(dir256));
    const int32_t ox = x, oy = y, oz = z;
    if (!slide(lv, dx, dy, dz)) return false;

    if (!noclip) {
        const int top = (z >> 16) + boxH;
        if (top >= (lv.ceilingHeight(x, y) >> 16) && lv.floorType(x >> 22, y >> 22) != 3) {
            message = "You Are Too Big To Fit.";
            x = ox;
            y = oy;
            z = oz;
            return false;
        }
    }
    if (onStep) onStep(onStepCtx);
    lastStepDir = dir256 & 255;
    return true;
}

void Player::vertical(const Level& lv) {
    const int32_t floorZ = lv.floorHeight(x, y);
    const int32_t ceilZ = lv.ceilingHeight(x, y);
    if (state != 2 && state != 8) return;

    if (jump > 1) {
        --jump;
        hold = 7;
        const bool moved = slide(lv, 0, 0, 0x13E00);
        if (!moved || ceilZ - 0xC6C00 < z) { jump = 1; hold = 0; }
    } else if (jump == 1) {
        --hold;
        fall = 0;
        if (hold <= 0) {
            jump = 0;
            airborne = false;
            perFrame(lv);
        }
    } else if (z > floorZ) {
        ++fall;
        if (!slide(lv, 0, 0, -((fall / 2) + 1) * 0x9F00)) fall = 0;
        if (z < floorZ) {
            z = floorZ;
            if (fall >= 4) jump = fall / 3;
            fall = 0;
        }
    } else if (z < floorZ) {
        slide(lv, 0, 0, 0x9F00);
    }
}

void Player::moveStep(const Level& lv) {
    if (turnL || turnR) {
        turnAmount = std::min(std::max(turnAmount + 15, 64), turnMax);
        angle += (turnL ? turnAmount : 0) - (turnR ? turnAmount : 0);
    } else {
        turnAmount = 0;
    }
    if (strafeL || strafeR) {
        speed = backSpeed;
        moveDir = angle + (strafeL ? 0x4000 : -0x4000);
        fwd = back = turnL = turnR = false;
    } else if (back) {
        fwd = false;
        speed = backSpeed;
        moveDir = angle - 0x8000;
    } else if (fwd) {
        if (jump == 0) speed += accel;
        speed = std::min(speed, fwdMax);
        moveDir = angle;
    } else if (speed > 0) {
        speed = std::max(0, speed - accel * 2);
    }
    if (speed != 0 && !step(lv, (moveDir >> 8) & 255, speed)) speed = 0;
    angle &= 0xFFFF;
}
