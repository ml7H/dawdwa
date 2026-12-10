#include "features.h"
#include "config.h"
#include "imgui.h"
#include <map>
#include <deque>
#include <algorithm>

namespace {
    std::map<uintptr_t, std::deque<s_trail>> g_trails;
    bool  g_aim_toggled = false;
    DWORD g_last_click = 0;

    ImU32 col(const float c[4], int a = 255) {
        return IM_COL32((int)(c[0] * 255.f), (int)(c[1] * 255.f), (int)(c[2] * 255.f), a);
    }
    void key_down_state(int vk, bool& toggle) {
        if (GetAsyncKeyState(vk) & 1) toggle = !toggle;
    }
}

bool features::bone_enabled(int id) { return id >= 0 && id < BONE_COUNT && g_cfg.bone_sel[id]; }

void features::reset() { g_trails.clear(); }

int features::best_bone(c_game& g, const s_actor& a) {
    int best = -1;
    float best_fov = 1e9f;
    for (int id = 0; id < BONE_COUNT; ++id) {
        if (!bone_enabled(id)) continue;
        if (a.idx[id] < 0) continue;
        float f = g.fov_between(a.bones[a.idx[id]].pos);
        if (f > g_cfg.aim_fov) continue;
        if (f < best_fov) { best_fov = f; best = id; }
    }
    return best;
}

