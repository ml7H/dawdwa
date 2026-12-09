#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>

#include "server.hpp"
#include "config.hpp"
#include "backend.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

#pragma comment(lib, "shell32.lib")

namespace {
bool TryStoi(const httplib::Request& req, const char* key, int& out) {
    if (!req.has_param(key)) return false;
    try { out = std::stoi(req.get_param_value(key)); } catch (...) { return false; }
    return true;
}

bool TryStof(const httplib::Request& req, const char* key, float& out) {
    if (!req.has_param(key)) return false;
    try { out = std::stof(req.get_param_value(key)); } catch (...) { return false; }
    return true;
}

int ParseColorId(std::string v) {
    std::transform(v.begin(), v.end(), v.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });

    if (v == "red"    || v == "vermelho" || v == "default") return 0;
    if (v == "purple" || v == "roxo"     || v == "violet")  return 1;
    if (v == "yellow" || v == "amarelo")                    return 2;
    if (v == "protan" || v == "protanopia")                 return 3;

    try { return std::clamp(std::stoi(v), 0, 3); } catch (...) { return -1; }
}

const char* ColorName(int id) {
    switch (id) {
        case 1:  return "purple";
        case 2:  return "yellow";
        case 3:  return "protan";
        default: return "red";
    }
}

bool WaitForPort(int port, int timeoutMs) {
    WSADATA wsa{};
    const bool wsaStarted = (WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
    const DWORD begin = GetTickCount();
    bool up = false;

    while (GetTickCount() - begin < (DWORD)timeoutMs) {
        SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s != INVALID_SOCKET) {
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port = htons((u_short)port);
            addr.sin_addr.s_addr = inet_addr("127.0.0.1");
            up = (connect(s, (sockaddr*)&addr, sizeof(addr)) == 0);
            closesocket(s);
            if (up) break;
        }
        Sleep(50);
    }

    if (wsaStarted) WSACleanup();
    return up;
}

void OpenBrowser(int port) {
    const std::wstring url = L"http://127.0.0.1:" + std::to_wstring(port) + L"/";
    if ((INT_PTR)ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL) > 32)
        return;
    const std::wstring args = L"/c start \"\" \"" + url + L"\"";
    ShellExecuteW(nullptr, L"open", L"cmd.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
}
}

