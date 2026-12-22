#include "render.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "anim.h"
#include "castr.h"
#include "door.h"
#include "level.h"
#include "sprites.h"

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kMaxDepth = 384.0;

double sin8192(int i) { return std::sin(((i & 8191) + 0.5) * kPi / 4096.0); }

double cot4096(int i) { return 1.0 / std::tan(((i & 4095) + 0.5) * kPi / 4096.0); }

double cos256(int a) { return std::cos((a & 255) * 2.0 * kPi / 256.0); }
double sin256(int a) { return std::sin((a & 255) * 2.0 * kPi / 256.0); }

int floorInt(double v) { return static_cast<int>(std::floor(v)); }

int32_t fxMul(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint64_t>((static_cast<int64_t>(a) * b) >> 16)));
}

int32_t fxDiv(int32_t a, int32_t b) {
    if (b == 0) return 0;
    return static_cast<int32_t>((static_cast<int64_t>(a) * 65536) / b);
}
constexpr double kNoWall = 384.0 + 1.0 / 65536.0;

int roundHalfTrunc(double v) { return static_cast<int>(v + 0.5); }
}

void Renderer::resize(int w, int h) {

    W_ = std::min(w & ~3, 302);
    H_ = std::min(h, 200);
    cx_ = W_ / 2;
    cy_ = H_ / 2;
    frame_.assign(static_cast<size_t>(W_) * H_, 0);

    colAngle_.resize(W_ + 1);
    colCos_.resize(W_ + 1);
    colRatio_.resize(W_ + 1);
    for (int i = 0; i <= W_; ++i) {
        colAngle_[i] = roundHalfTrunc(std::atan(static_cast<double>(cx_ - (i + 1)) / cx_) * 4096.0 / kPi);
        colCos_[i] = sin8192(colAngle_[i] + 2048);
        colRatio_[i] = static_cast<double>((i + 1) - cx_) / cx_;
    }
    wallDepth_.assign(W_, kNoWall);
    wallCellX_.assign(W_, 0);
    wallCellY_.assign(W_, 0);
    wallEdge_.assign(W_, 0);
    wallTexCol_.assign(W_, 0);
    wallTop_.assign(W_, 0);
    rowRatio_.resize(H_);
    for (int r = 0; r < H_; ++r) rowRatio_[r] = (cy_ - r + 0.5) / cx_;
    spans_.clear();
}

bool Renderer::init(Catalogs& cat, int w, int h, std::string* err) {
    cat_ = &cat;
    resize(w, h);

    for (int a = 0; a < 256; ++a) {
        cos256f_[a] = static_cast<int32_t>(std::cos(a * 2.0 * kPi / 256.0) * 65536.0 + 0.5);
        sin256f_[a] = static_cast<int32_t>(std::sin(a * 2.0 * kPi / 256.0) * 65536.0 + 0.5);
    }

    auto need = [&](const char* name) {
        const int n = cat.find(name);
        if (n < 0 && err) *err = std::string("not found in the catalogs: ") + name;
        return n;
    };
    startwalls = need("startwalls");
    endwalls = need("endwalls");
    startflats = need("startflats");
    endflats = need("endflats");
    const int startlights = need("startlights");
    skyItem_ = need("sky");
    sky1Item_ = need("sky1");
    fogItem_ = need("fog");
    fog1Item_ = need("fog1");
    const int palItem = need("palette");
    if (startwalls < 0 || endwalls < 0 || startflats < 0 || endflats < 0 || startlights < 0 || palItem < 0)
        return false;
    lightsItem_ = startlights + 1;

    const std::vector<uint8_t>* pal = cat.get(palItem);
    if (!pal || pal->size() < 768) {
        if (err) *err = "cannot read the palette";
        return false;
    }
    for (int i = 0; i < 768; ++i) pal_[i] = static_cast<uint8_t>((*pal)[i] * 255 / 63);

    setLightType(0);
    return !lightTable_.empty();
}

void Renderer::setLightType(int type) {
    lightType_ = type;
    std::vector<uint8_t> table;

    const int item = lightsItem_ + (type == 3 ? 0 : type);
    if (!cat_->getRaw(item, table) || table.size() < 256) {
        std::fprintf(stderr, "cannot read the light table %d\n", type);
        return;
    }
    if (type == 3) {
        const std::vector<uint8_t>* gold = cat_->get(cat_->find("goldmask"));
        if (gold && gold->size() >= 256)
            for (auto& b : table) b = (*gold)[b];
    }
    lightTable_ = table;
    lightStages_ = std::max(1, static_cast<int>(table.size() / 256));

    if (type == 0 || type == 3) fillColor_ = 1;
    else if (type == 4) fillColor_ = 0x52;
    else fillColor_ = table.size() > 0x3AFF ? table[0x3AFF] : 1;

    skyLeft_ = (type == 1) ? fogItem_ : skyItem_;
    skyRight_ = (type == 1) ? fog1Item_ : sky1Item_;
}

