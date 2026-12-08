#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <thread>
#include <atomic>
#include <iostream>
#include <vector>
#include <mutex>

// Inclusão dos módulos do projeto (APENAS .hpp)
#include "config.hpp"
#include "capture.hpp"   // Crie este arquivo
#include "detector.hpp"   // Crie este arquivo
#include "aim.hpp"        // Crie este arquivo
#include "server.hpp"      // Crie este arquivo
#include "overlay.hpp"    // Crie este arquivo


// Controle de ciclo de vida global
std::atomic<bool> g_Running{ true };

// Buffer de frame compartilhado
unsigned char g_FrameBuffer[1024 * 1024 * 4]; 
std::mutex g_FrameMutex;

// --- THREAD DE CAPTURA ---
void CaptureThread() {
    ScreenCapture capture;
    if (!capture.Init()) {
        std::cerr << "[FATAL] Falha ao iniciar DXGI Capture." << std::endl;
        g_Running = false;
        return;
    }

    while (g_Running) {
        // CORRIGIDO: getCurrent() com C maiúsculo
        auto cfg = ConfigManager::getInstance().getCurrent();
        
        {
            std::lock_guard<std::mutex> lock(g_FrameMutex);
            capture.CaptureFrame(g_FrameBuffer, cfg.fov, cfg.fov);
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

// --- THREAD DE MIRA E DETECÇÃO ---
void AimThread() {
    ColorDetector detector;
    AimBot aim;

    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    while (g_Running) {
        // CORRIGIDO: getCurrent() em vez de .current
        auto cfg = ConfigManager::getInstance().getCurrent();

        if (cfg.bEnabled && !cfg.bPaused && (GetAsyncKeyState(cfg.activationKey) & 0x8000)) {
            Point target = { -1, -1 };

            {
                std::lock_guard<std::mutex> lock(g_FrameMutex);
                target = detector.FindTarget(g_FrameBuffer, cfg.fov, cfg.fov);
            }

            if (target.x != -1) {
                aim.MoveMouse(target.x, target.y, cfg.fov);
            }
        }
    }
}

// --- THREAD DO SERVIDOR WEB ---
void ServerThread() {
    WebServer server;
    server.Start();
}

// --- THREAD DO OVERLAY ---
void OverlayThread() {
    Overlay overlay;
    if (!overlay.Init()) {
        std::cerr << "[ERROR] Falha ao iniciar Overlay." << std::endl;
        return;
    }

    while (g_Running) {
        overlay.Render();
        std::this_thread::sleep_for(std::chrono::milliseconds(10)); 
    }
}

// Ponto de entrada do Windows
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    HWND console = GetConsoleWindow();
    if (console) ShowWindow(console, SW_HIDE);

    ConfigManager::getInstance().load();

    std::thread tCapture(CaptureThread);
    std::thread tAim(AimThread);
    std::thread tServer(ServerThread);
    std::thread tOverlay(OverlayThread);

    while (g_Running) {
        auto bindCfg = ConfigManager::getInstance().getCurrent();
        static bool wasX1Down = false;
        static bool wasX2Down = false;
        const bool x1Down = (GetAsyncKeyState(VK_XBUTTON1) & 0x8000) != 0;
        const bool x2Down = (GetAsyncKeyState(VK_XBUTTON2) & 0x8000) != 0;
        if (bindCfg.captureBind) {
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
        if (GetAsyncKeyState(VK_END)) { 
            g_Running = false;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    if (tCapture.joinable()) tCapture.join();
    if (tAim.joinable()) tAim.join();
    if (tServer.joinable()) tServer.join();
    if (tOverlay.joinable()) tOverlay.join();

    return 0;
}
