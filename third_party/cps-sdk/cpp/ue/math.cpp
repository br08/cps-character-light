#include "math.hpp"
#include <algorithm>

namespace cps::math {
// Same range as FRotator::NormalizeAxis: (-180, 180].
float normalize_angle(float d) {
    d = std::fmod(d, 360.f);
    if (d > 180.f)
        d -= 360.f;
    else if (d <= -180.f)
        d += 360.f;
    return d;
}

float shortest_delta(float from, float to) {
    return normalize_angle(to - from);
}

Vec3 forward(Rot r) {
    float cp = std::cos(radians(r.pitch)), sp = std::sin(radians(r.pitch)), cy = std::cos(radians(r.yaw)),
          sy = std::sin(radians(r.yaw));
    return {cp * cy, cp * sy, sp};
}

Vec3 right(Rot r) {
    return rotate(to_quat(r), {0, 1, 0});
}

Vec3 up(Rot r) {
    return rotate(to_quat(r), {0, 0, 1});
}

Rot look_rotation(Vec3 d) {
    float horizontal = std::sqrt(d.x * d.x + d.y * d.y);
    return {degrees(std::atan2(d.z, horizontal)), degrees(std::atan2(d.y, d.x)), 0};
}

// Matches FRotator::Quaternion() in UE 4.26.
Quat to_quat(Rot r) {
    float sp = std::sin(radians(r.pitch) * .5f), cp = std::cos(radians(r.pitch) * .5f);
    float sy = std::sin(radians(r.yaw) * .5f), cy = std::cos(radians(r.yaw) * .5f);
    float sr = std::sin(radians(r.roll) * .5f), cr = std::cos(radians(r.roll) * .5f);
    return {cr * sp * sy - sr * cp * cy, -cr * sp * cy - sr * cp * sy, cr * cp * sy - sr * sp * cy,
            cr * cp * cy + sr * sp * sy};
}

// Matches FQuat::Rotator() in UE 4.26, including the gimbal-lock handling.
Rot to_rot(Quat q) {
    float singularity = q.z * q.x - q.w * q.y;
    float yaw_y = 2.f * (q.w * q.z + q.x * q.y), yaw_x = 1.f - 2.f * (q.y * q.y + q.z * q.z);
    constexpr float threshold = .4999995f;
    Rot r;
    if (singularity < -threshold) {
        r.pitch = -90.f;
        r.yaw = degrees(std::atan2(yaw_y, yaw_x));
        r.roll = normalize_angle(-r.yaw - 2.f * degrees(std::atan2(q.x, q.w)));
    } else if (singularity > threshold) {
        r.pitch = 90.f;
        r.yaw = degrees(std::atan2(yaw_y, yaw_x));
        r.roll = normalize_angle(r.yaw - 2.f * degrees(std::atan2(q.x, q.w)));
    } else {
        r.pitch = degrees(std::asin(std::clamp(2.f * singularity, -1.f, 1.f)));
        r.yaw = degrees(std::atan2(yaw_y, yaw_x));
        r.roll = degrees(std::atan2(-2.f * (q.w * q.x + q.y * q.z), 1.f - 2.f * (q.x * q.x + q.y * q.y)));
    }
    return r;
}

Quat multiply(Quat a, Quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

Quat inverse(Quat q) {
    return {-q.x, -q.y, -q.z, q.w};
}

Vec3 rotate(Quat q, Vec3 v) {
    Vec3 u{q.x, q.y, q.z};
    Vec3 t{2.f * (u.y * v.z - u.z * v.y), 2.f * (u.z * v.x - u.x * v.z), 2.f * (u.x * v.y - u.y * v.x)};
    Vec3 c{u.y * t.z - u.z * t.y, u.z * t.x - u.x * t.z, u.x * t.y - u.y * t.x};
    return v + t * q.w + c;
}

Xform compose(const Xform& a, const Xform& b) {
    Xform out;
    out.rotation = multiply(b.rotation, a.rotation);
    Vec3 scaled{a.translation.x * b.scale.x, a.translation.y * b.scale.y, a.translation.z * b.scale.z};
    out.translation = rotate(b.rotation, scaled) + b.translation;
    out.scale = {a.scale.x * b.scale.x, a.scale.y * b.scale.y, a.scale.z * b.scale.z};
    return out;
}

Vec3 transform_point(const Xform& t, Vec3 p) {
    return rotate(t.rotation, {p.x * t.scale.x, p.y * t.scale.y, p.z * t.scale.z}) + t.translation;
}

float smooth(float current, float target, float half_life, float dt) {
    if (half_life <= 0)
        return target;
    return target + (current - target) * std::exp2(-dt / half_life);
}

float smooth_angle(float current, float target, float half_life, float dt) {
    float delta = shortest_delta(current, target);
    return half_life <= 0 ? target : current + delta * (1.f - std::exp2(-dt / half_life));
}

float focal_length_for_fov(float fov, float sensor) {
    return sensor / (2.f * std::tan(radians(std::clamp(fov, 1.f, 170.f)) * .5f));
}

float fov_for_focal_length(float focal, float sensor) {
    return degrees(2.f * std::atan(sensor / (2.f * std::max(focal, .1f))));
}
} // namespace cps::math
