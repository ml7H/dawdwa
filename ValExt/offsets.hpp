#pragma once
#include <cstdint>

struct Offsets {
    const char* sigGWorld   = "";
    const char* sigGObjects = "";

    uint32_t worldToGameState    = 0;
    uint32_t worldToGameInstance = 0;
    uint32_t gameInstanceToLocal = 0;
    uint32_t localToController   = 0;
    uint32_t controllerToCamera  = 0;
    uint32_t controllerToPawn    = 0;
    uint32_t cameraToCache       = 0;

    uint32_t gameStateToPlayers = 0;
    uint32_t playerStateToPawn  = 0;
    uint32_t playerStateToTeam  = 0;
    uint32_t playerStateToName  = 0;
    uint32_t pawnToMesh         = 0;
    uint32_t meshToBones        = 0;
    uint32_t meshToC2W          = 0;
    uint32_t pawnToHealth       = 0;
    uint32_t actorToDormant     = 0;

    uint32_t povOffset = 0x10;
    uint32_t povRotOff = 0x0C;
    uint32_t povFovOff = 0x18;

    uintptr_t gWorldAddr   = 0;
    uintptr_t gObjectsAddr = 0;
};

Offsets& Off();
void OffsetsLoad();
void OffsetsScan();