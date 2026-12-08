#include "aim.hpp"
#include "config.hpp"
#include <windows.h>
#include <cmath>

void AimBot::MoveMouse(int targetX, int targetY, int fov) {
    // CORREÇÃO C2440: Removido o '&'. Agora pegamos a cópia do objeto Config.
    auto cfg = ConfigManager::getInstance().getCurrent();

    if (cfg.bPaused) return;

    int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    int screenHeight = GetSystemMetrics(SM_CYSCREEN);
    int centerX = screenWidth / 2;
    int centerY = screenHeight / 2;

    // CORREÇÃO C2039: Como boneOffset não existe na struct Config, 
    // definimos um valor padrão de 0 para não travar o build.
    int offset = 0; 
    int finalY = targetY - offset;

    float diffX = (float)(targetX - centerX);
    float diffY = (float)(finalY - centerY);

    float distance = std::sqrt(diffX * diffX + diffY * diffY);
    if (distance > (float)cfg.fov) return;

    float moveX = (diffX / cfg.smoothness) * cfg.speed;
    float moveY = (diffY / cfg.smoothness) * cfg.speed;

    INPUT input = { 0 };
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = MOUSEEVENTF_MOVE;
    input.mi.dx = (long)moveX;
    input.mi.dy = (long)moveY;

    SendInput(1, &input, sizeof(INPUT));
}
