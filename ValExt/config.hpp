#pragma once
#include <algorithm>
#include <mutex>
#include <string>

struct Config {
    // esp
    bool  espEnabled = true;
    bool  espBox = true;
    bool  espHealth = true;
    bool  espNames = true;
    bool  espDistance = true;
    bool  espAllies = false;
    bool  espTeamCheck = true;
    float espThickness = 1.6f;
    float espMaxDist = 300.0f;

    // aim
    bool  aimEnabled = true;
    bool  aimTeamCheck = true;
    bool  aimVisibleOnly = false;
    int   aimFov = 120;
    int   aimBone = 0;          // 0 cabeca, 1 pescoco, 2 peito
    int   activationKey = 0x12; // ALT
    bool  toggleMode = true;
    int   captureBind = 0;

    // movimento
    float sensitivity = 1.0f;
    float countsPerFov = 300.0f;
    float smoothness = 3.0f;
    float jitter = 0.30f;
    float reactionMs = 45.0f;
    float overshoot = 0.88f;
    float flickTime = 0.14f;

    int   inputBackend = 1;
    int   myTeam = 0;
    bool  bPaused = false;
    bool  overlayVisible = true;
};

class ConfigManager {
private:
    Config c;
    std::mutex m;
    ConfigManager() {}

public:
    static ConfigManager& getInstance() { static ConfigManager i; return i; }

    Config getCurrent() { std::lock_guard<std::mutex> l(m); return c; }

    void load();
    void save();

    void setF(const std::string& k, float v) {
        std::lock_guard<std::mutex> l(m);
        if      (k == "espThickness") c.espThickness = std::clamp(v, 0.5f, 6.0f);
        else if (k == "espMaxDist")   c.espMaxDist = std::clamp(v, 10.0f, 2000.0f);
        else if (k == "sensitivity")  c.sensitivity = std::clamp(v, 0.05f, 20.0f);
        else if (k == "countsPerFov") c.countsPerFov = std::clamp(v, 10.0f, 5000.0f);
        else if (k == "smoothness")   c.smoothness = std::clamp(v, 0.6f, 12.0f);
        else if (k == "jitter")       c.jitter = std::clamp(v, 0.0f, 3.0f);
        else if (k == "reactionMs")   c.reactionMs = std::clamp(v, 0.0f, 300.0f);
        else if (k == "overshoot")    c.overshoot = std::clamp(v, 0.55f, 1.0f);
        else if (k == "flickTime")    c.flickTime = std::clamp(v, 0.03f, 0.60f);
    }

    void setB(const std::string& k, bool v) {
        std::lock_guard<std::mutex> l(m);
        if      (k == "espEnabled")   c.espEnabled = v;
        else if (k == "espBox")       c.espBox = v;
        else if (k == "espHealth")    c.espHealth = v;
        else if (k == "espNames")     c.espNames = v;
        else if (k == "espDistance")  c.espDistance = v;
        else if (k == "espAllies")    c.espAllies = v;
        else if (k == "espTeamCheck") c.espTeamCheck = v;
        else if (k == "aimEnabled")   c.aimEnabled = v;
        else if (k == "aimTeamCheck") c.aimTeamCheck = v;
        else if (k == "aimVisibleOnly") c.aimVisibleOnly = v;
        else if (k == "toggleMode")   c.toggleMode = v;
        else if (k == "bPaused")      c.bPaused = v;
        else if (k == "overlayVisible") c.overlayVisible = v;
    }

    void setI(const std::string& k, int v) {
        std::lock_guard<std::mutex> l(m);
        if      (k == "aimFov")       c.aimFov = std::clamp(v, 10, 800);
        else if (k == "aimBone")      c.aimBone = std::clamp(v, 0, 2);
        else if (k == "activationKey") c.activationKey = v;
        else if (k == "captureBind")  c.captureBind = v;
        else if (k == "inputBackend") c.inputBackend = std::clamp(v, 0, 2);
        else if (k == "myTeam")       c.myTeam = std::clamp(v, 0, 1);
    }
};