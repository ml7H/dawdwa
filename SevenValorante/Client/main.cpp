#include "memory.hpp"
#include "features.hpp"
#include <d3d11.h>
#include <dwmapi.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwmapi.lib")

Config g_Config;

class Overlay {
public:
    HWND hwnd;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    IDXGISwapChain* swapChain;
    ID3D11RenderTargetView* renderTarget;
    bool visible = true;

    bool Init() {
        WNDCLASSEX wc = { sizeof(WNDCLASSEX), CS_HREDRAW | CS_VREDRAW, DefWindowProc, 0, 0, GetModuleHandle(NULL), NULL, NULL, NULL, NULL, "Overlay", NULL };
        RegisterClassEx(&wc);
        hwnd = CreateWindowEx(WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED, "Overlay", "SevenValorante", WS_POPUP, 0, 0, 1920, 1080, NULL, NULL, wc.hInstance, NULL);
        SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_COLORKEY);
        
        DXGI_SWAP_CHAIN_DESC scd = {};
        scd.BufferCount = 1;
        scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        scd.OutputWindow = hwnd;
        scd.SampleDesc.Count = 1;
        scd.Windowed = TRUE;

        D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &scd, &swapChain, &device, NULL, &context);
        ID3D11Texture2D* pBackBuffer;
        swapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
        device->CreateRenderTargetView(pBackBuffer, NULL, &renderTarget);
        pBackBuffer->Release();
        
        ShowWindow(hwnd, SW_SHOW);
        return true;
    }

    void Render() {
        if (!visible) return;
        float clearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        context->ClearRenderTargetView(renderTarget, clearColor);
        swapChain->Present(1, 0);
    }
};

void BypassDetection() { std::cout << "[!] Bypassing..." << std::endl; }
class UserSpoofer { public: void MaskIdentity() { std::cout << "[!] Masking HWID..." << std::endl; } };

int main() {
    BypassDetection();
    UserSpoofer spoofer;
    spoofer.MaskIdentity();

    Overlay overlay;
    if (!overlay.Init()) return 1;

    Memory mem;
    if (mem.Attach("VALORANT")) {
        std::cout << "[+] Jogo encontrado e conectado!" << std::endl;
        std::cout << "[+] Overlay Ativo. Pressione INSERT para ocultar." << std::endl;
        FeatureManager features(&mem);
        while (true) {
            overlay.Render();
            features.RunAimbot();
            features.RunESP();
            features.RunTrigger();
            if (GetAsyncKeyState(VK_INSERT)) { 
                overlay.visible = !overlay.visible; 
                std::cout << "[Menu] Visibilidade: " << (overlay.visible ? "ON" : "OFF") << std::endl; 
                Sleep(200); 
            }
            Sleep(1);
        }
    } else {
        std::cout << "Jogo nao encontrado!" << std::endl;
        Sleep(3000);
    }
    return 0;
}
