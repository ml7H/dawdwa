# fix.ps1
[CmdletBinding()]
param(
    [string]$Root = 'C:\Users\marlo\Downloads\AimColor',
    [switch]$NoBuild
)

$ErrorActionPreference = 'Stop'
$utf8 = New-Object System.Text.UTF8Encoding($false)
$script:Failures = 0
$script:Done = 0

function Write-File {
    param([string]$Rel, [string]$Content)
    $p = Join-Path $Root $Rel
    $dir = Split-Path $p -Parent
    if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
    [IO.File]::WriteAllText($p, $Content, $utf8)
    Write-Host "  [ok] $Rel" -ForegroundColor Green
    $script:Done++
}

function Patch-File {
    param([string]$Rel, [string]$Pattern, [string]$Replacement, [string]$Label)
    $p = Join-Path $Root $Rel
    if (-not (Test-Path $p)) { Write-Host "  [FALHOU] $Rel nao existe ($Label)" -ForegroundColor Red; $script:Failures++; return }
    $text = [IO.File]::ReadAllText($p)
    $rx = [regex]$Pattern
    if (-not $rx.IsMatch($text)) { Write-Host "  [FALHOU] padrao nao encontrado: $Label" -ForegroundColor Red; $script:Failures++; return }
    [IO.File]::WriteAllText($p, $rx.Replace($text, $Replacement, 1), $utf8)
    Write-Host "  [ok] $Label" -ForegroundColor Green
    $script:Done++
}

Write-Host ""
Write-Host "=== Seven Color / AimColor - fix completo ===" -ForegroundColor Cyan

if (-not (Test-Path $Root)) { throw "Pasta nao encontrada: $Root" }
foreach ($f in @('main.cpp','aim.cpp','detector.cpp','config.cpp','server.cpp','build.ps1','web\index.html')) {
    if (-not (Test-Path (Join-Path $Root $f))) { throw "Arquivo esperado ausente: $f" }
}

$stamp  = Get-Date -Format 'yyyyMMdd_HHmmss'
$backup = Join-Path $Root "_backup_$stamp"
New-Item -ItemType Directory -Path $backup -Force | Out-Null
foreach ($f in @('main.cpp','aim.cpp','aim.hpp','detector.cpp','detector.hpp','config.cpp','config.hpp','server.cpp','build.ps1','presets.json','web\index.html')) {
    $src = Join-Path $Root $f
    if (Test-Path $src) {
        $dst = Join-Path $backup $f
        $dd  = Split-Path $dst -Parent
        if (-not (Test-Path $dd)) { New-Item -ItemType Directory -Path $dd -Force | Out-Null }
        Copy-Item $src $dst -Force
    }
}
Write-Host "  backup em: $backup" -ForegroundColor DarkGray
Write-Host ""

# ---------------------------------------------------------------- aim.hpp
Write-File 'aim.hpp' @'
#pragma once
#include <windows.h>

class AimBot {
public:
    bool MoveMouse(int targetX, int targetY, int fov, int blobHeight);
    void Reset();

private:
    float accX = 0.0f;
    float accY = 0.0f;
};
'@

# ---------------------------------------------------------------- aim.cpp
Write-File 'aim.cpp' @'
#define _WIN32_WINNT 0x0A00
#include "aim.hpp"
#include "config.hpp"
#include <algorithm>
#include <cmath>

void AimBot::Reset() { accX = 0.0f; accY = 0.0f; }

