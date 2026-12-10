#include "config.h"
#include <cstdio>
#include <cstdlib>
#include <string>

s_cfg g_cfg;

static std::string g_ini;

static const std::string& ini_path() {
    if (!g_ini.empty()) return g_ini;
    char buf[MAX_PATH]{};
    GetModuleFileNameA(nullptr, buf, MAX_PATH);
    std::string p = buf;
    size_t s = p.find_last_of("\\/");
    p = (s == std::string::npos) ? std::string() : p.substr(0, s + 1);
    g_ini = p + "bsx.ini";
    return g_ini;
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static int   clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static bool get_bool(const char* key, bool def) {
    char buf[16]{};
    GetPrivateProfileStringA("cfg", key, def ? "1" : "0", buf, sizeof(buf), ini_path().c_str());
    return atoi(buf) != 0;
}
static float get_float(const char* key, float def) {
    char buf[64]{};
    if (!GetPrivateProfileStringA("cfg", key, "", buf, sizeof(buf), ini_path().c_str()) || !buf[0]) return def;
    char* end = nullptr;
    float v = (float)strtod(buf, &end);
    if (end == buf) return def;
    return v;
}
static int get_int(const char* key, int def) {
    char buf[64]{};
    if (!GetPrivateProfileStringA("cfg", key, "", buf, sizeof(buf), ini_path().c_str()) || !buf[0]) return def;
    char* end = nullptr;
    long v = strtol(buf, &end, 10);
    if (end == buf) return def;
    return (int)v;
}

static bool set_b(const char* k, bool v) {
    return WritePrivateProfileStringA("cfg", k, v ? "1" : "0", ini_path().c_str()) != 0;
}
static bool set_f(const char* k, float v) {
    char b[64]; sprintf_s(b, "%.4f", v);
    return WritePrivateProfileStringA("cfg", k, b, ini_path().c_str()) != 0;
}
static bool set_i(const char* k, int v) {
    char b[32]; sprintf_s(b, "%d", v);
    return WritePrivateProfileStringA("cfg", k, b, ini_path().c_str()) != 0;
}

void s_cfg::sanitize() {
    max_dist    = clampf(max_dist, 50.f, 1500.f);
    fov_draw    = clampf(fov_draw, 5.f, 120.f);
    radar_zoom  = clampf(radar_zoom, 0.1f, 1.5f);
    trail_time  = clampf(trail_time, 0.05f, 1.5f);
    aim_fov     = clampf(aim_fov, 1.f, 90.f);
    smooth      = clampf(smooth, 1.f, 10.f);
    trig_radius = clampf(trig_radius, 5.f, 200.f);
    trig_delay  = clampi(trig_delay, 0, 200);
    mode        = clampi(mode, MODE_HOLD, MODE_ALWAYS);
    if (key < 1 || key > 0xFF) key = VK_XBUTTON2;
    if (trig_key < 1 || trig_key > 0xFF) trig_key = VK_MENU;
    for (int i = 0; i < 4; ++i) {
        color_vis[i] = clampf(color_vis[i], 0.f, 1.f);
        color_inv[i] = clampf(color_inv[i], 0.f, 1.f);
    }
}

void s_cfg::load() {
    esp         = get_bool("esp", esp);
    box         = get_bool("box", box);
    skeleton    = get_bool("skeleton", skeleton);
    skull       = get_bool("skull", skull);
    snapline    = get_bool("snapline", snapline);
    distance    = get_bool("distance", distance);
    offscreen   = get_bool("offscreen", offscreen);
    trail       = get_bool("trail", trail);
    radar       = get_bool("radar", radar);
    only_fov    = get_bool("only_fov", only_fov);
    max_dist    = get_float("max_dist", max_dist);
    fov_draw    = get_float("fov_draw", fov_draw);
    radar_zoom  = get_float("radar_zoom", radar_zoom);
    trail_time  = get_float("trail_time", trail_time);

    aim         = get_bool("aim", aim);
    aim_fov     = get_float("aim_fov", aim_fov);
    smooth      = get_float("smooth", smooth);
    mode        = get_int("mode", mode);
    key         = get_int("key", key);
    aim_visible_only = get_bool("aim_vis", aim_visible_only);
    aim_draw_fov = get_bool("aim_draw_fov", aim_draw_fov);

    trigger     = get_bool("trigger", trigger);
    trig_radius = get_float("trig_radius", trig_radius);
    trig_delay  = get_int("trig_delay", trig_delay);
    trig_key    = get_int("trig_key", trig_key);

    color_vis[0] = get_float("cv_r", color_vis[0]);
    color_vis[1] = get_float("cv_g", color_vis[1]);
    color_vis[2] = get_float("cv_b", color_vis[2]);
    color_vis[3] = get_float("cv_a", color_vis[3]);
    color_inv[0] = get_float("ci_r", color_inv[0]);
    color_inv[1] = get_float("ci_g", color_inv[1]);
    color_inv[2] = get_float("ci_b", color_inv[2]);
    color_inv[3] = get_float("ci_a", color_inv[3]);

    for (int i = 0; i < BONE_COUNT; ++i) {
        char k[16]; sprintf_s(k, "bone%d", i);
        bone_sel[i] = get_bool(k, bone_sel[i]);
    }

    sanitize();
}

bool s_cfg::save() {
    bool ok = true;
    ok &= set_b("esp", esp); ok &= set_b("box", box); ok &= set_b("skeleton", skeleton);
    ok &= set_b("skull", skull); ok &= set_b("snapline", snapline); ok &= set_b("distance", distance);
    ok &= set_b("offscreen", offscreen); ok &= set_b("trail", trail); ok &= set_b("radar", radar);
    ok &= set_b("only_fov", only_fov);
    ok &= set_f("max_dist", max_dist); ok &= set_f("fov_draw", fov_draw);
    ok &= set_f("radar_zoom", radar_zoom); ok &= set_f("trail_time", trail_time);

    ok &= set_b("aim", aim); ok &= set_f("aim_fov", aim_fov); ok &= set_f("smooth", smooth);
    ok &= set_i("mode", mode); ok &= set_i("key", key);
    ok &= set_b("aim_vis", aim_visible_only); ok &= set_b("aim_draw_fov", aim_draw_fov);

    ok &= set_b("trigger", trigger); ok &= set_f("trig_radius", trig_radius);
    ok &= set_i("trig_delay", trig_delay); ok &= set_i("trig_key", trig_key);

    ok &= set_f("cv_r", color_vis[0]); ok &= set_f("cv_g", color_vis[1]);
    ok &= set_f("cv_b", color_vis[2]); ok &= set_f("cv_a", color_vis[3]);
    ok &= set_f("ci_r", color_inv[0]); ok &= set_f("ci_g", color_inv[1]);
    ok &= set_f("ci_b", color_inv[2]); ok &= set_f("ci_a", color_inv[3]);

    for (int i = 0; i < BONE_COUNT; ++i) { char k[16]; sprintf_s(k, "bone%d", i); ok &= set_b(k, bone_sel[i]); }

    if (ok) {
        char buf[8]{};
        ok &= GetPrivateProfileStringA("cfg", "esp", "", buf, sizeof(buf), ini_path().c_str()) != 0;
    }
    return ok;
}