void Renderer::setViewDist(int v) {
    viewDist_ = v;

    lightK_ = (v * 0x17F00 + 0x10000) >> 16;
}

void Renderer::stepViewDist() {

    int v = viewDist_;
    if (v < viewTarget_) v = std::min(v + 8, viewTarget_);
    else if (v > viewTarget_) v = std::max(v - 8, viewTarget_);
    if (v != viewDist_) setViewDist(v);
}

const uint8_t* Renderer::shade(double z) const {

    int i = std::clamp(static_cast<int>(z), 0, 384);
    int stage = (lightStages_ * i) / lightK_;
    if (stage >= lightStages_) stage = lightStages_ - 1;
    return lightTable_.data() + stage * 256;
}

Renderer::Corner& Renderer::corner(const Level& lv, int i, int j) {
    Corner& c = corners_[std::clamp(j, 0, 32) * 33 + std::clamp(i, 0, 32)];
    if (c.frame == frameNo_) return c;
    c.frame = frameNo_;
    const double dx = 64.0 * i - v_.x;
    const double dy = 64.0 * j - v_.y;
    c.z = dx * cosA_ - dy * sinA_;
    c.s = dx * sinA_ + dy * cosA_;
    c.hf = lv.b(i, j) - v_.z;
    c.hc = lv.d(i, j) - v_.z;
    if (c.z >= 1.0) {
        const double k = cx_ / c.z;
        c.x = cx_ + floorInt(c.s * k);
        c.yf = cy_ - floorInt(c.hf * k);
        c.yc = cy_ - floorInt(c.hc * k);
    }
    return c;
}

bool Renderer::edgeVisible(Corner& P, Corner& Q) {
    if (P.z > kMaxDepth && Q.z > kMaxDepth) return false;
    if (P.z < 0 && Q.z < 0) return false;
    const double ds = Q.s - P.s, dz = Q.z - P.z;
    double tl = 0, tr = 0;
    if (P.z < 1.0) {
        const double den = ds + dz;
        if (std::fabs(den) < 1.0 / 64.0) return false;
        tl = -(P.s + P.z) / den;
        if (P.z + tl * dz < 0) return false;
        P.x = 0;
    }
    if (Q.z < 1.0) {
        const double den = ds - dz;
        if (std::fabs(den) < 1.0 / 64.0) return false;
        tr = (P.z - P.s) / den;
        if (P.z + tr * dz < 0) return false;
        Q.x = W_;
        if (P.z < 1.0 && tr < tl) return false;
    }
    return P.x != Q.x;
}

void Renderer::drawWall(const Level& lv, const Animations& anim, int edge, int x, int y, int value, int c0, int c1) {
    int s = value;
    if (value >= 0 && value < static_cast<int>(anim.wallXlat.size())) s = anim.wallXlat[value];
    const std::vector<uint8_t>* tex = cat_->get(startwalls + s);
    if (!tex || tex->size() < 130) return;
    const int first = (*tex)[0] | ((*tex)[1] << 8);
    const int rows = ((*tex)[0]) * 4;
    int bottomH = 0;
    double d = 0, t = 0;
    int off = 0;
    switch (edge) {
        case 0: d = v_.y - 64.0 * y; t = v_.x; off = 4096; bottomH = lv.f(x, y); break;
        case 1: d = 64.0 * (x + 1) - v_.x; t = v_.y; off = 2048; bottomH = lv.h(x + 1, y); break;
        case 2: d = 64.0 * (y + 1) - v_.y; t = -v_.x; off = 4096; bottomH = lv.f(x, y + 1); break;
        default: d = v_.x - 64.0 * x; t = -v_.y; off = 2048; bottomH = lv.h(x, y); break;
    }
    const int topH = bottomH + 4 * first;
    const uint8_t* src = tex->data();
    const size_t srcSize = tex->size();
    for (int c = c0; c <= c1; ++c) {
        const int theta = (A8192_ + colAngle_[c] + off) & 4095;
        int col = floorInt(t + d * cot4096(theta)) & 63;
        if (c == c0 && col == 63) col = 0;
        if (c == c1 && col == 0) col = 63;
        const double z = (d / sin8192(theta)) * colCos_[c];
        if (z > kMaxDepth || z <= 0) continue;
        const uint8_t* sh = shade(z);
        const double p = z / (cx_ + 6);
        const double e = (topH - v_.z) / p;
        int topRow = cy_ - floorInt(e);
        wallTop_[c] = topRow;
        double read = (e - std::floor(e)) * p;
        if (topRow < 0) {
            read += -topRow * p;
            topRow = 0;
        }
        const double b = (v_.z - bottomH) / p + 1.0;
        int bottomRow = (b < cy_) ? cy_ + floorInt(b) : H_ - 1;
        if (bottomRow < 0 || topRow >= H_) continue;
        bottomRow = std::min(bottomRow, H_ - 1);
        wallDepth_[c] = z;
        wallCellX_[c] = x;
        wallCellY_[c] = y;
        wallEdge_[c] = edge;
        wallTexCol_[c] = col;
        const size_t colStart = 130 + static_cast<size_t>(rows) * col;
        for (int r = topRow; r <= bottomRow; ++r) {
            const size_t idx = colStart + static_cast<size_t>(read);
            const uint8_t px = idx < srcSize ? src[idx] : 0;
            frame_[static_cast<size_t>(r) * W_ + c] = sh[px];
            read += p;
        }
    }
}

