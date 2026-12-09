#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <atomic>
#include <cmath>
#include "esp.hpp"
#include "offsets.hpp"
#include "process.hpp"
#include "config.hpp"
#include "debug_logger.hpp"

namespace {

std::atomic_flag g_Lock = ATOMIC_FLAG_INIT;
EspSnapshot     g_Snap{};

inline void L() { while (g_Lock.test_and_set(std::memory_order_acquire)) {} }
inline void U() { g_Lock.clear(std::memory_order_release); }

template <typename T>
bool R(uintptr_t a, T& v) { return a && Proc::ReadT(a, v); }

uintptr_t Deref(uintptr_t a, uint32_t off) {
    uintptr_t v = 0;
    if (!a || !off) return 0;
    if (!R(a + off, v)) return 0;
    return v;
}

bool ReadBone(uintptr_t mesh, int idx, Vec3& out) {
    const Offsets& o = Off();
    uintptr_t arr = 0;
    if (!R(mesh + o.meshToBones, arr) || !arr) return false;

    const uintptr_t base = arr + (size_t)idx * 0x30;
    float quat[4]{};
    Vec3 trans{}, scale{};
    if (!Proc::Read(base, quat, sizeof(quat))) return false;
    if (!Proc::Read(base + 0x10, &trans, sizeof(trans))) return false;
    if (!Proc::Read(base + 0x1C, &scale, sizeof(scale))) return false;

    float c2w[4]{};
    Vec3 c2wT{}, c2wS{};
    if (!Proc::Read(mesh + o.meshToC2W, c2w, sizeof(c2w))) return false;
    if (!Proc::Read(mesh + o.meshToC2W + 0x10, &c2wT, sizeof(c2wT))) return false;
    if (!Proc::Read(mesh + o.meshToC2W + 0x1C, &c2wS, sizeof(c2wS))) return false;

    const Vec3 local = ApplyTransform(trans, quat, Vec3{}, scale);
    out = ApplyTransform(local, c2w, c2wT, c2wS);
    return true;
}
}

namespace Esp {

void Reset() { L(); g_Snap = EspSnapshot{}; U(); }

bool ReadSnapshot(EspSnapshot& out) {
    L();
    out = g_Snap;
    U();
    return out.count > 0;
}

void Update(int width, int height) {
    const Offsets& o = Off();
    const Config cfg = ConfigManager::getInstance().getCurrent();

    EspSnapshot snap;
    snap.screen = { (float)width, (float)height };
    snap.tick = GetTickCount64();

    uintptr_t world = 0;
    if (!R(o.gWorldAddr, world) || !world) { L(); g_Snap = snap; U(); return; }

    uintptr_t gameState = Deref(world, o.worldToGameState);
    uintptr_t gameInst  = Deref(world, o.worldToGameInstance);
    uintptr_t local     = gameInst ? Deref(gameInst, o.gameInstanceToLocal) : 0;
    uintptr_t controller = local ? Deref(local, o.localToController) : 0;
    uintptr_t camMgr     = controller ? Deref(controller, o.controllerToCamera) : 0;
    const uintptr_t camCache = camMgr ? camMgr + o.cameraToCache : 0;

    Vec3 camLoc{};
    Rot  camRot{};
    float fov = 0.0f;
    if (!camCache
        || !Proc::Read(camCache + o.povOffset, &camLoc, sizeof(camLoc))
        || !Proc::Read(camCache + o.povOffset + o.povRotOff, &camRot, sizeof(camRot))
        || !Proc::Read(camCache + o.povOffset + o.povFovOff, &fov, sizeof(fov))
        || fov < 10.0f) {
        L(); g_Snap = snap; U();
        return;
    }

    const uintptr_t myPawn = controller ? Deref(controller, o.controllerToPawn) : 0;

    uintptr_t arr = 0;
    uint32_t  num = 0;
    if (!gameState || !R(gameState + o.gameStateToPlayers, arr) || !arr) {
        L(); g_Snap = snap; U();
        return;
    }
    R(gameState + o.gameStateToPlayers + 8, num);
    if (num > 64) num = 64;

    for (uint32_t i = 0; i < num; ++i) {
        uintptr_t ps = 0;
        if (!R(arr + (size_t)i * 8, ps) || !ps) continue;

        const uintptr_t pawn = Deref(ps, o.playerStateToPawn);
        if (!pawn || pawn == myPawn) continue;

        if (o.actorToDormant) {
            uint8_t dormant = 0;
            if (R(pawn + o.actorToDormant, dormant) && dormant) continue;
        }

        const uintptr_t mesh = Deref(pawn, o.pawnToMesh);
        if (!mesh) continue;

        Vec3 head{}, feet{};
        if (!ReadBone(mesh, 8, head) || !ReadBone(mesh, 0, feet)) continue;

        Vec2 hs{}, fs{};
        if (!WorldToScreen(head, hs, camLoc, camRot, fov, width, height)) continue;
        if (!WorldToScreen(feet, fs, camLoc, camRot, fov, width, height)) continue;
        if (hs.x < -500 || hs.x > width + 500 || hs.y < -500 || hs.y > height + 500) continue;

        EspPlayer& p = snap.players[snap.count];
        p.valid = true;
        p.head  = hs;
        p.feet  = fs;
        const float dx = head.x - camLoc.x, dy = head.y - camLoc.y, dz = head.z - camLoc.z;
        p.dist = sqrtf(dx * dx + dy * dy + dz * dz) / 100.0f;

        int team = 0;
        R(ps + o.playerStateToTeam, team);
        p.ally = (team == cfg.myTeam);

        if (o.pawnToHealth) R(pawn + o.pawnToHealth, p.health);
        if (p.health <= 0 || p.health > 200) p.health = 100;

        if (++snap.count >= 64) break;
    }

    L(); g_Snap = snap; U();
}
}