#ifndef CONFIG_HPP
#define CONFIG_HPP

#include <mutex>
#include <string>

struct Config {
    float fov = 100.0f;
    int boneOffset = 0;
    bool fovVisible = true;
    int fovColor = 0x00FFFF;
    float fovThickness = 2.0f;
    float fovOpacity = 0.5f;
    bool crosshairEnabled = true;
    float crosshairSize = 10.0f;
    float crosshairGap = 2.0f;
    bool centerDot = true;
    int activationKey = 0x12; // VK_C
    bool captureBind = false;
    float smoothness = 5.0f;
    float speed = 1.0f;
    bool bPaused = false;
    bool bEnabled = true;
};

class ConfigManager {
public:
    static ConfigManager& getInstance() {
        static ConfigManager instance;
        return instance;
    }

    void load();
    void save();
    Config getCurrent();
    void setActivationKey(int key);
    void setCaptureBind(bool enable);

private:
    ConfigManager() = default;
    Config currentConfig;
    std::mutex configMutex; // ESSA LINHA RESOLVE O ERRO C2065
};

#endif
