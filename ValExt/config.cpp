#include "config.hpp"
#include <fstream>
#include <sstream>

static std::string Val(const std::string& j, const char* k) {
    const std::string n = std::string("\"") + k + "\"";
    const size_t p = j.find(n);
    if (p == std::string::npos) return {};
    const size_t c = j.find(':', p + n.size());
    if (c == std::string::npos) return {};
    const size_t e = j.find_first_of(",}", c + 1);
    return j.substr(c + 1, e == std::string::npos ? std::string::npos : e - c - 1);
}

void ConfigManager::load() {
    std::ifstream f("config.json");
    if (!f) return;
    const std::string j((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

    auto gi = [&](const char* k, int d) { const std::string v = Val(j, k); return v.empty() ? d : atoi(v.c_str()); };
    auto gf = [&](const char* k, float d) { const std::string v = Val(j, k); return v.empty() ? d : (float)atof(v.c_str()); };
    auto gb = [&](const char* k, bool d) { const std::string v = Val(j, k); return v.empty() ? d : (v.find("true") != std::string::npos); };

    std::lock_guard<std::mutex> l(m);
    c.espEnabled   = gb("espEnabled", c.espEnabled);
    c.espBox       = gb("espBox", c.espBox);
    c.espHealth    = gb("espHealth", c.espHealth);
    c.espNames     = gb("espNames", c.espNames);
    c.espDistance  = gb("espDistance", c.espDistance);
    c.espAllies    = gb("espAllies", c.espAllies);
    c.espTeamCheck = gb("espTeamCheck", c.espTeamCheck);
    c.espThickness = gf("espThickness", c.espThickness);
    c.espMaxDist   = gf("espMaxDist", c.espMaxDist);
    c.aimEnabled   = gb("aimEnabled", c.aimEnabled);
    c.aimTeamCheck = gb("aimTeamCheck", c.aimTeamCheck);
    c.aimFov       = gi("aimFov", c.aimFov);
    c.aimBone      = gi("aimBone", c.aimBone);
    c.activationKey = gi("activationKey", c.activationKey);
    c.toggleMode   = gb("toggleMode", c.toggleMode);
    c.sensitivity  = gf("sensitivity", c.sensitivity);
    c.countsPerFov = gf("countsPerFov", c.countsPerFov);
    c.smoothness   = gf("smoothness", c.smoothness);
    c.jitter       = gf("jitter", c.jitter);
    c.reactionMs   = gf("reactionMs", c.reactionMs);
    c.overshoot    = gf("overshoot", c.overshoot);
    c.flickTime    = gf("flickTime", c.flickTime);
    c.inputBackend = gi("inputBackend", c.inputBackend);
    c.myTeam       = gi("myTeam", c.myTeam);
    c.overlayVisible = gb("overlayVisible", c.overlayVisible);
}

void ConfigManager::save() {
    Config s;
    { std::lock_guard<std::mutex> l(m); s = c; }
    std::ofstream f("config.json");
    if (!f) return;
    f << "{\n"
      << "  \"espEnabled\": " << (s.espEnabled ? "true" : "false") << ",\n"
      << "  \"espBox\": " << (s.espBox ? "true" : "false") << ",\n"
      << "  \"espHealth\": " << (s.espHealth ? "true" : "false") << ",\n"
      << "  \"espNames\": " << (s.espNames ? "true" : "false") << ",\n"
      << "  \"espDistance\": " << (s.espDistance ? "true" : "false") << ",\n"
      << "  \"espAllies\": " << (s.espAllies ? "true" : "false") << ",\n"
      << "  \"espTeamCheck\": " << (s.espTeamCheck ? "true" : "false") << ",\n"
      << "  \"espThickness\": " << s.espThickness << ",\n"
      << "  \"espMaxDist\": " << s.espMaxDist << ",\n"
      << "  \"aimEnabled\": " << (s.aimEnabled ? "true" : "false") << ",\n"
      << "  \"aimTeamCheck\": " << (s.aimTeamCheck ? "true" : "false") << ",\n"
      << "  \"aimFov\": " << s.aimFov << ",\n"
      << "  \"aimBone\": " << s.aimBone << ",\n"
      << "  \"activationKey\": " << s.activationKey << ",\n"
      << "  \"toggleMode\": " << (s.toggleMode ? "true" : "false") << ",\n"
      << "  \"sensitivity\": " << s.sensitivity << ",\n"
      << "  \"countsPerFov\": " << s.countsPerFov << ",\n"
      << "  \"smoothness\": " << s.smoothness << ",\n"
      << "  \"jitter\": " << s.jitter << ",\n"
      << "  \"reactionMs\": " << s.reactionMs << ",\n"
      << "  \"overshoot\": " << s.overshoot << ",\n"
      << "  \"flickTime\": " << s.flickTime << ",\n"
      << "  \"inputBackend\": " << s.inputBackend << ",\n"
      << "  \"myTeam\": " << s.myTeam << ",\n"
      << "  \"overlayVisible\": " << (s.overlayVisible ? "true" : "false") << "\n"
      << "}\n";
}