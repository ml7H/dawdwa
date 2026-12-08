#ifndef CAPTURE_HPP
#define CAPTURE_HPP

#include <windows.h>

class ScreenCapture {
public:
    // Inicializa o Device D3D11 e a API de Duplicação do Desktop
    bool Init();

    // Captura a região central da tela (FOV) e salva no buffer
    // width e height definem o tamanho do quadrado de captura
    void CaptureFrame(unsigned char* buffer, int width, int height);
};

#endif
