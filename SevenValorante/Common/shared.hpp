#pragma once
#include <windows.h>
#include <iostream>
#include <vector>
#include <string>
#include <cmath>

struct Vector3 {
    float x, y, z;
    Vector3 operator-(const Vector3& v) { return {x - v.x, y - v.y, z - v.z}; }
    Vector3 operator+(const Vector3& v) { return {x + v.x, y + v.y, z + v.z}; }
    float Distance(const Vector3& v) { return sqrt(pow(x - v.x, 2) + pow(y - v.y, 2) + pow(z - v.z, 2)); }
};

struct Config {
    bool esp_box = false, esp_skeleton = false, esp_name = false, esp_hp = false;
    bool aimbot_enabled = false, trigger_enabled = false;
    float aim_fov = 90.0f, aim_smoothing = 1.0f;
    float color_accent[4] = { 0.4f, 0.2f, 0.9f, 1.0f };
};
extern Config g_Config;
