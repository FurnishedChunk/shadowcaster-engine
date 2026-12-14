
#pragma once
#include <cstdint>
#include <vector>

class Catalogs;

class Animations {
public:

    void init(Catalogs& cat, int startwalls, int endwalls, int startflats, int endflats);
    void tick();
    void writeTables();

    std::vector<int32_t> wallXlat;
    std::vector<int32_t> flatXlat;

private:
    struct Frame { int8_t num; int8_t wait; };
    struct Seq { int b; int count; int first; };
    struct Anim { int value; int counter; int wait; int cur; int seq; };
    std::vector<Frame> frames_;
    std::vector<Seq> seqs_;
    std::vector<Anim> flats_, walls_;
    bool active_ = false;
    void step(std::vector<Anim>& list);
};
