#pragma once
#include <cstdint>

constexpr uintptr_t ChIEntity = 0x40, ChActorInstance = 0x378, ChActorComp = 0xE8;
constexpr uintptr_t ChActorProps = 0x30, ChIArea = 0x28;
constexpr uintptr_t EntTransform = 0x40, EntPos = 0x54, CamPosX = 0x3E0;

constexpr uintptr_t CE_SLOT_RVA = 0x8B8D4A0;
constexpr uintptr_t OffIGameplay = 0x8B8D490;
constexpr uintptr_t OffClientPlayer = 0x10;
constexpr uintptr_t OffCamera = 0x41C;

namespace off {
    constexpr uintptr_t RegRootRva   = 0x8B8D490;
    constexpr uintptr_t RegEngineRva = 0x80E5D70;

    constexpr uintptr_t NodeNext = 0x0, NodeKey = 0x10, NodeComp = 0x18;
    constexpr uintptr_t CompEntity = 0x40, CompActor = 0x378, CompSkel = 0xE8;
    constexpr uintptr_t EntInWorld = 0x130, ActorSerial = 0xC, ActorRes = 0xD8;
    constexpr uintptr_t EntityComponents = 0x130;
    constexpr uintptr_t EntPosInt = 0x30, EntPosFrac = 0x3C;

    constexpr uintptr_t PoseVector = 0x10, BoneStride = 0xA0, BonePosition = 0x54, BoneParent = 0x94;
    constexpr uintptr_t BoneNameSymbol = 0x68, SymbolText = 0x0, SymbolLength = 0x8;

    constexpr uintptr_t CameraView = 0x41C, CameraFov = 0x1DC, CameraDimensions = 0x408, CamMgrLocal = 0xDD8;

    constexpr uintptr_t WorldLevelsHead  = 0x8B8D4A8;
    constexpr uintptr_t LevelRootArea    = 0x30;
    constexpr uintptr_t AreaEntitiesHead = 0x48;
    constexpr uintptr_t EntityTransform  = 0x40;
    constexpr uintptr_t PoseCache        = 0xD8;
    constexpr uintptr_t WorldPosition    = 0x54;
}
