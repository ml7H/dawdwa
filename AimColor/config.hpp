#pragma once
#include <mutex>

struct Config {
    int fov = 150;
    int boneOffset = 20;
    bool fovVisible = true;
    int fovColor = 0;
    float fovThickness = 2.0f;
    float fovOpacity = 1.0f;
    bool crosshairEnabled = true;
    float crosshairSize = 8.0f;
    float crosshairGap = 4.0f;
    bool centerDot = true;
    int activationKey = 0x12;
    bool captureBind = false;
    float smoothness = 1.0f;
    float speed = 1.0f;
    bool bEnabled = true;
    bool bPaused = false;
};

class ConfigManager {
    Config currentConfig;
    mutable std::mutex configMutex;
    ConfigManager() = default;
public:
    static ConfigManager& getInstance() { static ConfigManager instance; return instance; }
    void load();
    void save();
    Config& getCurrent() const {
        thread_local Config snapshot;
        std::lock_guard<std::mutex> lock(configMutex);
        snapshot = currentConfig;
        return snapshot;
    }
    void setFov(int v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.fov = v < 10 ? 10 : (v > 500 ? 500 : v); }
    void setBoneOffset(int v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.boneOffset = v; }
    void setFovVisible(bool v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.fovVisible = v; }
    void setFovColor(int v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.fovColor = v < 0 ? 0 : (v > 3 ? 3 : v); }
    void setFovThickness(float v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.fovThickness = v; }
    void setFovOpacity(float v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.fovOpacity = v; }
    void setCrosshairEnabled(bool v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.crosshairEnabled = v; }
    void setCrosshairSize(float v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.crosshairSize = v; }
    void setCrosshairGap(float v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.crosshairGap = v; }
    void setCenterDot(bool v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.centerDot = v; }
    void setActivationKey(int v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.activationKey = v; }
    void setCaptureBind(bool v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.captureBind = v; }
    void setSmoothness(float v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.smoothness = v; }
    void setSpeed(float v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.speed = v; }
    void setPaused(bool v) { std::lock_guard<std::mutex> l(configMutex); currentConfig.bPaused = v; }
};
