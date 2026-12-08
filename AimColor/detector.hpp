#pragma once

struct Point {
    int x, y;
};

class ColorDetector {
public:
    // Função estática para encontrar o alvo no buffer de imagem
    static Point FindTarget(unsigned char* buffer, int width, int height);
};
