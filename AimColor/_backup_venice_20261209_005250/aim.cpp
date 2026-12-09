#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include "aim.hpp"
#include "config.hpp"
#include "debug_logger.hpp"
#include "backend.hpp"
#include <algorithm>
#include <cmath>

// counts necessarios para atravessar o FOV inteiro, na forca base
static constexpr float kDefaultCountsPerFov = 300.0f;

void AimBot::Reset() { accX = 0.0f; accY = 0.0f; }

bool AimBot::MoveMouse(int targetX, int targetY, int fov, int blobHeight) {
    const Config cfg = ConfigManager::getInstance().getCurrent();
    static bool layoutLogged = false;
    if (!layoutLogged) {
        DebugLog("INPUT_LAYOUT sizeof_INPUT=%zu sizeof_MOUSEINPUT=%zu cbSize=%u",
                 sizeof(INPUT), sizeof(MOUSEINPUT),
                 static_cast<unsigned int>(sizeof(INPUT)));
        layoutLogged = true;
    }

    if (fov <= 0) {
        DebugLog("AIM_SKIP invalid_fov fov=%d", fov);
        return false;
    }

    const float kCountsPerFov = (cfg.countsPerFov > 1.0f) ? cfg.countsPerFov : kDefaultCountsPerFov;
    const float center = fov * 0.5f;

    // boneOffset em % da altura do blob: 0 = centroide, 100 = topo (cabeca)
    const float offsetPx = (blobHeight > 0)
        ? blobHeight * (std::clamp(cfg.boneOffset, 0, 100) / 100.0f)
        : 0.0f;

    const float errX = (float)targetX - center;
    const float errY = ((float)targetY - offsetPx) - center;

    const float dist   = std::sqrt(errX * errX + errY * errY);
    const float deadPx = std::max(2.0f, 2.0f * (float)fov / 150.0f);

    // deadzone NAO zera o acumulador: a fracao sub-pixel sobrevive
    if (dist < deadPx) {
        DebugLog("AIM_SKIP deadzone dist=%.3f dead=%.3f target=%d,%d fov=%d h=%d offset=%.3f",
                 dist, deadPx, targetX, targetY, fov, blobHeight, offsetPx);
        return false;
    }

    const float sens   = (cfg.sensitivity > 0.05f) ? cfg.sensitivity : 1.0f;
    const float smooth = (cfg.smoothness > 0.5f) ? cfg.smoothness : 1.0f;

    // adaptativo: erro grande reduz a suavizacao (puxa), erro pequeno mantem (assenta)
    const float rel   = dist / (float)fov;
    const float adapt = 1.0f + std::clamp(rel * 6.0f, 0.0f, 2.0f);

    const float gain = (kCountsPerFov * sens * adapt) / (smooth * (float)fov);

    float stepX = errX * gain;
    float stepY = errY * gain;

    // teto de 90% do erro: impede passar do alvo em erro grande com ganho alto
    const float stepLen = std::sqrt(stepX * stepX + stepY * stepY);
    const float maxLen  = dist * 0.9f;
    if (stepLen > maxLen && stepLen > 0.0f) {
        const float k = maxLen / stepLen;
        stepX *= k;
        stepY *= k;
    }

    accX += stepX;
    accY += stepY;

    long dx = (long)std::lround(accX);
    long dy = (long)std::lround(accY);

    // garante pelo menos 1 count na direcao dominante: nunca descarta o movimento
    if (dx == 0 && dy == 0 && dist >= 4.0f) {
        if (std::fabs(errX) >= std::fabs(errY)) dx = (errX > 0.0f) ? 1 : -1;
        else                                    dy = (errY > 0.0f) ? 1 : -1;
    }
    if (dx == 0 && dy == 0) {
        DebugLog("AIM_SKIP zero_delta dist=%.3f err=%.3f,%.3f acc=%.3f,%.3f",
                 dist, errX, errY, accX, accY);
        return false;
    }

    accX -= (float)dx;
    accY -= (float)dy;

    INPUT in{};
    in.type        = INPUT_MOUSE;
    in.mi.dwFlags  = MOUSEEVENTF_MOVE;
    in.mi.dx       = dx;
    in.mi.dy       = dy;
    const UINT cbSize = static_cast<UINT>(sizeof(INPUT));
    const DWORD inputType = in.type;
    const DWORD inputFlags = in.mi.dwFlags;
    const LONG inputDx = in.mi.dx;
    const LONG inputDy = in.mi.dy;
    DebugLog("SEND_PRE sizeof_INPUT=%zu sizeof_MOUSEINPUT=%zu cbSize=%u type=%lu flags=0x%08lX dx=%ld dy=%ld",
             sizeof(INPUT), sizeof(MOUSEINPUT), cbSize,
             static_cast<unsigned long>(inputType),
             static_cast<unsigned long>(inputFlags), inputDx, inputDy);
    const UINT result = SendInput(1, &in, cbSize);
    const DWORD error = (result == 1) ? ERROR_SUCCESS : GetLastError();
    DebugLog("SEND_POST result=%u error=%lu", result,
             static_cast<unsigned long>(error));
    return result == 1;
}
