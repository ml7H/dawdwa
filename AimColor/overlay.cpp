#include "overlay.hpp"
#include <dwmapi.h>
#include <atomic> // Necessário para std::atomic
#include "config.hpp"
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "d3d11.lib")

bool Overlay::Init() {
    WNDCLASSEXW wc = { sizeof(WNDCLASSEXW), CS_CLASSDC, DefWindowProc, 0L, 0L, GetModuleHandle(NULL), NULL, NULL, NULL, NULL, L"SevenColorOverlay", NULL };
    RegisterClassExW(&wc);

    hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT |
        WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        L"SevenColorOverlay", L"Seven Color",
        WS_POPUP, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
        NULL, NULL, wc.hInstance, NULL
    );

    if (!hwnd) return false;

    SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_COLORKEY);
    
    ShowWindow(hwnd, SW_SHOW);
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);

    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 1; 
    sd.BufferDesc.Width = GetSystemMetrics(SM_CXSCREEN); 
    sd.BufferDesc.Height = GetSystemMetrics(SM_CYSCREEN);
    sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd; 
    sd.SampleDesc.Count = 1; 
    sd.Windowed = TRUE; 
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, flags, NULL, 0, 
        D3D11_SDK_VERSION, &sd, &swapChain, &device, NULL, &context
    );

    if (FAILED(hr) || !swapChain || !device || !context)
        return false;

    ID3D11Texture2D* pBackBuffer = nullptr;
    hr = swapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    if (FAILED(hr) || !pBackBuffer)
        return false;

    hr = device->CreateRenderTargetView(pBackBuffer, NULL, &renderTarget);
    pBackBuffer->Release();
    if (FAILED(hr) || !renderTarget)
        return false;

    IMGUI_CHECKVERSION(); 
    ImGui::CreateContext(); 
    if (!ImGui_ImplWin32_Init(hwnd)) return false;
    if (!ImGui_ImplDX11_Init(device, context)) return false;

    return true;
}

void Overlay::Render() {
    MSG msg;
    while (PeekMessage(&msg, NULL, 0U, 0U, PM_REMOVE)) { 
        TranslateMessage(&msg); 
        DispatchMessage(&msg); 
    }

    float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f }; 
    context->ClearRenderTargetView(renderTarget, clearColor);
    context->OMSetRenderTargets(1, &renderTarget, nullptr);

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    auto cfg = ConfigManager::getInstance().getCurrent();
    ImDrawList* drawList = ImGui::GetForegroundDrawList();
    
    float centerX = GetSystemMetrics(SM_CXSCREEN) / 2.0f;
    float centerY = GetSystemMetrics(SM_CYSCREEN) / 2.0f;
    float radius = (cfg.fov > 0) ? (cfg.fov / 2.0f) : 100.0f;
    ImU32 fovColor = IM_COL32(34, 211, 238, (int)(cfg.fovOpacity * 255.0f));
    if (cfg.fovColor == 1) fovColor = IM_COL32(232, 121, 249, (int)(cfg.fovOpacity * 255.0f));
    if (cfg.fovColor == 2) fovColor = IM_COL32(74, 222, 128, (int)(cfg.fovOpacity * 255.0f));
    if (cfg.fovColor == 3) fovColor = IM_COL32(250, 204, 21, (int)(cfg.fovOpacity * 255.0f));

    if (cfg.fovVisible)
        drawList->AddCircle(ImVec2(centerX, centerY), radius, fovColor, 100, cfg.fovThickness);

    if (cfg.crosshairEnabled) {
        const ImU32 crosshairColor = IM_COL32(255, 255, 255, 230);
        const float half = cfg.crosshairSize;
        const float gap = cfg.crosshairGap;
        drawList->AddLine(ImVec2(centerX - gap - half, centerY), ImVec2(centerX - gap, centerY), crosshairColor, 2.0f);
        drawList->AddLine(ImVec2(centerX + gap, centerY), ImVec2(centerX + gap + half, centerY), crosshairColor, 2.0f);
        drawList->AddLine(ImVec2(centerX, centerY - gap - half), ImVec2(centerX, centerY - gap), crosshairColor, 2.0f);
        drawList->AddLine(ImVec2(centerX, centerY + gap), ImVec2(centerX, centerY + gap + half), crosshairColor, 2.0f);
    }

    if (cfg.centerDot)
        drawList->AddCircleFilled(ImVec2(centerX, centerY), 2.0f, IM_COL32(255, 255, 255, 255));

    ImGui::Render();
    ImDrawData* drawData = ImGui::GetDrawData();
    if (drawData && drawData->CmdListsCount > 0)
        ImGui_ImplDX11_RenderDrawData(drawData);
    
    HRESULT hr = swapChain->Present(1, 0);
    if (FAILED(hr)) {
        // CORREÇÃO AQUI: Tipo alterado para std::atomic<bool> para bater com o main.cpp
        extern std::atomic<bool> g_Running; 
        g_Running = false;
    }
}

Overlay::~Overlay() {
    ImGui_ImplDX11_Shutdown(); 
    ImGui_ImplWin32_Shutdown(); 
    ImGui::DestroyContext();
    if (renderTarget) renderTarget->Release(); 
    if (swapChain) swapChain->Release();
    if (context) context->Release(); 
    if (device) device->Release();
}
