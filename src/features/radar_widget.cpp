#include "features/radar_widget.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <imgui.h>

#include "game/math.hpp"
#include "ui/theme.hpp"

namespace ritmada {

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kMetersToUnits = 1.0f / 0.01905f;
} // namespace

void render_radar_and_hud(const FrameSnapshot& snap,
                          const RadarConfig& radar_cfg,
                          const CombatConfig& combat_cfg,
                          const VisualsConfig& vis_cfg,
                          const OffsetRegistry& offsets,
                          float screen_w,
                          float screen_h) {
    if (screen_w <= 0.0f || screen_h <= 0.0f) {
        return;
    }

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (dl == nullptr) {
        return;
    }

    // Aim FOV circle around screen center
    if (combat_cfg.aim_enabled && combat_cfg.show_fov_circle && combat_cfg.aim_fov_deg > 0.0f) {
        constexpr float kHalfVerticalFovRad = 37.0f * kDegToRad;
        const float fov_rad = std::clamp(combat_cfg.aim_fov_deg, 0.1f, 89.0f) * kDegToRad;
        const float radius = (std::tan(fov_rad) / std::tan(kHalfVerticalFovRad)) * (screen_h * 0.5f);
        dl->AddCircle(
            ImVec2(screen_w * 0.5f, screen_h * 0.5f),
            radius,
            IM_COL32(0x38, 0xBD, 0xF8, 150),
            64,
            1.3f
        );
    }

    // 2D Tactical Radar
    if (!radar_cfg.enabled || !offsets.radar_gate().enabled || !snap.in_game) {
        return;
    }

    const float size = std::max(80.0f, radar_cfg.size_px);
    const float radius = size * 0.5f;
    const float x0 = std::clamp(radar_cfg.pos_x, 0.0f, std::max(0.0f, screen_w - size));
    const float y0 = std::clamp(radar_cfg.pos_y, 0.0f, std::max(0.0f, screen_h - size));
    const ImVec2 center(x0 + radius, y0 + radius);

    const uint8_t bg_a = static_cast<uint8_t>(std::clamp(radar_cfg.bg_alpha, 0.0f, 1.0f) * 255.0f);
    if (radar_cfg.circular) {
        dl->AddCircleFilled(center, radius, theme::with_alpha(theme::kBgPrimary, bg_a), 64);
        dl->AddCircle(center, radius, theme::kBorder, 64, 1.4f);
    } else {
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + size, y0 + size),
                          theme::with_alpha(theme::kBgPrimary, bg_a), 8.0f);
        dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + size, y0 + size), theme::kBorder, 8.0f, 0, 1.2f);
    }

    // Range rings
    dl->AddCircle(center, radius * 0.33f, IM_COL32(255, 255, 255, 18), 32, 1.0f);
    dl->AddCircle(center, radius * 0.66f, IM_COL32(255, 255, 255, 18), 32, 1.0f);
    dl->AddCircle(center, radius - 6.0f, IM_COL32(255, 255, 255, 26), 40, 1.0f);

    // Crosshair axes
    dl->AddLine(ImVec2(x0 + 6.0f, center.y), ImVec2(x0 + size - 6.0f, center.y), IM_COL32(255, 255, 255, 20), 1.0f);
    dl->AddLine(ImVec2(center.x, y0 + 6.0f), ImVec2(center.x, y0 + size - 6.0f), IM_COL32(255, 255, 255, 20), 1.0f);

    // Forward 90-degree view cone
    const float cone_len = radius - 6.0f;
    const float cone_dx = cone_len * 0.70710678f;
    dl->AddTriangleFilled(
        center,
        ImVec2(center.x - cone_dx, center.y - cone_dx),
        ImVec2(center.x + cone_dx, center.y - cone_dx),
        IM_COL32(255, 255, 255, 14)
    );

    if (radar_cfg.show_map_header && !snap.map_name.empty()) {
        const ImVec2 msz = ImGui::CalcTextSize(snap.map_name.c_str());
        const float hx = center.x - msz.x * 0.5f;
        const float hy = y0 - msz.y - 4.0f;
        dl->AddRectFilled(ImVec2(hx - 6.0f, hy - 2.0f), ImVec2(hx + msz.x + 6.0f, hy + msz.y + 2.0f),
                          theme::with_alpha(theme::kBgCard, 220), 4.0f);
        dl->AddText(ImVec2(hx, hy), theme::kTextPrimary, snap.map_name.c_str());
    }

    // Local player dot
    dl->AddCircleFilled(center, 3.5f, theme::kTextPrimary, 12);

    const float range_units = std::max(200.0f, radar_cfg.range_units);
    const float max_blip_r = radius - 6.0f;

    // Planted C4 bomb icon on radar
    if (radar_cfg.show_bomb_icon) {
        for (const WorldEntity& ent : snap.world_entities) {
            if (ent.kind != WorldEntityKind::PlantedC4 || !is_plausible_world_pos(ent.origin)) {
                continue;
            }
            bool b_clamped = false;
            const Vec2 brel = world_to_radar(
                snap.local.origin,
                snap.local.view_angles.yaw,
                ent.origin,
                range_units,
                max_blip_r,
                b_clamped
            );
            const ImVec2 bp(center.x + brel.x, center.y + brel.y);
            const ImU32 c4_col = ent.bomb_being_defused ? theme::kWarning : theme::kDanger;
            dl->AddQuadFilled(
                ImVec2(bp.x, bp.y - 5.5f),
                ImVec2(bp.x + 5.5f, bp.y),
                ImVec2(bp.x, bp.y + 5.5f),
                ImVec2(bp.x - 5.5f, bp.y),
                c4_col
            );
            dl->AddText(ImVec2(bp.x + 7.0f, bp.y - 6.0f), c4_col, "C4");
            break;
        }
    }

    for (const PlayerEntity& p : snap.players) {
        if (!p.alive || p.dormant || p.health <= 0) {
            continue;
        }
        const bool is_teammate = (snap.local.team != 0 && p.team == snap.local.team);
        if (!radar_cfg.show_teammates && is_teammate) {
            continue;
        }
        if (!is_plausible_world_pos(p.origin)) {
            continue;
        }

        bool clamped = false;
        Vec2 rel = world_to_radar(
            snap.local.origin,
            snap.local.view_angles.yaw,
            p.origin,
            range_units,
            max_blip_r,
            clamped
        );

        const ImVec2 blip_pos(center.x + rel.x, center.y + rel.y);
        const Color4& c4 = is_teammate
            ? vis_cfg.team_color
            : (p.is_visible ? vis_cfg.enemy_visible_color : vis_cfg.enemy_occluded_color);
        const ImU32 blip_col = theme::to_imu32(c4, 1.0f);

        if (radar_cfg.show_enemy_cones && !is_teammate) {
            const float rel_yaw = p.eye_angles.yaw - snap.local.view_angles.yaw;
            const float screen_ang = (-rel_yaw - 90.0f) * kDegToRad;
            const float ec_len = 15.0f;
            const float ec_spread = 0.45f;
            const ImVec2 p1(blip_pos.x + std::cos(screen_ang - ec_spread) * ec_len,
                            blip_pos.y + std::sin(screen_ang - ec_spread) * ec_len);
            const ImVec2 p2(blip_pos.x + std::cos(screen_ang + ec_spread) * ec_len,
                            blip_pos.y + std::sin(screen_ang + ec_spread) * ec_len);
            dl->AddTriangleFilled(blip_pos, p1, p2, theme::to_imu32(c4, 0.30f));
        }

        dl->AddCircleFilled(blip_pos, radar_cfg.dot_radius_px + 1.2f, IM_COL32(0, 0, 0, 210), 12);
        dl->AddCircleFilled(blip_pos, radar_cfg.dot_radius_px, blip_col, 12);

        if (radar_cfg.show_elevation_arrows) {
            const float dz = p.origin.z - snap.local.origin.z;
            if (dz > 64.0f) {
                const ImVec2 ax(blip_pos.x + radar_cfg.dot_radius_px + 5.0f, blip_pos.y - 3.0f);
                dl->AddTriangleFilled(ImVec2(ax.x, ax.y - 4.0f), ImVec2(ax.x - 3.5f, ax.y + 2.0f),
                                      ImVec2(ax.x + 3.5f, ax.y + 2.0f), theme::kTextPrimary);
            } else if (dz < -64.0f) {
                const ImVec2 ax(blip_pos.x + radar_cfg.dot_radius_px + 5.0f, blip_pos.y + 3.0f);
                dl->AddTriangleFilled(ImVec2(ax.x, ax.y + 4.0f), ImVec2(ax.x - 3.5f, ax.y - 2.0f),
                                      ImVec2(ax.x + 3.5f, ax.y - 2.0f), theme::kTextPrimary);
            }
        }

        if (radar_cfg.show_names && !p.name.empty()) {
            char nbuf[16]{};
            std::snprintf(nbuf, sizeof(nbuf), "%.12s", p.name.c_str());
            const ImVec2 nsz = ImGui::CalcTextSize(nbuf);
            dl->AddText(ImVec2(blip_pos.x - nsz.x * 0.5f, blip_pos.y + radar_cfg.dot_radius_px + 2.0f),
                        theme::kTextPrimary, nbuf);
        }
    }
}

} // namespace ritmada
