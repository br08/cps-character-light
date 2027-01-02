#pragma once
// Unreal-convention math (left-handed, X forward, Y right, Z up, rotators in degrees).
#include <cmath>

namespace cps::math {
constexpr float pi = 3.14159265358979f;

inline float radians(float d) {
    return d * pi / 180.f;
}

inline float degrees(float r) {
    return r * 180.f / pi;
}

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

struct Rot {
    float pitch = 0, yaw = 0, roll = 0;
};

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
};

struct Xform {
    Quat rotation;
    Vec3 translation;
    Vec3 scale{1, 1, 1};
};

inline Vec3 operator+(Vec3 a, Vec3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

inline Vec3 operator-(Vec3 a, Vec3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

inline Vec3 operator*(Vec3 a, float s) {
    return {a.x * s, a.y * s, a.z * s};
}

inline float dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline float length(Vec3 a) {
    return std::sqrt(dot(a, a));
}

float normalize_angle(float degrees);
float shortest_delta(float from, float to);
Vec3 forward(Rot);
Vec3 right(Rot);
Vec3 up(Rot);
Rot look_rotation(Vec3 direction);
Quat to_quat(Rot);
Rot to_rot(Quat);
Quat multiply(Quat a, Quat b);
Vec3 rotate(Quat, Vec3);
Quat inverse(Quat);
// Unreal FTransform composition: child * parent.
Xform compose(const Xform& child, const Xform& parent);
Vec3 transform_point(const Xform&, Vec3);
// Frame-rate independent; half_life in seconds.
float smooth(float current, float target, float half_life, float dt);
float smooth_angle(float current, float target, float half_life, float dt);
float focal_length_for_fov(float fov_degrees, float sensor_width = 36.f);
float fov_for_focal_length(float focal_mm, float sensor_width = 36.f);
} // namespace cps::math
