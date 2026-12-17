#include "game/math.hpp"

#include <algorithm>
#include <cmath>

namespace ritmada {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kRadToDeg = 180.0f / kPi;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kMaxWorldExtent = 65536.0f;

float wrap_yaw_deg(float yaw) {
    if (!std::isfinite(yaw)) {
        return 0.0f;
    }
    yaw = std::fmod(yaw, 360.0f);
    if (yaw > 180.0f) {
        yaw -= 360.0f;
    } else if (yaw < -180.0f) {
        yaw += 360.0f;
    }
    return yaw;
}

} // namespace

bool Vec2::is_finite() const {
    return std::isfinite(x) && std::isfinite(y);
}

Vec3 Vec3::operator+(const Vec3& rhs) const {
    return Vec3{x + rhs.x, y + rhs.y, z + rhs.z};
}

Vec3 Vec3::operator-(const Vec3& rhs) const {
    return Vec3{x - rhs.x, y - rhs.y, z - rhs.z};
}

Vec3 Vec3::operator*(float scalar) const {
    return Vec3{x * scalar, y * scalar, z * scalar};
}

float Vec3::length() const {
    return std::sqrt(x * x + y * y + z * z);
}

float Vec3::distance_to(const Vec3& rhs) const {
    return (*this - rhs).length();
}

bool Vec3::is_finite() const {
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
}

bool QAngle::is_finite() const {
    return std::isfinite(pitch) && std::isfinite(yaw) && std::isfinite(roll);
}

bool Mat4x4::is_finite() const {
    for (float v : m) {
        if (!std::isfinite(v)) {
            return false;
        }
    }
    return true;
}

bool is_plausible_world_pos(const Vec3& p) {
    if (!p.is_finite()) {
        return false;
    }
    return std::fabs(p.x) <= kMaxWorldExtent &&
           std::fabs(p.y) <= kMaxWorldExtent &&
           std::fabs(p.z) <= kMaxWorldExtent;
}

std::optional<Vec2> world_to_screen(
    const Vec3& world,
    const Mat4x4& view_matrix,
    float viewport_w,
    float viewport_h
) {
    if (!world.is_finite() || !view_matrix.is_finite()) {
        return std::nullopt;
    }
    if (!std::isfinite(viewport_w) || !std::isfinite(viewport_h) ||
        viewport_w <= 0.0f || viewport_h <= 0.0f) {
        return std::nullopt;
    }

    const float* m = view_matrix.m;
    const float w = m[12] * world.x + m[13] * world.y + m[14] * world.z + m[15];
    if (!std::isfinite(w) || w <= 0.001f) {
        return std::nullopt;
    }

    const float inv_w = 1.0f / w;
    const float ndc_x = (m[0] * world.x + m[1] * world.y + m[2] * world.z + m[3]) * inv_w;
    const float ndc_y = (m[4] * world.x + m[5] * world.y + m[6] * world.z + m[7]) * inv_w;

    const float sx = (viewport_w * 0.5f) * (1.0f + ndc_x);
    const float sy = (viewport_h * 0.5f) * (1.0f - ndc_y);
    if (!std::isfinite(sx) || !std::isfinite(sy)) {
        return std::nullopt;
    }

    return Vec2{sx, sy};
}

QAngle normalize_angles(QAngle a) {
    if (!std::isfinite(a.pitch)) {
        a.pitch = 0.0f;
    }
    a.pitch = std::clamp(a.pitch, -89.0f, 89.0f);
    a.yaw = wrap_yaw_deg(a.yaw);
    a.roll = 0.0f;
    return a;
}

QAngle calc_angle(const Vec3& src, const Vec3& dst) {
    const Vec3 delta = dst - src;
    if (!delta.is_finite()) {
        return QAngle{};
    }
    const float hyp = std::hypot(delta.x, delta.y);
    const float pitch = -std::atan2(delta.z, hyp) * kRadToDeg;
    const float yaw = std::atan2(delta.y, delta.x) * kRadToDeg;
    return normalize_angles(QAngle{pitch, yaw, 0.0f});
}

float angle_fov_degrees(const QAngle& current, const QAngle& target) {
    const QAngle cur = normalize_angles(current);
    const QAngle tgt = normalize_angles(target);
    const float dp = tgt.pitch - cur.pitch;
    const float dy = wrap_yaw_deg(tgt.yaw - cur.yaw);
    return std::hypot(dp, dy);
}

QAngle smooth_angle_step(
    const QAngle& current,
    const QAngle& target,
    float smooth_factor
) {
    const QAngle cur = normalize_angles(current);
    const QAngle tgt = normalize_angles(target);
    if (!std::isfinite(smooth_factor) || smooth_factor <= 1.0f) {
        return tgt;
    }

    const float dp = tgt.pitch - cur.pitch;
    const float dy = wrap_yaw_deg(tgt.yaw - cur.yaw);

    return normalize_angles(QAngle{
        cur.pitch + dp / smooth_factor,
        cur.yaw + dy / smooth_factor,
        0.0f
    });
}

