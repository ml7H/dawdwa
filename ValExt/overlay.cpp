#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <d3d11.h>
#include <dwmapi.h>
#include "overlay.hpp"
#include "esp.hpp"
#include "config.hpp"
#include "debug_logger.hpp"
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwmapi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return true;
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

static HWND GameWindow() {
    static HWND cached = nullptr;
    if (cached && IsWindow(cached) && IsWindowVisible(cached)) return cached;
    cached = FindWindowW(L"UnrealWindow", nullptr);
    if (!cached) cached = GetForegroundWindow();
    return cached;
}

bool Overlay::Init() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"ValExtOverlay";
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_NOACTIVATE,
        L"ValExtOverlay", L"ValExt", WS_POPUP,
        0, 0, 1920, 1080, nullptr, nullptr, wc.hInstance, nullptr);
    if (!m_hwnd) return false;

    MARGINS m{ -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(m_hwnd, &m);
    ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);

    if (!CreateDevice()) { DestroyWindow(m_hwnd); m_hwnd = nullptr; return false; }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;

    ImGui_ImplWin32_Init(m_hwnd);
    ImGui_ImplDX11_Init((ID3D11Device*)m_dev, (ID3D11DeviceContext*)m_ctx);

    m_ok = true;
    DebugLog("OVERLAY ready");
    return true;
}

bool Overlay::CreateDevice() {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 0;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = m_hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL lvl = D3D_FEATURE_LEVEL_11_0;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    IDXGISwapChain* sc = nullptr;

    const HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT, &lvl, 1, D3D11_SDK_VERSION,
        &sd, &sc, &dev, nullptr, &ctx);
    if (FAILED(hr)) return false;

    m_dev = dev; m_ctx = ctx; m_swap = sc;

    ID3D11Texture2D* back = nullptr;
    if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back)) || !back) return false;
    ID3D11RenderTargetView* rtv = nullptr;
    dev->CreateRenderTargetView(back, nullptr, &rtv);
    back->Release();
    m_rtv = rtv;
    return rtv != nullptr;
}

void Overlay::DestroyDevice() {
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (m_rtv)  { ((ID3D11RenderTargetView*)m_rtv)->Release(); m_rtv = nullptr; }
    if (m_swap) { ((IDXGISwapChain*)m_swap)->Release(); m_swap = nullptr; }
    if (m_ctx)  { ((ID3D11DeviceContext*)m_ctx)->Release(); m_ctx = nullptr; }
    if (m_dev)  { ((ID3D11Device*)m_dev)->Release(); m_dev = nullptr; }
}

void Overlay::Shutdown() {
    m_ok = false;
    if (m_hwnd) DestroyDevice();
    if (m_hwnd) { DestroyWindow(m_hwnd); m_hwnd = nullptr; }
}

void Overlay::SetVisible(bool v) {
    m_visible = v;
    if (m_hwnd) ShowWindow(m_hwnd, v ? SW_SHOWNOACTIVATE : SW_HIDE);
}

void Overlay::FitToGame() {
    const HWND game = GameWindow();
    if (!game) return;

    RECT cr{};
    POINT tl{ 0, 0 };
    if (!GetClientRect(game, &cr)) return;
    ClientToScreen(game, &tl);

    const int w = cr.right - cr.left;
    const int h = cr.bottom - cr.top;
    if (w <= 0 || h <= 0) return;

    if (w != m_w || h != m_h) {
        m_w = w; m_h = h;
        SetWindowPos(m_hwnd, HWND_TOPMOST, tl.x, tl.y, w, h, SWP_NOACTIVATE);
        if (m_swap) ((IDXGISwapChain*)m_swap)->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
    } else {
        SetWindowPos(m_hwnd, HWND_TOPMOST, tl.x, tl.y, w, h, SWP_NOACTIVATE | SWP_NOSIZE);
    }
}

void Overlay::Render() {
    if (!m_ok) return;

    const HWND game = GameWindow();
    if (!game) return;
    if (!IsWindowVisible(game) || IsIconic(game)) {
        if (m_visible) SetVisible(false);
        return;
    }
    if (m_visible != true) SetVisible(true);

    FitToGame();

    MSG msg;
    while (PeekMessageW(&msg, m_hwnd, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    ((ID3D11DeviceContext*)m_ctx)->OMSetRenderTargets(1, (ID3D11RenderTargetView**)&m_rtv, nullptr);
    ((ID3D11DeviceContext*)m_ctx)->ClearRenderTargetView((ID3D11RenderTargetView*)m_rtv, clear);

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    const Config cfg = ConfigManager::getInstance().getCurrent();
    EspSnapshot snap;
    Esp::ReadSnapshot(snap);

    if (cfg.espEnabled && snap.count > 0) {
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        const ImVec2 scr{ snap.screen.x, snap.screen.y };

        for (int i = 0; i < snap.count; ++i) {
            const EspPlayer& p = snap.players[i];
            if (!p.valid) continue;
            if (p.ally && !cfg.espAllies) continue;
            if (p.dist > cfg.espMaxDist) continue;

            const ImU32 col = p.ally ? IM_COL32(90, 200, 255, 235) : IM_COL32(255, 70, 85, 235);
            const float hgt = p.feet.y - p.head.y;
            const float wid = hgt * 0.52f;
            const float x0 = p.head.x - wid * 0.5f;
            const float x1 = p.head.x + wid * 0.5f;

            if (cfg.espBox) {
                dl->AddRect({ x0, p.head.y }, { x1, p.feet.y }, IM_COL32(0, 0, 0, 200), 0, 0, cfg.espThickness + 1.6f);
                dl->AddRect({ x0, p.head.y }, { x1, p.feet.y }, col, 0, 0, cfg.espThickness);
            }

            if (cfg.espHealth) {
                const float hp = (float)(p.health < 0 ? 0 : (p.health > 100 ? 100 : p.health)) / 100.0f;
                const float bx = x0 - 5.0f;
                dl->AddRectFilled({ bx, p.head.y }, { bx + 2.5f, p.feet.y }, IM_COL32(0, 0, 0, 190));
                dl->AddRectFilled({ bx, p.feet.y - hgt * hp }, { bx + 2.5f, p.feet.y },
                                  hp > 0.5f ? IM_COL32(120, 230, 120, 230) : IM_COL32(235, 190, 70, 230));
            }

            if (cfg.espNames && p.name[0])
                dl->AddText({ x0, p.head.y - 14.0f }, IM_COL32(255, 255, 255, 240), p.name);

            if (cfg.espDistance) {
                char buf[24];
                sprintf_s(buf, "%.0fm", p.dist);
                dl->AddText({ x0, p.feet.y + 2.0f }, IM_COL32(215, 215, 215, 230), buf);
            }
        }

        const Config cf = cfg;
        if (cf.aimEnabled) {
            const ImVec2 c{ scr.x * 0.5f, scr.y * 0.5f };
            dl->AddCircle(c, (float)cf.aimFov, IM_COL32(255, 255, 255, 55), 0, 1.2f);
        }
    }

    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    ((IDXGISwapChain*)m_swap)->Present(1, 0);
}