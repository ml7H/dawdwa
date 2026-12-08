#pragma once
#include <windows.h>

struct Point {
    int x, y;
};

class ScreenCapture {
private:
    // Variáveis internas do DXGI
public:
    bool Init();
    void CaptureFrame(unsigned char* buffer, int width, int height);
};
