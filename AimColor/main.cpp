#include <windows.h>
#include <thread>
#include <vector>
#include <iostream>
#include <atomic>

#include "config.hpp"
#include "capture.hpp"
#include "detector.hpp"
#include "aim.hpp"
#include "server.hpp"
#include "overlay.hpp"

// Threads globais para controle de ciclo de vida
std::thread captureThread;
std::thread aimThread;
std::thread serverThread;
std::thread overlayThread;

// Usando std::atomic para evitar erros de linkagem LNK2019 e garantir thread-safety
std::atomic<bool> g_Running{true};

// Função de emergência para fechar o programa (Tecla END)
void EmergencyExit() {
    while (g_Running) {
        if (GetAsyncKeyState(VK_END) & 0x8000) {
            g_Running = false;
            PostQuitMessage(0);
            exit(0);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd) {
    // 1. Inicializa Configurações (Lê o presets.json)
    ConfigManager::getInstance().load();

    // 2. Inicia as Threads de Processamento
    
    // Thread de Captura: Chama o método update da instância do CaptureManager
    captureThread = std::thread([]() {
        while (g_Running) {
            CaptureManager::getInstance().update(); 
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });

    // Thread de Mira: Chama o método process da instância do AimManager
    aimThread = std::thread([]() {
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
        while (g_Running) {
            AimManager::getInstance().process(); 
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });

    // Thread do Servidor: Chama o método start da instância do ServerManager
    serverThread = std::thread([]() {
            ServerManager::getInstance().start();
    });

    // Thread do Overlay: Chama o método start da instância do OverlayManager
    overlayThread = std::thread([]() {
            OverlayManager::getInstance().start();
    });

    // Thread de monitoramento de saída (Tecla END)
    std::thread exitThread(EmergencyExit);

    // O programa fica retido aqui enquanto o Overlay estiver rodando
    if (overlayThread.joinable()) overlayThread.join();
    
    g_Running = false;
    
    // Finaliza e limpa as outras threads
    if (captureThread.joinable()) captureThread.join();
    if (aimThread.joinable()) aimThread.join();
    if (serverThread.joinable()) serverThread.join();
    if (exitThread.joinable()) exitThread.join();

    return 0;
}
