#include "detector.hpp"

Point ColorDetector::FindTarget(unsigned char* buffer, int width, int height) {
    if (!buffer || width <= 0 || height <= 0)
        return { -1, -1 };

    return { -1, -1 };
}
