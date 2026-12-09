#pragma once
#include "sdk.hpp"
#include "config.hpp"

class AimBot {
public:
    void Reset();
    bool Tick(float dt, bool haveTarget, const Vec2& target, const Vec2& center,
              int fov, const Config& cfg);

private:
    bool Flush();
    float pendX = 0, pendY = 0;
    float velX = 0, velY = 0;
    float pA = 0, pB = 0, pC = 0;
    float reaction = 0;
    bool  engaged = false;
};