bool AimBot::MoveMouse(int targetX, int targetY, int fov, int blobHeight) {
    const Config cfg = ConfigManager::getInstance().getCurrent();
    if (fov <= 0) return false;

    const float center = fov * 0.5f;

    // boneOffset em % da altura do blob: 0 = centroide, 100 = topo (cabeca)
    const float offsetPx = (blobHeight > 0)
        ? blobHeight * (std::clamp(cfg.boneOffset, 0, 100) / 100.0f)
        : 0.0f;

    const float errX = (float)targetX - center;
    const float errY = ((float)targetY - offsetPx) - center;

    const float dist   = std::sqrt(errX * errX + errY * errY);
    const float deadPx = std::max(2.0f, 2.0f * (float)fov / 150.0f);
    if (dist < deadPx) { accX = accY = 0.0f; return false; }

    // counts necessarios para varrer o FOV inteiro; independe do fov e do framerate
    const float countsPerFov = 40.0f * ((cfg.sensitivity > 0.01f) ? cfg.sensitivity : 1.0f);
    const float smooth       = (cfg.smoothness > 0.5f) ? cfg.smoothness : 1.0f;
    const float gain         = countsPerFov / (smooth * (float)fov);

    float stepX = errX * gain;
    float stepY = errY * gain;

    // nunca avanca mais que 90% do erro: mata o overshoot e o limit cycle
    const float stepLen = std::sqrt(stepX * stepX + stepY * stepY);
    const float maxLen  = dist * 0.9f;
    if (stepLen > maxLen && stepLen > 0.0f) {
        const float k = maxLen / stepLen;
        stepX *= k;
        stepY *= k;
    }

    accX += stepX;
    accY += stepY;

    const long dx = (long)std::lround(accX);
    const long dy = (long)std::lround(accY);
    accX -= (float)dx;
    accY -= (float)dy;
    if (dx == 0 && dy == 0) return false;

    INPUT in{};
    in.type        = INPUT_MOUSE;
    in.mi.dwFlags  = MOUSEEVENTF_MOVE | MOUSEEVENTF_MOVE_NOCOALESCE;
    in.mi.dx       = dx;
    in.mi.dy       = dy;
    return SendInput(1, &in, sizeof(INPUT)) == 1;
}
'@

# ---------------------------------------------------------------- input.hpp
Write-File 'input.hpp' @'
#pragma once

void InputThread();
bool InputHeld();
bool InputToggleState();
void InputToggleSet(bool v);
void InputToggleFlip();
bool InputTakeBind(int& button);
'@

# ---------------------------------------------------------------- input.cpp
Write-File 'input.cpp' @'
#include "input.hpp"
#include "config.hpp"
#include <atomic>
#include <chrono>
#include <thread>
#include <windows.h>

extern std::atomic<bool> g_Running;

static HHOOK             g_Hook   = nullptr;
static std::atomic<bool> g_Held{ false };
static std::atomic<bool> g_Toggle{ false };
static std::atomic<int>  g_Bind{ 0 };

bool InputHeld()             { return g_Held.load(); }
bool InputToggleState()      { return g_Toggle.load(); }
void InputToggleSet(bool v)  { g_Toggle = v; }
void InputToggleFlip()       { g_Toggle = !g_Toggle.load(); }

bool InputTakeBind(int& button) {
    const int b = g_Bind.exchange(0);
    if (!b) return false;
    button = b;
    return true;
}

static bool IsAimButton(int btn) {
    const int k = ConfigManager::getInstance().getCurrent().activationKey;
    return (btn == 1 && k == VK_XBUTTON1) || (btn == 2 && k == VK_XBUTTON2);
}

static LRESULT CALLBACK MouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION) {
        const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
        const int btn  = (HIWORD(ms->mouseData) == XBUTTON1) ? 1 : 2;

        if (wParam == WM_XBUTTONDOWN) {
            if (ConfigManager::getInstance().getCurrent().captureBind) g_Bind.store(btn);
            if (IsAimButton(btn)) g_Held = true;
        } else if (wParam == WM_XBUTTONUP) {
            if (IsAimButton(btn)) g_Held = false;
        }
    }
    return CallNextHookEx(g_Hook, nCode, wParam, lParam);
}

