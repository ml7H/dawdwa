#include "config.hpp"

#include <algorithm>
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
        setFloat("smoothness", currentConfig.smoothness);
        setInt("targetColorId", currentConfig.targetColorId);
        setInt("boneOffset", currentConfig.boneOffset);

        const std::string sensValue  = ReadValue(json, "sensitivity");
        const std::string speedValue = ReadValue(json, "speed");
        if (!sensValue.empty())       currentConfig.sensitivity = std::stof(sensValue);
        else if (!speedValue.empty()) currentConfig.sensitivity = std::stof(speedValue);
        currentConfig.speed = currentConfig.sensitivity;

        setBool("bEnabled", currentConfig.bEnabled);
        setBool("bPaused", currentConfig.bPaused);
        setBool("paused", currentConfig.paused);
        setBool("toggleMode", currentConfig.toggleMode);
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
        setInt("inputBackend", currentConfig.inputBackend);
        setFloat("countsPerFov", currentConfig.countsPerFov);
        setBool("openBrowser", currentConfig.openBrowser);
    } catch (const std::exception& error) {
        std::cerr << "[Config] Erro ao ler presets.json: " << error.what() << std::endl;
    }

    currentConfig.fov           = std::clamp(currentConfig.fov, 32, 1000);
    currentConfig.targetColorId = std::clamp(currentConfig.targetColorId, 0, 3);
    currentConfig.tolerance     = std::clamp(currentConfig.tolerance, 1, 100);
    currentConfig.boneOffset    = std::clamp(currentConfig.boneOffset, 0, 100);
    if (currentConfig.smoothness <= 0.5f) currentConfig.smoothness = 1.0f;
    currentConfig.inputBackend = std::clamp(currentConfig.inputBackend, 0, 1);
    currentConfig.countsPerFov  = std::clamp(currentConfig.countsPerFov, 10.0f, 5000.0f);
    if (currentConfig.sensitivity <= 0.01f) {
        currentConfig.sensitivity = 1.0f;
        currentConfig.speed = 1.0f;
    }
}

void ConfigManager::save() {
    Config cfg;
    {
        std::lock_guard<std::mutex> lock(mtx);
        cfg = currentConfig;
    }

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
         << "  \"speed\": " << cfg.sensitivity << ",\n"
         << "  \"bEnabled\": " << (cfg.bEnabled ? "true" : "false") << ",\n"
         << "  \"bPaused\": " << (cfg.bPaused ? "true" : "false") << ",\n"
         << "  \"paused\": " << (cfg.paused ? "true" : "false") << ",\n"
         << "  \"toggleMode\": " << (cfg.toggleMode ? "true" : "false") << ",\n"
         << "  \"fovVisible\": " << (cfg.fovVisible ? "true" : "false") << ",\n"
         << "  \"fovColor\": " << cfg.fovColor << ",\n"
         << "  \"fovThickness\": " << cfg.fovThickness << ",\n"
         << "  \"fovOpacity\": " << cfg.fovOpacity << ",\n"
         << "  \"crosshairEnabled\": " << (cfg.crosshairEnabled ? "true" : "false") << ",\n"
         << "  \"crosshairSize\": " << cfg.crosshairSize << ",\n"
         << "  \"crosshairGap\": " << cfg.crosshairGap << ",\n"
         << "  \"centerDot\": " << (cfg.centerDot ? "true" : "false") << ",\n"
         << "  \"activationKey\": " << cfg.activationKey << ",\n"
         << "  \"captureBind\": " << cfg.captureBind << ",\n"
         << "  \"inputBackend\": " << cfg.inputBackend << ",\n"
         << "  \"countsPerFov\": " << cfg.countsPerFov << ",\n"
         << "  \"openBrowser\": " << (cfg.openBrowser ? "true" : "false") << "\n"
         << "}\n";
}