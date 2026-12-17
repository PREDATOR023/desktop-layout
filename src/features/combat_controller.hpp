#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <chrono>
#include <random>

#include "config/app_config.hpp"
#include "config/offsets.hpp"
#include "game/entity_snapshot.hpp"
#include "game/math.hpp"

namespace ritmada {

class CombatController {
public:
    void update(const FrameSnapshot& snap,
                const CombatConfig& cfg,
                const OffsetRegistry& offsets,
                HWND cs2_hwnd,
                bool menu_open,
                float dt_sec);

    void reset_state();

private:
    void run_aim_assist(const FrameSnapshot& snap, const CombatConfig& cfg);
    void run_triggerbot(const FrameSnapshot& snap, const CombatConfig& cfg);
    void run_rcs(const FrameSnapshot& snap, const CombatConfig& cfg);

    static bool is_key_held(int vk);
    static bool update_keybind_mode(KeybindMode mode, int vk, bool& prev_down, bool& toggled);
    static bool is_line_blocked_by_smoke(const FrameSnapshot& snap, const Vec3& start, const Vec3& end);
    static void send_mouse_move(int dx, int dy);
    static void send_mouse_button(bool down);

    float aim_rem_x_ = 0.0f;
    float aim_rem_y_ = 0.0f;

    float rcs_rem_x_ = 0.0f;
    float rcs_rem_y_ = 0.0f;
    QAngle prev_punch_{};

    bool aim_toggle_down_ = false;
    bool aim_toggled_ = false;
    bool trigger_toggle_down_ = false;
    bool trigger_toggled_ = false;

    std::uint32_t last_target_index_ = 0;
    bool has_last_target_ = false;
    std::chrono::steady_clock::time_point kill_delay_until_{};

    bool trigger_hovering_ = false;
    bool trigger_mouse_down_ = false;
    int trigger_target_delay_ms_ = 0;
    std::chrono::steady_clock::time_point trigger_hover_start_{};
    std::mt19937 rng_{std::random_device{}()};
};

} // namespace ritmada
