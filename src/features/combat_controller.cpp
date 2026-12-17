#include "features/combat_controller.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ritmada {

namespace {
constexpr float kCs2YawPerCount = 0.022f;
} // namespace

bool CombatController::is_key_held(int vk) {
    if (vk <= 0) {
        return false;
    }
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool CombatController::update_keybind_mode(KeybindMode mode, int vk, bool& prev_down, bool& toggled) {
    if (mode == KeybindMode::AlwaysOn) {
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

bool CombatController::is_line_blocked_by_smoke(const FrameSnapshot& snap, const Vec3& start, const Vec3& end) {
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

void CombatController::send_mouse_move(int dx, int dy) {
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

void CombatController::send_mouse_button(bool down) {
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
    SendInput(1, &in, sizeof(INPUT));
}

void CombatController::reset_state() {
    aim_rem_x_ = 0.0f;
    aim_rem_y_ = 0.0f;
    rcs_rem_x_ = 0.0f;
    rcs_rem_y_ = 0.0f;
    prev_punch_ = QAngle{};
    trigger_hovering_ = false;
    trigger_target_delay_ms_ = 0;
    if (trigger_mouse_down_) {
        send_mouse_button(false);
        trigger_mouse_down_ = false;
    }
}

void CombatController::update(const FrameSnapshot& snap,
                              const CombatConfig& cfg,
                              const OffsetRegistry& offsets,
                              HWND cs2_hwnd,
                              bool menu_open,
                              float /*dt_sec*/) {
    // Hard focus lock: never inject input outside active CS2 window or when menu is open
    if (cs2_hwnd == nullptr || GetForegroundWindow() != cs2_hwnd ||
        menu_open || !snap.in_game || !snap.local.alive) {
        reset_state();
        return;
    }

    if (cfg.aim_enabled && offsets.aim_gate().enabled &&
        update_keybind_mode(cfg.aim_mode, cfg.aim_key, aim_toggle_down_, aim_toggled_)) {
        run_aim_assist(snap, cfg);
    } else {
        aim_rem_x_ = 0.0f;
        aim_rem_y_ = 0.0f;
        has_last_target_ = false;
    }

    if (cfg.trigger_enabled && offsets.trigger_gate().enabled &&
        update_keybind_mode(cfg.trigger_mode, cfg.trigger_key, trigger_toggle_down_, trigger_toggled_)) {
        run_triggerbot(snap, cfg);
    } else {
        trigger_hovering_ = false;
        if (trigger_mouse_down_) {
            send_mouse_button(false);
            trigger_mouse_down_ = false;
        }
    }

    if (cfg.rcs_enabled && offsets.rcs_gate().enabled) {
        run_rcs(snap, cfg);
    } else {
        prev_punch_ = QAngle{};
        rcs_rem_x_ = 0.0f;
        rcs_rem_y_ = 0.0f;
    }
}

void CombatController::run_aim_assist(const FrameSnapshot& snap, const CombatConfig& cfg) {
    if (cfg.flash_check && snap.local.flash_duration > 0.3f) {
        aim_rem_x_ = 0.0f;
        aim_rem_y_ = 0.0f;
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    if (has_last_target_ && cfg.kill_delay_ms > 0) {
        bool target_still_alive = false;
        for (const PlayerEntity& p : snap.players) {
            if (p.index == last_target_index_) {
                target_still_alive = p.alive && p.health > 0;
                break;
            }
        }
        if (!target_still_alive) {
            kill_delay_until_ = now + std::chrono::milliseconds(cfg.kill_delay_ms);
            has_last_target_ = false;
        }
    }
    if (now < kill_delay_until_) {
        aim_rem_x_ = 0.0f;
        aim_rem_y_ = 0.0f;
        return;
    }

    const LegitWeaponProfile& lprof = cfg.resolve_legit_profile(snap.local.active_weapon_id);

    std::size_t candidate_bones[4]{};
    std::size_t candidate_count = 0;
    if (lprof.hit_head)    candidate_bones[candidate_count++] = 6;
    if (lprof.hit_neck)    candidate_bones[candidate_count++] = 5;
    if (lprof.hit_chest)   candidate_bones[candidate_count++] = 4;
    if (lprof.hit_stomach) candidate_bones[candidate_count++] = 2;
    if (candidate_count == 0) {
        std::size_t fallback = 6;
        if (lprof.bone == AimBone::Neck) fallback = 5;
        else if (lprof.bone == AimBone::Chest) fallback = 4;
        candidate_bones[candidate_count++] = fallback;
    }

    float best_fov = lprof.fov_deg;
    QAngle best_angle{};
    std::uint32_t best_player_idx = 0;
    bool found = false;

    for (const PlayerEntity& p : snap.players) {
        if (!p.alive || p.dormant || p.health <= 0) {
            continue;
        }
        if (!cfg.aim_target_team && snap.local.team != 0 && p.team == snap.local.team) {
            continue;
        }
        if (cfg.aim_visible_only && !p.is_visible) {
            continue;
        }

        for (std::size_t bi = 0; bi < candidate_count; ++bi) {
            const std::size_t bone_idx = candidate_bones[bi];
            Vec3 target_pos{};
            if (p.bones_valid && bone_idx < kBoneCount && is_plausible_world_pos(p.bones[bone_idx])) {
                target_pos = p.bones[bone_idx];
            } else if (is_plausible_world_pos(p.eye_pos)) {
                target_pos = p.eye_pos;
            } else {
                continue;
            }

            if (cfg.velocity_lead_ms > 0.0f) {
                target_pos = target_pos + p.velocity * (cfg.velocity_lead_ms * 0.001f);
            }

            if (cfg.smoke_check && is_line_blocked_by_smoke(snap, snap.local.eye_pos, target_pos)) {
                continue;
            }

            const QAngle ang = calc_angle(snap.local.eye_pos, target_pos);
            const float fov = angle_fov_degrees(snap.local.view_angles, ang);
            if (fov <= best_fov) {
                best_fov = fov;
                best_angle = ang;
                best_player_idx = p.index;
                found = true;
            }
        }
    }

    if (!found) {
        aim_rem_x_ = 0.0f;
        aim_rem_y_ = 0.0f;
        return;
    }

    last_target_index_ = best_player_idx;
    has_last_target_ = true;

    const float fov_to_target = angle_fov_degrees(snap.local.view_angles, best_angle);
    const QAngle stepped = humanized_aim_step(
        snap.local.view_angles,
        best_angle,
        lprof.smooth,
        lprof.deadzone_deg,
        lprof.max_speed_deg
    );
    QAngle delta = normalize_angles(QAngle{
        stepped.pitch - snap.local.view_angles.pitch,
        stepped.yaw - snap.local.view_angles.yaw,
        0.0f
    });

    if (fov_to_target > lprof.deadzone_deg && cfg.aim_humanize_jitter > 0.0f &&
        (std::abs(delta.pitch) > 1e-5f || std::abs(delta.yaw) > 1e-5f)) {
        std::uniform_real_distribution<float> jitter_dist(-cfg.aim_humanize_jitter, cfg.aim_humanize_jitter);
        delta.pitch += jitter_dist(rng_);
        delta.yaw += jitter_dist(rng_);
    }

    const float deg_per_pixel = kCs2YawPerCount * std::max(0.1f, cfg.sensitivity_scale);
    // In Source/CS2: positive yaw turns left (negative mouse dx), positive pitch looks down (positive mouse dy)
    const float fx = (-delta.yaw / deg_per_pixel) + aim_rem_x_;
    const float fy = (delta.pitch / deg_per_pixel) + aim_rem_y_;

    const int ix = static_cast<int>(std::trunc(fx));
    const int iy = static_cast<int>(std::trunc(fy));
    aim_rem_x_ = fx - static_cast<float>(ix);
    aim_rem_y_ = fy - static_cast<float>(iy);

    send_mouse_move(ix, iy);
}

void CombatController::run_triggerbot(const FrameSnapshot& snap, const CombatConfig& cfg) {
    if (cfg.flash_check && snap.local.flash_duration > 0.3f) {
        trigger_hovering_ = false;
        if (trigger_mouse_down_) {
            send_mouse_button(false);
            trigger_mouse_down_ = false;
        }
        return;
    }

    const int cross_id = snap.local.crosshair_entity_index;
    const PlayerEntity* hit_player = nullptr;

    if (cross_id > 0) {
        for (const PlayerEntity& p : snap.players) {
            if (!p.alive || p.dormant || p.health <= 0) {
                continue;
            }
            if (static_cast<int>(p.index) == cross_id) {
                hit_player = &p;
                break;
            }
        }
    }

    bool valid_target = (hit_player != nullptr) &&
        (cfg.trigger_target_team || snap.local.team == 0 || hit_player->team != snap.local.team);
    if (valid_target && cfg.smoke_check) {
        const Vec3 target_pt = is_plausible_world_pos(hit_player->eye_pos)
            ? hit_player->eye_pos
            : hit_player->origin;
        if (is_line_blocked_by_smoke(snap, snap.local.eye_pos, target_pt)) {
            valid_target = false;
        }
    }

    if (!valid_target) {
        trigger_hovering_ = false;
        if (trigger_mouse_down_) {
            send_mouse_button(false);
            trigger_mouse_down_ = false;
        }
        return;
    }

    const auto now = std::chrono::steady_clock::now();
    if (!trigger_hovering_) {
        trigger_hovering_ = true;
        trigger_hover_start_ = now;
        const int jitter_max = std::max(0, cfg.trigger_delay_jitter_ms);
        int jitter = 0;
        if (jitter_max > 0) {
            std::uniform_int_distribution<int> dist(0, jitter_max);
            jitter = dist(rng_);
        }
        trigger_target_delay_ms_ = std::max(0, cfg.trigger_delay_ms) + jitter;
    }

    const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - trigger_hover_start_
    ).count();

    if (elapsed_ms >= trigger_target_delay_ms_) {
        if (!trigger_mouse_down_) {
            send_mouse_button(true);
            trigger_mouse_down_ = true;
        } else {
            send_mouse_button(false);
            trigger_mouse_down_ = false;
        }
    }
}

void CombatController::run_rcs(const FrameSnapshot& snap, const CombatConfig& cfg) {
    const int min_shots = std::max(1, cfg.rcs_min_shots);
    if (snap.local.shots_fired < min_shots) {
        prev_punch_ = snap.local.aim_punch;
        rcs_rem_x_ = 0.0f;
        rcs_rem_y_ = 0.0f;
        return;
    }

    const LegitWeaponProfile& lprof = cfg.resolve_legit_profile(snap.local.active_weapon_id);
    const QAngle punch_delta{
        (snap.local.aim_punch.pitch - prev_punch_.pitch) * 2.0f * lprof.rcs_scale_y * cfg.rcs_strength,
        (snap.local.aim_punch.yaw - prev_punch_.yaw) * 2.0f * lprof.rcs_scale_x * cfg.rcs_strength,
        0.0f
    };
    prev_punch_ = snap.local.aim_punch;

    const float deg_per_pixel = kCs2YawPerCount * std::max(0.1f, cfg.sensitivity_scale);
    // Counter recoil: subtract punch delta from view angles
    const float fx = (punch_delta.yaw / deg_per_pixel) + rcs_rem_x_;
    const float fy = (-punch_delta.pitch / deg_per_pixel) + rcs_rem_y_;

    const int ix = static_cast<int>(std::trunc(fx));
    const int iy = static_cast<int>(std::trunc(fy));
    rcs_rem_x_ = fx - static_cast<float>(ix);
    rcs_rem_y_ = fy - static_cast<float>(iy);

    send_mouse_move(ix, iy);
}

} // namespace ritmada
