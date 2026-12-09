#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

#include "config.hpp"
#include "process.hpp"
#include "offsets.hpp"
#include "esp.hpp"
#include "aim.hpp"
#include "overlay.hpp"
#include "server.hpp"
#include "input.hpp"
#include "backend.hpp"

#pragma comment(lib, "winmm.lib")

std::atomic<bool> g_Running{ true };
FILE* g_Log = nullptr;
std::mutex g_LogMutex;

static void Log(const char* f, ...) {
    std::lock_guard<std::mutex> l(g_LogMutex);
    if (!g_Log) return;
    va_list a; va_start(a, f);
    vfprintf(g_Log, f, a);
    va_end(a);
    fputc('\n', g_Log);
    fflush(g_Log);
}

static bool KeyDown(int vk) {
    if (vk == VK_XBUTTON1 || vk == VK_XBUTTON2) return InputHeld();
    if (vk <= 0) return false;
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

static void DataThread() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    while (g_Running) {
        if (!Proc::Alive()) {
            Esp::Reset();
            if (!Proc::Attach(L"VALORANT-Win64-Shipping.exe")) {
                Log("ATTACH fail");
                Sleep(2000);
                continue;
            }
            OffsetsLoad();
            OffsetsScan();
        }

        const HWND game = FindWindowW(L"UnrealWindow", nullptr);
        RECT r{};
        if (game && GetClientRect(game, &r)) Esp::Update(r.right - r.left, r.bottom - r.top);

        Sleep(4);
    }
}

static void AimThread() {
    AimBot aim;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    LARGE_INTEGER freq, prev;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prev);

    bool wasDown = false;

    while (g_Running) {
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        const float dt = (float)((double)(now.QuadPart - prev.QuadPart) / (double)freq.QuadPart);
        prev = now;

        const Config cfg = ConfigManager::getInstance().getCurrent();
        const bool down = KeyDown(cfg.activationKey);
        if (down && !wasDown) aim.Reset();
        wasDown = down;

        EspSnapshot snap;
        Esp::ReadSnapshot(snap);

        const Vec2 center{ snap.screen.x * 0.5f, snap.screen.y * 0.5f };
        const bool held = cfg.toggleMode ? InputToggleState() : down;

        Vec2 best{};
        bool have = false;
        float bestD = 1e9f;

        if (cfg.aimEnabled && !cfg.bPaused && held && snap.count > 0) {
            for (int i = 0; i < snap.count; ++i) {
                const EspPlayer& p = snap.players[i];
                if (!p.valid) continue;
                if (cfg.aimTeamCheck && p.ally) continue;

                Vec2 pt = p.head;
                if (cfg.aimBone == 1) pt.y = p.head.y + (p.feet.y - p.head.y) * 0.16f;
                else if (cfg.aimBone == 2) pt.y = p.head.y + (p.feet.y - p.head.y) * 0.36f;

                const float d = Dist2D(pt, center);
                if (d > (float)cfg.aimFov) continue;
                if (d < bestD) { bestD = d; best = pt; have = true; }
            }
        }

        aim.Tick(dt, have, best, center, std::max(cfg.aimFov, 60), cfg);
        Sleep(1);
    }
}

static void OverlayThread() {
    Overlay ov;
    if (!ov.Init()) { Log("OVERLAY fail"); return; }
    while (g_Running) {
        ov.Render();
        Sleep(1);
    }
    ov.Shutdown();
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    if (HWND c = GetConsoleWindow()) ShowWindow(c, SW_HIDE);
    timeBeginPeriod(1);

    fopen_s(&g_Log, "ext.log", "w");
    Log("BOOT");

    ConfigManager::getInstance().load();
    InputBackendInit();

    if (!Proc::Attach(L"VALORANT-Win64-Shipping.exe")) Log("BOOT attach_fail");
    else { OffsetsLoad(); OffsetsScan(); }

    std::thread(DataThread).detach();
    std::thread(AimThread).detach();
    std::thread(OverlayThread).detach();
    std::thread([] { WebServer s; s.Start(); }).detach();
    std::thread(InputThread).detach();

    bool insertWas = false;
    while (g_Running) {
        const bool ins = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
        if (ins && !insertWas) {
            Config c = ConfigManager::getInstance().getCurrent();
            ConfigManager::getInstance().setB("overlayVisible", !c.overlayVisible);
        }
        insertWas = ins;

        int btn = 0;
        if (InputTakeBind(btn)) {
            ConfigManager::getInstance().setI("activationKey", btn == 1 ? VK_XBUTTON1 : VK_XBUTTON2);
            ConfigManager::getInstance().setI("captureBind", 0);
            ConfigManager::getInstance().save();
        }

        if (GetAsyncKeyState(VK_END) & 0x8000) { g_Running = false; break; }
        Sleep(20);
    }

    Sleep(120);
    InputBackendShutdown();
    timeEndPeriod(1);
    if (g_Log) fclose(g_Log);
    return 0;
}