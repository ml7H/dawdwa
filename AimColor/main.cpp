#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

#include "config.hpp"
#include "capture.hpp"
#include "detector.hpp"
#include "aim.hpp"
#include "server.hpp"
#include "overlay.hpp"

extern std::atomic<int> g_MatchCount;

static constexpr int kMaxFov  = 1000;
static constexpr int kBufSide = 1024;

std::atomic<bool> g_Running{ true };
unsigned char g_FrameBuffer[kBufSide * kBufSide * 4]{};
std::mutex g_FrameMutex;
std::atomic<unsigned long long> g_FrameSeq{ 0 };

static FILE* g_Log = nullptr;

static void Log(const char* fmt, ...) {
    if (!g_Log) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_Log, fmt, ap);
    va_end(ap);
    fputc('\n', g_Log);
    fflush(g_Log);
}

static bool DumpBmp(const char* path, const unsigned char* rgba, int w, int h) {
    const int rowBytes = ((w * 3) + 3) & ~3;
    const DWORD imgSize = (DWORD)rowBytes * (DWORD)h;

    BITMAPFILEHEADER fh{};
    BITMAPINFOHEADER ih{};
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = fh.bfOffBits + imgSize;
    ih.biSize = sizeof(ih);
    ih.biWidth = w;
    ih.biHeight = h;
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    ih.biCompression = BI_RGB;
    ih.biSizeImage = imgSize;

    FILE* f = nullptr;
    if (fopen_s(&f, path, "wb") != 0 || !f) return false;

    fwrite(&fh, sizeof(fh), 1, f);
    fwrite(&ih, sizeof(ih), 1, f);

    std::vector<unsigned char> row(rowBytes, 0);
    for (int y = h - 1; y >= 0; --y) {
        const unsigned char* src = rgba + (size_t)y * w * 4;
        for (int x = 0; x < w; ++x) {
            row[x * 3 + 0] = src[x * 4 + 2];
            row[x * 3 + 1] = src[x * 4 + 1];
            row[x * 3 + 2] = src[x * 4 + 0];
        }
        fwrite(row.data(), rowBytes, 1, f);
    }
    fclose(f);
    return true;
}

static void EnableDpiAwareness() {
    using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        auto fn = (SetDpiCtxFn)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (fn) { fn((HANDLE)-4); return; }
    }
    SetProcessDPIAware();
}

void CaptureThread() {
    ScreenCapture capture;
    if (!capture.Init()) { Log("FATAL: Init da captura falhou"); g_Running = false; return; }

    while (g_Running) {
        const int fov = std::clamp(ConfigManager::getInstance().getCurrent().fov, 32, kMaxFov);

        bool fresh = false;
        {
            std::lock_guard<std::mutex> lock(g_FrameMutex);
            fresh = capture.CaptureFrame(g_FrameBuffer, fov, fov);
        }

        if (fresh) g_FrameSeq.fetch_add(1, std::memory_order_release);
        else       std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    capture.Shutdown();
}

void AimThread() {
    AimBot aim;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    unsigned long long seen = 0;
    unsigned long long sent = 0;
    unsigned long long lastLog = 0;
    bool wasF9 = false;

    while (g_Running) {
        const Config cfg = ConfigManager::getInstance().getCurrent();
        const int fov = std::clamp(cfg.fov, 32, kMaxFov);

        const bool f9 = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
        if (f9 && !wasF9) {
            bool ok = false;
            {
                std::lock_guard<std::mutex> lock(g_FrameMutex);
                ok = DumpBmp("debug_fov.bmp", g_FrameBuffer, fov, fov);
            }
            Log("DUMP ok=%d fov=%d", ok ? 1 : 0, fov);
        }
        wasF9 = f9;

        const bool down = (GetAsyncKeyState(cfg.activationKey) & 0x8000) != 0;
        const bool active = cfg.bEnabled && !cfg.bPaused && down;

        const unsigned long long nowMs = GetTickCount64();
        if (nowMs - lastLog >= 250) {
            lastLog = nowMs;
            Log("t=%llu en=%d pz=%d vk=%d down=%d fov=%d color=%d seq=%llu sent=%llu",
                nowMs, cfg.bEnabled ? 1 : 0, cfg.bPaused ? 1 : 0, cfg.activationKey,
                down ? 1 : 0, fov, cfg.targetColorId, g_FrameSeq.load(), sent);
        }

        if (!active) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); continue; }

        const unsigned long long seq = g_FrameSeq.load(std::memory_order_acquire);
        if (seq == seen) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); continue; }
        seen = seq;

        Point target{ -1, -1 };
        {
            std::lock_guard<std::mutex> lock(g_FrameMutex);
            target = ColorDetector::FindTarget(g_FrameBuffer, fov, fov);
        }

        if (target.x >= 0 && target.y >= 0) {
            aim.MoveMouse(target.x, target.y, fov);
            ++sent;
            Log("HIT x=%d y=%d m=%d", target.x, target.y, g_MatchCount.load());
        }
    }
}

void ServerThread() { WebServer server; server.Start(); }

void OverlayThread() {
    Overlay overlay;
    if (!overlay.Init()) { Log("FATAL: overlay falhou"); return; }
    while (g_Running) {
        overlay.Render();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    EnableDpiAwareness();
    if (HWND console = GetConsoleWindow()) ShowWindow(console, SW_HIDE);

    fopen_s(&g_Log, "debug.log", "w");

    ConfigManager::getInstance().load();
    {
        const Config c = ConfigManager::getInstance().getCurrent();
        Log("BOOT fov=%d color=%d vk=%d bind=%d en=%d pz=%d",
            c.fov, c.targetColorId, c.activationKey, c.captureBind,
            c.bEnabled ? 1 : 0, c.bPaused ? 1 : 0);
    }

    std::thread captureThread(CaptureThread);
    std::thread aimThread(AimThread);
    std::thread serverThread(ServerThread);
    std::thread overlayThread(OverlayThread);

    bool wasX1Down = false, wasX2Down = false;

    while (g_Running) {
        const Config cfg = ConfigManager::getInstance().getCurrent();
        const bool x1Down = (GetAsyncKeyState(VK_XBUTTON1) & 0x8000) != 0;
        const bool x2Down = (GetAsyncKeyState(VK_XBUTTON2) & 0x8000) != 0;

        if (cfg.captureBind) {
            if (x1Down && !wasX1Down) {
                ConfigManager::getInstance().setActivationKey(VK_XBUTTON1);
                ConfigManager::getInstance().setCaptureBind(false);
                ConfigManager::getInstance().save();
                Log("BIND vk=%d", VK_XBUTTON1);
            } else if (x2Down && !wasX2Down) {
                ConfigManager::getInstance().setActivationKey(VK_XBUTTON2);
                ConfigManager::getInstance().setCaptureBind(false);
                ConfigManager::getInstance().save();
                Log("BIND vk=%d", VK_XBUTTON2);
            }
        }

        wasX1Down = x1Down;
        wasX2Down = x2Down;

        if (GetAsyncKeyState(VK_END) & 0x8000) { g_Running = false; break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    if (captureThread.joinable()) captureThread.join();
    if (aimThread.joinable())     aimThread.join();
    if (serverThread.joinable())  serverThread.detach();
    if (overlayThread.joinable()) overlayThread.join();
    if (g_Log) fclose(g_Log);
    return 0;
}