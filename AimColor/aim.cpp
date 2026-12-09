#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include "aim.hpp"
#include "config.hpp"
#include "debug_logger.hpp"
#include "backend.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

static constexpr float  kDefaultCountsPerFov = 300.0f;
static constexpr int    kMaxSubsteps         = 8;
static constexpr double kSubstepBudgetMs     = 6.0;

static long long g_lastCall = 0;

static void PreciseWait(double ms) {
    static HANDLE timer = nullptr;
    if (!timer) {
        timer = CreateWaitableTimerExW(nullptr, nullptr,
                                       CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!timer) timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }
    if (!timer) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); return; }
    LARGE_INTEGER due;
    due.QuadPart = -(LONGLONG)(ms * 10000.0);
    SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
    WaitForSingleObject(timer, 2);
}

void AimBot::Reset() { accX = accY = 0.0f; g_lastCall = 0; }

bool AimBot::MoveMouse(int targetX, int targetY, int fov, int blobHeight) {
    if (fov <= 0) return false;

    // dt real desde a chamada anterior: o movimento deixa de depender do framerate
    LARGE_INTEGER now, freq;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&freq);

    double dt = 1.0 / 144.0;
    if (g_lastCall != 0)
        dt = (double)(now.QuadPart - g_lastCall) / (double)freq.QuadPart;
    g_lastCall = now.QuadPart;
    dt = std::clamp(dt, 0.004, 0.050);

    const Config cfg = ConfigManager::getInstance().getCurrent();
    const float kCountsPerFov = (cfg.countsPerFov > 1.0f) ? cfg.countsPerFov : kDefaultCountsPerFov;
    const float center = fov * 0.5f;

    const float offsetPx = (blobHeight > 0)
        ? blobHeight * (std::clamp(cfg.boneOffset, 0, 100) / 100.0f)
        : 0.0f;

    const float errX = (float)targetX - center;
    const float errY = ((float)targetY - offsetPx) - center;
    const float dist = std::sqrtf(errX * errX + errY * errY);

    // deadzone suave: desacelera antes de assentar e NAO descarta o acumulador
    const float deadPx = std::max(0.6f, (float)fov / 300.0f);
    if (dist < deadPx * 0.4f) return false;
    float ease = 1.0f;
    if (dist < deadPx * 3.0f) ease = dist / (deadPx * 3.0f);

    const float sens = (cfg.sensitivity > 0.05f) ? cfg.sensitivity : 1.0f;
    const float countsPerPx = (kCountsPerFov * sens) / (float)fov;

    // aproximacao exponencial por tempo: sem o teto de 90% que fazia o "puxao"
    const float smooth = (cfg.smoothness > 0.5f) ? cfg.smoothness : 1.0f;
    const float tau = std::clamp(0.006f * smooth, 0.008f, 0.12f);
    const float alpha = 1.0f - std::expf(-(float)dt / tau);

    accX += errX * countsPerPx * alpha * ease;
    accY += errY * countsPerPx * alpha * ease;

    long totalX = (long)std::lroundf(accX);
    long totalY = (long)std::lroundf(accY);

    if (totalX == 0 && totalY == 0) {
        if (dist < 2.0f) return false;
        if (std::fabsf(errX) >= std::fabsf(errY)) totalX = (errX > 0.0f) ? 1 : -1;
        else                                      totalY = (errY > 0.0f) ? 1 : -1;
    }

    accX -= (float)totalX;
    accY -= (float)totalY;

    // AQUI esta a correcao: divide o passo em pacotes de ~2 counts espacados
    const float totalLen = std::sqrtf((float)(totalX * totalX + totalY * totalY));
    int n = (int)std::ceil(totalLen / 2.0f);
    n = std::clamp(n, 1, kMaxSubsteps);
    const double spacing = kSubstepBudgetMs / (double)n;

    long doneX = 0, doneY = 0;
    bool any = false;

    for (int i = 1; i <= n; ++i) {
        const long tx = (long)std::llround((double)totalX * (double)i / (double)n);
        const long ty = (long)std::llround((double)totalY * (double)i / (double)n);
        const long dx = tx - doneX;
        const long dy = ty - doneY;
        doneX = tx;
        doneY = ty;
        if (dx == 0 && dy == 0) continue;
        if (InputBackendSendMove((int)dx, (int)dy)) any = true;
        if (i < n) PreciseWait(spacing);
    }

    if (!any) DebugLog("SEND_FAIL backend=%s total=%ld,%ld", InputBackendName(), totalX, totalY);
    return any;
}