void features::run(c_game& g, float dt, bool menu_open) {
    if (menu_open) return;

    // ---------- Aimbot ----------
    if (g_cfg.aim) {
        key_down_state(g_cfg.key, g_aim_toggled);
        bool active = (g_cfg.mode == MODE_ALWAYS)
            || (g_cfg.mode == MODE_HOLD && (GetAsyncKeyState(g_cfg.key) & 0x8000))
            || (g_cfg.mode == MODE_TOGGLE && g_aim_toggled);

        if (active) {
            float best_fov = 1e9f;
            vec2 target{};
            bool found = false;

            for (auto& a : g.actors) {
                if (g_cfg.aim_visible_only && !a.visible) continue;
                int id = best_bone(g, a);
                if (id < 0) continue;
                vec2 s;
                if (!g.bone_screen(a, id, s)) continue;
                float f = g.fov_between(a.bones[a.idx[id]].pos);
                if (f < best_fov) { best_fov = f; target = s; found = true; }
            }

            if (found) {
                vec2 c{ (float)g.width * 0.5f, (float)g.height * 0.5f };
                float sm = std::clamp(g_cfg.smooth, 1.f, 10.f);
                float dx = (target.x - c.x) / sm;
                float dy = (target.y - c.y) / sm;
                if (fabsf(dx) > 0.4f || fabsf(dy) > 0.4f) {
                    INPUT in{};
                    in.type = INPUT_MOUSE;
                    in.mi.dx = (LONG)dx;
                    in.mi.dy = (LONG)dy;
                    in.mi.dwFlags = MOUSEEVENTF_MOVE;
                    SendInput(1, &in, sizeof(INPUT));
                }
            }
        }
    }

    // ---------- Triggerbot ----------
    if (g_cfg.trigger) {
        bool held = (GetAsyncKeyState(g_cfg.trig_key) & 0x8000) != 0;
        if (held && GetTickCount() - g_last_click > (DWORD)g_cfg.trig_delay) {
            vec2 c{ (float)g.width * 0.5f, (float)g.height * 0.5f };
            for (auto& a : g.actors) {
                vec2 h;
                if (!g.bone_screen(a, BONE_HEAD, h)) continue;
                if (dist2d(h, c) > g_cfg.trig_radius) continue;
                INPUT in[2]{};
                in[0].type = INPUT_MOUSE; in[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
                in[1].type = INPUT_MOUSE; in[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
                SendInput(2, in, sizeof(INPUT));
                g_last_click = GetTickCount();
                break;
            }
        }
    }

    // ---------- Trails ----------
    if (g_cfg.trail) {
        for (auto& a : g.actors) {
            vec2 h;
            if (!g.bone_screen(a, BONE_HEAD, h)) continue;
            auto& q = g_trails[a.addr];
            q.push_back({ h, 0.f });
            if (q.size() > 32) q.pop_front();
        }
        for (auto it = g_trails.begin(); it != g_trails.end();) {
            for (auto& t : it->second) t.t += dt;
            while (!it->second.empty() && it->second.front().t > g_cfg.trail_time) it->second.pop_front();
            if (it->second.empty()) it = g_trails.erase(it); else ++it;
        }
    } else {
        g_trails.clear();
    }
}

void features::draw(c_game& g, bool menu_open) {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const vec2 center{ (float)g.width * 0.5f, (float)g.height * 0.5f };

    if (g_cfg.aim && g_cfg.aim_draw_fov && !menu_open) {
        float r = (g_cfg.aim_fov / (g.fov * 0.5f)) * (g.height * 0.5f);
        dl->AddCircle({ center.x, center.y }, r, IM_COL32(255, 255, 255, 60), 64, 1.f);
    }

    if (g_cfg.esp) {
        for (auto& a : g.actors) {
            if (a.dist > g_cfg.max_dist) continue;
            if (g_cfg.only_fov && g.fov_between(a.world) > g_cfg.fov_draw) continue;

            const float* c = a.visible ? g_cfg.color_vis : g_cfg.color_inv;
            const ImU32 clr = col(c);
            const ImU32 shadow = IM_COL32(0, 0, 0, 200);

            vec2 head, feet;
            bool hh = g.bone_screen(a, BONE_HEAD, head);
            bool hf = g.w2s(a.world, feet);

            if (g_cfg.box && hh && hf) {
                vec2 mn{ 1e9f, 1e9f }, mx{ -1e9f, -1e9f };
                for (auto& b : a.bones) {
                    if (!b.valid) continue;
                    vec2 s;
                    if (!g.w2s(b.pos, s)) continue;
                    mn.x = std::min(mn.x, s.x); mn.y = std::min(mn.y, s.y);
                    mx.x = std::max(mx.x, s.x); mx.y = std::max(mx.y, s.y);
                }
                if (mx.x > mn.x && mx.y > mn.y) {
                    float pad = (mx.y - mn.y) * 0.04f;
                    mn.x -= pad; mn.y -= pad; mx.x += pad; mx.y += pad;
                    dl->AddRect({ mn.x - 1, mn.y - 1 }, { mx.x + 1, mx.y + 1 }, shadow, 0.f, 0, 3.f);
                    dl->AddRect({ mn.x, mn.y }, { mx.x, mx.y }, clr, 0.f, 0, 1.6f);
                }
            }

            if (g_cfg.skeleton) {
                for (int i = 0; i < (int)a.bones.size(); ++i) {
                    if (!a.bones[i].valid) continue;
                    int p = a.bones[i].parent;
                    if (p < 0 || p >= (int)a.bones.size() || !a.bones[p].valid) continue;
                    vec2 s1, s2;
                    if (!g.w2s(a.bones[i].pos, s1) || !g.w2s(a.bones[p].pos, s2)) continue;
                    dl->AddLine({ s1.x, s1.y }, { s2.x, s2.y }, shadow, 3.f);
                    dl->AddLine({ s1.x, s1.y }, { s2.x, s2.y }, clr, 1.4f);
                }
            }

            if (g_cfg.skull && hh) {
                float r = std::clamp((g.height * 0.5f) / std::max(a.dist, 1.f) * 0.35f, 4.f, 40.f);
                dl->AddCircle({ head.x, head.y }, r, clr, 24, 1.5f);
                dl->AddTriangleFilled({ head.x - r * 0.55f, head.y + r * 0.75f },
                                      { head.x + r * 0.55f, head.y + r * 0.75f },
                                      { head.x, head.y + r * 1.5f }, clr);
                dl->AddCircleFilled({ head.x - r * 0.42f, head.y - r * 0.1f }, r * 0.22f, clr);
                dl->AddCircleFilled({ head.x + r * 0.42f, head.y - r * 0.1f }, r * 0.22f, clr);
            }

            if (g_cfg.snapline && hf) {
                dl->AddLine({ (float)g.width * 0.5f, (float)g.height }, { feet.x, feet.y }, shadow, 2.5f);
                dl->AddLine({ (float)g.width * 0.5f, (float)g.height }, { feet.x, feet.y }, clr, 1.2f);
            }

            if (g_cfg.distance) {
                vec2 anchor = hh ? vec2{ head.x, head.y - 14.f } : vec2{ feet.x, feet.y - 8.f };
                char buf[32];
                sprintf_s(buf, "%.0fm", a.dist);
                dl->AddText({ anchor.x + 1, anchor.y + 1 }, shadow, buf);
                dl->AddText({ anchor.x, anchor.y }, clr, buf);
            }

            if (g_cfg.trail) {
                auto it = g_trails.find(a.addr);
                if (it != g_trails.end()) {
                    for (size_t i = 1; i < it->second.size(); ++i) {
                        float k = 1.f - it->second[i].t / std::max(g_cfg.trail_time, 0.01f);
                        ImU32 tc = col(c, (int)(k * 160.f));
                        dl->AddLine({ it->second[i - 1].p.x, it->second[i - 1].p.y },
                                    { it->second[i].p.x, it->second[i].p.y }, tc, 1.2f + k);
                    }
                }
            }

            if (g_cfg.offscreen && !a.visible) {
                vec3 rel = norm3(sub3(a.world, g.cam_pos));
                float ang = atan2f(rel.x, rel.z) - atan2f(g.cam_fwd.x, g.cam_fwd.z);
                float radius = std::min(g.width, g.height) * 0.34f;
                vec2 pos{ center.x + sinf(ang) * radius, center.y - cosf(ang) * radius };
                float dir = ang - 1.5707963f;
                vec2 tip{ pos.x + cosf(dir) * 14.f, pos.y + sinf(dir) * 14.f };
                vec2 l{ pos.x + cosf(dir + 2.5f) * 12.f, pos.y + sinf(dir + 2.5f) * 12.f };
                vec2 r2{ pos.x + cosf(dir - 2.5f) * 12.f, pos.y + sinf(dir - 2.5f) * 12.f };
                dl->AddTriangleFilled({ tip.x, tip.y }, { l.x, l.y }, { r2.x, r2.y }, clr);
            }
        }
    }

    // ---------- Radar circular ----------
    if (g_cfg.radar) {
        const float R = 96.f;
        ImGui::SetNextWindowPos({ 20.f, 20.f }, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({ R * 2.f + 16.f, R * 2.f + 40.f }, ImGuiCond_FirstUseEver);
        ImGui::Begin("##radar", nullptr, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoCollapse |
                                        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBackground);
        ImVec2 org = ImGui::GetCursorScreenPos();
        vec2 c{ org.x + R + 8.f, org.y + R + 4.f };
        dl->AddCircleFilled({ c.x, c.y }, R, IM_COL32(8, 12, 18, 190), 64);
        dl->AddCircle({ c.x, c.y }, R, IM_COL32(120, 220, 255, 200), 64, 1.5f);
        dl->AddCircle({ c.x, c.y }, R * 0.5f, IM_COL32(120, 220, 255, 60), 64, 1.f);
        dl->AddLine({ c.x - R, c.y }, { c.x + R, c.y }, IM_COL32(120, 220, 255, 40), 1.f);
        dl->AddLine({ c.x, c.y - R }, { c.x, c.y + R }, IM_COL32(120, 220, 255, 40), 1.f);

        float camyaw = atan2f(g.cam_fwd.x, g.cam_fwd.z);
        for (auto& a : g.actors) {
            vec3 rel = sub3(a.world, g.cam_pos);
            float d = len3(rel) / 100.f;
            if (d > g_cfg.max_dist) continue;
            float s = sinf(-camyaw), co = cosf(-camyaw);
            float px = (rel.x * co - rel.z * s) * g_cfg.radar_zoom;
            float py = (rel.x * s + rel.z * co) * g_cfg.radar_zoom;
            float mag = sqrtf(px * px + py * py);
            if (mag > R - 4.f) { float k = (R - 4.f) / mag; px *= k; py *= k; }
            dl->AddCircleFilled({ c.x + px, c.y + py }, a.visible ? 3.5f : 2.5f,
                                a.visible ? col(g_cfg.color_vis) : col(g_cfg.color_inv));
        }
        dl->AddCircleFilled({ c.x, c.y }, 3.f, IM_COL32(255, 255, 255, 230));
        ImGui::Dummy({ R * 2.f, R * 2.f + 8.f });
        ImGui::End();
    }
}