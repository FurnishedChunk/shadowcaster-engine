#include "objects.h"

#include <cstdio>
#include <cstdlib>

#include "castr.h"
#include "level.h"
#include "lib_archive.h"
#include "sprites.h"

namespace {
int32_t rd32(const uint8_t* p) {
    return static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24));
}
int16_t rd16(const uint8_t* p) { return static_cast<int16_t>(p[0] | (p[1] << 8)); }
}

bool Objects::load(const LibArchive& lib, Catalogs& cat, const std::string& levelName, const Level& lv,
                   Sprites& sprites, std::string* err) {
    (void)err;
    list_.clear();
    morph_ = -1;
    sprites_ = &sprites;
    cat_ = &cat;
    std::vector<uint8_t> data;
    if (!lib.read(levelName + ".ojt", data, nullptr)) return true;
    const size_t n = data.size() / 57;
    for (size_t i = 0; i < n; ++i) {
        if (list_.size() >= kMax) {
            std::fprintf(stderr, "Maximum number of objects exceeded in %s.ojt.\n", levelName.c_str());
            std::exit(1);
        }
        const uint8_t* r = data.data() + i * 57;
        const int pic = rd32(r + 0x22) & 0xFFFF;
        const int cx = r[0x32], cy = r[0x33];
        const uint8_t w = static_cast<uint8_t>(rd32(r + 0x26) & 0xFF);
        const uint8_t h = static_cast<uint8_t>(rd32(r + 0x2A) & 0xFF);
        const uint8_t zMode = r[0x0D];
        const uint8_t dirs = r[0x34];
        const uint8_t flags = r[0x0C];

        cat.get(pic);
        sprites.markLoaded(pic);
        for (int k = 0; k < dirs; ++k) {
            cat.get(pic + k);
            sprites.markLoaded(pic + k);
        }

        Object o;
        o.sprite = sprites.acquire();
        o.flags = flags;
        o.zMode = zMode;
        o.w = w;
        o.d = w;
        o.h = h;
        o.cx = cx;
        o.cy = cy;
        SpriteFrame& f = sprites.at(o.sprite);

        f.X = (cx * 64 + 32) * 65536;
        f.Y = (cy * 64 + 32) * 65536;
        const int32_t fh = lv.floorHeight(f.X, f.Y);
        const int32_t ch = lv.ceilingHeight(f.X, f.Y);
        const int32_t hh = static_cast<int32_t>(h) * 65536;
        switch (zMode) {
            case 0: f.Z = fh + 2 * 65536; break;
            case 1: f.Z = ch - hh - 0x9F00; break;
            case 2: f.Z = ch - (ch - fh) / 2 - hh / 2; break;
            default: break;
        }
        f.pic = pic;
        f.dirs = dirs;

        f.X = (cx * 64 + rd16(r + 0x35)) * 65536;
        f.Y = (cy * 64 + rd16(r + 0x37)) * 65536;
        if (zMode == 3) f.Z = rd32(r + 0x2E) * 65536;
        o.number = rd16(r + 0x00);
        list_.push_back(o);
    }
    return true;
}

void Objects::createMorphObject(const Level& lv) {

    if (morph_ >= 0 || !cat_ || !sprites_ || static_cast<int>(list_.size()) >= kMax) return;
    Object o;
    o.flags = 5;
    o.w = o.d = 60;
    o.h = 30;
    o.sprite = sprites_->acquire();
    const int pic = cat_->find("veste");
    loadPic(pic);
    SpriteFrame& f = sprites_->at(o.sprite);
    f.X = f.Y = 32 * 65536;
    f.Z = lv.floorHeight(f.X, f.Y) + 2 * 65536;
    f.pic = pic;
    f.dirs = 0;
    morph_ = static_cast<int>(list_.size());
    list_.push_back(o);
}

