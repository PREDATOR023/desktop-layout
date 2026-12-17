#pragma once

#include "config/app_config.hpp"
#include "config/offsets.hpp"
#include "game/entity_snapshot.hpp"

namespace ritmada {

void render_radar_and_hud(const FrameSnapshot& snap,
                          const RadarConfig& radar_cfg,
                          const CombatConfig& combat_cfg,
                          const VisualsConfig& vis_cfg,
                          const OffsetRegistry& offsets,
                          float screen_w,
                          float screen_h);

} // namespace ritmada
