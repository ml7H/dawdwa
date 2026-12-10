#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dwmapi.h>
#include <chrono>
#include <thread>
#include <cstdio>
#include <cstdarg>
#include <string>

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#include "config.h"
#include "sdk.h"
#include "features.h"
#include "menu.h"
#include "log.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwmapi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
extern IMGUI_IMPL_API bool ImGui_ImplDX11_Init(ID3D11Device*, ID3D11DeviceContext*);
extern IMGUI_IMPL_API void ImGui_ImplDX11_NewFrame();
extern IMGUI_IMPL_API void ImGui_ImplDX11_RenderDrawData(ImDrawData*);
extern IMGUI_IMPL_API void ImGui_ImplDX11_Shutdown();

static ID3D11Device* g_dev = nullptr;
static ID3D11DeviceContext* g_ctx = nullptr;
static IDXGISwapChain* g_swap = nullptr;
static ID3D11RenderTargetView* g_rtv = nullptr;
static HWND g_hwnd = nullptr;
static bool g_menu = true;
static bool g_run = true;
static bool g_colorkey = false;
static bool g_presented = false;
static bool g_warned = false;
static bool g_capturing = false;
static bool g_through_ok = true;
static bool g_force_through = false;
static c_game g_game;
static bool g_attached = false;
static bool g_borderless_done = false;
static int g_bw = 0, g_bh = 0;
static int g_present_fail = 0;
static int g_rtv_fail = 0;
static unsigned long long g_frames = 0;
static bool g_item_active = false;

void logline(const char* fmt, ...) {
    static std::string path;
    if (path.empty()) {
        char buf[MAX_PATH]{};
        GetModuleFileNameA(nullptr, buf, MAX_PATH);
        std::string p = buf;
        size_t s = p.find_last_of("\\/");
        path = (s == std::string::npos) ? std::string("bsx.log") : p.substr(0, s + 1) + "bsx.log";
    }
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "a") != 0 || !f) return;
    SYSTEMTIME st{}; GetLocalTime(&st);
    fprintf(f, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap; va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static LRESULT CALLBACK wnd_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(h, msg, wp, lp)) return true;
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, msg, wp, lp);
}

static void apply_click_through(bool on) {
    if (!g_hwnd) return;
    LONG ex = GetWindowLongW(g_hwnd, GWL_EXSTYLE);
    LONG want = on ? (ex | WS_EX_TRANSPARENT) : (ex & ~WS_EX_TRANSPARENT);
    if (want != ex) {
        SetWindowLongW(g_hwnd, GWL_EXSTYLE, want);
        SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    LONG now = GetWindowLongW(g_hwnd, GWL_EXSTYLE);
    g_through_ok = (((now & WS_EX_TRANSPARENT) != 0) == on);
    if (g_colorkey) SetLayeredWindowAttributes(g_hwnd, RGB(0, 0, 0), 255, LWA_COLORKEY);
    logline("click_through=%d ok=%d ex=0x%08lX", (int)on, (int)g_through_ok, now);
}

static void force_borderless(HWND game) {
    if (!game || !IsWindow(game)) return;
    MONITORINFO mi{}; mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(MonitorFromWindow(game, MONITOR_DEFAULTTONEAREST), &mi)) return;

    LONG_PTR exs = GetWindowLongPtrW(game, GWL_EXSTYLE);
    exs &= ~(WS_EX_CLIENTEDGE | WS_EX_WINDOWEDGE | WS_EX_DLGMODALFRAME | WS_EX_STATICEDGE);
    SetWindowLongPtrW(game, GWL_EXSTYLE, exs);
    SetWindowLongPtrW(game, GWL_STYLE, WS_VISIBLE | WS_POPUP);
    SetWindowPos(game, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                 mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                 SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
    logline("borderless aplicado");
}

static bool make_rtv() {
    if (!g_swap || !g_dev) return false;
    ID3D11Texture2D* back = nullptr;
    if (FAILED(g_swap->GetBuffer(0, IID_PPV_ARGS(&back))) || !back) return false;
    HRESULT hr = g_dev->CreateRenderTargetView(back, nullptr, &g_rtv);
    back->Release();
    return SUCCEEDED(hr) && g_rtv != nullptr;
}

static bool resize_buffers(int w, int h) {
    if (!g_swap || w < 16 || h < 16) return false;
    if (w == g_bw && h == g_bh && g_rtv) return true;

    if (g_ctx) { g_ctx->OMSetRenderTargets(0, nullptr, nullptr); g_ctx->Flush(); }
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    g_bw = 0; g_bh = 0;

    HRESULT hr = g_swap->ResizeBuffers(0, (UINT)w, (UINT)h, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) { logline("ResizeBuffers falhou 0x%08lX", (unsigned long)hr); return false; }
    if (!make_rtv()) { logline("make_rtv falhou apos resize"); return false; }

    g_bw = w; g_bh = h;
    g_rtv_fail = 0;
    logline("resize ok %dx%d", w, h);
    return true;
}

static bool create_overlay() {
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"bsx_overlay";
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        logline("RegisterClass falhou %lu", GetLastError());
        return false;
    }

    int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int w = GetSystemMetrics(SM_CXVIRTUALSCREEN), h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    logline("criando overlay em %d,%d %dx%d", x, y, w, h);

    g_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"bsx_overlay", L"bsx", WS_POPUP, x, y, w, h, nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_hwnd) { logline("CreateWindowEx falhou %lu", GetLastError()); return false; }
    logline("hwnd=0x%p", (void*)g_hwnd);

    g_colorkey = true;
    if (!SetLayeredWindowAttributes(g_hwnd, RGB(0, 0, 0), 255, LWA_COLORKEY)) {
        logline("SetLayeredWindowAttributes falhou %lu", GetLastError());
        return false;
    }
    logline("camada colorkey ativa");

    ShowWindow(g_hwnd, SW_SHOWNOACTIVATE);
    UpdateWindow(g_hwnd);

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = w; sd.BufferDesc.Height = h;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 144; sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = g_hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL lvl{};
    const D3D_FEATURE_LEVEL want[]{ D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT, want, 2, D3D11_SDK_VERSION, &sd,
            &g_swap, &g_dev, &lvl, &g_ctx);
    if (FAILED(hr)) { logline("D3D11CreateDeviceAndSwapChain falhou 0x%08lX", (unsigned long)hr); return false; }
    logline("d3d ok nivel=0x%X", (unsigned)lvl);

    if (!make_rtv()) { logline("make_rtv inicial falhou"); return false; }
    g_bw = w; g_bh = h;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().WindowRounding = 6.f;

    if (!ImGui_ImplWin32_Init(g_hwnd)) { logline("ImGui_ImplWin32_Init falhou"); return false; }
    if (!ImGui_ImplDX11_Init(g_dev, g_ctx)) { logline("ImGui_ImplDX11_Init falhou"); return false; }
    logline("overlay pronto");
    return true;
}

