#include "features/rage_controller.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

namespace ritmada {

namespace {

constexpr float kCs2YawPerCount = 0.022f;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr std::uint32_t kFlOnGround = (1u << 0);

bool is_sniper_weapon(std::uint16_t weapon_id) {
    return weapon_id == 9 ||   // AWP
           weapon_id == 40 ||  // SSG 08
           weapon_id == 11 ||  // G3SG1
           weapon_id == 38;    // SCAR-20
}

bool is_line_blocked_by_smoke(const FrameSnapshot& snap, const Vec3& start, const Vec3& end) {
    constexpr float kSmokeRadius = 144.0f;
    for (const WorldEntity& ent : snap.world_entities) {
        if (ent.kind != WorldEntityKind::SmokeCloud || !is_plausible_world_pos(ent.origin)) {
            continue;
        }
        if (ray_intersects_sphere(start, end, ent.origin, kSmokeRadius)) {
            return true;
        }
    }
    return false;
}

Vec3 resolve_hitbox_pos(const PlayerEntity& p, int bone_id, float head_z_offset) {
    Vec3 pos{};
    if (p.bones_valid && bone_id >= 0 && static_cast<std::size_t>(bone_id) < kBoneCount &&
        is_plausible_world_pos(p.bones[static_cast<std::size_t>(bone_id)])) {
        pos = p.bones[static_cast<std::size_t>(bone_id)];
    } else if (bone_id == 6 && is_plausible_world_pos(p.eye_pos)) {
        pos = p.eye_pos;
    } else if (is_plausible_world_pos(p.origin)) {
        pos = p.origin;
        if (bone_id == 6) pos.z += 64.0f;
        else if (bone_id == 5) pos.z += 56.0f;
        else if (bone_id == 4) pos.z += 44.0f;
        else if (bone_id == 2) pos.z += 34.0f;
        else pos.z += 24.0f;
    }

    if (bone_id == 6) {
        pos.z += head_z_offset;
    }
    return pos;
}

float compute_target_score(const FrameSnapshot& snap,
                           const PlayerEntity& p,
                           float fov_deg,
                           TargetPriority priority) {
    const float dist = snap.local.eye_pos.distance_to(p.origin);
    switch (priority) {
    case TargetPriority::CrosshairFov:
        return fov_deg;
    case TargetPriority::LowestDistance:
        return dist + fov_deg * 5.0f;
    case TargetPriority::LowestHp:
        return static_cast<float>(p.health) + fov_deg * 0.1f;
    case TargetPriority::ThreatScore:
    default:
        return fov_deg * 15.0f + dist * 0.02f + static_cast<float>(p.health) * 0.25f;
    }
}

} // namespace

RageTargetResult select_rage_target(
    const FrameSnapshot& snap,
    const RageConfig& cfg,
    const RageWeaponProfile& prof
) {
    RageTargetResult best{};
    if (!snap.in_game || !snap.local.alive || !is_plausible_world_pos(snap.local.eye_pos)) {
        return best;
    }
    if (cfg.flash_check && snap.local.flash_duration > 0.3f) {
        return best;
    }

    float best_score = std::numeric_limits<float>::max();

    for (const PlayerEntity& p : snap.players) {
        if (!p.alive || p.dormant || p.health <= 0) {
            continue;
        }
        if (!cfg.target_team && snap.local.team != 0 && p.team == snap.local.team) {
            continue;
        }
        if (cfg.visible_only && !p.is_visible) {
            continue;
        }
        if (!is_plausible_world_pos(p.origin)) {
            continue;
        }

        const bool force_baim = (prof.baim_if_hp_below > 0 && p.health <= prof.baim_if_hp_below);

        std::vector<int> candidate_bones;
        candidate_bones.reserve(6);

        auto push_bone = [&](AimBone b) {
            if (b == AimBone::Head) candidate_bones.push_back(6);
            else if (b == AimBone::Neck) candidate_bones.push_back(5);
            else candidate_bones.push_back(4);
        };

        if (force_baim) {
            candidate_bones.push_back(4);
            candidate_bones.push_back(2);
        } else {
            push_bone(prof.primary_bone);
            if (prof.allow_body_fallback) {
                if (prof.primary_bone != AimBone::Neck) candidate_bones.push_back(5);
                if (prof.primary_bone != AimBone::Chest) candidate_bones.push_back(4);
                candidate_bones.push_back(2);
                candidate_bones.push_back(0);
            }
        }

        int chosen_bone = -1;
        Vec3 chosen_pos{};
        QAngle chosen_ang{};
        float chosen_fov = 999.0f;

        for (int bone_id : candidate_bones) {
            Vec3 pos = resolve_hitbox_pos(p, bone_id, 0.0f);
            if (!is_plausible_world_pos(pos)) {
                continue;
            }
            if (cfg.velocity_lead_ms > 0.0f) {
                pos = pos + p.velocity * (cfg.velocity_lead_ms * 0.001f);
            }
            if (cfg.smoke_check && is_line_blocked_by_smoke(snap, snap.local.eye_pos, pos)) {
                continue;
            }
            const QAngle ang = calc_angle(snap.local.eye_pos, pos);
            const float fov = angle_fov_degrees(snap.local.view_angles, ang);
            if (fov <= prof.fov_deg) {
                if (chosen_bone < 0 || fov < chosen_fov) {
                    chosen_bone = bone_id;
                    chosen_pos = pos;
                    chosen_ang = ang;
                    chosen_fov = fov;
                    if (!force_baim && bone_id == candidate_bones.front()) {
                        break;
                    }
                    if (force_baim && (bone_id == 4 || bone_id == 2)) {
                        break;
                    }
                }
            }
        }

        if (chosen_bone < 0) {
            continue;
        }

        const float score = compute_target_score(snap, p, chosen_fov, cfg.priority);
        if (score < best_score) {
            best_score = score;
            best.found = true;
            best.player_index = p.index;
            best.hitbox_bone = chosen_bone;
            best.target_pos = chosen_pos;
            best.aim_angle = chosen_ang;
            best.fov_deg = chosen_fov;
            best.score = score;
        }
    }

    return best;
}

bool RageController::is_key_held(int vk) {
    if (vk <= 0) {
        return false;
    }
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool RageController::update_keybind_mode(KeybindMode mode, bool always_on, int vk, bool& prev_down, bool& toggled) {
    if (always_on || mode == KeybindMode::AlwaysOn || vk <= 0) {
        return true;
    }
    const bool down = is_key_held(vk);
    if (mode == KeybindMode::Toggle) {
        if (down && !prev_down) {
            toggled = !toggled;
        }
        prev_down = down;
        return toggled;
    }
    prev_down = down;
    return down;
}

void RageController::send_mouse_move(int dx, int dy) {
    if (dx == 0 && dy == 0) {
        return;
    }
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dx = dx;
    in.mi.dy = dy;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &in, sizeof(INPUT));
}

void RageController::send_mouse_button(DWORD down_flag, DWORD up_flag, bool down) {
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = down ? down_flag : up_flag;
    SendInput(1, &in, sizeof(INPUT));
}

void RageController::send_key_state(WORD vk, bool down) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &in, sizeof(INPUT));
}

