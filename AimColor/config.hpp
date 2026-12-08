#pragma once
#include <mutex>
#include <string>

struct Config {
    // --- Detecção e Mira ---
    int fov = 150;
    int tolerance = 30;
    float sensitivity = 1.0f;
    float smoothness = 5.0f;
    int targetColorId = 0; 
    int boneOffset = 20;

    // Retrocompatibilidade para evitar erros de compilação
    float speed = 1.0f;           // Algumas partes do seu código usam 'speed' em vez de 'sensitivity'
    bool bEnabled = true;         // Usado no main.cpp
    bool bPaused = false;        // Usado no aim.cpp e server.cpp
    bool paused = false;          // Usado no frontend novo
    int captureBind = 0;          // Usado no server.cpp

    // --- Overlay ---
    bool fovVisible = true;
    int fovColor = 0;
    float fovThickness = 2.0f;
    float fovOpacity = 1.0f;
    bool crosshairEnabled = true;
    int crosshairSize = 8;
    int crosshairGap = 4;
    bool centerDot = true;

    // --- Sistema ---
    int activationKey = 0x12; 
};

class ConfigManager {
private:
    Config currentConfig;
    std::mutex mtx;
    ConfigManager() {}

public:
    static ConfigManager& getInstance() {
        static ConfigManager instance;
        return instance;
    }

    Config getCurrent() {
        std::lock_guard<std::mutex> lock(mtx);
        return currentConfig;
    }

    // Funções de "Seta" para resolver os erros do server.cpp
    void setFov(float v) { setConfig("fov", v); }
    void setBoneOffset(float v) { setConfig("boneOffset", v); }
    void setFovVisible(bool v) { setBool("fovVisible", v); }
    void setFovColor(int v) { setInt("fovColor", v); }
    void setFovThickness(float v) { setConfig("fovThickness", v); }
    void setFovOpacity(float v) { setConfig("fovOpacity", v); }
    void setCrosshairEnabled(bool v) { setBool("crosshairEnabled", v); }
    void setCrosshairSize(float v) { setConfig("crosshairSize", v); }
    void setCrosshairGap(float v) { setConfig("crosshairGap", v); }
    void setCenterDot(bool v) { setBool("centerDot", v); }
    void setActivationKey(int v) { setInt("activationKey", v); }
    void setCaptureBind(int v) { setInt("captureBind", v); }
    void setSmoothness(float v) { setConfig("smoothness", v); }
    void setSpeed(float v) { setConfig("sensitivity", v); }
    void setPaused(bool v) { setBool("paused", v); }

    // Retrocompatibilidade para o config.cpp e main.cpp
    void load();
    void save();

    void setConfig(const std::string& key, float value) {
        std::lock_guard<std::mutex> lock(mtx);
        if (key == "fov") currentConfig.fov = (int)value;
        else if (key == "tolerance") currentConfig.tolerance = (int)value;
        else if (key == "sensitivity") currentConfig.sensitivity = value;
        else if (key == "smoothness") currentConfig.smoothness = value;
        else if (key == "targetColorId") currentConfig.targetColorId = (int)value;
        else if (key == "boneOffset") currentConfig.boneOffset = (int)value;
        else if (key == "fovThickness") currentConfig.fovThickness = value;
        else if (key == "fovOpacity") currentConfig.fovOpacity = value;
        else if (key == "crosshairSize") currentConfig.crosshairSize = (int)value;
        else if (key == "crosshairGap") currentConfig.crosshairGap = (int)value;
    }

    void setBool(const std::string& key, bool value) {
        std::lock_guard<std::mutex> lock(mtx);
        if (key == "fovVisible") currentConfig.fovVisible = value;
        else if (key == "crosshairEnabled") currentConfig.crosshairEnabled = value;
        else if (key == "centerDot") currentConfig.centerDot = value;
        else if (key == "paused") {
            currentConfig.paused = value;
            currentConfig.bPaused = value; // Sincroniza os dois nomes
        }
    }

    void setInt(const std::string& key, int value) {
        std::lock_guard<std::mutex> lock(mtx);
        if (key == "activationKey") currentConfig.activationKey = value;
        else if (key == "fovColor") currentConfig.fovColor = value;
        else if (key == "captureBind") currentConfig.captureBind = value;
    }
};