void InputThread() {
    g_Hook = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, GetModuleHandleW(nullptr), 0);
    MSG msg;
    while (g_Running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    if (g_Hook) { UnhookWindowsHookEx(g_Hook); g_Hook = nullptr; }
}
'@

# ---------------------------------------------------------------- detector.hpp
Write-File 'detector.hpp' @'
#pragma once

struct Point { int x, y; };

struct Target {
    bool found   = false;
    int  x       = -1;
    int  y       = -1;
    int  top     = 0;
    int  bottom  = 0;
    int  height  = 0;
    int  width   = 0;
    int  pixels  = 0;
};

class ColorDetector {
public:
    static Target FindTarget(unsigned char* buffer, int width, int height);
    static void Reset();
};
'@

# ---------------------------------------------------------------- detector.cpp
Write-File 'detector.cpp' @'
#define NOMINMAX
#include "detector.hpp"
#include "config.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

std::atomic<int> g_MatchCount{ 0 };

static std::mutex        g_StateMutex;
static int               g_LastX = -1;
static int               g_LastY = -1;
static unsigned long long g_LastTick = 0;

struct HSVRange { float hMin, hMax, sMin, sMax, vMin, vMax; };

void ColorDetector::Reset() {
    std::lock_guard<std::mutex> lock(g_StateMutex);
    g_LastX = -1;
    g_LastY = -1;
    g_LastTick = 0;
}

static HSVRange GetRange(int colorId, int tolerance) {
    const float t = (float)std::clamp(tolerance, 1, 100) / 100.0f;

    HSVRange r;
    switch (colorId) {
        case 1:  r = { 270.0f, 330.0f, 0.40f, 1.0f, 0.30f, 1.0f }; break;
        case 2:  r = {  45.0f,  65.0f, 0.40f, 1.0f, 0.30f, 1.0f }; break;
        case 3:  r = {  50.0f,  70.0f, 0.40f, 1.0f, 0.30f, 1.0f }; break;
        default: r = { 345.0f,  15.0f, 0.45f, 1.0f, 0.35f, 1.0f }; break;
    }

    r.hMin -= 25.0f * t;
    r.hMax += 25.0f * t;
    r.sMin  = std::max(0.05f, r.sMin - 0.35f * t);
    r.vMin  = std::max(0.05f, r.vMin - 0.35f * t);

    if (r.hMin < 0.0f)    r.hMin += 360.0f;
    if (r.hMax >= 360.0f) r.hMax -= 360.0f;
    return r;
}

static bool InRange(float h, float s, float v, const HSVRange& r) {
    if (s < r.sMin || s > r.sMax || v < r.vMin || v > r.vMax) return false;
    if (r.hMin <= r.hMax) return h >= r.hMin && h <= r.hMax;
    return h >= r.hMin || h <= r.hMax;
}

static void RGBtoHSV(unsigned char r, unsigned char g, unsigned char b, float& h, float& s, float& v) {
    const float fr = r / 255.0f;
    const float fg = g / 255.0f;
    const float fb = b / 255.0f;

    const float mx = std::max({ fr, fg, fb });
    const float mn = std::min({ fr, fg, fb });
    const float d  = mx - mn;

    v = mx;
    s = (mx <= 0.0f) ? 0.0f : (d / mx);

    if (d <= 0.0f) { h = 0.0f; return; }

    if (mx == fr)      h = 60.0f * std::fmod((fg - fb) / d, 6.0f);
    else if (mx == fg) h = 60.0f * (((fb - fr) / d) + 2.0f);
    else               h = 60.0f * (((fr - fg) / d) + 4.0f);

    if (h < 0.0f) h += 360.0f;
}

