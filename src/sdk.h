#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <windows.h>
#include "config.h"
#include "memory.h"
#include "offsets.h"
#include "math_types.h"

struct s_bone { int idx{}, parent{}; vec3 pos{}; bool valid{}; };

struct s_actor {
    uintptr_t addr{}, skel{}; int serial{};
    int idx[BONE_COUNT]{};
    bool valid{}, in_world{}, visible{}, local{};
    vec3 world{}; float dist{}; std::vector<s_bone> bones;
};

struct c_game {
    mutable HWND hwnd{}; mutable c_memory* mem{}; mutable RECT rect{};
    mutable int width{}, height{}; mutable float fov{};
    mutable uintptr_t world{}, m_ce{}, m_ig{}, m_cp{}, m_area{}, m_cam{};
    mutable float m_cam_fov{};
    mutable matrix view{}; mutable vec3 cam_pos{}, cam_fwd{};
    mutable std::vector<s_actor> actors;
    mutable uintptr_t best{}, local{};

    bool attach(const wchar_t* title, const char* cls);
    uintptr_t find_world() const;
    uintptr_t find_area() const;
    uintptr_t find_camera(const std::vector<uintptr_t>& slots) const;
    bool read_pose(uintptr_t skel, uintptr_t actor, s_actor& out) const;
    bool update();
    void build_entities() const;
    void probe(int depth) const;
    std::string bone_name(c_memory& m, uintptr_t off);
    std::string bone_name(c_memory& m, uintptr_t off) const;

    float fov_between(const vec3& w) const;
    bool bone_screen(const s_actor& a, int id, vec2& out) const;
    bool w2s(const vec3& w, vec2& o) const;
    bool w2s(const vec3& w, vec2& o, const matrix& vm) const;
    vec3 bone_pos(const s_actor& a, int id) const;
    static vec2 project(const vec3& w, const matrix& vm, int wpx, int hpx);
};

namespace features {
    int best_bone(c_game& g, const s_actor& a);
    bool bone_enabled(int id);
}

extern c_game game; extern c_game g;

constexpr float CamFov = 60.0f, CamFovFallback = 60.0f;


