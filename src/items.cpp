#include "items.h"

#include <cstring>

namespace {
constexpr size_t kTypeRecordBytes = 178;
constexpr size_t kMaxItemTypes = 66;
constexpr size_t kItemRecordBytes = 42;
constexpr size_t kMaxLevelItems = 200;

uint32_t u32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}
int32_t i32(const uint8_t* p) { return static_cast<int32_t>(u32(p)); }
uint16_t u16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
int16_t i16(const uint8_t* p) { return static_cast<int16_t>(u16(p)); }
}

bool ItemType::isSwing() const {
    return name.find("SWORD") != std::string::npos || name.find("TRIDENT") != std::string::npos;
}

bool loadItemTypes(const LibArchive& lib, std::vector<ItemType>& out, std::string* err) {
    out.clear();
    const LibEntry* e = lib.find("itemtype.nfo");
    if (!e) {
        if (err) *err = "itemtype.nfo not in archive";
        return false;
    }
    std::vector<uint8_t> raw;
    if (!lib.read(*e, raw)) {
        if (err) *err = "cannot read itemtype.nfo";
        return false;
    }
    const size_t count = raw.size() / kTypeRecordBytes;
    if (count > kMaxItemTypes) {
        if (err) *err = "itemtype.nfo count exceeds limit (66)";
        return false;
    }
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* r = raw.data() + i * kTypeRecordBytes;
        ItemType t;
        t.id = u16(r + 0x00);

        const char* nameStart = reinterpret_cast<const char*>(r + 0x0C);
        size_t len = 0;
        while (len < 0x14 && nameStart[len] != '\0') ++len;
        t.name.assign(nameStart, len);
        t.invPic = i32(r + 0x34);
        t.floorPic = t.invPic + i32(r + 0x92);
        t.startUses = i32(r + 0x38);
        t.costPerUse = i32(r + 0x3C);
        t.useCode = i32(r + 0x9A);
        t.tier = i32(r + 0x9E) & 0xFF;
        t.minDamage = i32(r + 0xA6);
        t.maxDamage = i32(r + 0xAA);
        t.flags = r[0x59];
        t.formMask = r[0x58];
        t.armour = r[0x54];
        out.push_back(t);
    }
    return true;
}

const ItemType* findItemType(const std::vector<ItemType>& types, int id) {
    for (const auto& t : types) {
        if (t.id == id) return &t;
    }
    return nullptr;
}

bool loadLevelItems(const LibArchive& lib, const std::string& levelName, std::vector<LevelItem>& out, std::string* err) {
    out.clear();
    const LibEntry* e = lib.find(levelName + ".itm");
    if (!e) return true;
    std::vector<uint8_t> raw;
    if (!lib.read(*e, raw)) {
        if (err) *err = "cannot read item record: " + levelName + ".itm";
        return false;
    }
    const size_t count = raw.size() / kItemRecordBytes;
    if (count > kMaxLevelItems) {
        if (err) *err = "item count exceeds limit (200)";
        return false;
    }
    for (size_t i = 0; i < count; ++i) {
        const uint8_t* r = raw.data() + i * kItemRecordBytes;
        LevelItem it;
        it.cellX = static_cast<int>(u32(r + 0x0C));
        it.cellY = static_cast<int>(u32(r + 0x10));
        it.typeId = i32(r + 0x18);
        it.count = i32(r + 0x1C);
        it.uses = static_cast<int>(u32(r + 0x20));
        it.offsetX = i16(r + 0x24);
        it.offsetY = i16(r + 0x26);
        it.z = i16(r + 0x28);
        if (it.count > 0) out.push_back(it);
    }
    return true;
}
