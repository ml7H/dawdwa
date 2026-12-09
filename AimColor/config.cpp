#include "config.hpp"

#include <fstream>
#include <iostream>
#include <string>

namespace {
std::string ReadValue(const std::string& json, const char* key) {
    const std::string needle = std::string("\"") + key + "\"";
    const size_t keyPos = json.find(needle);
    if (keyPos == std::string::npos) return {};
    const size_t colon = json.find(':', keyPos + needle.size());
    if (colon == std::string::npos) return {};
    const size_t begin = colon + 1;
    const size_t end = json.find_first_of(",}", begin);
    return json.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
}
}

void ConfigManager::load() {
    std::lock_guard<std::mutex> lock(mtx);
    std::ifstream file("presets.json");
    if (!file) {
        std::cout << "[Config] presets.json nao encontrado; usando padroes." << std::endl;
        return;
    }

    const std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    try {
        const auto setInt = [&](const char* key, int& target) {
            const std::string value = ReadValue(json, key);
            if (!value.empty()) target = std::stoi(value);
        };
        const auto setFloat = [&](const char* key, float& target) {
            const std::string value = ReadValue(json, key);
            if (!value.empty()) target = std::stof(value);
        };
        const auto setBool = [&](const char* key, bool& target) {
            const std::string value = ReadValue(json, key);
            if (!value.empty()) target = value.find("true") != std::string::npos;
        };

        setInt("fov", currentConfig.fov);
        setInt("tolerance", currentConfig.tolerance);
        setFloat("sensitivity", currentConfig.sensitivity);
        setFloat("smoothness", currentConfig.smoothness);
        setInt("targetColorId", currentConfig.targetColorId);
        setInt("boneOffset", currentConfig.boneOffset);
        setFloat("speed", currentConfig.speed);
        setBool("bEnabled", currentConfig.bEnabled);
        setBool("bPaused", currentConfig.bPaused);
        setBool("paused", currentConfig.paused);
        setBool("fovVisible", currentConfig.fovVisible);
        setInt("fovColor", currentConfig.fovColor);
        setFloat("fovThickness", currentConfig.fovThickness);
        setFloat("fovOpacity", currentConfig.fovOpacity);
        setInt("crosshairSize", currentConfig.crosshairSize);
        setInt("crosshairGap", currentConfig.crosshairGap);
        setBool("crosshairEnabled", currentConfig.crosshairEnabled);
        setBool("centerDot", currentConfig.centerDot);
        setInt("activationKey", currentConfig.activationKey);
        setInt("captureBind", currentConfig.captureBind);
    } catch (const std::exception& error) {
        std::cerr << "[Config] Erro ao ler presets.json: " << error.what() << std::endl;
    }
}

void ConfigManager::save() {
    const Config cfg = currentConfig;
    std::ofstream file("presets.json");
    if (!file) {
        std::cerr << "[Config] Erro ao salvar presets.json." << std::endl;
        return;
    }

    file << "{\n"
         << "  \"fov\": " << cfg.fov << ",\n"
         << "  \"tolerance\": " << cfg.tolerance << ",\n"
         << "  \"sensitivity\": " << cfg.sensitivity << ",\n"
         << "  \"smoothness\": " << cfg.smoothness << ",\n"
         << "  \"targetColorId\": " << cfg.targetColorId << ",\n"
         << "  \"boneOffset\": " << cfg.boneOffset << ",\n"
         << "  \"speed\": " << cfg.speed << ",\n"
         << "  \"bEnabled\": " << (cfg.bEnabled ? "true" : "false") << ",\n"
         << "  \"bPaused\": " << (cfg.bPaused ? "true" : "false") << ",\n"
         << "  \"paused\": " << (cfg.paused ? "true" : "false") << ",\n"
         << "  \"fovVisible\": " << (cfg.fovVisible ? "true" : "false") << ",\n"
         << "  \"fovColor\": " << cfg.fovColor << ",\n"
         << "  \"fovThickness\": " << cfg.fovThickness << ",\n"
         << "  \"fovOpacity\": " << cfg.fovOpacity << ",\n"
         << "  \"crosshairEnabled\": " << (cfg.crosshairEnabled ? "true" : "false") << ",\n"
         << "  \"crosshairSize\": " << cfg.crosshairSize << ",\n"
         << "  \"crosshairGap\": " << cfg.crosshairGap << ",\n"
         << "  \"centerDot\": " << (cfg.centerDot ? "true" : "false") << ",\n"
         << "  \"activationKey\": " << cfg.activationKey << ",\n"
         << "  \"captureBind\": " << cfg.captureBind << "\n"
         << "}\n";
}
