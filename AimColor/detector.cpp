#define NOMINMAX
#include "detector.hpp"
#include "config.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>

std::atomic<int> g_MatchCount{ 0 };

struct HSVRange {
    float hMin, hMax;
    float sMin, sMax;
    float vMin, vMax;
};

HSVRange GetValorantColor(int colorId) {
    switch (colorId) {
        case 1:  return { 270.0f, 330.0f, 0.40f, 1.0f, 0.30f, 1.0f }; // ROXO
        case 2:  return {  45.0f,  65.0f, 0.40f, 1.0f, 0.30f, 1.0f }; // AMARELO
        case 3:  return {  50.0f,  70.0f, 0.40f, 1.0f, 0.30f, 1.0f }; // AMARELO (protan)
        default: return { 345.0f,  15.0f, 0.45f, 1.0f, 0.35f, 1.0f }; // VERMELHO, com wrap
    }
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

Point ColorDetector::FindTarget(unsigned char* buffer, int width, int height) {
    if (!buffer || width < 8 || height < 8) { g_MatchCount.store(0); return { -1, -1 }; }

    const HSVRange range = GetValorantColor(ConfigManager::getInstance().getCurrent().targetColorId);

    const float cx = width * 0.5f;
    const float cy = height * 0.5f;
    const float maxR = cx - 4.0f; // ignora a borda: mata o anel do overlay se a cor bater

    int ax = -1, ay = -1;
    int matches = 0;
    float best = 1e9f;

    // 1) ancora: pixel valido mais proximo do centro
    for (int y = 0; y < height; ++y) {
        const unsigned char* row = buffer + (size_t)y * width * 4;
        for (int x = 0; x < width; ++x) {
            float h, s, v;
            RGBtoHSV(row[x * 4], row[x * 4 + 1], row[x * 4 + 2], h, s, v);
            if (!InRange(h, s, v, range)) continue;

            ++matches;

            const float dx = x - cx;
            const float dy = y - cy;
            const float d = dx * dx + dy * dy;

            if (d > maxR * maxR || d >= best) continue;
            best = d;
            ax = x;
            ay = y;
        }
    }

    if (ax < 0) { g_MatchCount.store(matches); return { -1, -1 }; }

    // 2) centroide da mancha em volta da ancora
    const int R = 18;
    const int minPix = 6;
    long sumX = 0, sumY = 0;
    int n = 0;

    for (int y = ay - R; y <= ay + R; ++y) {
        if (y < 0 || y >= height) continue;
        const unsigned char* row = buffer + (size_t)y * width * 4;
        for (int x = ax - R; x <= ax + R; ++x) {
            if (x < 0 || x >= width) continue;
            float h, s, v;
            RGBtoHSV(row[x * 4], row[x * 4 + 1], row[x * 4 + 2], h, s, v);
            if (!InRange(h, s, v, range)) continue;
            sumX += x;
            sumY += y;
            ++n;
        }
    }

    g_MatchCount.store(matches);

    if (n < minPix) return { -1, -1 };
    return { (int)(sumX / n), (int)(sumY / n) };
}