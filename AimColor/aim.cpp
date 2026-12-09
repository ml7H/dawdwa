#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include "aim.hpp"
#include "config.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

static void LogSendInput(UINT result, long dx, long dy, DWORD error) {
    FILE* file = nullptr;
    if (fopen_s(&file, "debug.log", "a") != 0 || !file) return;
    std::fprintf(file, "SEND result=%u dx=%ld dy=%ld error=%lu\n",
                 result, dx, dy, (unsigned long)error);
    std::fclose(file);
}

// counts necessarios para atravessar o FOV inteiro, na forca base
static constexpr float kCountsPerFov = 300.0f;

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

    // deadzone NAO zera o acumulador: a fracao sub-pixel sobrevive
    if (dist < deadPx) return false;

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
    if (dx == 0 && dy == 0) return false;

    accX -= (float)dx;
    accY -= (float)dy;

    INPUT in{};
    in.type        = INPUT_MOUSE;
    in.mi.dwFlags  = MOUSEEVENTF_MOVE | MOUSEEVENTF_MOVE_NOCOALESCE;
    in.mi.dx       = dx;
    in.mi.dy       = dy;
    const UINT result = SendInput(1, &in, sizeof(INPUT));
    LogSendInput(result, dx, dy, GetLastError());
    return result == 1;
}
