#pragma once
#include <cmath>

#define D2R(x) ((x) * 0.017453292519943295f)

struct Vec3 { float x = 0, y = 0, z = 0; };
struct Vec2 { float x = 0, y = 0; };
struct Rot  { float pitch = 0, yaw = 0, roll = 0; };

inline Vec3 operator-(const Vec3& a, const Vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline Vec3 operator+(const Vec3& a, const Vec3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec3 operator*(const Vec3& a, float s)          { return { a.x * s, a.y * s, a.z * s }; }
inline float Dot(const Vec3& a, const Vec3& b)         { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline void GetAxes(const Rot& r, Vec3& X, Vec3& Y, Vec3& Z) {
    const float sp = sinf(D2R(r.pitch)), cp = cosf(D2R(r.pitch));
    const float sy = sinf(D2R(r.yaw)),   cy = cosf(D2R(r.yaw));
    const float sr = sinf(D2R(r.roll)),  cr = cosf(D2R(r.roll));
    X = { cp * cy, cp * sy, sp };
    Y = { sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp };
    Z = { -(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp };
}

inline bool WorldToScreen(const Vec3& world, Vec2& out, const Vec3& cam,
                          const Rot& rot, float fovDeg, int w, int h) {
    if (w <= 0 || h <= 0 || fovDeg <= 1.0f) return false;
    Vec3 X, Y, Z;
    GetAxes(rot, X, Y, Z);
    const Vec3 d = world - cam;
    const float px = Dot(d, X), py = Dot(d, Y), pz = Dot(d, Z);
    if (pz < 1.0f) return false;
    const float tanHalf = tanf(D2R(fovDeg) * 0.5f);
    const float aspect  = (float)w / (float)h;
    out.x = (w * 0.5f) * (1.0f + px / (tanHalf * aspect * pz));
    out.y = (h * 0.5f) * (1.0f - py / (tanHalf * pz));
    return true;
}

inline float Dist2D(const Vec2& a, const Vec2& b) {
    const float dx = a.x - b.x, dy = a.y - b.y;
    return sqrtf(dx * dx + dy * dy);
}

inline Vec3 ApplyTransform(const Vec3& local, const float* quat, const Vec3& trans, const Vec3& scale) {
    const float x = quat[0], y = quat[1], z = quat[2], w = quat[3];
    const Vec3 s{ local.x * scale.x, local.y * scale.y, local.z * scale.z };
    const float ix =  w * s.x + y * s.z - z * s.y;
    const float iy =  w * s.y + z * s.x - x * s.z;
    const float iz =  w * s.z + x * s.y - y * s.x;
    const float iw = -x * s.x - y * s.y - z * s.z;
    return { ix * w + iw * -x + iy * -z - iz * -y + trans.x,
             iy * w + iw * -y + iz * -x - ix * -z + trans.y,
             iz * w + iw * -z + ix * -y - iy * -x + trans.z };
}