void Renderer::renderDoor(const Level& lv, const Animations& anim, const Range& rg) {
    const int x = rg.cx, y = rg.cy;
    const int idx = doors_ ? doors_->find(x, y) : -1;
    if (idx < 0) {
        std::fprintf(stderr, "RenderDoor: Door not located\n");
        std::exit(1);
    }
    const Door& d = doors_->list()[idx];
    if (d.width == 0) return;

    const bool alongX = !d.yDir;
    double ex[2], ey[2];
    if (alongX) { ex[0] = 64.0 * x; ex[1] = 64.0 * x + d.width; ey[0] = ey[1] = 64.0 * y + 32; }
    else { ey[0] = 64.0 * y; ey[1] = 64.0 * y + d.width; ex[0] = ex[1] = 64.0 * x + 32; }

    double es[2], ez[2];
    int ec[2];
    for (int k = 0; k < 2; ++k) {
        const double dx = ex[k] - v_.x, dy = ey[k] - v_.y;
        es[k] = dx * sinA_ + dy * cosA_;
        ez[k] = dx * cosA_ - dy * sinA_;
        ec[k] = ez[k] >= 1.0 ? cx_ + floorInt(es[k] * cx_ / ez[k]) : -1;
    }
    if (ez[0] > kMaxDepth && ez[1] > kMaxDepth) return;
    if (ez[0] < 0 && ez[1] < 0) return;
    if (ez[0] < 1.0 && ez[1] < 1.0) return;
    for (int k = 0; k < 2; ++k) {
        if (ez[k] >= 1.0) continue;

        const int o = 1 - k;
        const double t = ez[k] / (ez[k] - ez[o]);
        const double sCross = es[k] + (es[o] - es[k]) * t;
        ec[k] = sCross < 0 ? 0 : W_;
    }

    const int lo = std::max(std::min(ec[0], ec[1]), rg.l);
    const int hi = std::min(std::max(ec[0], ec[1]) - 1, rg.r);
    if (lo > hi) return;

    int s = d.texValue;
    if (s >= 0 && s < static_cast<int>(anim.wallXlat.size())) s = anim.wallXlat[s];
    const std::vector<uint8_t>* tex = cat_->get(startwalls + s);
    if (!tex || tex->size() < 130) return;
    const size_t rows = static_cast<size_t>((*tex)[0]) * 4;
    const int off = alongX ? 4096 : 2048;
    const double dist = alongX ? v_.y - ey[0] : ex[0] - v_.x;
    const double shift = alongX ? v_.x + 64 - (64.0 * x + d.width) : v_.y + 64 - (64.0 * y + d.width);

    const int bottomH = lv.B[y * 32 + x];
    const double topRel = bottomH + d.height - v_.z;
    const double botNeg = v_.z - bottomH;
    for (int c = lo; c <= hi; ++c) {
        const int theta = (A8192_ + colAngle_[c] + off) & 4095;
        const double z = (std::fabs(dist) / sin8192(theta)) * colCos_[c];
        if (z < 1.0 || z > kMaxDepth) continue;
        const int col = floorInt(dist * cot4096(theta) + shift) & 63;
        const size_t start = 130 + rows * col;
        if (start >= tex->size()) continue;
        Span sp{};
        sp.kind = d.transparent ? 4 : 2;
        sp.door = idx;
        sp.col = c;
        sp.colData = tex->data() + start;
        sp.colRows = std::min(rows, tex->size() - start);
        sp.z = z;
        sp.topRel = topRel;
        sp.botNeg = botNeg;
        sp.slope = false;
        const uint32_t zKey = static_cast<uint32_t>(std::min(4095.0, std::floor(z * 8.0)));
        sp.key = (zKey << 20) | (static_cast<uint32_t>(255 - c) << 11) |
                 (static_cast<uint32_t>(spans_.size()) & 0x7FF);
        spans_.push_back(sp);
    }
}

