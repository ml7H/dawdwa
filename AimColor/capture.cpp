#include "capture.hpp"
#include "debug_logger.hpp"
#include <d3d11.h>
#include <dxgi1_2.h>
#include <iostream>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

static ID3D11Device*           g_Device   = nullptr;
static ID3D11DeviceContext*    g_Context  = nullptr;
static IDXGIOutputDuplication* g_DeskDupl = nullptr;
static ID3D11Texture2D*        g_Staging  = nullptr;
static UINT                    g_TexW = 0;
static UINT                    g_TexH = 0;

ScreenCapture::~ScreenCapture() { Shutdown(); }

void ScreenCapture::Shutdown() {
    if (g_Staging)  { g_Staging->Release();  g_Staging = nullptr; }
    if (g_DeskDupl) { g_DeskDupl->Release(); g_DeskDupl = nullptr; }
    if (g_Context)  { g_Context->Release();  g_Context = nullptr; }
    if (g_Device)   { g_Device->Release();   g_Device = nullptr; }
    g_TexW = g_TexH = 0;
}

bool ScreenCapture::Init() {
    Shutdown();

    D3D_FEATURE_LEVEL featureLevel = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                                   &featureLevel, 1, D3D11_SDK_VERSION,
                                   &g_Device, nullptr, &g_Context);
    if (FAILED(hr) || !g_Device || !g_Context) {
        DebugLog("CAPTURE device_fail hr=0x%08lX", static_cast<unsigned long>(hr));
        Shutdown(); return false;
    }

    IDXGIDevice* dxgiDevice = nullptr;
    hr = g_Device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDevice);
    if (FAILED(hr) || !dxgiDevice) { Shutdown(); return false; }

    IDXGIAdapter* dxgiAdapter = nullptr;
    hr = dxgiDevice->GetAdapter(&dxgiAdapter);
    dxgiDevice->Release();
    if (FAILED(hr) || !dxgiAdapter) { Shutdown(); return false; }

    IDXGIOutput* dxgiOutput = nullptr;
    hr = dxgiAdapter->EnumOutputs(0, &dxgiOutput);
    dxgiAdapter->Release();
    if (FAILED(hr) || !dxgiOutput) { Shutdown(); return false; }

    IDXGIOutput1* dxgiOutput1 = nullptr;
    hr = dxgiOutput->QueryInterface(__uuidof(IDXGIOutput1), (void**)&dxgiOutput1);
    dxgiOutput->Release();
    if (FAILED(hr) || !dxgiOutput1) { Shutdown(); return false; }

    hr = dxgiOutput1->DuplicateOutput(g_Device, &g_DeskDupl);
    dxgiOutput1->Release();
    if (FAILED(hr) || !g_DeskDupl) { Shutdown(); return false; }

    std::cout << "[Capture] DXGI OK." << std::endl;
    DebugLog("CAPTURE dxgi_ok");
    return true;
}

bool ScreenCapture::CaptureFrame(unsigned char* buffer, int width, int height) {
    if (!buffer || width <= 0 || height <= 0) return false;

    if (!g_DeskDupl || !g_Context || !g_Device) {
        static DWORD lastTry = 0;
        const DWORD now = GetTickCount();
        if (now - lastTry < 500) return false;
        lastTry = now;
        if (!Init()) return false;
    }

    IDXGIResource* screenResource = nullptr;
    DXGI_OUTDUPL_FRAME_INFO frameInfo{};

    HRESULT hr = g_DeskDupl->AcquireNextFrame(16, &frameInfo, &screenResource);

    if (hr == DXGI_ERROR_WAIT_TIMEOUT) return false;
    if (hr == DXGI_ERROR_ACCESS_LOST) { DebugLog("CAPTURE access_lost"); Shutdown(); return false; }
    if (FAILED(hr) || !screenResource) {
        if (SUCCEEDED(hr) && screenResource) screenResource->Release();
        return false;
    }

    if (frameInfo.LastPresentTime.QuadPart == 0) {
        screenResource->Release();
        g_DeskDupl->ReleaseFrame();
        return false;
    }

    ID3D11Texture2D* tex = nullptr;
    hr = screenResource->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&tex);
    if (FAILED(hr) || !tex) {
        screenResource->Release();
        g_DeskDupl->ReleaseFrame();
        return false;
    }

    D3D11_TEXTURE2D_DESC desc;
    tex->GetDesc(&desc);

    if (!g_Staging || desc.Width != g_TexW || desc.Height != g_TexH) {
        if (g_Staging) { g_Staging->Release(); g_Staging = nullptr; }

        D3D11_TEXTURE2D_DESC stagingDesc = desc;
        stagingDesc.Usage          = D3D11_USAGE_STAGING;
        stagingDesc.BindFlags      = 0;
        stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        stagingDesc.MiscFlags      = 0;

        hr = g_Device->CreateTexture2D(&stagingDesc, nullptr, &g_Staging);
        if (FAILED(hr) || !g_Staging) {
            tex->Release();
            screenResource->Release();
            g_DeskDupl->ReleaseFrame();
            return false;
        }
        g_TexW = desc.Width;
        g_TexH = desc.Height;
    }

    g_Context->CopyResource(g_Staging, tex);

    bool ok = false;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(g_Context->Map(g_Staging, 0, D3D11_MAP_READ, 0, &mapped))) {
        const int screenWidth  = (int)desc.Width;
        const int screenHeight = (int)desc.Height;

        int startX = (screenWidth  / 2) - (width  / 2);
        int startY = (screenHeight / 2) - (height / 2);
        if (startX < 0) startX = 0;
        if (startY < 0) startY = 0;
        if (startX + width  > screenWidth)  startX = screenWidth  - width;
        if (startY + height > screenHeight) startY = screenHeight - height;
        if (startX < 0) startX = 0;
        if (startY < 0) startY = 0;

        for (int y = 0; y < height; y++) {
            unsigned char* row = (unsigned char*)mapped.pData + ((size_t)(startY + y) * mapped.RowPitch);
            for (int x = 0; x < width; x++) {
                const int dst = (y * width + x) * 4;
                const int src = (startX + x) * 4;
                buffer[dst]     = row[src + 2];
                buffer[dst + 1] = row[src + 1];
                buffer[dst + 2] = row[src];
                buffer[dst + 3] = 255;
            }
        }
        g_Context->Unmap(g_Staging, 0);
        ok = true;
    }

    tex->Release();
    screenResource->Release();
    g_DeskDupl->ReleaseFrame();
    return ok;
}
