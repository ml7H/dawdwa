#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include "detector.hpp"
#include "config.hpp"
#include "debug_logger.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

std::atomic<int> g_MatchCount{ 0 };

static std::mutex         g_StateMutex;
static int                g_LastX = -1;
static int                g_LastY = -1;
static unsigned long long g_LastTick = 0;

struct HSVRange { float hMin, hMax, sMin, sMax, vMin, vMax; };
struct HSVColor { float h, sMin, vMin; };

// Cores de outline do Valorant, medidas nos hex originais do jogo:
//   0 padrao      #FF4655  -> H 355  S 0.73 V 1.00
//   1 tritanopia  #FF70E8  -> H 308  S 0.56 V 1.00
//   2 deuteranopia#FFEE32  -> H  55  S 0.80 V 1.00
//   3 protanopia  #FFD24A  -> H  45  S 0.71 V 1.00
static const HSVColor kPalette[4] = {
    { 355.0f, 0.62f, 0.55f },
    { 308.0f, 0.45f, 0.50f },
    {  55.0f, 0.60f, 0.60f },
    {  45.0f, 0.55f, 0.55f }
};

void ColorDetector::Reset() {
    std::lock_guard<std::mutex> lock(g_StateMutex);
    g_LastX = -1;
    g_LastY = -1;
    g_LastTick = 0;
}

static HSVRange GetRange(int colorId, int tolerance) {
    const HSVColor c = kPalette[std::clamp(colorId, 0, 3)];
    const float    t = (float)std::clamp(tolerance, 1, 100) / 100.0f;

    // meia-largura de matiz: 8 graus (tolerancia 1) ate 30 graus (tolerancia 100)
    const float half = 8.0f + 22.0f * t;

    HSVRange r;
    r.hMin = c.h - half;
    r.hMax = c.h + half;
    r.sMin = std::max(0.12f, c.sMin - 0.45f * t);
    r.sMax = 1.0f;
    r.vMin = std::max(0.12f, c.vMin - 0.40f * t);
    r.vMax = 1.0f;

    while (r.hMin < 0.0f)    r.hMin += 360.0f;
    while (r.hMax >= 360.0f) r.hMax -= 360.0f;
    return r;
}

static bool InRange(float h, float s, float v, const HSVRange& r) {
    if (s < r.sMin || s > r.sMax || v < r.vMin || v > r.vMax) return false;
    if (r.hMin <= r.hMax) return h >= r.hMin && h <= r.hMax;
    return h >= r.hMin || h <= r.hMax;
}

static void RGBtoHSV(unsigned char r, unsigned char g, unsigned char b, float& h, float& s, float& v) {
    const float fr = r / 255.0f;
    const float fg = g / 255.0f;
    const float fb = b / 255.0f;

    const float mx = std::max({ fr, fg, fb });
    const float mn = std::min({ fr, fg, fb });
    const float d  = mx - mn;

    v = mx;
    s = (mx <= 0.0f) ? 0.0f : (d / mx);

    if (d <= 0.0f) { h = 0.0f; return; }

    if (mx == fr)      h = 60.0f * std::fmod((fg - fb) / d, 6.0f);
    else if (mx == fg) h = 60.0f * (((fb - fr) / d) + 2.0f);
    else               h = 60.0f * (((fr - fg) / d) + 4.0f);

    if (h < 0.0f) h += 360.0f;
}

Target ColorDetector::FindTarget(unsigned char* buffer, int width, int height) {
    Target out;
    if (!buffer || width < 8 || height < 8) { g_MatchCount.store(0); return out; }

    const Config   cfg   = ConfigManager::getInstance().getCurrent();
    const HSVRange range = GetRange(cfg.targetColorId, cfg.tolerance);

    const float cx    = width * 0.5f;
    const float cy    = height * 0.5f;
    const float maxR  = cx - 4.0f;
    const float maxR2 = maxR * maxR;

    int prevX, prevY;
    unsigned long long prevTick;
    {
        std::lock_guard<std::mutex> lock(g_StateMutex);
        prevX = g_LastX; prevY = g_LastY; prevTick = g_LastTick;
    }
    const bool hasPrev = (prevX >= 0) && (GetTickCount64() - prevTick < 400);

    int   ax = -1, ay = -1;
    float best = 1e18f;
    int   matches = 0;

    for (int y = 0; y < height; ++y) {
        const unsigned char* row = buffer + (size_t)y * width * 4;
        for (int x = 0; x < width; ++x) {
            const float dx = x - cx;
            const float dy = y - cy;
            const float d2 = dx * dx + dy * dy;
            if (d2 > maxR2) continue;

            float h, s, v;
            RGBtoHSV(row[x * 4], row[x * 4 + 1], row[x * 4 + 2], h, s, v);
            if (!InRange(h, s, v, range)) continue;

            ++matches;

            float score = d2;
            if (hasPrev) {
                const float px  = x - prevX;
                const float py  = y - prevY;
                const float pd2 = px * px + py * py;
                if (pd2 < 22500.0f) score += 3.0f * pd2;
            }
            if (score < best) { best = score; ax = x; ay = y; }
        }
    }

    g_MatchCount.store(matches);
    if (ax < 0) return out;

    const int R = 26;
    long sumX = 0, sumY = 0;
    int  n = 0;
    int  minX = ax, maxX = ax, minY = ay, maxY = ay;

    const int y0 = std::max(0, ay - R), y1 = std::min(height - 1, ay + R);
    const int x0 = std::max(0, ax - R), x1 = std::min(width - 1, ax + R);

    for (int y = y0; y <= y1; ++y) {
        const unsigned char* row = buffer + (size_t)y * width * 4;
        for (int x = x0; x <= x1; ++x) {
            const float dx = x - cx;
            const float dy = y - cy;
            if (dx * dx + dy * dy > maxR2) continue;

            float h, s, v;
            RGBtoHSV(row[x * 4], row[x * 4 + 1], row[x * 4 + 2], h, s, v);
            if (!InRange(h, s, v, range)) continue;

            sumX += x; sumY += y; ++n;
            minX = std::min(minX, x); maxX = std::max(maxX, x);
            minY = std::min(minY, y); maxY = std::max(maxY, y);
        }
    }

    if (n < 10) return out;

    const int hgt = maxY - minY + 1;
    const int wid = maxX - minX + 1;
    if (hgt < 6) return out;

    out.found  = true;
    out.x      = (int)(sumX / n);
    out.y      = (int)(sumY / n);
    out.top    = minY;
    out.bottom = maxY;
    out.height = hgt;
    out.width  = wid;
    out.pixels = n;

    DebugLog("TARGET found=1 x=%d y=%d h=%d w=%d pixels=%d color=%d tolerance=%d",
             out.x, out.y, out.height, out.width, out.pixels,
             cfg.targetColorId, cfg.tolerance);

    {
        std::lock_guard<std::mutex> lock(g_StateMutex);
        g_LastX = out.x;
        g_LastY = out.y;
        g_LastTick = GetTickCount64();
    }
    return out;
}