QAngle humanized_aim_step(
    const QAngle& current,
    const QAngle& target,
    float smooth_factor,
    float deadzone_deg,
    float max_step_deg
) {
    const QAngle cur = normalize_angles(current);
    const QAngle tgt = normalize_angles(target);

    const float dp = tgt.pitch - cur.pitch;
    const float dy = wrap_yaw_deg(tgt.yaw - cur.yaw);
    const float dist = std::sqrt(dp * dp + dy * dy);
    const float dz = std::isfinite(deadzone_deg) ? std::max(0.0f, deadzone_deg) : 0.0f;

    if (!std::isfinite(dist) || dist <= dz) {
        return cur;
    }

    const float s = std::isfinite(smooth_factor) ? std::max(1.0f, smooth_factor) : 1.0f;
    const float t = 1.0f / s;
    float step_p = dp * t;
    float step_y = dy * t;

    const float step_mag = std::sqrt(step_p * step_p + step_y * step_y);
    if (std::isfinite(max_step_deg) && max_step_deg > 0.0f && step_mag > max_step_deg) {
        const float scale = max_step_deg / step_mag;
        step_p *= scale;
        step_y *= scale;
    }

    return normalize_angles(QAngle{cur.pitch + step_p, cur.yaw + step_y, 0.0f});
}

Vec2 world_to_radar(
    const Vec3& local_pos,
    float local_yaw_deg,
    const Vec3& target_pos,
    float radar_range_units,
    float radar_radius_px,
    bool& out_clamped
) {
    out_clamped = false;
    if (!local_pos.is_finite() || !target_pos.is_finite() ||
        !std::isfinite(local_yaw_deg) ||
        !std::isfinite(radar_range_units) || radar_range_units <= 0.0f ||
        !std::isfinite(radar_radius_px) || radar_radius_px <= 0.0f) {
        return Vec2{0.0f, 0.0f};
    }

    const float dx = target_pos.x - local_pos.x;
    const float dy = target_pos.y - local_pos.y;

    const float yaw_rad = local_yaw_deg * kDegToRad;
    const float cos_y = std::cos(yaw_rad);
    const float sin_y = std::sin(yaw_rad);

    // Forward vector in XY is (cos_y, sin_y); right vector is (sin_y, -cos_y).
    const float forward = dx * cos_y + dy * sin_y;
    const float right = dx * sin_y - dy * cos_y;

    const float scale = radar_radius_px / radar_range_units;
    float rx = right * scale;
    float ry = -forward * scale;

    const float dist_px = std::hypot(rx, ry);
    if (dist_px > radar_radius_px && dist_px > 0.0f) {
        const float clamp_scale = radar_radius_px / dist_px;
        rx *= clamp_scale;
        ry *= clamp_scale;
        out_clamped = true;
    }

    return Vec2{rx, ry};
}

bool ray_intersects_sphere(
    const Vec3& ray_origin,
    const Vec3& ray_end,
    const Vec3& sphere_center,
    float sphere_radius
) {
    if (!ray_origin.is_finite() || !ray_end.is_finite() || !sphere_center.is_finite() ||
        !std::isfinite(sphere_radius) || sphere_radius < 0.0f) {
        return false;
    }

    const Vec3 d = ray_end - ray_origin;
    const float len_sq = d.x * d.x + d.y * d.y + d.z * d.z;
    const float r_sq = sphere_radius * sphere_radius;

    if (len_sq <= 1e-8f) {
        const Vec3 diff = sphere_center - ray_origin;
        return (diff.x * diff.x + diff.y * diff.y + diff.z * diff.z) <= r_sq;
    }

    const Vec3 to_center = sphere_center - ray_origin;
    float t = (to_center.x * d.x + to_center.y * d.y + to_center.z * d.z) / len_sq;
    t = std::clamp(t, 0.0f, 1.0f);

    const Vec3 closest = ray_origin + d * t;
    const Vec3 diff = sphere_center - closest;
    const float dist_sq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
    return dist_sq <= r_sq;
}

Vec3 angle_to_forward(const QAngle& angles) {
    if (!angles.is_finite()) {
        return Vec3{0.0f, 0.0f, 0.0f};
    }

    const float pitch_rad = angles.pitch * kDegToRad;
    const float yaw_rad = angles.yaw * kDegToRad;
    const float cp = std::cos(pitch_rad);
    const float sp = std::sin(pitch_rad);
    const float cy = std::cos(yaw_rad);
    const float sy = std::sin(yaw_rad);

    return Vec3{cp * cy, cp * sy, -sp};
}

} // namespace ritmada
