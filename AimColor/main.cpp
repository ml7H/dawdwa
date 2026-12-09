#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>

#include "config.hpp"
#include "capture.hpp"
#include "detector.hpp"
#include "aim.hpp"
#include "server.hpp"
#include "overlay.hpp"

std::atomic<bool> g_Running{ true };
unsigned char g_FrameBuffer[1024 * 1024 * 4]{};
std::mutex g_FrameMutex;

void CaptureThread() {
    ScreenCapture capture;
    if (!capture.Init()) {
        std::cerr << "[FATAL] Falha ao iniciar captura." << std::endl;
        return;
    }

    while (g_Running) {
        const Config cfg = ConfigManager::getInstance().getCurrent();
        {
            std::lock_guard<std::mutex> lock(g_FrameMutex);
            capture.CaptureFrame(g_FrameBuffer, cfg.fov, cfg.fov);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void AimThread() {
    ColorDetector detector;
    AimBot aim;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    while (g_Running) {
        const Config cfg = ConfigManager::getInstance().getCurrent();
        if (cfg.bEnabled && !cfg.bPaused && (GetAsyncKeyState(cfg.activationKey) & 0x8000)) {
            Point target{ -1, -1 };
            {
                std::lock_guard<std::mutex> lock(g_FrameMutex);
                target = detector.FindTarget(g_FrameBuffer, cfg.fov, cfg.fov);
            }
            if (target.x != -1)
                aim.MoveMouse(target.x, target.y, cfg.fov);
        }
    }
}

void ServerThread() {
    WebServer server;
    server.Start();
}

void OverlayThread() {
    Overlay overlay;
    if (!overlay.Init()) {
        std::cerr << "[ERROR] Falha ao iniciar overlay." << std::endl;
        return;
    }
    while (g_Running) {
        overlay.Render();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    if (HWND console = GetConsoleWindow())
        ShowWindow(console, SW_HIDE);

    ConfigManager::getInstance().load();

    std::thread captureThread(CaptureThread);
    std::thread aimThread(AimThread);
    std::thread serverThread(ServerThread);
    std::thread overlayThread(OverlayThread);

    bool wasX1Down = false;
    bool wasX2Down = false;
    while (g_Running) {
        const Config cfg = ConfigManager::getInstance().getCurrent();
        const bool x1Down = (GetAsyncKeyState(VK_XBUTTON1) & 0x8000) != 0;
        const bool x2Down = (GetAsyncKeyState(VK_XBUTTON2) & 0x8000) != 0;

        if (cfg.captureBind) {
            if (x1Down && !wasX1Down) {
                ConfigManager::getInstance().setActivationKey(VK_XBUTTON1);
                ConfigManager::getInstance().setCaptureBind(false);
            } else if (x2Down && !wasX2Down) {
                ConfigManager::getInstance().setActivationKey(VK_XBUTTON2);
                ConfigManager::getInstance().setCaptureBind(false);
            }
        }

        wasX1Down = x1Down;
        wasX2Down = x2Down;
        if (GetAsyncKeyState(VK_END) & 0x8000) {
            g_Running = false;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    if (captureThread.joinable()) captureThread.join();
    if (aimThread.joinable()) aimThread.join();
    if (serverThread.joinable()) serverThread.detach();
    if (overlayThread.joinable()) overlayThread.join();
    return 0;
}
