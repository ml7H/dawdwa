#pragma once
#include <windows.h>
#include "capture.hpp" // Para usar a struct Point

class ColorDetector {
public:
    Point FindTarget(unsigned char* buffer, int width, int height);
};
