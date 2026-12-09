#pragma once
#include <algorithm>
#include <mutex>
#include <string>

struct Config {
    int   fov = 300;
    int   tolerance = 35;
    float sensitivity = 1.0f;
    float smoothness = 3.0f;
    int   targetColorId = 0;
    int   boneOffset = 55;

    float speed = 1.0f;
    bool  bEnabled = true;
    bool  bPaused = false;
    bool  paused = false;
    int   captureBind = 0;
    bool  toggleMode = true;
    bool  openBrowser = true;

    bool  fovVisible = true;
    int   fovColor = 0;
    float fovThickness = 2.0f;
    float fovOpacity = 1.0f;
    bool  crosshairEnabled = true;
    int   crosshairSize = 8;
    int   crosshairGap = 4;
    bool  centerDot = true;

    int   activationKey = 0x12;

    int   inputBackend = 0;
    float countsPerFov = 300.0f;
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

    void load();
    void save();

    void setFov(float v)             { setConfig("fov", v); }
    void setBoneOffset(float v)      { setConfig("boneOffset", v); }
    void setFovVisible(bool v)       { setBool("fovVisible", v); }
    void setFovColor(int v)          { setInt("fovColor", v); }
    void setFovThickness(float v)    { setConfig("fovThickness", v); }
    void setFovOpacity(float v)      { setConfig("fovOpacity", v); }
    void setCrosshairEnabled(bool v) { setBool("crosshairEnabled", v); }
    void setCrosshairSize(float v)   { setConfig("crosshairSize", v); }
    void setCrosshairGap(float v)    { setConfig("crosshairGap", v); }
    void setCenterDot(bool v)        { setBool("centerDot", v); }
    void setActivationKey(int v)     { setInt("activationKey", v); }
    void setCaptureBind(int v)       { setInt("captureBind", v); }
    void setTolerance(int v)         { setInt("tolerance", v); }
    void setToggleMode(bool v)       { setBool("toggleMode", v); }
    void setSmoothness(float v)      { setConfig("smoothness", v); }
    void setTargetColorId(int v)     { setInt("targetColorId", v); }
    void setOpenBrowser(bool v)      { setBool("openBrowser", v); }
    void setPaused(bool v)           { setBool("paused", v); }
    void setInputBackend(int v)      { setInt("inputBackend", v); }
    void setCountsPerFov(float v)    { setConfig("countsPerFov", v); }

    void setSpeed(float v) {
        std::lock_guard<std::mutex> lock(mtx);
        currentConfig.speed = v;
        currentConfig.sensitivity = v;
    }

    void setConfig(const std::string& key, float value) {
        std::lock_guard<std::mutex> lock(mtx);
        if (key == "fov")                currentConfig.fov = std::clamp((int)value, 32, 1000);
        else if (key == "sensitivity")   { currentConfig.sensitivity = value; currentConfig.speed = value; }
        else if (key == "smoothness")    currentConfig.smoothness = (value > 0.5f) ? value : 1.0f;
        else if (key == "targetColorId") currentConfig.targetColorId = std::clamp((int)value, 0, 3);
        else if (key == "boneOffset")    currentConfig.boneOffset = std::clamp((int)value, 0, 100);
        else if (key == "fovThickness")  currentConfig.fovThickness = value;
        else if (key == "fovOpacity")    currentConfig.fovOpacity = value;
        else if (key == "crosshairSize") currentConfig.crosshairSize = (int)value;
        else if (key == "crosshairGap")  currentConfig.crosshairGap = (int)value;
        else if (key == "countsPerFov")  currentConfig.countsPerFov = std::clamp(value, 10.0f, 5000.0f);
    }

    void setBool(const std::string& key, bool value) {
        std::lock_guard<std::mutex> lock(mtx);
        if (key == "fovVisible")            currentConfig.fovVisible = value;
        else if (key == "crosshairEnabled") currentConfig.crosshairEnabled = value;
        else if (key == "centerDot")        currentConfig.centerDot = value;
        else if (key == "openBrowser")      currentConfig.openBrowser = value;
        else if (key == "toggleMode")       currentConfig.toggleMode = value;
        else if (key == "paused") {
            currentConfig.paused = value;
            currentConfig.bPaused = value;
        }
    }

    void setInt(const std::string& key, int value) {
        std::lock_guard<std::mutex> lock(mtx);
        if (key == "activationKey")      currentConfig.activationKey = value;
        else if (key == "fovColor")      currentConfig.fovColor = value;
        else if (key == "captureBind")   currentConfig.captureBind = value;
        else if (key == "tolerance")     currentConfig.tolerance = std::clamp(value, 1, 100);
        else if (key == "targetColorId") currentConfig.targetColorId = std::clamp(value, 0, 3);
        else if (key == "inputBackend")  currentConfig.inputBackend = std::clamp(value, 0, 1);
    }
};