#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>
#include "server.hpp"
#include "config.hpp"
#include "backend.hpp"
#include "process.hpp"
#include <fstream>
#include <sstream>
#include <thread>

#pragma comment(lib, "shell32.lib")

static const char* B(bool v) { return v ? "true" : "false"; }

void WebServer::Start() {
    std::thread([p = port]() {
        Sleep(1200);
        const std::wstring url = L"http://127.0.0.1:" + std::to_wstring(p) + L"/";
        ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }).detach();

    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        std::ifstream f("web/index.html", std::ios::binary);
        if (!f) { res.set_content("web/index.html ausente", "text/plain; charset=utf-8"); return; }
        std::stringstream ss;
        ss << f.rdbuf();
        res.set_content(ss.str(), "text/html; charset=utf-8");
    });

    svr.Get("/api/state", [](const httplib::Request&, httplib::Response& res) {
        const Config c = ConfigManager::getInstance().getCurrent();
        std::string j = "{";
        j += "\"attached\":" + std::string(B(Proc::Alive())) + ",";
        j += "\"pid\":" + std::to_string(Proc::Pid()) + ",";
        j += "\"backend\":\"" + std::string(InputBackendName()) + "\",";
        j += "\"espEnabled\":" + std::string(B(c.espEnabled)) + ",";
        j += "\"espBox\":" + std::string(B(c.espBox)) + ",";
        j += "\"espHealth\":" + std::string(B(c.espHealth)) + ",";
        j += "\"espNames\":" + std::string(B(c.espNames)) + ",";
        j += "\"espDistance\":" + std::string(B(c.espDistance)) + ",";
        j += "\"espAllies\":" + std::string(B(c.espAllies)) + ",";
        j += "\"espThickness\":" + std::to_string(c.espThickness) + ",";
        j += "\"aimEnabled\":" + std::string(B(c.aimEnabled)) + ",";
        j += "\"aimTeamCheck\":" + std::string(B(c.aimTeamCheck)) + ",";
        j += "\"aimFov\":" + std::to_string(c.aimFov) + ",";
        j += "\"aimBone\":" + std::to_string(c.aimBone) + ",";
        j += "\"toggleMode\":" + std::string(B(c.toggleMode)) + ",";
        j += "\"activationKey\":" + std::to_string(c.activationKey) + ",";
        j += "\"smoothness\":" + std::to_string(c.smoothness) + ",";
        j += "\"sensitivity\":" + std::to_string(c.sensitivity) + ",";
        j += "\"reactionMs\":" + std::to_string(c.reactionMs) + ",";
        j += "\"jitter\":" + std::to_string(c.jitter) + ",";
        j += "\"flickTime\":" + std::to_string(c.flickTime) + ",";
        j += "\"overshoot\":" + std::to_string(c.overshoot) + ",";
        j += "\"inputBackend\":" + std::to_string(c.inputBackend);
        j += "}";
        res.set_content(j, "application/json");
    });

    svr.Post("/api/config", [](const httplib::Request& req, httplib::Response& res) {
        auto& m = ConfigManager::getInstance();
        for (const char* k : { "espEnabled","espBox","espHealth","espNames","espDistance","espAllies","aimEnabled","aimTeamCheck","toggleMode" })
            if (req.has_param(k)) m.setB(k, req.get_param_value(k) == "true");

        for (const char* k : { "aimFov","aimBone" })
            if (req.has_param(k)) { try { m.setI(k, std::stoi(req.get_param_value(k))); } catch (...) {} }

        if (req.has_param("inputBackend")) {
            try {
                const int b = std::stoi(req.get_param_value("inputBackend"));
                if (InputBackendApply(b)) m.setI("inputBackend", b);
                else m.setI("inputBackend", InputBackendActive());
            } catch (...) {}
        }

        for (const char* k : { "smoothness","sensitivity","reactionMs","jitter","overshoot","flickTime","espThickness" })
            if (req.has_param(k)) { try { m.setF(k, std::stof(req.get_param_value(k))); } catch (...) {} }

        m.save();
        res.set_content("{\"ok\":true}", "application/json");
    });

    svr.listen("0.0.0.0", port);
}