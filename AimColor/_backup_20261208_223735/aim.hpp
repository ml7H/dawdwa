#pragma once
#include <windows.h>

class AimBot {
public:
    bool MoveMouse(int targetX, int targetY, int fov, int blobHeight);
    void Reset();

private:
    float accX = 0.0f;
    float accY = 0.0f;
};