Target ColorDetector::FindTarget(unsigned char* buffer, int width, int height) {
    Target out;
    if (!buffer || width < 8 || height < 8) { g_MatchCount.store(0); return out; }

    const Config   cfg   = ConfigManager::getInstance().getCurrent();
    const HSVRange range = GetRange(cfg.targetColorId, cfg.tolerance);

    const float cx    = width * 0.5f;
    const float cy    = height * 0.5f;
    const float maxR  = cx - 4.0f;
    const float maxR2 = maxR * maxR;

    int prevX, prevY;
    unsigned long long prevTick;
    {
        std::lock_guard<std::mutex> lock(g_StateMutex);
        prevX = g_LastX; prevY = g_LastY; prevTick = g_LastTick;
    }
    const bool hasPrev = (prevX >= 0) && (GetTickCount64() - prevTick < 400);

    int   ax = -1, ay = -1;
    float best = 1e18f;
    int   matches = 0;

    // ancora: pixel valido com melhor pontuacao (centro + proximidade do ultimo alvo)
    for (int y = 0; y < height; ++y) {
        const unsigned char* row = buffer + (size_t)y * width * 4;
        for (int x = 0; x < width; ++x) {
            const float dx = x - cx;
            const float dy = y - cy;
            const float d2 = dx * dx + dy * dy;
            if (d2 > maxR2) continue;

            float h, s, v;
            RGBtoHSV(row[x * 4], row[x * 4 + 1], row[x * 4 + 2], h, s, v);
            if (!InRange(h, s, v, range)) continue;

            ++matches;

            float score = d2;
            if (hasPrev) {
                const float px  = x - prevX;
                const float py  = y - prevY;
                const float pd2 = px * px + py * py;
                if (pd2 < 22500.0f) score += 3.0f * pd2;
            }
            if (score < best) { best = score; ax = x; ay = y; }
        }
    }

    g_MatchCount.store(matches);
    if (ax < 0) return out;

    // blob local: centroide + bbox, sem invadir o anel do overlay
    const int R = 26;
    long sumX = 0, sumY = 0;
    int  n = 0;
    int  minX = ax, maxX = ax, minY = ay, maxY = ay;

    const int y0 = std::max(0, ay - R), y1 = std::min(height - 1, ay + R);
    const int x0 = std::max(0, ax - R), x1 = std::min(width - 1, ax + R);

    for (int y = y0; y <= y1; ++y) {
        const unsigned char* row = buffer + (size_t)y * width * 4;
        for (int x = x0; x <= x1; ++x) {
            const float dx = x - cx;
            const float dy = y - cy;
            if (dx * dx + dy * dy > maxR2) continue;

            float h, s, v;
            RGBtoHSV(row[x * 4], row[x * 4 + 1], row[x * 4 + 2], h, s, v);
            if (!InRange(h, s, v, range)) continue;

            sumX += x; sumY += y; ++n;
            minX = std::min(minX, x); maxX = std::max(maxX, x);
            minY = std::min(minY, y); maxY = std::max(maxY, y);
        }
    }

    if (n < 10) return out;

    const int hgt = maxY - minY + 1;
    const int wid = maxX - minX + 1;
    if (hgt < 6) return out;   // linha fina = HUD, nao silhueta

    out.found  = true;
    out.x      = (int)(sumX / n);
    out.y      = (int)(sumY / n);
    out.top    = minY;
    out.bottom = maxY;
    out.height = hgt;
    out.width  = wid;
    out.pixels = n;

    {
        std::lock_guard<std::mutex> lock(g_StateMutex);
        g_LastX = out.x;
        g_LastY = out.y;
        g_LastTick = GetTickCount64();
    }
    return out;
}
'@

# ---------------------------------------------------------------- config.hpp
Write-File 'config.hpp' @'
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
    }
};
'@