void WebServer::Start() {
    std::cout << "[SERVER] Iniciando servidor na porta " << port << "..." << std::endl;

    const int p = port;
    std::thread([p]() {
        if (WaitForPort(p, 5000)) OpenBrowser(p);
    }).detach();

    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        std::ifstream file("web/index.html");
        if (!file) {
            res.set_content("Erro: Arquivo web/index.html nao encontrado!", "text/plain");
            return;
        }
        std::stringstream buffer;
        buffer << file.rdbuf();
        res.set_content(buffer.str(), "text/html");
    });

    svr.Get("/api/state", [](const httplib::Request&, httplib::Response& res) {
        const Config cfg = ConfigManager::getInstance().getCurrent();

        std::string json = "{";
        json += "\"fov\":" + std::to_string(cfg.fov) + ",";
        json += "\"boneOffset\":" + std::to_string(cfg.boneOffset) + ",";
        json += "\"tolerance\":" + std::to_string(cfg.tolerance) + ",";
        json += "\"toggleMode\":" + std::string(cfg.toggleMode ? "true" : "false") + ",";
        json += "\"tolerance\":" + std::to_string(cfg.tolerance) + ",";
        json += "\"toggleMode\":" + std::string(cfg.toggleMode ? "true" : "false") + ",";
        json += "\"targetColorId\":" + std::to_string(cfg.targetColorId) + ",";
        json += "\"color\":\"" + std::string(ColorName(cfg.targetColorId)) + "\",";
        json += "\"fovVisible\":" + std::string(cfg.fovVisible ? "true" : "false") + ",";
        json += "\"fovColor\":" + std::to_string(cfg.fovColor) + ",";
        json += "\"fovThickness\":" + std::to_string(cfg.fovThickness) + ",";
        json += "\"fovOpacity\":" + std::to_string(cfg.fovOpacity) + ",";
        json += "\"crosshairEnabled\":" + std::string(cfg.crosshairEnabled ? "true" : "false") + ",";
        json += "\"crosshairSize\":" + std::to_string(cfg.crosshairSize) + ",";
        json += "\"crosshairGap\":" + std::to_string(cfg.crosshairGap) + ",";
        json += "\"centerDot\":" + std::string(cfg.centerDot ? "true" : "false") + ",";
        json += "\"activationKey\":" + std::to_string(cfg.activationKey) + ",";
        json += "\"captureBind\":" + std::string(cfg.captureBind ? "true" : "false") + ",";
        json += "\"inputBackend\":" + std::to_string(cfg.inputBackend) + ",";
        json += "\"inputBackendName\":\"" + std::string(InputBackendName()) + "\",";
        json += "\"countsPerFov\":" + std::to_string(cfg.countsPerFov) + ",";
        json += "\"smoothness\":" + std::to_string(cfg.smoothness) + ",";
        json += "\"speed\":" + std::to_string(cfg.sensitivity) + ",";
        json += "\"openBrowser\":" + std::string(cfg.openBrowser ? "true" : "false") + ",";
        json += "\"paused\":" + std::string(cfg.bPaused ? "true" : "false");
        json += "}";

        res.set_content(json, "application/json");
    });

    svr.Post("/api/config", [](const httplib::Request& req, httplib::Response& res) {
        auto& mgr = ConfigManager::getInstance();

        int   i = 0;
        float f = 0.0f;

        if (req.has_param("color")) {
            const int id = ParseColorId(req.get_param_value("color"));
            if (id >= 0) mgr.setTargetColorId(id);
        }
        if (TryStoi(req, "targetColorId", i)) mgr.setTargetColorId(i);

        if (TryStoi(req, "fov", i))           mgr.setFov((float)i);
        if (TryStoi(req, "tolerance", i))     mgr.setTolerance(i);
        if (TryStoi(req, "tolerance", i))     mgr.setTolerance(i);
        if (TryStoi(req, "boneOffset", i))    mgr.setBoneOffset((float)i);
        if (TryStoi(req, "fovColor", i))      mgr.setFovColor(i);
        if (TryStoi(req, "crosshairSize", i)) mgr.setCrosshairSize((float)i);
        if (TryStoi(req, "crosshairGap", i))  mgr.setCrosshairGap((float)i);
        if (TryStoi(req, "activationKey", i)) mgr.setActivationKey(i);
        if (TryStof(req, "countsPerFov", f))   mgr.setCountsPerFov(f);
        if (TryStoi(req, "inputBackend", i)) {
            mgr.setInputBackend(i);
            if (!InputBackendApply(i)) mgr.setInputBackend(InputBackendActive());
        }

        if (TryStof(req, "fovThickness", f)) mgr.setFovThickness(f);
        if (TryStof(req, "fovOpacity", f))   mgr.setFovOpacity(f);
        if (TryStof(req, "smoothness", f))   mgr.setSmoothness(f);
        if (TryStof(req, "speed", f))        mgr.setSpeed(f);
        if (TryStof(req, "sensitivity", f))  mgr.setSpeed(f);

        if (req.has_param("fovVisible"))       mgr.setFovVisible(req.get_param_value("fovVisible") == "true");
        if (req.has_param("crosshairEnabled")) mgr.setCrosshairEnabled(req.get_param_value("crosshairEnabled") == "true");
        if (req.has_param("centerDot"))        mgr.setCenterDot(req.get_param_value("centerDot") == "true");
        if (req.has_param("captureBind"))      mgr.setCaptureBind(req.get_param_value("captureBind") == "true" ? 1 : 0);
        if (req.has_param("toggleMode"))        mgr.setToggleMode(req.get_param_value("toggleMode") == "true");
        if (req.has_param("toggleMode"))        mgr.setToggleMode(req.get_param_value("toggleMode") == "true");
        if (req.has_param("openBrowser"))      mgr.setOpenBrowser(req.get_param_value("openBrowser") == "true");
        if (req.has_param("paused"))           mgr.setPaused(req.get_param_value("paused") == "true");

        mgr.save();
        res.set_content("{\"status\":\"success\",\"backendName\":\"" + std::string(InputBackendName()) + "\"}", "application/json");
    });

    if (svr.listen("0.0.0.0", port)) {
        std::cout << "[SERVER] SUCESSO! Servidor online em http://0.0.0.0:" << port << std::endl;
    } else {
        std::cerr << "[SERVER] ERRO: Nao foi possivel abrir a porta " << port << std::endl;
    }
}