#pragma once
// Registro de atores (build 24c1ba6e / IMAGE_SIZE 0x94FA000). Pronto para ligar no build_entities.
#include <vector>
#include <cstdint>
struct reg_actor { uintptr_t node, component, actor, entity; uint32_t key, serial; bool in_world; float pos[3]; };
static constexpr uintptr_t REG_ROOT_RVA = 0x8B8D490;
static constexpr uintptr_t REG_ENGINE_RVA = 0x80E5D70;
static inline bool reg_ok(uintptr_t p) { return p > 0x10000 && p < 0x00007FFFFFFFFFF8ULL && (p & 7) == 0; }