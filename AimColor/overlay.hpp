#pragma once
#include <windows.h>
#include <d3d11.h>

class Overlay {
private:
    HWND hwnd = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    IDXGISwapChain* swapChain = nullptr;
    ID3D11RenderTargetView* renderTarget = nullptr;
public:
    bool Init();
    void Render();
    ~Overlay();
};
