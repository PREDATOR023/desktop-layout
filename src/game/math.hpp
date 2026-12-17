#pragma once

#include <optional>

namespace ritmada {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    bool is_finite() const;
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vec3 operator+(const Vec3& rhs) const;
    Vec3 operator-(const Vec3& rhs) const;
    Vec3 operator*(float scalar) const;
    float length() const;
    float distance_to(const Vec3& rhs) const;
    bool is_finite() const;
};

inline Vec3 operator*(float scalar, const Vec3& v) {
    return v * scalar;
}

struct QAngle {
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;

    bool is_finite() const;
};

struct Mat4x4 {
    float m[16] = {};

    bool is_finite() const;
};

bool is_plausible_world_pos(const Vec3& p);

std::optional<Vec2> world_to_screen(
    const Vec3& world,
    const Mat4x4& view_matrix,
    float viewport_w,
    float viewport_h
);

QAngle normalize_angles(QAngle a);

QAngle calc_angle(const Vec3& src, const Vec3& dst);

float angle_fov_degrees(const QAngle& current, const QAngle& target);

QAngle smooth_angle_step(
    const QAngle& current,
    const QAngle& target,
    float smooth_factor
);

QAngle humanized_aim_step(
    const QAngle& current,
    const QAngle& target,
    float smooth_factor,
    float deadzone_deg,
    float max_step_deg
);

Vec2 world_to_radar(
    const Vec3& local_pos,
    float local_yaw_deg,
    const Vec3& target_pos,
    float radar_range_units,
    float radar_radius_px,
    bool& out_clamped
);

bool ray_intersects_sphere(
    const Vec3& ray_origin,
    const Vec3& ray_end,
    const Vec3& sphere_center,
    float sphere_radius
);

Vec3 angle_to_forward(const QAngle& angles);

} // namespace ritmada