void RageController::release_strafe_keys() {
    if (held_w_) { send_key_state('W', false); held_w_ = false; }
    if (held_s_) { send_key_state('S', false); held_s_ = false; }
    if (held_a_) { send_key_state('A', false); held_a_ = false; }
    if (held_d_) { send_key_state('D', false); held_d_ = false; }
}

void RageController::reset_state() {
    active_ = false;
    aim_rem_x_ = 0.0f;
    aim_rem_y_ = 0.0f;
    if (lmb_down_) {
        send_mouse_button(MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP, false);
        lmb_down_ = false;
    }
    release_strafe_keys();
}

void RageController::update(const FrameSnapshot& snap,
                            const RageConfig& cfg,
                            const OffsetRegistry& offsets,
                            HWND cs2_hwnd,
                            bool menu_open) {
    if (cs2_hwnd == nullptr || GetForegroundWindow() != cs2_hwnd ||
        menu_open || !snap.in_game || !snap.local.alive ||
        !cfg.enabled || !offsets.rage_gate().enabled) {
        reset_state();
        return;
    }

    if (!update_keybind_mode(cfg.mode, cfg.always_on, cfg.key, rage_toggle_down_, rage_toggled_)) {
        reset_state();
        return;
    }

    const WeaponGroup grp = weapon_id_to_group(snap.local.active_weapon_id);
    const RageWeaponProfile& group_prof = cfg.profiles[static_cast<std::size_t>(grp)];
    const RageWeaponProfile& prof = group_prof.override_global
        ? group_prof
        : cfg.profiles[static_cast<std::size_t>(WeaponGroup::Global)];

    const RageTargetResult res = select_rage_target(snap, cfg, prof);
    if (!res.found) {
        reset_state();
        last_target_name_.clear();
        return;
    }

    active_ = true;
    for (const PlayerEntity& p : snap.players) {
        if (p.index == res.player_index) {
            last_target_name_ = p.name;
            break;
        }
    }

    const auto now = std::chrono::steady_clock::now();

    // Auto-Scope for sniper rifles
    if (prof.auto_scope && is_sniper_weapon(snap.local.active_weapon_id) && !snap.local.is_scoped) {
        const auto scope_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - last_scope_time_).count();
        if (scope_ms >= 250) {
            send_mouse_button(MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP, true);
            send_mouse_button(MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP, false);
            last_scope_time_ = now;
        }
    }

    // Auto-Stop counter-strafe when on ground and moving faster than threshold
    const bool on_ground = (snap.local.flags & kFlOnGround) != 0;
    constexpr float kMaxAccurateSpeed = 95.0f;
    if (prof.auto_stop_hint && on_ground && snap.local.speed_2d > kMaxAccurateSpeed) {
        const float yaw_rad = snap.local.view_angles.yaw * kDegToRad;
        const float fwd_x = std::cos(yaw_rad);
        const float fwd_y = std::sin(yaw_rad);
        const float right_x = std::sin(yaw_rad);
        const float right_y = -std::cos(yaw_rad);

        const float v_fwd = snap.local.velocity.x * fwd_x + snap.local.velocity.y * fwd_y;
        const float v_right = snap.local.velocity.x * right_x + snap.local.velocity.y * right_y;

        const bool want_s = (v_fwd > 25.0f);
        const bool want_w = (v_fwd < -25.0f);
        const bool want_a = (v_right > 25.0f);
        const bool want_d = (v_right < -25.0f);

        auto sync_key = [](WORD vk, bool want, bool& held) {
            if (want != held) {
                send_key_state(vk, want);
                held = want;
            }
        };
        sync_key('W', want_w, held_w_);
        sync_key('S', want_s, held_s_);
        sync_key('A', want_a, held_a_);
        sync_key('D', want_d, held_d_);
    } else {
        release_strafe_keys();
    }

    // Aim + integrated RCS
    QAngle desired = res.aim_angle;
    if (cfg.rcs_enabled && snap.local.shots_fired >= 1) {
        desired.pitch -= snap.local.aim_punch.pitch * 2.0f * cfg.rcs_scale_y;
        desired.yaw -= snap.local.aim_punch.yaw * 2.0f * cfg.rcs_scale_x;
        desired = normalize_angles(desired);
    }

    const QAngle stepped = (prof.smooth > 1.0f)
        ? smooth_angle_step(snap.local.view_angles, desired, prof.smooth)
        : desired;
    const QAngle delta = normalize_angles(QAngle{
        stepped.pitch - snap.local.view_angles.pitch,
        stepped.yaw - snap.local.view_angles.yaw,
        0.0f
    });

    const float deg_per_pixel = kCs2YawPerCount;
    const float fx = (-delta.yaw / deg_per_pixel) + aim_rem_x_;
    const float fy = (delta.pitch / deg_per_pixel) + aim_rem_y_;

    const int ix = static_cast<int>(std::trunc(fx));
    const int iy = static_cast<int>(std::trunc(fy));
    aim_rem_x_ = fx - static_cast<float>(ix);
    aim_rem_y_ = fy - static_cast<float>(iy);
    send_mouse_move(ix, iy);

    // Auto-Fire when within tight FOV and speed threshold
    constexpr float kAutoFireFovDeg = 1.25f;
    constexpr float kAutoFireMaxSpeed = 95.0f;
    if (prof.auto_fire &&
        res.fov_deg <= kAutoFireFovDeg &&
        snap.local.speed_2d <= kAutoFireMaxSpeed) {
        if (!lmb_down_) {
            const auto shot_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                now - last_shot_time_).count();
            if (shot_ms >= 55) {
                send_mouse_button(MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP, true);
                lmb_down_ = true;
                last_shot_time_ = now;
            }
        } else {
            send_mouse_button(MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP, false);
            lmb_down_ = false;
        }
    } else if (lmb_down_) {
        send_mouse_button(MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP, false);
        lmb_down_ = false;
    }
}

} // namespace ritmada
