#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <thread>
#include <vector>
#include <iostream>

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

bool g_Running = true;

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
    
    // Thread de Captura: Captura a tela via DXGI
    captureThread = std::thread([]() {
        while (g_Running) {
            Capture::update();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });

    // Thread de Mira: Processa a cor e move o mouse (Prioridade Crítica)
    aimThread = std::thread([]() {
        // Define prioridade máxima para evitar lag na movimentação do mouse
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
        while (g_Running) {
            Aim::process();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });

    // Thread do Servidor: Interface Web (HTTP)
    serverThread = std::thread([]() {
        Server::start();
    });

    // Thread do Overlay: Desenha o FOV e Crosshair (D3D11)
    overlayThread = std::thread([]() {
        Overlay::init();
        Overlay::run();
    });

    // Thread de monitoramento de saída (Tecla END)
    std::thread exitThread(EmergencyExit);

    // O programa fica retido aqui enquanto o Overlay (janela) estiver rodando
    if (overlayThread.joinable()) overlayThread.join();
    
    g_Running = false;
    
    // Finaliza e limpa as outras threads
    if (captureThread.joinable()) captureThread.join();
    if (aimThread.joinable()) aimThread.join();
    if (serverThread.joinable()) serverThread.join();
    if (exitThread.joinable()) exitThread.join();

    return 0;
}
