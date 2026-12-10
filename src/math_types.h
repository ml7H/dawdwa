#pragma once
#include <cmath>
#include <cstdint>

struct vec2 {
    float x{}, y{};
    float& operator[](int i) { return (&x)[i]; }
    float  operator[](int i) const { return (&x)[i]; }
};

struct vec3 {
    float x{}, y{}, z{};
    float& operator[](int i) { return (&x)[i]; }
    float  operator[](int i) const { return (&x)[i]; }
};

struct matrix { float m[4][4]{}; float* operator[](int i) { return m[i]; } };

inline vec3 operator-(const vec3& a, const vec3& b) { return { a.x-b.x, a.y-b.y, a.z-b.z }; }
inline vec3 operator+(const vec3& a, const vec3& b) { return { a.x+b.x, a.y+b.y, a.z+b.z }; }
inline vec3 operator*(const vec3& a, float s) { return { a.x*s, a.y*s, a.z*s }; }

inline bool finite3(const vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
inline vec3 sub3(const vec3& a, const vec3& b) { return a - b; }
inline float dot3(const vec3& a, const vec3& b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline float len3(const vec3& v) { return std::sqrt(dot3(v, v)); }
inline vec3 norm3(const vec3& v) { float l = len3(v); if (l <= 0.0001f) return {}; return v * (1.0f / l); }
inline float dist2d(const vec2& a, const vec2& b) { float dx = a.x-b.x, dy = a.y-b.y; return std::sqrt(dx*dx + dy*dy); }
