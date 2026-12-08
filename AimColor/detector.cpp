#define NOMINMAX
#include "detector.hpp"
#include "config.hpp"
#include <cmath>
#include <algorithm>

struct HSVRange {
    float hMin, hMax;
    float sMin, sMax;
    float vMin, vMax;
};

HSVRange GetValorantColor(int colorId) {
    switch (colorId) {
        case 1: // ROXO (Tritanopia)
            return { 270.0f, 330.0f, 0.4f, 1.0f, 0.3f, 1.0f };
        case 2: // AMARELO (Deuteranopia)
            return { 45.0f, 65.0f, 0.4f, 1.0f, 0.3f, 1.0f };
        case 3: // AMARELO (Protanopia)
            return { 50.0f, 70.0f, 0.4f, 1.0f, 0.3f, 1.0f };
        default: // VERMELHO (Default)
            return { 0.0f, 15.0f, 0.5f, 1.0f, 0.4f, 1.0f };
    }
}

void RGBtoHSV(unsigned char r, unsigned char g, unsigned char b, float& h, float& s, float& v) {
    float fr = r / 255.0f;
    float fg = g / 255.0f;
    float fb = b / 255.0f;

    float maxVal = std::max({fr, fg, fb});
    float minVal = std::min({fr, fg, fb});
    float delta = maxVal - minVal;

    v = maxVal;
    s = (maxVal == 0) ? 0 : (delta / maxVal);

    if (delta == 0) {
        h = 0;
    } else if (maxVal == fr) {
        h = 60.0f * fmod(((fg - fb) * 6.0f / delta), 6.0f);
    } else if (maxVal == fg) {
        h = 60.0f * (((fb - fr) / delta) + 2.0f);
    } else {
        h = 60.0f * (((fr - fg) / delta) + 4.0f);
    }

    if (h < 0) h += 360.0f;
}

Point ColorDetector::FindTarget(unsigned char* buffer, int width, int height) {
    if (!buffer || width <= 0 || height <= 0) return { -1, -1 };

    auto cfg = ConfigManager::getInstance().getCurrent();
    HSVRange targetRange = GetValorantColor(cfg.targetColorId);

    int bestX = -1, bestY = -1;
    float minDistance = 1e9f;

    for (int y = 0; y < height; y += 2) {
        for (int x = 0; x < width; x += 2) {
            int offset = (y * width + x) * 4;

            unsigned char r = buffer[offset];
            unsigned char g = buffer[offset + 1];
            unsigned char b = buffer[offset + 2];

            float h, s, v;
            RGBtoHSV(r, g, b, h, s, v);

            if (h >= targetRange.hMin && h <= targetRange.hMax &&
                s >= targetRange.sMin && s <= targetRange.sMax &&
                v >= targetRange.vMin && v <= targetRange.vMax) {

                float dx = (float)(x - width / 2);
                float dy = (float)(y - height / 2);
                float dist = std::sqrt(dx * dx + dy * dy);

                if (dist < minDistance) {
                    minDistance = dist;
                    bestX = x;
                    bestY = y;
                }
            }
        }
    }
    return { bestX, bestY };
}