void Renderer::drawDoorColumn(const Span& sp) {
    const uint8_t* sh = shade(sp.z);
    const double p = sp.z / cx_;
    int topRow = cy_ - floorInt(sp.topRel * cx_ / sp.z);
    double read = 0;
    if (topRow < 0) {
        read += -topRow * p;
        topRow = 0;
    }
    int bottomRow = cy_ + floorInt(sp.botNeg * cx_ / sp.z + 1.0);
    const bool clipped = bottomRow > H_ - 1;
    if (clipped) bottomRow = H_ - 1;
    if (bottomRow <= 0 || topRow >= H_) return;

    int last = sp.kind == 4 ? bottomRow - 1 : bottomRow;
    if (sp.kind == 4 && clipped && drawClippedBottomRow) last = bottomRow;
    for (int r = topRow; r <= last; ++r) {
        const size_t i = static_cast<size_t>(read);
        const uint8_t px = i < sp.colRows ? sp.colData[i] : 0;
        if (sp.kind == 2 || px != 0) frame_[static_cast<size_t>(r) * W_ + sp.col] = sh[px];
        read += p;
    }
}

void Renderer::collectSprites() {
    if (!sprites_) return;
    const int a = v_.angle & 255;
    const int32_t Xc = static_cast<int32_t>(std::lround(v_.x * 65536.0));
    const int32_t Yc = static_cast<int32_t>(std::lround(v_.y * 65536.0));
    const int32_t Zc = static_cast<int32_t>(std::lround(v_.z * 65536.0));
    constexpr int32_t kRange = 384 * 65536;
    for (int idx : sprites_->used()) {
        const SpriteFrame& f = sprites_->at(idx);
        const int32_t dx = f.X - Xc, dy = f.Y - Yc;
        if (dx < -kRange || dx > kRange || dy < -kRange || dy > kRange) continue;
        const int32_t lat = fxMul(dx, sin256f_[a]) + fxMul(dy, cos256f_[a]);
        const int32_t depth = fxMul(dx, cos256f_[a]) - fxMul(dy, sin256f_[a]);
        if (depth < 65536 || depth > kRange) continue;
        int pic = f.pic;
        if (f.dirs != 0) pic += ((a - f.angle + 128) >> 5) & 7;
        Span sp{};
        sp.kind = 3;
        sp.frame = idx;
        sp.slope = false;
        sp.row = -1;
        sp.pic = sprites_->isLoaded(pic) ? cat_->get(pic) : nullptr;
        sp.sprD = depth & 0x01FFE000;
        sp.sprLat = lat;
        sp.sprZr = f.Z - Zc;

        sp.key = (static_cast<uint32_t>(depth >> 13) << 20) | (static_cast<uint32_t>(spans_.size()) & 0x7FF);
        spans_.push_back(sp);
    }
}

void Renderer::drawSprite(const Span& sp) {
    if (!sp.pic || sp.pic->size() < 4) return;
    const std::vector<uint8_t>& pic = *sp.pic;
    const int base = static_cast<int16_t>(pic[0] | (pic[1] << 8));
    const int numCols = static_cast<int16_t>(pic[2] | (pic[3] << 8));
    const int32_t D = sp.sprD;
    const int w2 = cx_;
    const int32_t s = fxDiv(w2 * 65536, D);
    const int32_t r = 65536 / w2;
    const int32_t t = fxMul(D, r);
    int left = w2 + (fxMul(sp.sprLat - base * 65536, s) >> 16);
    uint32_t u = 0;
    if (left < 0) {
        u = static_cast<uint32_t>(t) * static_cast<uint32_t>(-left);
        left = 0;
    }
    const uint8_t* sh = shade(D >> 16);
    const double dz = D / 65536.0;
    for (int x = left; x < W_; ++x) {
        const uint32_t colIdx = u >> 16;
        u += static_cast<uint32_t>(t);
        if (colIdx >= static_cast<uint32_t>(numCols)) break;
        if (dz > wallDepth_[x]) continue;
        const size_t offPos = 4 + colIdx * 2;
        if (offPos + 1 >= pic.size()) break;
        const size_t off = pic[offPos] | (pic[offPos + 1] << 8);
        if (off == 0 || off + 2 > pic.size()) continue;
        const int a = pic[off], b = pic[off + 1];
        const uint8_t* px = pic.data() + off + 2;
        const size_t npx = a >= b ? static_cast<size_t>(a - b + 1) : 0;
        int top = cy_ - (fxMul(sp.sprZr + a * 65536, s) >> 16);
        int bottom = cy_ - (fxMul(sp.sprZr + b * 65536, s) >> 16);
        uint32_t v = 0;
        if (top < 0) {
            v = static_cast<uint32_t>(t) * static_cast<uint32_t>(-top);
            top = 0;
        }
        const bool clipped = bottom > H_ - 1;
        if (clipped) bottom = H_ - 1;
        if (bottom < 0 || top >= H_) continue;
        if (bottom - top + 1 <= 0) continue;

        const int last = (clipped && drawClippedBottomRow) ? bottom : bottom - 1;
        for (int row = top; row <= last; ++row) {
            const size_t i = v >> 16;
            v += static_cast<uint32_t>(t);
            if (i >= npx || off + 2 + i >= pic.size()) continue;
            const uint8_t c = px[i];
            if (c != 0) frame_[static_cast<size_t>(row) * W_ + x] = sh[c];
        }
    }
}