# ---------------------------------------------------------------- config.cpp
Write-File 'config.cpp' @'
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
        setBool("openBrowser", currentConfig.openBrowser);
    } catch (const std::exception& error) {
        std::cerr << "[Config] Erro ao ler presets.json: " << error.what() << std::endl;
    }

    currentConfig.fov           = std::clamp(currentConfig.fov, 32, 1000);
    currentConfig.targetColorId = std::clamp(currentConfig.targetColorId, 0, 3);
    currentConfig.tolerance     = std::clamp(currentConfig.tolerance, 1, 100);
    currentConfig.boneOffset    = std::clamp(currentConfig.boneOffset, 0, 100);
    if (currentConfig.smoothness <= 0.5f) currentConfig.smoothness = 1.0f;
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
         << "  \"openBrowser\": " << (cfg.openBrowser ? "true" : "false") << "\n"
         << "}\n";
}
'@

# ---------------------------------------------------------------- main.cpp
Write-File 'main.cpp' @'
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

#include "config.hpp"
#include "capture.hpp"
#include "detector.hpp"
#include "aim.hpp"
#include "server.hpp"
#include "overlay.hpp"
#include "input.hpp"

extern std::atomic<int> g_MatchCount;

static constexpr int kMaxFov  = 1000;
static constexpr int kBufSide = 1024;

std::atomic<bool> g_Running{ true };
unsigned char g_FrameBuffer[kBufSide * kBufSide * 4]{};
std::mutex g_FrameMutex;
std::atomic<unsigned long long> g_FrameSeq{ 0 };

static FILE* g_Log = nullptr;

static void Log(const char* fmt, ...) {
    if (!g_Log) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(g_Log, fmt, ap);
    va_end(ap);
    fputc('\n', g_Log);
    fflush(g_Log);
}

static bool DumpBmp(const char* path, const unsigned char* rgba, int w, int h) {
    const int rowBytes = ((w * 3) + 3) & ~3;
    const DWORD imgSize = (DWORD)rowBytes * (DWORD)h;

    BITMAPFILEHEADER fh{};
    BITMAPINFOHEADER ih{};
    fh.bfType = 0x4D42;
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = fh.bfOffBits + imgSize;
    ih.biSize = sizeof(ih);
    ih.biWidth = w;
    ih.biHeight = h;
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    ih.biCompression = BI_RGB;
    ih.biSizeImage = imgSize;

    FILE* f = nullptr;
    if (fopen_s(&f, path, "wb") != 0 || !f) return false;

    fwrite(&fh, sizeof(fh), 1, f);
    fwrite(&ih, sizeof(ih), 1, f);

    std::vector<unsigned char> row(rowBytes, 0);
    for (int y = h - 1; y >= 0; --y) {
        const unsigned char* src = rgba + (size_t)y * w * 4;
        for (int x = 0; x < w; ++x) {
            row[x * 3 + 0] = src[x * 4 + 2];
            row[x * 3 + 1] = src[x * 4 + 1];
            row[x * 3 + 2] = src[x * 4 + 0];
        }
        fwrite(row.data(), rowBytes, 1, f);
    }
    fclose(f);
    return true;
}

static void EnableDpiAwareness() {
    using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        auto fn = (SetDpiCtxFn)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (fn) { fn((HANDLE)-4); return; }
    }
    SetProcessDPIAware();
}

static bool IsElevated() {
    HANDLE tok = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) return false;
    TOKEN_ELEVATION te{};
    DWORD sz = 0;
    const BOOL ok = GetTokenInformation(tok, TokenElevation, &te, sizeof(te), &sz);
    CloseHandle(tok);
    return ok && te.TokenIsElevated;
}

