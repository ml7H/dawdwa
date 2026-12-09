#pragma once
#include "sdk.hpp"

struct EspPlayer {
    bool  valid = false;
    bool  ally  = false;
    int   health = 100;
    float dist = 0.0f;
    Vec2  head;
    Vec2  feet;
    char  name[32] = {};
};

struct EspSnapshot {
    int   count = 0;
    EspPlayer players[64];
    Vec2  screen{};
    unsigned long long tick = 0;
};

namespace Esp {
    void Reset();
    void Update(int width, int height);
    bool ReadSnapshot(EspSnapshot& out);
}