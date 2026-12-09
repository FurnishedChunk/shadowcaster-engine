
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "lib_archive.h"

struct ItemType {
    int id = 0;
    std::string name;
    int useCode = 0;
    int tier = 0;
    int startUses = 0;
    int costPerUse = 0;
    int minDamage = 0;
    int maxDamage = 0;
    uint8_t flags = 0;
    uint8_t formMask = 0;
    uint8_t armour = 0;
    int invPic = 0;
    int floorPic = 0;
    bool isSwing() const;
};

bool loadItemTypes(const LibArchive& lib, std::vector<ItemType>& out, std::string* err);

const ItemType* findItemType(const std::vector<ItemType>& types, int id);

struct LevelItem {
    int cellX = 0, cellY = 0;
    int typeId = 0;
    int count = 1;
    int uses = 0;
    int offsetX = 0, offsetY = 0;
    int z = 0;
};

bool loadLevelItems(const LibArchive& lib, const std::string& levelName, std::vector<LevelItem>& out, std::string* err);
