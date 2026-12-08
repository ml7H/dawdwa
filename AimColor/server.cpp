#include "server.hpp"
#include "config.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

void WebServer::Start() {
    std::cout << "[SERVER] Iniciando servidor na porta " << port << "..." << std::endl;

    // Rota Principal: Serve a interface web
    svr.Get("/", [](const httplib::Request& req, httplib::Response& res) {
        std::ifstream file("web/index.html");
        if (!file) {
            res.set_content("Erro: Arquivo web/index.html nao encontrado!", "text/plain");
            return;
        }
        std::stringstream buffer;
        buffer << file.rdbuf();
        res.set_content(buffer.str(), "text/html");
    });

    // API de Estado: Envia as configs atuais para o celular
    svr.Get("/api/state", [](const httplib::Request& req, httplib::Response& res) {
        auto cfg = ConfigManager::getInstance().getCurrent();
        
        std::string json = "{";
        json += "\"fov\":" + std::to_string(cfg.fov) + ",";
        json += "\"boneOffset\":" + std::to_string(cfg.boneOffset) + ",";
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
        json += "\"smoothness\":" + std::to_string(cfg.smoothness) + ",";
        json += "\"speed\":" + std::to_string(cfg.speed) + ",";
        json += "\"paused\":" + std::string(cfg.bPaused ? "true" : "false");
        json += "}";
        
        res.set_content(json, "application/json");
    });

    // API de Configuração: Recebe ajustes do celular e aplica no PC
    svr.Post("/api/config", [](const httplib::Request& req, httplib::Response& res) {
        
        // USAMOS O set de cada parâmetro para garantir que o Mutex proteja a memória
        if (req.has_param("fov")) {
            ConfigManager::getInstance().setFov(std::stoi(req.get_param_value("fov")));
        }
        if (req.has_param("boneOffset")) ConfigManager::getInstance().setBoneOffset(std::stoi(req.get_param_value("boneOffset")));
        if (req.has_param("fovVisible")) ConfigManager::getInstance().setFovVisible(req.get_param_value("fovVisible") == "true");
        if (req.has_param("fovColor")) ConfigManager::getInstance().setFovColor(std::stoi(req.get_param_value("fovColor")));
        if (req.has_param("fovThickness")) ConfigManager::getInstance().setFovThickness(std::stof(req.get_param_value("fovThickness")));
        if (req.has_param("fovOpacity")) ConfigManager::getInstance().setFovOpacity(std::stof(req.get_param_value("fovOpacity")));
        if (req.has_param("crosshairEnabled")) ConfigManager::getInstance().setCrosshairEnabled(req.get_param_value("crosshairEnabled") == "true");
        if (req.has_param("crosshairSize")) ConfigManager::getInstance().setCrosshairSize(std::stof(req.get_param_value("crosshairSize")));
        if (req.has_param("crosshairGap")) ConfigManager::getInstance().setCrosshairGap(std::stof(req.get_param_value("crosshairGap")));
        if (req.has_param("centerDot")) ConfigManager::getInstance().setCenterDot(req.get_param_value("centerDot") == "true");
        if (req.has_param("activationKey")) ConfigManager::getInstance().setActivationKey(std::stoi(req.get_param_value("activationKey")));
        if (req.has_param("captureBind")) ConfigManager::getInstance().setCaptureBind(req.get_param_value("captureBind") == "true");
        if (req.has_param("smoothness")) {
            ConfigManager::getInstance().setSmoothness(std::stof(req.get_param_value("smoothness")));
        }
        if (req.has_param("speed")) {
            ConfigManager::getInstance().setSpeed(std::stof(req.get_param_value("speed")));
        }
        if (req.has_param("paused")) {
            bool isPaused = (std::string(req.get_param_value("paused")) == "true");
            ConfigManager::getInstance().setPaused(isPaused);
        }

        // Salva no presets.json para persistência
        ConfigManager::getInstance().save();
        
        res.set_content("{\"status\":\"success\"}", "application/json");
    });

    if (svr.listen("0.0.0.0", port)) {
        std::cout << "[SERVER] SUCESSO! Servidor online em http://0.0.0.0:" << port << std::endl;
    } else {
        std::cerr << "[SERVER] ERRO: Nao foi possivel abrir a porta " << port << std::endl;
    }
}