bool Renderer::spriteHit(const Span& sp, int col, int row) const {
    if (!sp.pic || sp.pic->size() < 4 || col < 0 || col >= W_) return false;
    const std::vector<uint8_t>& pic = *sp.pic;
    const int base = static_cast<int16_t>(pic[0] | (pic[1] << 8));
    const int numCols = static_cast<int16_t>(pic[2] | (pic[3] << 8));
    const int32_t D = sp.sprD;
    const int32_t s = fxDiv(cx_ * 65536, D);
    const int32_t t = fxMul(D, 65536 / cx_);
    const int left = cx_ + (fxMul(sp.sprLat - base * 65536, s) >> 16);
    if (col < left) return false;
    const uint32_t colIdx = (static_cast<uint32_t>(t) * static_cast<uint32_t>(col - left)) >> 16;
    if (colIdx >= static_cast<uint32_t>(numCols)) return false;
    if (D / 65536.0 > wallDepth_[col]) return false;
    const size_t offPos = 4 + colIdx * 2;
    if (offPos + 1 >= pic.size()) return false;
    const size_t off = pic[offPos] | (pic[offPos + 1] << 8);
    if (off + 2 > pic.size()) return false;
    const int a = pic[off], b = pic[off + 1];
    const int top0 = cy_ - (fxMul(sp.sprZr + a * 65536, s) >> 16);
    int bottom = cy_ - (fxMul(sp.sprZr + b * 65536, s) >> 16);
    int top = top0 < 0 ? 0 : top0;
    if (bottom > H_ - 1) bottom = H_ - 1;
    if (row < top || row > bottom) return false;
    const uint32_t v = static_cast<uint32_t>(t) * static_cast<uint32_t>(row - top0);
    const size_t i = off + 2 + (v >> 16);
    return i < pic.size() && pic[i] != 0;
}

int Renderer::pickDoor(int col, int row) const {
    const Pick p = pick(col, row);
    if (p.kind == 5) return kPickSprite + p.frame;
    if (p.kind == 4) return p.door;
    return -1;
}

Renderer::Pick Renderer::pick(int col, int row) const {
    Pick r;
    r.x = pointX_;
    r.y = pointY_;

    auto wallCell = [&]() {
        if (col >= 0 && col < W_) {
            pickWallX_ = wallCellX_[col];
            pickWallY_ = wallCellY_[col];
        }
    };
    auto finish = [&](Pick& p) {
        p.wallX = pickWallX_;
        p.wallY = pickWallY_;
        p.edge = pickEdge_;
    };
    for (auto it = spans_.rbegin(); it != spans_.rend(); ++it) {
        const Span& sp = *it;
        if (sp.kind == 3) {
            if (spriteHit(sp, col, row)) {
                r.kind = 5;
                r.frame = sp.frame;
                finish(r);
                return r;
            }
        } else if (sp.kind == 2 || sp.kind == 4) {
            if (sp.col == col) {
                r.kind = 4;
                r.door = sp.door;
                wallCell();
                finish(r);
                return r;
            }
        } else if (sp.row == row && col >= sp.c0 && col < sp.c1) {

            r.kind = (sp.key & 0x80000u) ? 3 : 2;
            const double xl = v_.x + sp.zl * cosA_ + sp.zl * sinA_ * colRatio_[sp.c0];
            const double yl = v_.y - sp.zl * sinA_ + sp.zl * cosA_ * colRatio_[sp.c0];
            double dx, dy;
            if (!sp.slope) {
                dx = sp.zl * sinA_ / cx_;
                dy = sp.zl * cosA_ / cx_;
            } else {
                const double xr = v_.x + sp.zr * cosA_ + sp.zr * sinA_ * colRatio_[sp.c1];
                const double yr = v_.y - sp.zr * sinA_ + sp.zr * cosA_ * colRatio_[sp.c1];
                dx = (xr - xl) / (sp.c1 - sp.c0);
                dy = (yr - yl) / (sp.c1 - sp.c0);
            }
            pointX_ = floorInt(xl + dx * (col - sp.c0));
            pointY_ = floorInt(yl + dy * (col - sp.c0));
            r.x = pointX_;
            r.y = pointY_;
            wallCell();
            finish(r);
            return r;
        }
    }

    if (col >= 0 && col < W_ && wallDepth_[col] != kNoWall) {
        r.kind = 1;
        wallCell();
        pickEdge_ = wallEdge_[col];

        pointX_ = wallTexCol_[col];
        pointY_ = std::max(0, floorInt((row - wallTop_[col]) * wallDepth_[col] / (cx_ + 6)));
    }
    r.x = pointX_;
    r.y = pointY_;
    finish(r);
    return r;
}