static bool IsKeyDown(int vk) {
    if (vk == VK_XBUTTON1 || vk == VK_XBUTTON2) return InputHeld();
    if (vk <= 0) return false;
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

void CaptureThread() {
    ScreenCapture capture;
    if (!capture.Init()) { Log("FATAL: Init da captura falhou"); g_Running = false; return; }

    while (g_Running) {
        const int fov = std::clamp(ConfigManager::getInstance().getCurrent().fov, 32, kMaxFov);

        bool fresh = false;
        {
            std::lock_guard<std::mutex> lock(g_FrameMutex);
            fresh = capture.CaptureFrame(g_FrameBuffer, fov, fov);
        }

        if (fresh) g_FrameSeq.fetch_add(1, std::memory_order_release);
        else       std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    capture.Shutdown();
}

void AimThread() {
    AimBot aim;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    unsigned long long seen = 0, sent = 0, lastLog = 0, lastHitLog = 0;
    bool wasF9 = false, wasDown = false;

    while (g_Running) {
        const Config cfg = ConfigManager::getInstance().getCurrent();
        const int fov = std::clamp(cfg.fov, 32, kMaxFov);
        const unsigned long long nowMs = GetTickCount64();

        const bool f9 = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
        if (f9 && !wasF9) {
            bool ok = false;
            {
                std::lock_guard<std::mutex> lock(g_FrameMutex);
                ok = DumpBmp("debug_fov.bmp", g_FrameBuffer, fov, fov);
            }
            Log("DUMP ok=%d fov=%d", ok ? 1 : 0, fov);
        }
        wasF9 = f9;

        const bool down = IsKeyDown(cfg.activationKey);
        if (down && !wasDown) {
            InputToggleFlip();
            aim.Reset();
            ColorDetector::Reset();
        }
        wasDown = down;

        if (!cfg.bEnabled || cfg.bPaused) InputToggleSet(false);

        const bool held = cfg.toggleMode ? InputToggleState() : down;
        const bool active = cfg.bEnabled && !cfg.bPaused && held;

        if (nowMs - lastLog >= 250) {
            lastLog = nowMs;
            Log("t=%llu en=%d pz=%d vk=%d held=%d tog=%d fov=%d color=%d tol=%d seq=%llu sent=%llu",
                nowMs, cfg.bEnabled ? 1 : 0, cfg.bPaused ? 1 : 0, cfg.activationKey,
                held ? 1 : 0, InputToggleState() ? 1 : 0, fov, cfg.targetColorId, cfg.tolerance,
                g_FrameSeq.load(), sent);
        }

        if (!active) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); continue; }

        const unsigned long long seq = g_FrameSeq.load(std::memory_order_acquire);
        if (seq == seen) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); continue; }
        seen = seq;

        Target target;
        {
            std::lock_guard<std::mutex> lock(g_FrameMutex);
            target = ColorDetector::FindTarget(g_FrameBuffer, fov, fov);
        }

        if (!target.found) continue;

        if (aim.MoveMouse(target.x, target.y, fov, target.height)) {
            ++sent;
            if (nowMs - lastHitLog >= 30) {
                lastHitLog = nowMs;
                Log("HIT x=%d y=%d h=%d m=%d sent=%llu", target.x, target.y, target.height,
                    g_MatchCount.load(), sent);
            }
        }
    }
}

void ServerThread() { WebServer server; server.Start(); }

