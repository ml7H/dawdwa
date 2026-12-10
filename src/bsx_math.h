#pragma once
#include <cmath>

struct vec2 { float x, y; };
struct vec3 { float x, y, z; };

struct matrix { float m[4][4]; };

inline float len3(const vec3& v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }
inline vec3 sub3(const vec3& a, const vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline vec3 scale3(const vec3& v, float s) { return { v.x * s, v.y * s, v.z * s }; }
inline vec3 norm3(vec3 v) { float l = len3(v); return l > 0.0001f ? vec3{ v.x / l, v.y / l, v.z / l } : vec3{ 0, 0, 0 }; }
inline bool finite3(const vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

inline float dist2d(const vec2& a, const vec2& b) { float dx = a.x - b.x, dy = a.y - b.y; return sqrtf(dx * dx + dy * dy); }
