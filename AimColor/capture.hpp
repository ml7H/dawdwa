#ifndef CAPTURE_HPP
#define CAPTURE_HPP

#include <windows.h>

class ScreenCapture {
public:
    ~ScreenCapture();

    bool Init();
    void Shutdown();

    // Retorna true SOMENTE quando o buffer foi realmente atualizado.
    bool CaptureFrame(unsigned char* buffer, int width, int height);
};

#endif