void Renderer::processCell(const Level& lv, const Animations& anim, const Range& rg, std::vector<Range>& next) {
    const int x = rg.cx, y = rg.cy;
    Corner* c[4] = {&corner(lv, x, y), &corner(lv, x + 1, y), &corner(lv, x + 1, y + 1), &corner(lv, x, y + 1)};

    if (lv.fl(x, y) & 0x80) renderDoor(lv, anim, rg);
    for (int k = 0; k < 4; ++k) {
        Corner& P = *c[k];
        Corner& Q = *c[(k + 1) & 3];
        if (!edgeVisible(P, Q)) continue;
        if (!(P.x < Q.x)) continue;
        int wall = 0;
        switch (k) {
            case 0: wall = lv.e(x, y); break;
            case 1: wall = lv.g(x + 1, y); break;
            case 2: wall = lv.e(x, y + 1); break;
            default: wall = lv.g(x, y); break;
        }
        const int l = std::max(P.x, rg.l);
        const int r = std::min(Q.x - 1, rg.r);
        if (l > r) continue;
        if (wall != 0) {
            drawWall(lv, anim, k, x, y, wall, l, r);
        } else {
            static const int nx[4] = {0, 1, 0, -1}, ny[4] = {-1, 0, 1, 0};
            const int tx = x + nx[k], ty = y + ny[k];
            if (Level::inMap(tx, ty)) next.push_back({tx, ty, l, r});
        }
    }
    addFace(lv, anim, rg, false);
    if (!outdoor_) addFace(lv, anim, rg, true);
}

static void planeFrom(const double* p0, const double* p1, const double* p2, double* out) {
    const double u[3] = {p0[0] - p1[0], p0[1] - p1[1], p0[2] - p1[2]};
    const double v[3] = {p2[0] - p1[0], p2[1] - p1[1], p2[2] - p1[2]};
    const double ns = u[1] * v[2] - u[2] * v[1];
    const double nh = u[2] * v[0] - u[0] * v[2];
    const double nz = u[0] * v[1] - u[1] * v[0];
    out[0] = ns;
    out[1] = nh;
    out[2] = nz;
    out[3] = ns * p0[0] + nh * p0[1] + nz * p0[2];
}

void Renderer::addFace(const Level& lv, const Animations& anim, const Range& rg, bool ceiling) {
    const int x = rg.cx, y = rg.cy;
    const int fl = lv.fl(x, y);
    const int shape = ceiling ? (fl & 0x38) >> 3 : (fl & 7);
    if (shape >= 4) return;
    int value = ceiling ? lv.c(x, y) : lv.a(x, y);
    if (value >= 0 && value < static_cast<int>(anim.flatXlat.size())) value = anim.flatXlat[value];
    const std::vector<uint8_t>* tex = cat_->get(startflats + value);
    if (!tex || tex->size() < 4096) return;

    Corner* c[4] = {&corner(lv, x, y), &corner(lv, x + 1, y), &corner(lv, x + 1, y + 1), &corner(lv, x, y + 1)};
    auto pv = [&](int i) {
        const Corner& k = *c[i];
        return PV{k.s, ceiling ? k.hc : k.hf, k.z, k.x, ceiling ? k.yc : k.yf};
    };
    auto plane3 = [&](int a, int b, int d, double* out) {
        const PV A = pv(a), B = pv(b), D = pv(d);
        const double pa[3] = {A.s, A.h, A.z}, pb[3] = {B.s, B.h, B.z}, pd[3] = {D.s, D.h, D.z};
        planeFrom(pa, pb, pd, out);
    };
    const uint8_t* t = tex->data();
    double plane[4];
    if (shape == 0) {
        const double h = (ceiling ? lv.d(x, y) : lv.b(x, y)) - v_.z;
        if (!ceiling && h >= 0) return;
        if (ceiling && h <= 0) return;
        std::vector<PV> poly = ceiling ? std::vector<PV>{pv(3), pv(2), pv(1), pv(0)}
                                       : std::vector<PV>{pv(0), pv(1), pv(2), pv(3)};
        addPolygon(poly, rg, ceiling, false, h, nullptr, t);
    } else if (shape == 1) {
        if (ceiling) {
            plane3(3, 2, 1, plane);
            addPolygon({pv(3), pv(2), pv(1), pv(0)}, rg, ceiling, true, 0, plane, t);
        } else {
            plane3(0, 1, 2, plane);
            addPolygon({pv(0), pv(1), pv(2), pv(3)}, rg, ceiling, true, 0, plane, t);
        }
    } else {
        static const int floorTri[2][2][3] = {{{0, 1, 2}, {2, 3, 0}}, {{0, 1, 3}, {1, 2, 3}}};
        static const int ceilTri[2][2][3] = {{{3, 2, 1}, {3, 1, 0}}, {{3, 2, 0}, {2, 1, 0}}};
        const auto& tri = ceiling ? ceilTri[shape - 2] : floorTri[shape - 2];
        for (int k = 0; k < 2; ++k) {
            plane3(tri[k][0], tri[k][1], tri[k][2], plane);
            addPolygon({pv(tri[k][0]), pv(tri[k][1]), pv(tri[k][2])}, rg, ceiling, true, 0, plane, t);
        }
    }
}

