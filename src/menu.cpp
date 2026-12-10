#include "menu.h"
#include "config.h"
#include "features.h"
#include "imgui.h"

s_menu_rect g_menu_rect;

static const char* kBoneNames[BONE_COUNT] = { "Cabeca", "Pescoco", "Peito", "Pelvis", "Mao E", "Mao D", "Pe E", "Pe D" };
static const char* kModes[] = { "Hold", "Toggle", "Always" };
static const char* kKeys[] = { "Botao direito", "Botao esquerdo", "Shift", "Alt", "X1", "X2" };
static const int kVk[] = { VK_RBUTTON, VK_LBUTTON, VK_SHIFT, VK_MENU, VK_XBUTTON1, VK_XBUTTON2 };

void draw_menu(c_game& g, bool& open, bool& attached) {
    g_menu_rect = s_menu_rect{};
    if (!open) return;

    static DWORD status_at = 0;
    static bool  status_ok = true;

    ImGui::SetNextWindowPos({ ImGui::GetIO().DisplaySize.x * 0.5f, ImGui::GetIO().DisplaySize.y * 0.5f },
                            ImGuiCond_FirstUseEver, { 0.5f, 0.5f });
    ImGui::SetNextWindowSize({ 460, 580 }, ImGuiCond_FirstUseEver);
    ImGui::Begin("BloodStrike External", &open);

    if (!ImGui::IsWindowCollapsed()) {
        ImVec2 wp = ImGui::GetWindowPos();
        ImVec2 ws = ImGui::GetWindowSize();
        g_menu_rect = s_menu_rect{ wp.x, wp.y, ws.x, ws.y };
    } else {
        ImVec2 wp = ImGui::GetWindowPos();
        g_menu_rect = s_menu_rect{ wp.x, wp.y, 460.f, 32.f };
    }

    ImGui::TextColored({ 0.4f, 1.f, 0.6f, 1.f }, "World: %s   Atores: %d", g.world ? "ok" : "---", (int)g.actors.size());
    ImGui::TextDisabled("INSERT fecha - F3 solta o mouse na marra");
    ImGui::Separator();

    if (ImGui::CollapsingHeader("ESP / Visuals", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Ativar ESP", &g_cfg.esp);
        ImGui::Checkbox("Caixas", &g_cfg.box);  ImGui::SameLine();
        ImGui::Checkbox("Esqueleto", &g_cfg.skeleton); ImGui::SameLine();
        ImGui::Checkbox("Cranio", &g_cfg.skull);
        ImGui::Checkbox("Snap lines", &g_cfg.snapline); ImGui::SameLine();
        ImGui::Checkbox("Distancia", &g_cfg.distance);
        ImGui::Checkbox("Setas fora do FOV", &g_cfg.offscreen); ImGui::SameLine();
        ImGui::Checkbox("Motion trail", &g_cfg.trail);
        ImGui::Checkbox("Radar circular", &g_cfg.radar);
        ImGui::Checkbox("So dentro do FOV", &g_cfg.only_fov);
        ImGui::SliderFloat("Distancia max (m)", &g_cfg.max_dist, 50.f, 1500.f, "%.0f");
        ImGui::SliderFloat("FOV de desenho", &g_cfg.fov_draw, 5.f, 120.f, "%.0f");
        ImGui::SliderFloat("Zoom radar", &g_cfg.radar_zoom, 0.1f, 1.5f, "%.2f");
        ImGui::SliderFloat("Duracao trail", &g_cfg.trail_time, 0.05f, 1.5f, "%.2fs");
        ImGui::ColorEdit4("Cor visivel", g_cfg.color_vis, ImGuiColorEditFlags_NoInputs);
        ImGui::ColorEdit4("Cor fora de vista", g_cfg.color_inv, ImGuiColorEditFlags_NoInputs);
    }

    if (ImGui::CollapsingHeader("Aimbot", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Ativar aimbot", &g_cfg.aim);
        ImGui::SliderFloat("FOV aim", &g_cfg.aim_fov, 1.f, 90.f, "%.0f");
        ImGui::SliderFloat("Smoothing", &g_cfg.smooth, 1.0f, 10.0f, "%.2f");
        ImGui::Combo("Modo", &g_cfg.mode, kModes, IM_ARRAYSIZE(kModes));
        int ki = 0;
        for (int i = 0; i < IM_ARRAYSIZE(kVk); ++i) if (kVk[i] == g_cfg.key) ki = i;
        if (ImGui::Combo("Tecla", &ki, kKeys, IM_ARRAYSIZE(kVk))) g_cfg.key = kVk[ki];
        ImGui::Checkbox("So alvos visiveis", &g_cfg.aim_visible_only);
        ImGui::Checkbox("Desenhar circulo do FOV", &g_cfg.aim_draw_fov);
        ImGui::Text("Ossos:");
        for (int i = 0; i < BONE_COUNT; ++i) {
            ImGui::Checkbox(kBoneNames[i], &g_cfg.bone_sel[i]);
            if (i % 4 != 3) ImGui::SameLine();
        }
    }

    if (ImGui::CollapsingHeader("Triggerbot", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Ativar triggerbot", &g_cfg.trigger);
        ImGui::SliderFloat("Alcance (px)", &g_cfg.trig_radius, 5.f, 200.f, "%.0f");
        ImGui::SliderInt("Delay (ms)", &g_cfg.trig_delay, 0, 200);
        int ti = 0;
        for (int i = 0; i < IM_ARRAYSIZE(kVk); ++i) if (kVk[i] == g_cfg.trig_key) ti = i;
        if (ImGui::Combo("Tecla trigger", &ti, kKeys, IM_ARRAYSIZE(kVk))) g_cfg.trig_key = kVk[ti];
        ImGui::TextDisabled("Clica quando a cabeca entra no alcance.");
    }

    ImGui::Separator();
    if (ImGui::Button("Salvar config")) { status_ok = g_cfg.save(); status_at = GetTickCount(); }
    ImGui::SameLine();
    if (ImGui::Button("Recarregar")) { g_cfg.load(); status_at = 0; }

    if (status_at && GetTickCount() - status_at < 3000) {
        ImGui::SameLine();
        if (status_ok) ImGui::TextColored({ 0.4f, 1.f, 0.5f, 1.f }, "salvo");
        else           ImGui::TextColored({ 1.f, 0.4f, 0.4f, 1.f }, "falha ao salvar");
    }
    if (!attached) { ImGui::SameLine(); ImGui::TextColored({ 1,0.4f,0.4f,1 }, "aguardando processo..."); }

    ImGui::End();
}
