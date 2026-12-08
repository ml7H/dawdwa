#include "config.hpp"
#include <fstream>
#include <iostream>
#include <string>

namespace {
std::string valueOf(const std::string& json, const char* key) {
    const std::string needle = std::string("\"") + key + "\"";
    const size_t p = json.find(needle);
    if (p == std::string::npos) return {};
    const size_t c = json.find(':', p + needle.size());
    if (c == std::string::npos) return {};
    const size_t start = c + 1;
    const size_t end = json.find_first_of(",}", start);
    return json.substr(start, end == std::string::npos ? std::string::npos : end - start);
}
}

void ConfigManager::load() {
    std::lock_guard<std::mutex> lock(configMutex);
    std::ifstream file("presets.json");
    if (!file) return;
    const std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    try {
        const auto integer = [&](const char* k, int& v) { const auto s = valueOf(json, k); if (!s.empty()) v = std::stoi(s); };
        const auto decimal = [&](const char* k, float& v) { const auto s = valueOf(json, k); if (!s.empty()) v = std::stof(s); };
        const auto boolean = [&](const char* k, bool& v) { const auto s = valueOf(json, k); if (!s.empty()) v = s.find("true") != std::string::npos; };
        integer("fov", currentConfig.fov); integer("boneOffset", currentConfig.boneOffset); integer("fovColor", currentConfig.fovColor); integer("activationKey", currentConfig.activationKey);
        decimal("fovThickness", currentConfig.fovThickness); decimal("fovOpacity", currentConfig.fovOpacity);
        decimal("crosshairSize", currentConfig.crosshairSize); decimal("crosshairGap", currentConfig.crosshairGap);
        decimal("smoothness", currentConfig.smoothness); decimal("speed", currentConfig.speed);
        boolean("fovVisible", currentConfig.fovVisible); boolean("crosshairEnabled", currentConfig.crosshairEnabled);
        boolean("centerDot", currentConfig.centerDot); boolean("paused", currentConfig.bPaused);
    } catch (const std::exception& e) {
        std::cerr << "[CONFIG] Erro ao ler presets.json: " << e.what() << std::endl;
    }
}

void ConfigManager::save() {
    const Config c = getCurrent();
    std::ofstream file("presets.json");
    if (!file) return;
    file << "{\n"
         << "  \"fov\": " << c.fov << ",\n"
         << "  \"boneOffset\": " << c.boneOffset << ",\n"
         << "  \"fovVisible\": " << (c.fovVisible ? "true" : "false") << ",\n"
         << "  \"fovColor\": " << c.fovColor << ",\n"
         << "  \"fovThickness\": " << c.fovThickness << ",\n"
         << "  \"fovOpacity\": " << c.fovOpacity << ",\n"
         << "  \"crosshairEnabled\": " << (c.crosshairEnabled ? "true" : "false") << ",\n"
         << "  \"crosshairSize\": " << c.crosshairSize << ",\n"
         << "  \"crosshairGap\": " << c.crosshairGap << ",\n"
         << "  \"centerDot\": " << (c.centerDot ? "true" : "false") << ",\n"
         << "  \"activationKey\": " << c.activationKey << ",\n"
         << "  \"captureBind\": false,\n"
         << "  \"smoothness\": " << c.smoothness << ",\n"
         << "  \"speed\": " << c.speed << ",\n"
         << "  \"paused\": " << (c.bPaused ? "true" : "false") << "\n"
         << "}\n";
}
