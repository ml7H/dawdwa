#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "aim.hpp"
#include "backend.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr float  kDefaultCpf = 300.0f;
constexpr int    kMaxPackets = 2;
constexpr double kSpacingUs  = 300.0;

uint32_t g_Rng = 0x9E3779B9u;
float Rand01() { g_Rng ^= g_Rng << 13; g_Rng ^= g_Rng >> 17; g_Rng ^= g_Rng << 5; return (g_Rng & 0xFFFFFF) / 16777216.0f; }
float RandR(float a, float b) { return a + (b - a) * Rand01(); }

void SpinUs(double us) {
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    const double t = us * (double)f.QuadPart / 1e6;
    do { QueryPerformanceCounter(&b); } while ((double)(b.QuadPart - a.QuadPart) < t);
}
}

void AimBot::Reset() {
    pendX = pendY = velX = velY = 0.0f;
    reaction = 0.0f;
    engaged = false;
}

bool AimBot::Flush() {
    long nx = (long)std::truncf(pendX);
    long ny = (long)std::truncf(pendY);
    if (nx == 0 && ny == 0) return false;
    pendX -= (float)nx;
    pendY -= (float)ny;

    const long len = (long)std::lround(std::sqrt((double)(nx * nx + ny * ny)));
    const int packets = (int)std::clamp<long>((len + 1) / 2, 1L, (long)kMaxPackets);

    bool any = false;
    long doneX = 0, doneY = 0;
    for (int i = 1; i <= packets; ++i) {
        const long tx = (long)std::llround((double)nx * i / (double)packets);
        const long ty = (long)std::llround((double)ny * i / (double)packets);
        const long dx = tx - doneX, dy = ty - doneY;
        doneX = tx; doneY = ty;
        if (dx == 0 && dy == 0) continue;
        if (InputBackendSendMove((int)dx, (int)dy)) any = true;
        if (i < packets) SpinUs(kSpacingUs);
    }
    return any;
}

bool AimBot::Tick(float dt, bool haveTarget, const Vec2& target, const Vec2& center,
                  int fov, const Config& cfg) {
    if (fov <= 0) return false;
    dt = std::clamp(dt, 0.0004f, 0.008f);

    const float sens = (cfg.sensitivity > 0.05f) ? cfg.sensitivity : 1.0f;
    const float cpf = ((cfg.countsPerFov > 1.0f) ? cfg.countsPerFov : kDefaultCpf) * sens / (float)fov;

    if (!haveTarget) {
        engaged = false;
        reaction = 0.0f;
        const float d = std::expf(-dt / 0.045f);
        velX *= d; velY *= d;
        if (std::fabsf(velX) < 12.0f) velX = 0.0f;
        if (std::fabsf(velY) < 12.0f) velY = 0.0f;
        pendX += velX * dt;
        pendY += velY * dt;
        return Flush();
    }

    if (!engaged) {
        engaged = true;
        reaction = RandR(cfg.reactionMs * 0.7f, cfg.reactionMs * 1.4f) / 1000.0f;
        pendX = pendY = velX = velY = 0.0f;
        pA = RandR(0, 6.283f); pB = RandR(0, 6.283f); pC = RandR(0, 6.283f);
    }
    if (reaction > 0.0f) { reaction -= dt; return false; }

    const float jit = cfg.jitter / std::max(cpf, 0.05f);
    pA += dt * 7.1f; pB += dt * 13.7f; pC += dt * 21.3f;
    const float jx = jit * (std::sinf(pA) + 0.55f * std::sinf(pB));
    const float jy = jit * (std::sinf(pC) + 0.55f * std::sinf(pB * 1.31f));

    const float errX = (target.x + jx - center.x) * cpf;
    const float errY = (target.y + jy - center.y) * cpf;

    const float omega = 90.0f / std::max(cfg.smoothness, 0.6f);
    const float zeta  = std::clamp(cfg.overshoot, 0.55f, 1.0f);
    const float k     = omega * omega;
    const float c     = 2.0f * zeta * omega;
    const float vmax  = std::min((float)fov * cpf / std::max(cfg.flickTime, 0.03f), 2600.0f);

    float remX = errX - pendX;
    float remY = errY - pendY;

    const float cap = (float)fov * cpf * 1.5f;
    if (std::fabsf(remX) > cap || std::fabsf(remY) > cap) {
        pendX = pendY = velX = velY = 0.0f;
        remX = errX; remY = errY;
    }

    velX += (k * remX - c * velX) * dt;
    velY += (k * remY - c * velY) * dt;

    const float spd = std::sqrtf(velX * velX + velY * velY);
    if (spd > vmax) { const float s = vmax / spd; velX *= s; velY *= s; }

    pendX += velX * dt;
    pendY += velY * dt;
    return Flush();
}