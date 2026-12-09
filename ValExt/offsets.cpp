#include "offsets.hpp"
#include "process.hpp"
#include "debug_logger.hpp"
#include <cctype>
#include <fstream>
#include <string>

static Offsets g_off;
Offsets& Off() { return g_off; }

static bool ReadNum(const std::string& j, const char* key, uint32_t& out) {
    const std::string needle = std::string("\"") + key + "\"";
    const size_t kp = j.find(needle);
    if (kp == std::string::npos) return false;
    const size_t c = j.find(':', kp + needle.size());
    if (c == std::string::npos) return false;
    size_t b = c + 1;
    while (b < j.size() && (j[b] == ' ' || j[b] == '\t')) ++b;
    size_t e = b;
    while (e < j.size() && (isxdigit((unsigned char)j[e]) || j[e] == 'x' || j[e] == 'X')) ++e;
    if (e == b) return false;
    try { out = (uint32_t)std::stoul(j.substr(b, e - b), nullptr, 0); } catch (...) { return false; }
    return true;
}

static std::string ReadStr(const std::string& j, const char* key) {
    const std::string needle = std::string("\"") + key + "\"";
    const size_t kp = j.find(needle);
    if (kp == std::string::npos) return {};
    const size_t c = j.find(':', kp + needle.size());
    if (c == std::string::npos) return {};
    const size_t q1 = j.find('"', c + 1);
    if (q1 == std::string::npos) return {};
    const size_t q2 = j.find('"', q1 + 1);
    if (q2 == std::string::npos) return {};
    return j.substr(q1 + 1, q2 - q1 - 1);
}

void OffsetsLoad() {
    std::ifstream f("offsets.json");
    if (!f) { DebugLog("OFF no_file"); return; }
    const std::string j((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());

    static std::string sWorld, sObjects;
    sWorld   = ReadStr(j, "sigGWorld");
    sObjects = ReadStr(j, "sigGObjects");
    g_off.sigGWorld   = sWorld.c_str();
    g_off.sigGObjects = sObjects.c_str();

    ReadNum(j, "worldToGameState",    g_off.worldToGameState);
    ReadNum(j, "worldToGameInstance", g_off.worldToGameInstance);
    ReadNum(j, "gameInstanceToLocal", g_off.gameInstanceToLocal);
    ReadNum(j, "localToController",   g_off.localToController);
    ReadNum(j, "controllerToCamera",  g_off.controllerToCamera);
    ReadNum(j, "controllerToPawn",    g_off.controllerToPawn);
    ReadNum(j, "cameraToCache",       g_off.cameraToCache);
    ReadNum(j, "gameStateToPlayers",  g_off.gameStateToPlayers);
    ReadNum(j, "playerStateToPawn",   g_off.playerStateToPawn);
    ReadNum(j, "playerStateToTeam",   g_off.playerStateToTeam);
    ReadNum(j, "playerStateToName",   g_off.playerStateToName);
    ReadNum(j, "pawnToMesh",          g_off.pawnToMesh);
    ReadNum(j, "meshToBones",         g_off.meshToBones);
    ReadNum(j, "meshToC2W",           g_off.meshToC2W);
    ReadNum(j, "pawnToHealth",        g_off.pawnToHealth);
    ReadNum(j, "actorToDormant",      g_off.actorToDormant);
    ReadNum(j, "povOffset",           g_off.povOffset);
    ReadNum(j, "povRotOff",           g_off.povRotOff);
    ReadNum(j, "povFovOff",           g_off.povFovOff);

    DebugLog("OFF loaded players=0x%X pawn=0x%X mesh=0x%X bones=0x%X",
             g_off.gameStateToPlayers, g_off.playerStateToPawn, g_off.pawnToMesh, g_off.meshToBones);
}

void OffsetsScan() {
    if (g_off.sigGWorld && g_off.sigGWorld[0]) {
        const uintptr_t at = Proc::ScanModule(g_off.sigGWorld);
        if (at) g_off.gWorldAddr = Proc::ResolveRip(at, 3, 7, 1);
        DebugLog("OFF gworld at=0x%llX -> 0x%llX", (unsigned long long)at, (unsigned long long)g_off.gWorldAddr);
    }
    if (g_off.sigGObjects && g_off.sigGObjects[0]) {
        const uintptr_t at = Proc::ScanModule(g_off.sigGObjects);
        if (at) g_off.gObjectsAddr = Proc::ResolveRip(at, 3, 7, 1);
        DebugLog("OFF gobjects at=0x%llX -> 0x%llX", (unsigned long long)at, (unsigned long long)g_off.gObjectsAddr);
    }
}