void Renderer::addPolygon(std::vector<PV> poly, const Range& rg, bool ceiling, bool slope, double planeH,
                          const double* plane, const uint8_t* tex) {

    const double N = slope ? 1.0 : std::max(1.0, std::fabs(planeH));
    std::vector<PV> clipped;
    const size_t n = poly.size();
    for (size_t i = 0; i < n; ++i) {
        const PV& a = poly[i];
        const PV& b = poly[(i + 1) % n];
        if (a.z >= N) clipped.push_back(a);
        if ((a.z >= N) != (b.z >= N)) {
            const double t = (N - a.z) / (b.z - a.z);
            PV m{a.s + (b.s - a.s) * t, a.h + (b.h - a.h) * t, N, 0, 0};
            const double k = cx_ / N;
            m.x = cx_ + floorInt(m.s * k);
            m.y = cy_ - floorInt(m.h * k);
            clipped.push_back(m);
        }
    }
    const int m = static_cast<int>(clipped.size());
    if (m < 3) return;

    int top = 0;
    for (int i = 1; i < m; ++i)
        if (clipped[i].y < clipped[top].y) top = i;
    struct Walker { int from, to; int64_t x, step; int yEnd; };
    auto setup = [&](Walker& w, int from, int to) {
        w.from = from;
        w.to = to;
        w.x = static_cast<int64_t>(clipped[from].x) * 65536;
        const int dy = clipped[to].y - clipped[from].y;
        w.step = dy != 0 ? (static_cast<int64_t>(clipped[to].x - clipped[from].x) * 65536) / dy : 0;
        w.yEnd = clipped[to].y;
    };
    Walker left{}, right{};
    setup(left, top, (top - 1 + m) % m);
    setup(right, top, (top + 1) % m);
    int used = 2;
    int y = clipped[top].y;
    while (true) {
        while (left.yEnd <= y && used <= m) {
            if (left.to == right.to) { used = m + 1; break; }
            setup(left, left.to, (left.to - 1 + m) % m);
            ++used;
        }
        while (right.yEnd <= y && used <= m) {
            if (right.to == left.to) { used = m + 1; break; }
            setup(right, right.to, (right.to + 1) % m);
            ++used;
        }
        if (left.yEnd <= y || right.yEnd <= y) break;
        const int end = std::min(left.yEnd, right.yEnd);
        for (; y < end; ++y) {
            if (y >= H_) return;
            if (y >= 0) {
                int l = static_cast<int>(left.x >> 16);
                int r = static_cast<int>(right.x >> 16);

                const int rEnd = rg.r + 1;
                l = std::max(l, rg.l);
                r = std::min(r, rEnd);
                if (l < rEnd && r > l) {
                    Span sp{};
                    sp.slope = slope;
                    sp.tex = tex;
                    sp.row = y;
                    sp.c0 = l;
                    sp.c1 = r;
                    if (!slope) {
                        const double z = planeH / rowRatio_[y];
                        if (z > kMaxDepth || z <= 0) goto next;
                        sp.zl = sp.zr = z;
                    } else {
                        const double dl = plane[2] + plane[1] * rowRatio_[y] + plane[0] * colRatio_[l];
                        const double dr = plane[2] + plane[1] * rowRatio_[y] + plane[0] * colRatio_[r];
                        if (dl == 0 || dr == 0) goto next;
                        sp.zl = plane[3] / dl;
                        sp.zr = plane[3] / dr;
                        if (sp.zl < 1 || sp.zl > kMaxDepth || sp.zr < 1 || sp.zr > kMaxDepth) goto next;
                    }
                    {
                        const uint32_t zKey = static_cast<uint32_t>(std::min(4095, static_cast<int>(sp.zl * 8)));
                        const uint32_t colKey = static_cast<uint32_t>(255 - std::min(l, 255));
                        sp.key = (zKey << 20) | (ceiling ? 0x80000u : 0u) | (colKey << 11) |
                                 static_cast<uint32_t>(spans_.size() & 0x7FF);
                        spans_.push_back(sp);
                    }
                }
            }
        next:
            left.x += left.step;
            right.x += right.step;
        }
    }
}

