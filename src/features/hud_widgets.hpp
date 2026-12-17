#pragma once

#include <cstdint>

#include "config/app_config.hpp"
#include "game/entity_snapshot.hpp"

namespace ritmada {

struct HudRuntimeInfo {
    bool attached = false;
    std::uint32_t pid = 0;
    float fps = 0.0f;
    bool write_enabled = false;
    bool rage_active = false;
    bool legit_active = false;
    bool trigger_active = false;
    bool bhop_active = false;
    bool skins_active = false;
    bool stream_proof = false;
    float worker_hz = 0.0f;
};

void render_hud_widgets(
    const FrameSnapshot& snap,
    const HudConfig& hud_cfg,
    const Color4& accent,
    const HudRuntimeInfo& info,
    float screen_w,
    float screen_h
);

} // namespace ritmada
