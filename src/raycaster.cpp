#include "raycaster.h"

#include "lights.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace {

struct Rgb {
    uint8_t r, g, b;
};

Rgb shade(Rgb c, double k) {
    return Rgb{static_cast<uint8_t>(c.r * k), static_cast<uint8_t>(c.g * k), static_cast<uint8_t>(c.b * k)};
}

uint32_t pack(Rgb c) {
    return 0xff000000u | (static_cast<uint32_t>(c.r) << 16) | (static_cast<uint32_t>(c.g) << 8) | c.b;
}

}

double eyeHeight(const TileMap& map, const Player& player) {
    const int cx = static_cast<int>(std::floor(player.x));
    const int cy = static_cast<int>(std::floor(player.y));
    double footZ = map.floorAt(cx, cy);

    if (map.indoor) {
        const double ceil = map.ceilingAt(cx, cy);
        if (footZ + player.eyeOffset >= ceil - kCeilingMargin) footZ = ceil - kCeilingMargin - player.eyeOffset;
    }
    return std::floor(footZ + player.eyeOffset) + 0.5;
}

Player fixedStartPlayer() {
    Player p;
    p.x = 1.5;
    p.y = 6.5;
    p.angle = 0.0;
    return p;
}

bool canOccupy(const TileMap& map, double x, double y, double half, const std::vector<Door>* doors) {
    const double lx = x - half, rx = x + half;
    const double ly = y - half, ry = y + half;

    const int x0 = static_cast<int>(std::floor(lx));
    const int x1 = static_cast<int>(std::floor(rx - 1e-9));
    const int y0 = static_cast<int>(std::floor(ly));
    const int y1 = static_cast<int>(std::floor(ry - 1e-9));

    for (int iy = y0; iy <= y1; ++iy) {
        for (int ix = x0; ix <= x1; ++ix) {
            if (map.solid(ix, iy)) return false;
        }
    }

    for (int k = x0 + 1; k <= x1; ++k) {
        for (int iy = y0; iy <= y1; ++iy) {
            if (map.westEdge(k, iy) != 0) return false;
        }
    }

    for (int k = y0 + 1; k <= y1; ++k) {
        for (int ix = x0; ix <= x1; ++ix) {
            if (map.northEdge(ix, k) != 0) return false;
        }
    }

    if (doors) {
        for (const auto& d : *doors) {
            if (doorBlocksBox(d, x, y, half)) return false;
        }
    }
    return true;
}

RayHit castRay(const TileMap& map, double px, double py, double rayX, double rayY) {
    RayHit r;
    const double kInf = 1e30;
    int mapX = static_cast<int>(std::floor(px));
    int mapY = static_cast<int>(std::floor(py));

    const double deltaX = rayX == 0.0 ? kInf : std::fabs(1.0 / rayX);
    const double deltaY = rayY == 0.0 ? kInf : std::fabs(1.0 / rayY);

    int stepX, stepY;
    double sideX, sideY;
    if (rayX < 0) {
        stepX = -1;
        sideX = (px - mapX) * deltaX;
    } else {
        stepX = 1;
        sideX = (mapX + 1.0 - px) * deltaX;
    }
    if (rayY < 0) {
        stepY = -1;
        sideY = (py - mapY) * deltaY;
    } else {
        stepY = 1;
        sideY = (mapY + 1.0 - py) * deltaY;
    }

    for (int i = 0; i < 256; ++i) {
        const int prevX = mapX, prevY = mapY;
        if (sideX < sideY) {
            sideX += deltaX;
            mapX += stepX;
            r.side = 0;

            r.edgeX = stepX > 0 ? mapX : prevX;
            r.edgeY = mapY;
            r.edgeValue = map.westEdge(r.edgeX, r.edgeY);
        } else {
            sideY += deltaY;
            mapY += stepY;
            r.side = 1;

            r.edgeX = mapX;
            r.edgeY = stepY > 0 ? mapY : prevY;
            r.edgeValue = map.northEdge(r.edgeX, r.edgeY);
        }
        if (!map.inside(mapX, mapY)) {
            r.edgeValue = 0;
            break;
        }
        if (r.edgeValue != 0 || map.solid(mapX, mapY)) break;
    }

    r.perpDist = (r.side == 0) ? (sideX - deltaX) : (sideY - deltaY);
    if (r.perpDist < 1e-4) r.perpDist = 1e-4;
    return r;
}

