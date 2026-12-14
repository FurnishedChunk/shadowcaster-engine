#include "anim.h"

#include <cstdio>
#include <string>

#include "castr.h"

void Animations::init(Catalogs& cat, int startwalls, int endwalls, int startflats, int endflats) {

    wallXlat.resize(endwalls - startwalls + 1);
    flatXlat.resize(endflats - startflats + 1);
    for (size_t i = 0; i < wallXlat.size(); ++i) wallXlat[i] = static_cast<int32_t>(i);
    for (size_t i = 0; i < flatXlat.size(); ++i) flatXlat[i] = static_cast<int32_t>(i);
    frames_.clear();
    seqs_.clear();
    flats_.clear();
    walls_.clear();

    const std::vector<uint8_t>* list = cat.get(cat.find("animlist"));
    if (!list) {
        std::fprintf(stderr, "animlist not found; textures will not animate\n");
        return;
    }
    const std::vector<uint8_t>& d = *list;
    size_t p = 0;
    while (p < d.size() && d[p] != 0) {
        const int len = d[p++];
        if (p + len + 2 > d.size()) break;
        const std::string name(reinterpret_cast<const char*>(&d[p]), len);
        p += len;
        const int n = d[p++];
        const int f = d[p++];
        if (p + static_cast<size_t>(f) * 2 > d.size()) break;
        const bool isWall = !name.empty() && name[0] == 'W';
        const int item = cat.find(name);
        const int b = item < 0 ? -1 : item - (isWall ? startwalls : startflats);
        const int first = static_cast<int>(frames_.size());
        for (int i = 0; i < f; ++i) {
            const int8_t num = static_cast<int8_t>(d[p] - 1);
            const int8_t wait = static_cast<int8_t>(d[p + 1]);
            frames_.push_back({num, wait});
            p += 2;
        }
        if (item < 0) continue;
        const int seq = static_cast<int>(seqs_.size());
        seqs_.push_back({b, f, first});
        for (int i = 0; i < n; ++i) (isWall ? walls_ : flats_).push_back({b + i, i, 0, first, seq});
    }
    active_ = true;
}

void Animations::step(std::vector<Anim>& list) {
    for (Anim& a : list) {
        if (a.wait > 0) {
            --a.wait;
            continue;
        }
        const Seq& s = seqs_[a.seq];
        ++a.counter;
        if (a.counter >= s.count) {
            a.counter = 0;
            a.cur = s.first;
        } else {
            ++a.cur;
        }
        a.wait = frames_[a.cur].wait;
    }
}

void Animations::tick() {
    if (!active_) return;
    step(flats_);
    step(walls_);
}

void Animations::writeTables() {
    for (const Anim& a : flats_)
        if (a.value >= 0 && a.value < static_cast<int>(flatXlat.size()))
            flatXlat[a.value] = seqs_[a.seq].b + frames_[a.cur].num;
    for (const Anim& a : walls_)
        if (a.value >= 0 && a.value < static_cast<int>(wallXlat.size()))
            wallXlat[a.value] = seqs_[a.seq].b + frames_[a.cur].num;
}
