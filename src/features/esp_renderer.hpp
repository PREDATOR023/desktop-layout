#pragma once

#include "config/app_config.hpp"
#include "config/offsets.hpp"
#include "game/entity_snapshot.hpp"

namespace ritmada {

void render_esp(const FrameSnapshot& snap,
                const VisualsConfig& cfg,
                const OffsetRegistry& offsets,
                float screen_w,
                float screen_h);

} // namespace ritmada