std::string describeCenterHit(const TileMap& map, const Player& player) {
    const RayHit hit = castRay(map, player.x, player.y, std::cos(player.angle), std::sin(player.angle));
    char buf[256];
    if (hit.edgeValue == 0) {
        std::snprintf(buf, sizeof(buf), "center: position(%.2f,%.2f) facing %.2f -> no wall (outside the map, or on the edge of a solid cell)",
                      player.x, player.y, player.angle);
        return buf;
    }
    const unsigned bottom = (hit.side == 1) ? map.bottomE(hit.edgeX, hit.edgeY) : map.bottomG(hit.edgeX, hit.edgeY);
    std::snprintf(buf, sizeof(buf), "center: position(%.2f,%.2f) facing %.2f -> %s[%d,%d] value=%u bottom=%u distance=%.2f",
                  player.x, player.y, player.angle, hit.side == 1 ? "E" : "G", hit.edgeX, hit.edgeY,
                  static_cast<unsigned>(hit.edgeValue), bottom, hit.perpDist);
    return buf;
}

void renderFrame(const TileMap& map, const Player& player, uint32_t* pixels, int w, int h,
                 const Palette* pal, const WallSet* walls, const std::vector<Door>* doors,
                 const FlatSet* flats, const std::map<uint32_t, WallTexture>* doorArts,
                 const SkyStyle* style, std::vector<double>* depthOut, std::vector<PickPixel>* pick,
                 const std::vector<uint8_t>* light, int lightRange, bool hideUntextured) {
    if (depthOut) depthOut->assign(w, 1e9);
    if (pick) pick->assign(static_cast<size_t>(w) * h, PickPixel{});

    const uint8_t* lightRow[kShadeMaxDepth + 1] = {};
    if (light && static_cast<int>(light->size()) >= kLightTableBytes) {
        for (int i = 0; i <= kShadeMaxDepth; ++i) lightRow[i] = light->data() + lightSegment(i, lightRange) * kLightRowBytes;
    }

    const Rgb ceiling{30, 30, 30};
    const uint8_t fillIndex = style ? style->fill : 1;
    const Rgb fill = pal ? Rgb{pal->rgb[fillIndex][0], pal->rgb[fillIndex][1], pal->rgb[fillIndex][2]} : ceiling;
    for (int y = 0; y < h; ++y) {
        uint32_t c = pack(fill);
        std::fill(pixels + y * w, pixels + (y + 1) * w, c);
    }

    const double dirX = std::cos(player.angle);
    const double dirY = std::sin(player.angle);
    const double planeX = -dirY * kFovPlane;
    const double planeY = dirX * kFovPlane;
    const double eyeZ = eyeHeight(map, player);

    const bool outdoor = !style || style->outdoor;
    if (pal && style && outdoor && style->pics) {
        if (style->lightKind == 1) {
            drawFog(pixels, w, h, *pal, 13);
        } else if (style->lightKind == 0 || style->lightKind == 2 || style->lightKind == 4 || style->lightKind == 5) {
            drawSky(pixels, w, h, *pal, *style->pics, style->dir);
        }
    }

    if (pal && flats && !flats->byValue.empty()) {
        for (int x = 0; x < w; ++x) {
            const double cx = 2.0 * x / w - 1.0;
            const double rx = dirX + planeX * cx;
            const double ry = dirY + planeY * cx;
            for (int y = h / 2 + 1; y < h; ++y) {

                double fz = map.floorAt(static_cast<int>(std::floor(player.x)), static_cast<int>(std::floor(player.y)));
                double fx = player.x, fy = player.y;
                int cellX = static_cast<int>(std::floor(fx)), cellY = cellX;
                double tFinal = 0.0;
                for (int iter = 0; iter < 3; ++iter) {
                    const double t = (eyeZ - fz) * (w / 2.0) / (64.0 * (y + 0.5 - h / 2.0));
                    tFinal = t;
                    fx = player.x + t * rx;
                    fy = player.y + t * ry;
                    cellX = static_cast<int>(std::floor(fx));
                    cellY = static_cast<int>(std::floor(fy));
                    fz = map.floorAt(cellX, cellY);
                }

                if (!map.inside(cellX, cellY)) continue;
                const auto* px = flats->get(map.at(cellX, cellY));
                if (!px) continue;
                int col = static_cast<int>((fx - cellX) * 64.0);
                int row = static_cast<int>((fy - cellY) * 64.0);
                col = std::min(std::max(col, 0), 63);
                row = std::min(std::max(row, 0), 63);

                const double zUnits = tFinal * 64.0;
                if (!(zUnits <= kShadeMaxDepth)) continue;
                uint8_t cIdx = (*px)[row * 64 + col];
                if (zUnits >= 0 && lightRow[static_cast<int>(zUnits)]) cIdx = lightRow[static_cast<int>(zUnits)][cIdx];
                const uint8_t* rgb = pal->rgb[cIdx];
                pixels[y * w + x] = pack(Rgb{rgb[0], rgb[1], rgb[2]});
                if (pick) (*pick)[y * w + x] = PickPixel{kPickFloor, -1, static_cast<float>(fx), static_cast<float>(fy)};
            }
        }
    }

    if (pal && flats && style && !outdoor) {
        std::vector<double> wallDist(w, 1e30);
        for (int x = 0; x < w; ++x) {
            const double cx = 2.0 * x / w - 1.0;
            wallDist[x] = castRay(map, player.x, player.y, dirX + planeX * cx, dirY + planeY * cx).perpDist;
        }
        for (int x = 0; x < w; ++x) {
            const double cx = 2.0 * x / w - 1.0;
            const double rx = dirX + planeX * cx;
            const double ry = dirY + planeY * cx;
            for (int y = 0; y < h / 2; ++y) {
                const double dy = h / 2.0 - (y + 0.5);
                if (dy <= 0) continue;

                double cz = map.ceilingAt(static_cast<int>(std::floor(player.x)), static_cast<int>(std::floor(player.y)));
                double fx = player.x, fy = player.y;
                int cellX = 0, cellY = 0;
                double tPerp = 0.0;
                for (int iter = 0; iter < 3; ++iter) {
                    const double t = (cz - eyeZ) * (w / 2.0) / (64.0 * dy);
                    tPerp = t;
                    if (t <= 0) break;
                    fx = player.x + t * rx;
                    fy = player.y + t * ry;
                    cellX = static_cast<int>(std::floor(fx));
                    cellY = static_cast<int>(std::floor(fy));
                    cz = map.ceilingAt(cellX, cellY);
                }
                if (!map.inside(cellX, cellY)) continue;
                if (tPerp > wallDist[x] + 1e-9) continue;
                const uint16_t value = map.ceilingValueAt(cellX, cellY);
                if (value == 0) continue;
                const auto* px = flats->get(value);
                if (!px) continue;
                int col = static_cast<int>((fx - cellX) * 64.0);
                int row = static_cast<int>((fy - cellY) * 64.0);
                col = std::min(std::max(col, 0), 63);
                row = std::min(std::max(row, 0), 63);
                const double zUnits = tPerp * 64.0;
                if (!(zUnits <= kShadeMaxDepth)) continue;
                uint8_t cIdx = (*px)[row * 64 + col];
                if (zUnits >= 0 && lightRow[static_cast<int>(zUnits)]) cIdx = lightRow[static_cast<int>(zUnits)][cIdx];
                const uint8_t* rgb = pal->rgb[cIdx];
                pixels[y * w + x] = pack(Rgb{rgb[0], rgb[1], rgb[2]});
                if (pick) (*pick)[y * w + x] = PickPixel{kPickCeiling, -1, static_cast<float>(fx), static_cast<float>(fy)};
            }
        }
    }

    for (int x = 0; x < w; ++x) {
        const double cameraX = 2.0 * x / w - 1.0;
        const double rayX = dirX + planeX * cameraX;
        const double rayY = dirY + planeY * cameraX;

        const RayHit hit = castRay(map, player.x, player.y, rayX, rayY);
        const int side = hit.side;
        double perpDist = hit.perpDist;
        const uint16_t edgeValue = hit.edgeValue;

        double doorT = -1.0;
        int doorCol = 0;
        const Door* hitDoor = nullptr;
        if (doors) {
            for (const auto& d : *doors) {
                double t = 0.0;
                int col = 0;
                if (doorView(d, player.x, player.y, rayX, rayY, &t, &col) && t < hit.perpDist && (doorT < 0.0 || t < doorT)) {
                    doorT = t;
                    doorCol = col;
                    hitDoor = &d;
                }
            }
        }
        if (depthOut) (*depthOut)[x] = (doorT > 0.0) ? doorT : perpDist;

        const WallTexture* tex = (pal && walls) ? walls->get(edgeValue) : nullptr;
        const bool hasTex = tex && tex->height > 0;
        double bottomUnits = 52.0;
        double heightUnits = 64.0;
        if (edgeValue != 0) {
            bottomUnits = (side == 1) ? map.bottomE(hit.edgeX, hit.edgeY) : map.bottomG(hit.edgeX, hit.edgeY);
        }
        if (hasTex) heightUnits = tex->height;
        const double topUnits = bottomUnits + heightUnits;

        const double scale = (w / 2.0) / perpDist / 64.0;
        const double yTop = h / 2.0 - (topUnits - eyeZ) * scale;
        const double yBot = h / 2.0 - (bottomUnits - eyeZ) * scale;
        const int top = std::max(0, static_cast<int>(std::ceil(yTop)));
        const int bottom = std::min(h - 1, static_cast<int>(std::floor(yBot)));

        if (hasTex) {

            double wallX = (side == 0) ? player.y + perpDist * rayY : player.x + perpDist * rayX;
            wallX -= std::floor(wallX);
            int texX = static_cast<int>(wallX * 64.0);
            if (texX > 63) texX = 63;
            if (side == 0 && rayX > 0) texX = 63 - texX;
            if (side == 1 && rayY < 0) texX = 63 - texX;
            const double span = yBot - yTop;
            for (int y = top; y <= bottom; ++y) {
                int texY = static_cast<int>((y + 0.5 - yTop) / span * tex->height);
                texY = std::min(std::max(texY, 0), tex->height - 1);
                const uint8_t* rgb = pal->rgb[tex->at(texX, texY)];
                Rgb c{rgb[0], rgb[1], rgb[2]};
                if (side == 1) c = shade(c, 0.7);
                pixels[y * w + x] = pack(c);
            }
        } else if (!hideUntextured) {
            Rgb c{140, 140, 140};
            if (side == 1) c = shade(c, 0.7);
            const uint32_t color = pack(c);
            for (int y = top; y <= bottom; ++y) {
                pixels[y * w + x] = color;
            }
        }

        if (pick) {
            for (int y = top; y <= bottom; ++y) {
                (*pick)[y * w + x] = PickPixel{kPickWall, -1, hit.edgeX + 0.5f, hit.edgeY + 0.5f};
            }
        }

        if (hitDoor && pal && doorArts) {
            const auto it = doorArts->find(hitDoor->picture);
            if (it != doorArts->end() && it->second.height > 0) {
                const WallTexture& art = it->second;
                const double doorBottom = map.floorAt(hitDoor->cellX, hitDoor->cellY);
                const double doorTop = doorBottom + art.height;
                const double dscale = (w / 2.0) / doorT / 64.0;
                const double dTop = h / 2.0 - (doorTop - eyeZ) * dscale;
                const double dBot = h / 2.0 - (doorBottom - eyeZ) * dscale;
                const int dt = std::max(0, static_cast<int>(std::ceil(dTop)));
                const int db = std::min(h - 1, static_cast<int>(std::floor(dBot)));
                const double dSpan = dBot - dTop;
                for (int y = dt; y <= db; ++y) {
                    int texY = static_cast<int>((y + 0.5 - dTop) / dSpan * art.height);
                    texY = std::min(std::max(texY, 0), art.height - 1);
                    const uint8_t idx = art.at(doorCol, texY);
                    if (idx == 0) continue;
                    const uint8_t* rgb = pal->rgb[idx];
                    pixels[y * w + x] = pack(Rgb{rgb[0], rgb[1], rgb[2]});
                    if (pick) (*pick)[y * w + x] = PickPixel{kPickDoor, static_cast<int>(hitDoor - doors->data()), 0.0f, 0.0f};
                }
            }
        }
    }
}
