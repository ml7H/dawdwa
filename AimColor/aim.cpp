#include "aim.hpp"
#include "config.hpp"
#include <windows.h>
#include <cmath>

void AimBot::MoveMouse(int targetX, int targetY, int fov) {
    auto cfg = ConfigManager::getInstance().getCurrent();
    if (cfg.bPaused || fov <= 0) return;

    // targetX/targetY sao coordenadas DENTRO do buffer do FOV
    const float center = fov / 2.0f;
    float diffX = targetX - center;
    float diffY = targetY - center - cfg.boneOffset;

    float distance = std::sqrt(diffX * diffX + diffY * diffY);
    if (distance < 1.0f) return;

    const float smooth = (cfg.smoothness > 0.0f) ? cfg.smoothness : 1.0f;
    const float gain   = (cfg.sensitivity > 0.0f) ? cfg.sensitivity : 1.0f;

    // acumulador sub-pixel: sem isso o movimento morre em diffs pequenas
    static float accX = 0.0f, accY = 0.0f;
    accX += (diffX / smooth) * gain;
    accY += (diffY / smooth) * gain;

    long dx = (long)accX;
    long dy = (long)accY;
    accX -= (float)dx;
    accY -= (float)dy;
    if (dx == 0 && dy == 0) return;

    INPUT input = { 0 };
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = MOUSEEVENTF_MOVE;
    input.mi.dx = dx;
    input.mi.dy = dy;
    SendInput(1, &input, sizeof(INPUT));
}