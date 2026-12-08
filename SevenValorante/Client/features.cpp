#include "features.hpp"

FeatureManager::FeatureManager(Memory* m) : mem(m) {}
void FeatureManager::RunAimbot() { if (g_Config.aimbot_enabled) { } }
void FeatureManager::RunESP() { if (g_Config.esp_box) { } }
void FeatureManager::RunTrigger() { if (g_Config.trigger_enabled) { } }
