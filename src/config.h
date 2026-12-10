#pragma once
#include <windows.h>

enum aim_mode { MODE_HOLD = 0, MODE_TOGGLE = 1, MODE_ALWAYS = 2 };

enum bone_id {
    BONE_HEAD = 0, BONE_NECK, BONE_CHEST, BONE_PELVIS,
    BONE_LHAND, BONE_RHAND, BONE_LFOOT, BONE_RFOOT, BONE_COUNT
};

struct s_cfg {
    bool  esp = true;
    bool  box = true;
    bool  skeleton = true;
    bool  skull = true;
    bool  snapline = true;
    bool  distance = true;
    bool  offscreen = true;
    bool  trail = true;
    bool  radar = true;
    bool  only_fov = false;
    float max_dist = 500.f;
    float fov_draw = 60.f;
    float color_vis[4] = { 0.20f, 1.00f, 0.45f, 1.00f };
    float color_inv[4] = { 1.00f, 0.35f, 0.20f, 1.00f };
    float radar_zoom = 0.45f;
    float trail_time = 0.35f;

    bool  aim = true;
    bool  bone_sel[BONE_COUNT] = { true, false, false, false, false, false, false, false };
    float aim_fov = 12.f;
    float smooth = 3.0f;
    int   mode = MODE_HOLD;
    int   key = VK_XBUTTON2;
    bool  aim_visible_only = true;
    bool  aim_draw_fov = true;

    bool  trigger = false;
    float trig_radius = 45.f;
    int   trig_delay = 25;
    int   trig_key = VK_MENU;

    void load();
    bool save();
    void sanitize();
};

extern s_cfg g_cfg;

