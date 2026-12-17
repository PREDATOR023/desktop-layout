#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <chrono>
#include <cstdint>
#include <string>

#include "config/app_config.hpp"
#include "config/offsets.hpp"
#include "game/entity_snapshot.hpp"
#include "game/math.hpp"

namespace ritmada {

struct RageTargetResult {
    bool found = false;
    std::uint32_t player_index = 0;
    int hitbox_bone = 6;
    Vec3 target_pos{};
    QAngle aim_angle{};
    float fov_deg = 999.0f;
    float score = 0.0f;
};

RageTargetResult select_rage_target(
    const FrameSnapshot& snap,
    const RageConfig& cfg,
    const RageWeaponProfile& prof
);

class RageController {
public:
    void update(const FrameSnapshot& snap,
                const RageConfig& cfg,
                const OffsetRegistry& offsets,
                HWND cs2_hwnd,
                bool menu_open);

    void reset_state();

    bool is_active() const { return active_; }
    const std::string& last_target_name() const { return last_target_name_; }

private:
    static bool is_key_held(int vk);
    static bool update_keybind_mode(KeybindMode mode, bool always_on, int vk, bool& prev_down, bool& toggled);
    static void send_mouse_move(int dx, int dy);
    static void send_mouse_button(DWORD down_flag, DWORD up_flag, bool down);
    static void send_key_state(WORD vk, bool down);
    void release_strafe_keys();

    bool active_ = false;
    bool rage_toggle_down_ = false;
    bool rage_toggled_ = false;
    std::string last_target_name_;

    float aim_rem_x_ = 0.0f;
    float aim_rem_y_ = 0.0f;

    bool lmb_down_ = false;
    bool held_w_ = false;
    bool held_s_ = false;
    bool held_a_ = false;
    bool held_d_ = false;

    std::chrono::steady_clock::time_point last_scope_time_{};
    std::chrono::steady_clock::time_point last_shot_time_{};
};

} // namespace ritmada