void Renderer::drawSpan(const Span& sp) {
    const uint8_t* sh = shade(sp.zl);
    uint8_t* dst = frame_.data() + static_cast<size_t>(sp.row) * W_;

    const double xl = v_.x + sp.zl * cosA_ + sp.zl * sinA_ * colRatio_[sp.c0];
    const double yl = v_.y - sp.zl * sinA_ + sp.zl * cosA_ * colRatio_[sp.c0];
    double dx, dy;
    if (!sp.slope) {
        dx = sp.zl * sinA_ / cx_;
        dy = sp.zl * cosA_ / cx_;
    } else {
        const double xr = v_.x + sp.zr * cosA_ + sp.zr * sinA_ * colRatio_[sp.c1];
        const double yr = v_.y - sp.zr * sinA_ + sp.zr * cosA_ * colRatio_[sp.c1];
        const int count = sp.c1 - sp.c0;
        dx = (xr - xl) / count;
        dy = (yr - yl) / count;
    }
    double X = xl, Y = yl;
    for (int c = sp.c0; c < sp.c1; ++c) {
        const int tx = floorInt(X) & 63;
        const int ty = floorInt(Y) & 63;
        dst[c] = sh[sp.tex[ty * 64 + tx]];
        X += dx;
        Y += dy;
    }
}

void Renderer::render(const Level& lv, const Animations& anim, const View& v) {
    v_ = v;

    std::fill(frame_.begin(), frame_.end(), fillColor_);

    if (outdoor_) {
        const std::vector<uint8_t>* left = cat_->get(skyLeft_);
        const std::vector<uint8_t>* right = cat_->get(skyRight_);
        if (left && right && left->size() > 8 && right->size() > 8) {
            const int skyW = (*left)[0] | ((*left)[1] << 8);
            const int skyH = (*left)[2] | ((*left)[3] << 8);
            const int rows = std::min(skyH, H_);
            const int skip = skyH - rows;
            const int P = 2 * (255 - v.angle);
            int firstW, firstCol;
            const std::vector<uint8_t>* firstPic;
            const std::vector<uint8_t>* secondPic;
            if (P < 256) { firstPic = left; secondPic = right; firstCol = P; firstW = 255 - P; }
            else { firstPic = right; secondPic = left; firstCol = P - 255; firstW = 511 - P; }
            firstW = std::min(firstW, W_);
            for (int r = 0; r < rows; ++r) {
                const size_t srcRow = 8 + static_cast<size_t>(r + skip) * skyW;
                uint8_t* dst = frame_.data() + static_cast<size_t>(r) * W_;
                for (int i = 0; i < W_; ++i) {
                    const std::vector<uint8_t>* pic = i < firstW ? firstPic : secondPic;
                    const int col = i < firstW ? firstCol + i : i - firstW;
                    const size_t idx = srcRow + col;
                    dst[i] = idx < pic->size() ? (*pic)[idx] : 0;
                }
            }
        }
    }

    ++frameNo_;
    spans_.clear();
    std::fill(wallDepth_.begin(), wallDepth_.end(), kNoWall);
    A8192_ = v.angle * 32;
    cosA_ = cos256(v.angle);
    sinA_ = sin256(v.angle);
    const int vx = std::clamp(static_cast<int>(std::floor(v.x / 64.0)), 0, 31);
    const int vy = std::clamp(static_cast<int>(std::floor(v.y / 64.0)), 0, 31);
    std::vector<Range> cur{{vx, vy, 0, W_ - 1}}, next;
    for (int gen = 0; gen < 256 && !cur.empty(); ++gen) {
        next.clear();
        for (size_t i = 0; i < cur.size(); ++i) {
            Range rg = cur[i];
            if (rg.cx == -1) continue;
            for (size_t j = i + 1; j < cur.size(); ++j) {
                Range& o = cur[j];
                if (o.cx != rg.cx || o.cy != rg.cy) continue;
                if (rg.r + 1 == o.l) { rg.r = o.r; o.cx = -1; }
                else if (rg.l - 1 == o.r) { rg.l = o.l; o.cx = -1; }
                break;
            }
            processCell(lv, anim, rg, next);
        }
        cur.swap(next);
    }

    collectSprites();

    std::stable_sort(spans_.begin(), spans_.end(), [](const Span& a, const Span& b) { return a.key > b.key; });
    for (const Span& sp : spans_) {
        if (sp.kind == 2 || sp.kind == 4) drawDoorColumn(sp);
        else if (sp.kind == 3) drawSprite(sp);
        else drawSpan(sp);
    }
}
