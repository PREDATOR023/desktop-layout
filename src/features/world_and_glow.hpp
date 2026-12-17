#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <random>

#include "config/app_config.hpp"
#include "config/offsets.hpp"
#include "game/entity_snapshot.hpp"
#include "memory/process_memory.hpp"

namespace ritmada {

void render_world_esp(
    const FrameSnapshot& snap,
    const WorldConfig& cfg,
    const OffsetRegistry& offsets,
    float screen_w,
    float screen_h
);

void apply_native_glow_and_misc(
    const ProcessMemory& mem,
    const FrameSnapshot& snap,
    const GlowConfig& glow_cfg,
    const MiscConfig& misc_cfg,
    const OffsetRegistry& offsets
);

class MovementController {
public:
    void update(const FrameSnapshot& snap, const MiscConfig& cfg, HWND cs2_hwnd, bool menu_open);
    void reset_state();
    bool bhop_active() const { return bhop_active_; }

private:
    static void send_space_key(bool down);

    bool bhop_active_ = false;
    bool space_injected_down_ = false;
    bool was_on_ground_ = false;
    bool current_landing_hit_ = true;
    bool edge_jump_injected_down_ = false;
    std::mt19937 rng_{std::random_device{}()};
};

} // namespace ritmada
