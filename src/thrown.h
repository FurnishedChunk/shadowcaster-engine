
#pragma once

#include <vector>

#include "doors.h"
#include "player.h"
#include "raycaster.h"
#include "tilemap.h"

void startThrow(ThrownItem& f, const Slot& item, int hand, double playerX, double playerY, double playerAngle,
                  const TileMap& map, double eyeOffset);

bool stepThrow(ThrownItem& f, const TileMap& map, const std::vector<Door>& doors);
