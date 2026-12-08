#include <iostream>
#include <fstream>

struct Config {
    float fov = 90.0f;
    int targetColorId = 0;
    // Outras variáveis de configuração podem ser adicionadas aqui
};

Config g_Config;

void load() {
    std::ifstream file("config.bin", std::ios::binary);
    if (file.is_open()) {
        file.read(reinterpret_cast<char*>(&g_Config), sizeof(Config));
        file.close();
    }
}

void save() {
    std::ofstream file("config.bin", std::ios::binary);
    if (file.is_open()) {
        file.write(reinterpret_cast<const char*>(&g_Config), sizeof(Config));
        file.close();
    }
}