void OverlayThread() {
    Overlay overlay;
    if (!overlay.Init()) { Log("FATAL: overlay falhou"); return; }
    while (g_Running) {
        overlay.Render();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    EnableDpiAwareness();
    if (HWND console = GetConsoleWindow()) ShowWindow(console, SW_HIDE);

    fopen_s(&g_Log, "debug.log", "w");

    ConfigManager::getInstance().load();
    {
        const Config c = ConfigManager::getInstance().getCurrent();
        Log("BOOT fov=%d color=%d tol=%d vk=%d bind=%d en=%d pz=%d tog=%d",
            c.fov, c.targetColorId, c.tolerance, c.activationKey, c.captureBind,
            c.bEnabled ? 1 : 0, c.bPaused ? 1 : 0, c.toggleMode ? 1 : 0);
    }
    Log("ELEVATED=%d", IsElevated() ? 1 : 0);

    std::thread captureThread(CaptureThread);
    std::thread aimThread(AimThread);
    std::thread serverThread(ServerThread);
    std::thread overlayThread(OverlayThread);
    std::thread inputThread(InputThread);

    while (g_Running) {
        int btn = 0;
        if (InputTakeBind(btn)) {
            const int vk = (btn == 1) ? VK_XBUTTON1 : VK_XBUTTON2;
            ConfigManager::getInstance().setActivationKey(vk);
            ConfigManager::getInstance().setCaptureBind(0);
            ConfigManager::getInstance().save();
            Log("BIND vk=%d", vk);
        }

        if (GetAsyncKeyState(VK_END) & 0x8000) { g_Running = false; break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    if (captureThread.joinable()) captureThread.join();
    if (aimThread.joinable())     aimThread.join();
    if (serverThread.joinable())  serverThread.detach();
    if (overlayThread.joinable()) overlayThread.join();
    if (inputThread.joinable())   inputThread.join();
    if (g_Log) fclose(g_Log);
    return 0;
}
'@

# ---------------------------------------------------------------- presets.json
Write-File 'presets.json' @'
{
  "fov": 300,
  "tolerance": 35,
  "sensitivity": 1,
  "smoothness": 3,
  "targetColorId": 1,
  "boneOffset": 55,
  "speed": 1,
  "bEnabled": true,
  "bPaused": false,
  "paused": false,
  "toggleMode": true,
  "fovVisible": true,
  "fovColor": 0,
  "fovThickness": 1,
  "fovOpacity": 1,
  "crosshairEnabled": true,
  "crosshairSize": 2,
  "crosshairGap": 0,
  "centerDot": false,
  "activationKey": 5,
  "captureBind": 0,
  "openBrowser": true
}
'@

# ---------------------------------------------------------------- server.cpp
Patch-File 'server.cpp' `
    'json \+= "\\"boneOffset\\":" \+ std::to_string\(cfg\.boneOffset\) \+ ",";' `
    'json += "\"boneOffset\":" + std::to_string(cfg.boneOffset) + ",";`n        json += "\"tolerance\":" + std::to_string(cfg.tolerance) + ",";`n        json += "\"toggleMode\":" + std::string(cfg.toggleMode ? "true" : "false") + ",";' `
    'state: expoe tolerance + toggleMode'

Patch-File 'server.cpp' `
    'if \(TryStoi\(req, "fov", i\)\)\s+mgr\.setFov\(\(float\)i\);' `
    'if (TryStoi(req, "fov", i))           mgr.setFov((float)i);`n        if (TryStoi(req, "tolerance", i))     mgr.setTolerance(i);' `
    'POST: aceita tolerance'

Patch-File 'server.cpp' `
    'if \(req\.has_param\("openBrowser"\)\)' `
    'if (req.has_param("toggleMode"))        mgr.setToggleMode(req.get_param_value("toggleMode") == "true");`n        if (req.has_param("openBrowser"))' `
    'POST: aceita toggleMode'

# ---------------------------------------------------------------- web/index.html
Patch-File 'web\index.html' `
    '(?s)<div class="config-group">.*?</div>\s*</div>' `
    '<div class="slider-row">`n                            <div class="label-group">`n                                <label>Ajuste de Altura (% do alvo)</label>`n                                <span class="val-display" id="boneOffset-val">55</span>`n                            </div>`n                            <input type="range" id="boneOffset" min="0" max="100" step="1">`n                        </div>`n                    </div>' `
    'boneOffset vira slider 0-100'

Patch-File 'web\index.html' `
    'Clique e pressione uma tecla</button>' `
    'Clique e pressione uma tecla</button>`n                        <div class="slider-row" style="margin-top: 15px;">`n                            <div class="label-group"><label>Modo Toggle (1 clique liga/desliga)</label><input type="checkbox" id="toggleMode" checked></div>`n                        </div>' `
    'switch de modo toggle'

Patch-File 'web\index.html' `
    'centerDot: document\.getElementById\(''centerDot''\)' `
    'centerDot: document.getElementById(''centerDot''),`n            toggleMode: document.getElementById(''toggleMode'')' `
    'registra toggleMode nos controles'

Patch-File 'web\index.html' `
    'label for="boneOffset"' `
    'label' `
    'limpa label orfa'

# ---------------------------------------------------------------- build.bat + build.ps1
$vcvars = $null
$vsWhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (Test-Path $vsWhere) {
    $vsPath = & $vsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2>$null
    if ($vsPath) {
        $cand = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
        if (Test-Path $cand) { $vcvars = $cand }
    }
}
if (-not $vcvars) {
    foreach ($ed in @('Professional','Community','Enterprise','BuildTools')) {
        $cand = "C:\Program Files\Microsoft Visual Studio\2022\$ed\VC\Auxiliary\Build\vcvars64.bat"
        if (Test-Path $cand) { $vcvars = $cand; break }
    }
}
if (-not $vcvars) {
    $vcvars = 'C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat'
    Write-Host "  [aviso] vcvars64.bat nao localizado; usando caminho padrao" -ForegroundColor Yellow
}

$bat = @()
$bat += '@echo off'
$bat += 'cd /d "%~dp0"'
$bat += 'call "' + $vcvars + '" >nul'
$bat += 'cl.exe /nologo /EHsc /O2 /std:c++20 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN ^'
$bat += ' /Fe:SevenColor.exe ^'
$bat += ' main.cpp config.cpp server.cpp overlay.cpp capture.cpp detector.cpp aim.cpp input.cpp ^'
$bat += ' qrcodegen.cpp imgui.cpp imgui_draw.cpp imgui_widgets.cpp imgui_tables.cpp ^'
$bat += ' imgui_impl_dx11.cpp imgui_impl_win32.cpp ^'
$bat += ' /link /SUBSYSTEM:WINDOWS /MANIFESTUAC:level=requireAdministrator ^'
$bat += ' user32.lib gdi32.lib shell32.lib ws2_32.lib d3d11.lib dxgi.lib dwmapi.lib advapi32.lib'
$bat | Set-Content (Join-Path $Root 'build.bat') -Encoding ASCII
Write-Host "  [ok] build.bat" -ForegroundColor Green
$script:Done++

$bp = @()
$bp += 'Set-Location $PSScriptRoot'
$bp += 'cmd /c build.bat'
$bp | Set-Content (Join-Path $Root 'build.ps1') -Encoding ASCII
Write-Host "  [ok] build.ps1" -ForegroundColor Green
$script:Done++

Write-Host ""
Write-Host "Arquivos alterados: $script:Done  |  Falhas: $script:Failures" -ForegroundColor $(if ($script:Failures) { 'Yellow' } else { 'Green' })

if ($NoBuild) {
    Write-Host "Build pulado (-NoBuild)." -ForegroundColor DarkGray
    return
}

Write-Host ""
Write-Host "Compilando..." -ForegroundColor Cyan

Push-Location $Root
& cmd /c build.bat 2>&1 | ForEach-Object { Write-Host $_ }
$code = $LASTEXITCODE
Pop-Location

Write-Host ""
if ($code -eq 0 -and (Test-Path (Join-Path $Root 'SevenColor.exe'))) {
    Write-Host "BUILD OK -> SevenColor.exe" -ForegroundColor Green
    Write-Host ""
    Write-Host "Proximo passo:" -ForegroundColor Cyan
    Write-Host "  1. Start-Process .\SevenColor.exe -Verb RunAs"
    Write-Host "  2. No painel, clique em 'Tecla de Ativacao' e aperte o botao lateral do mouse"
    Write-Host "  3. Ajuste Sensibilidade ate a mira chegar ao centro sem passar"
    Write-Host "  4. Ajuste 'Ajuste de Altura' ate o crosshair parar na cabeca"
} else {
    Write-Host "BUILD FALHOU (exit $code). Backup em: $backup" -ForegroundColor Red
}