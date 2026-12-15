#include "player.h"

#include <algorithm>
#include <cmath>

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
    } else if (state == 0x40) {

        shakeStep(kShakeB);
        vertical(lv);

    }
}

void Player::setState2() {

    state = 2;
    shakeLen = 8;
    shakeK = 0;
    fwdMax = 0x30000;
    accel = 0x800;
    turnMax = 0x17F;
    eye = boxH;
}

void Player::setState8() {

    state = 8;
    shakeLen = 16;
    shakeX = shakeY = shakeZ = 0;
    fwdMax = 0x10000;
    accel = 0x400;
    turnMax = 0x17F;
    eye = 6;
}

void Player::setState40() {

    state = 0x40;
    shakeLen = 16;
    shakeX = shakeY = shakeZ = 0;
    fwdMax = 0x40000;
    turnMax = 0x17F;
    eye = boxH;
}

void Player::enterMap(int mapNumber) {
    if (mapNumber == 3 || mapNumber == 5 || mapNumber == 17 || mapNumber == 19 || mapNumber == 23) {
        setState40();
    } else {
        setState2();
    }
    prevFloorType = 0;
}

void Player::perFrame(const Level& lv) {
    if (airborne) return;
    const int ft = lv.floorType(x >> 22, y >> 22);
    if (ft == prevFloorType) return;
    prevFloorType = ft;
    if (state == 2 || state == 8) {
        if (ft == 3 || ft == 7 || ft == 8) setState8();
        else setState2();
    }
}

bool Player::canOccupy(const Level& lv, int32_t X, int32_t Y) const {
    const int xmin = (X >> 16) - boxW / 2, xmax = xmin + boxW;
    const int ymin = (Y >> 16) - boxD / 2, ymax = ymin + boxD;
    const int cx0 = xmin >> 6, cx1 = (xmax - 1) >> 6;
    const int cy0 = ymin >> 6, cy1 = (ymax - 1) >> 6;

    for (int gx = cx0 + 1; gx <= cx1; ++gx)
        for (int cy = cy0; cy <= cy1; ++cy)
            if (lv.g(gx, cy) != 0 || lv.solid(gx - 1, cy) != lv.solid(gx, cy)) return false;

    for (int gy = cy0 + 1; gy <= cy1; ++gy)
        for (int cx = cx0; cx <= cx1; ++cx)
            if (lv.e(cx, gy) != 0 || lv.solid(cx, gy - 1) != lv.solid(cx, gy)) return false;
    return true;
}

bool Player::step(const Level& lv, int dir256, int32_t spd) {
    const int32_t dx = mul16(spd, cos256(dir256));
    const int32_t dy = -mul16(spd, sin256(dir256));
    const int32_t ox = x, oy = y;
    if (noclip) {
        x = std::clamp(x + dx, 0x10000, kWorldMax - 1);
        y = std::clamp(y + dy, 0x10000, kWorldMax - 1);
        if (onStep) onStep(onStepCtx);
        return true;
    }
    if (canOccupy(lv, x + dx, y + dy)) { x += dx; y += dy; }
    else if (canOccupy(lv, x, y + dy)) { y += dy; }
    else if (canOccupy(lv, x + dx, y)) { x += dx; }
    else return false;

    const int top = (z >> 16) + boxH;
    if (top >= (lv.ceilingHeight(x, y) >> 16) && lv.floorType(x >> 22, y >> 22) != 3) {
        message = "You Are Too Big To Fit.";
        x = ox;
        y = oy;
        return false;
    }
    if (onStep) onStep(onStepCtx);
    return true;
}

void Player::vertical(const Level& lv) {
    const int32_t floorZ = lv.floorHeight(x, y);
    const int32_t ceilZ = lv.ceilingHeight(x, y);
    if (state == 0x40) {
        if (z > ceilZ - 0xC6C00) z = ceilZ - 0xC6C00;
        if (floorZ > z) z += 0x9F00;
        return;
    }
    if (state != 2 && state != 8) return;
    if (jump > 1) {
        --jump;
        hold = 7;
        z += 0x13E00;
        if (ceilZ - 0xC6C00 < z) { jump = 1; hold = 0; }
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
        z -= ((fall / 2) + 1) * 0x9F00;
        if (z < floorZ) {
            z = floorZ;
            if (fall >= 4) jump = fall / 3;
            fall = 0;
        }
    } else if (z < floorZ) {
        z += 0x9F00;
    }
}

void Player::tick(const Level& lv) {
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
    stateTick(lv);
}
