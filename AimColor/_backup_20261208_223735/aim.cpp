#define _WIN32_WINNT 0x0A00
#include "aim.hpp"
#include "config.hpp"
#include <algorithm>
#include <cmath>

void AimBot::Reset() { accX = 0.0f; accY = 0.0f; }

bool AimBot::MoveMouse(int targetX, int targetY, int fov, int blobHeight) {
    const Config cfg = ConfigManager::getInstance().getCurrent();
    if (fov <= 0) return false;

    const float center = fov * 0.5f;

    // boneOffset em % da altura do blob: 0 = centroide, 100 = topo (cabeca)
    const float offsetPx = (blobHeight > 0)
        ? blobHeight * (std::clamp(cfg.boneOffset, 0, 100) / 100.0f)
        : 0.0f;

    const float errX = (float)targetX - center;
    const float errY = ((float)targetY - offsetPx) - center;

    const float dist   = std::sqrt(errX * errX + errY * errY);
    const float deadPx = std::max(2.0f, 2.0f * (float)fov / 150.0f);
    if (dist < deadPx) { accX = accY = 0.0f; return false; }

    // counts necessarios para varrer o FOV inteiro; independe do fov e do framerate
    const float countsPerFov = 40.0f * ((cfg.sensitivity > 0.01f) ? cfg.sensitivity : 1.0f);
    const float smooth       = (cfg.smoothness > 0.5f) ? cfg.smoothness : 1.0f;
    const float gain         = countsPerFov / (smooth * (float)fov);

    float stepX = errX * gain;
    float stepY = errY * gain;

    // nunca avanca mais que 90% do erro: mata o overshoot e o limit cycle
    const float stepLen = std::sqrt(stepX * stepX + stepY * stepY);
    const float maxLen  = dist * 0.9f;
    if (stepLen > maxLen && stepLen > 0.0f) {
        const float k = maxLen / stepLen;
        stepX *= k;
        stepY *= k;
    }

    accX += stepX;
    accY += stepY;

    const long dx = (long)std::lround(accX);
    const long dy = (long)std::lround(accY);
    accX -= (float)dx;
    accY -= (float)dy;
    if (dx == 0 && dy == 0) return false;

    INPUT in{};
    in.type        = INPUT_MOUSE;
    in.mi.dwFlags  = MOUSEEVENTF_MOVE | MOUSEEVENTF_MOVE_NOCOALESCE;
    in.mi.dx       = dx;
    in.mi.dy       = dy;
    return SendInput(1, &in, sizeof(INPUT)) == 1;
}