int Objects::findByEditor(int id) const {
    id &= 0xFF;
    int i = 0;
    for (; i < kMax; ++i) {

        const int num = i < static_cast<int>(list_.size()) ? (list_[i].number & 0xFFFF) : 0;
        if (num == id) break;
    }
    if (i >= kMax) {
        std::fprintf(stderr, "Object Editor ID %d exceeds number of objects on level.\n", id);
        std::exit(1);
    }
    return i;
}

void Objects::loadPic(int pic) {
    if (!cat_ || !sprites_ || pic < 0) return;
    cat_->get(pic);
    sprites_->markLoaded(pic);
}

void Objects::startObelisk(int idx, EventTable& events) {
    if (!cat_ || !sprites_ || idx < 0 || idx >= static_cast<int>(list_.size())) return;
    const int anim = cat_->find("animateobelisk");
    Event* e = events.acquire();
    if (!e) return;
    e->kind = 4;
    e->count = 0;
    e->v09 = 0;
    e->v11 = 0;
    e->v15 = idx;
    e->v0D = anim;
    e->handler = obeliskTick;
    e->owner = this;

    for (int k = 0; k < 10; ++k) loadPic(anim + k);
    if (list_[idx].sprite < 0) return;
    SpriteFrame& f = sprites_->at(list_[idx].sprite);
    f.pic = anim;
    f.dirs = 0;
}

void Objects::obeliskTick(Event& e, void* ) {
    Objects& o = *static_cast<Objects*>(e.owner);
    if (!o.sprites_ || e.v15 < 0 || e.v15 >= static_cast<int>(o.list_.size())) return;

    if (o.list_[e.v15].sprite < 0) return;
    SpriteFrame& f = o.sprites_->at(o.list_[e.v15].sprite);

    if (e.v11 > 8) {
        f.pic = o.cat_ ? o.cat_->find("tipobelisk") : f.pic;
        f.dirs = 7;
        if (o.events_) o.events_->release(&e);
    }

    if (++e.count > 5) {
        ++e.v11;
        ++f.pic;
        if (!o.sprites_->isLoaded(f.pic)) o.loadPic(f.pic);
        e.count = 0;
    }
}

EventHandler Objects::obeliskHandler() { return obeliskTick; }

std::vector<Objects::Saved> Objects::saveState() const {
    std::vector<Saved> v;
    for (const Object& o : list_) {
        Saved sv;
        sv.used = o.sprite >= 0;
        if (sv.used && sprites_) {
            const SpriteFrame& f = sprites_->at(o.sprite);
            sv.pic = f.pic;
            sv.X = f.X;
            sv.Y = f.Y;
            sv.Z = f.Z;
            sv.dirs = f.dirs;
        }
        sv.flags = o.flags;
        v.push_back(sv);
    }
    return v;
}

void Objects::restoreState(const std::vector<Saved>& s) {
    if (!sprites_) return;
    for (size_t i = 0; i < list_.size() && i < s.size(); ++i) {
        Object& o = list_[i];
        o.flags = s[i].flags;
        if (!s[i].used) {

            if (o.sprite >= 0) sprites_->release(o.sprite);
            o.sprite = -1;
            continue;
        }
        if (o.sprite < 0) o.sprite = sprites_->acquire();
        if (o.sprite < 0) continue;
        SpriteFrame& f = sprites_->at(o.sprite);
        f.X = s[i].X;
        f.Y = s[i].Y;
        f.Z = s[i].Z;
        f.pic = s[i].pic;
        f.dirs = s[i].dirs;
        f.angle = 0;
        f.owner = -1;

        o.cx = s[i].X >> 22;
        o.cy = s[i].Y >> 22;
    }
}

void Objects::remove(int idx) {
    if (idx < 0 || idx >= static_cast<int>(list_.size())) return;
    Object& o = list_[idx];
    if (o.sprite >= 0 && sprites_) sprites_->release(o.sprite);
    o.sprite = -1;
}