static void destroy_gfx() {
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    if (g_swap) { g_swap->Release(); g_swap = nullptr; }
    if (g_ctx) { g_ctx->Release(); g_ctx = nullptr; }
    if (g_dev) { g_dev->Release(); g_dev = nullptr; }
}

static void sync_to_game() {
    if (!g_attached || !g_game.hwnd || !IsWindow(g_game.hwnd)) return;
    if (IsIconic(g_game.hwnd)) return;

    RECT cr; GetClientRect(g_game.hwnd, &cr);
    POINT tl{ 0, 0 }; ClientToScreen(g_game.hwnd, &tl);
    int w = cr.right - cr.left, h = cr.bottom - cr.top;
    if (w < 16 || h < 16) return;

    RECT wr{}; GetWindowRect(g_hwnd, &wr);
    if (wr.left != tl.x || wr.top != tl.y || (wr.right - wr.left) != w || (wr.bottom - wr.top) != h) {
        SetWindowPos(g_hwnd, HWND_TOPMOST, tl.x, tl.y, w, h, SWP_NOACTIVATE);
        resize_buffers(w, h);
    }
}

int APIENTRY wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    logline("=== inicio ===");
SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* ep) -> LONG { EXCEPTION_RECORD* r = ep->ExceptionRecord; logline("CRASH code=0x%08X addr=0x%p info0=0x%p info1=0x%p", (unsigned)r->ExceptionCode, (void*)r->ExceptionAddress, (void*)r->ExceptionInformation[0], (void*)r->ExceptionInformation[1]); return EXCEPTION_EXECUTE_HANDLER; });
    g_cfg.load();

    if (!create_overlay()) {
        logline("create_overlay FALHOU");
        MessageBoxA(nullptr, "Falha ao inicializar o overlay (D3D11 ou ImGui). Veja bsx.log.", "bsx", MB_ICONERROR);
        destroy_gfx();
        return 1;
    }
    g_capturing = false;
    apply_click_through(true);

    auto last = std::chrono::steady_clock::now();
    auto last_try = last;
    auto last_top = last;
    auto start = last;

    while (g_run) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) g_run = false;
        }
        if (!g_run) break;

        if (GetAsyncKeyState(VK_INSERT) & 1) { g_menu = !g_menu; logline("INSERT menu=%d", (int)g_menu); }
        if (GetAsyncKeyState(VK_F3) & 1) { g_force_through = !g_force_through; logline("F3 force=%d", (int)g_force_through); }

        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;

        if (g_attached && g_game.hwnd && !IsWindow(g_game.hwnd)) { g_attached = false; logline("janela sumiu, reanexando"); }
        if (!g_attached && std::chrono::duration<float>(now - last_try).count() > 2.f) {
            last_try = now;
            if (g_game.attach(L"BloodStrike.exe", "BloodStrike")) {
                g_attached = true;
                logline("anexado pid=%lu hwndJogo=0x%p", g_game.mem ? g_game.mem->pid : 0, (void*)g_game.hwnd);
                SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            } else {
                logline("attach falhou");
            }
        }

        if (g_attached) {
            if (!g_borderless_done && std::chrono::duration<float>(now - last_try).count() > 0.6f) {
                g_borderless_done = true;
                force_borderless(g_game.hwnd);
            }
            if (GetAsyncKeyState(VK_F2) & 1) force_borderless(g_game.hwnd);

            sync_to_game();
            if (std::chrono::duration<float>(now - last_top).count() > 1.f) {
                last_top = now;
                SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
        }

        bool ok = g_attached && g_game.update();
        if (!g_rtv && ok) {
            if (++g_rtv_fail % 60 == 1) resize_buffers(g_game.width, g_game.height);
        }
        if (ok) features::run(g_game, dt, g_menu);

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        dl->AddRectFilled({ 10.f, 10.f }, { 190.f, 38.f }, IM_COL32(0, 0, 0, 220));
        dl->AddRect({ 10.f, 10.f }, { 190.f, 38.f }, IM_COL32(0, 255, 120, 255), 0.f, 0, 2.f);
        {
            char cb[80];
            sprintf_s(cb, "BSX jogo:%s atores:%d", g_attached ? "sim" : "nao", (int)g_game.actors.size());
            dl->AddText({ 18.f, 20.f }, IM_COL32(0, 255, 120, 255), cb);
        }

        if (ok) features::draw(g_game, g_menu);
        draw_menu(g_game, g_menu, g_attached);

        bool cap = false;
        if (g_menu && !g_force_through) {
            if (ImGui::IsAnyItemActive()) {
                cap = true;
            } else {
                POINT mp{};
                if (GetCursorPos(&mp) && ScreenToClient(g_hwnd, &mp)) {
                    cap = mp.x >= g_menu_rect.x - 8 && mp.x <= g_menu_rect.x + g_menu_rect.w + 8 &&
                          mp.y >= g_menu_rect.y - 8 && mp.y <= g_menu_rect.y + g_menu_rect.h + 8;
                }
            }
        }
        if (cap != g_capturing) { g_capturing = cap; apply_click_through(!cap); }
        else if (!g_through_ok) apply_click_through(!cap);

        ImGui::Render();

        if (g_rtv && g_ctx) {
            const float clear[4]{ 0.f, 0.f, 0.f, g_colorkey ? 1.f : 0.f };
            g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
            g_ctx->ClearRenderTargetView(g_rtv, clear);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

            HRESULT hr = g_swap->Present(1, 0);
            if (hr == DXGI_STATUS_OCCLUDED) {
                g_present_fail = 0;
                if (g_frames % 300 == 0) logline("present occluded");
            } else if (FAILED(hr)) {
                if (++g_present_fail > 120 && !g_warned) {
                    g_warned = true;
                    logline("present falhou demais 0x%08lX", (unsigned long)hr);
                    MessageBoxA(g_hwnd, "Falha persistente ao apresentar o quadro.", "bsx", MB_ICONERROR);
                }
            } else {
                if (!g_presented) logline("primeiro present ok");
                g_present_fail = 0;
                g_presented = true;
            }
        }

        if (g_frames % 300 == 0) {
            RECT wr{}; GetWindowRect(g_hwnd, &wr);
            logline("frame=%llu vis=%d rect=%d,%d %dx%d ex=0x%08lX menu=%d cap=%d rtv=%d",
                    g_frames, (int)IsWindowVisible(g_hwnd), wr.left, wr.top,
                    wr.right - wr.left, wr.bottom - wr.top,
                    GetWindowLongW(g_hwnd, GWL_EXSTYLE), (int)g_menu, (int)g_capturing, g_rtv ? 1 : 0);
        }

        if (!g_presented && !g_warned && std::chrono::duration<float>(now - start).count() > 4.f) {
            g_warned = true;
            logline("nada apresentado em 4s");
            MessageBoxA(g_hwnd, "O overlay criou a janela mas nada foi apresentado.", "bsx", MB_ICONWARNING);
        }

        ++g_frames;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    g_cfg.save();
    destroy_gfx();
    logline("=== fim ===");
    return 0;
}















