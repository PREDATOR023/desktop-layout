#include "features/world_and_glow.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <imgui.h>

#include "game/math.hpp"
#include "ui/theme.hpp"

namespace ritmada {

namespace {

constexpr float kUnitToMeters = 0.01905f;
constexpr std::uint32_t kFlOnGround = (1u << 0);

void draw_shadowed_text(ImDrawList* dl, ImVec2 pos, ImU32 col, const char* text) {
    dl->AddText(ImVec2(pos.x + 1.0f, pos.y + 1.0f), IM_COL32(0, 0, 0, 220), text);
    dl->AddText(pos, col, text);
}

std::uint32_t pack_rgba_u32(const Color4& c) {
    const auto r = static_cast<std::uint32_t>(std::clamp(c.r, 0.0f, 1.0f) * 255.0f);
    const auto g = static_cast<std::uint32_t>(std::clamp(c.g, 0.0f, 1.0f) * 255.0f);
    const auto b = static_cast<std::uint32_t>(std::clamp(c.b, 0.0f, 1.0f) * 255.0f);
    const auto a = static_cast<std::uint32_t>(std::clamp(c.a, 0.0f, 1.0f) * 255.0f);
    return r | (g << 8) | (b << 16) | (a << 24);
}

} // namespace

void render_world_esp(
    const FrameSnapshot& snap,
    const WorldConfig& cfg,
    const OffsetRegistry& offsets,
    float screen_w,
    float screen_h
) {
    if (!offsets.world_esp_gate().enabled || !snap.in_game) {
        return;
    }
    if (screen_w <= 0.0f || screen_h <= 0.0f) {
        return;
    }

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (dl == nullptr) {
        return;
    }

    const WorldEntity* planted_c4 = nullptr;
    for (const WorldEntity& ent : snap.world_entities) {
        if (ent.kind == WorldEntityKind::PlantedC4) {
            planted_c4 = &ent;
        }
        if (!is_plausible_world_pos(ent.origin)) {
            continue;
        }

        const bool is_weapon = (ent.kind == WorldEntityKind::DroppedWeapon);
        const bool is_grenade = (ent.kind == WorldEntityKind::GrenadeProjectile);
        const bool is_bomb = (ent.kind == WorldEntityKind::PlantedC4);
        const bool is_smoke = (ent.kind == WorldEntityKind::SmokeCloud);
        const bool is_inferno = (ent.kind == WorldEntityKind::InfernoFire);

        if (is_weapon && !cfg.dropped_weapons) continue;
        if (is_grenade && !cfg.grenades) continue;
        if (is_bomb && !cfg.bomb_world_marker) continue;
        if (is_smoke && !cfg.smoke_timers) continue;
        if (is_inferno && !cfg.molotov_timers) continue;
        if (!is_weapon && !is_grenade && !is_bomb && !is_smoke && !is_inferno) continue;

        const float dist_m = snap.local.origin.distance_to(ent.origin) * kUnitToMeters;
        if (dist_m > cfg.max_world_distance_m) {
            continue;
        }

        const auto scr = world_to_screen(ent.origin, snap.view_matrix, screen_w, screen_h);
        if (!scr.has_value()) {
            continue;
        }

        ImU32 col = theme::to_imu32(cfg.weapon_color, 1.0f);
        if (is_grenade) {
            col = theme::to_imu32(cfg.grenade_color, 1.0f);
        } else if (is_bomb) {
            col = theme::to_imu32(cfg.bomb_color, 1.0f);
        }

        char buf[96]{};
        if (is_smoke || is_inferno) {
            const float rem = std::max(0.0f, ent.effect_time_left);
            const float dur = std::max(0.1f, ent.effect_duration);
            const float frac = std::clamp(rem / dur, 0.0f, 1.0f);
            std::snprintf(buf, sizeof(buf), is_smoke ? "SMOKE %.1fs" : "MOLOTOV %.1fs", rem);

            const ImVec2 sz = ImGui::CalcTextSize(buf);
            const float pad_x = 7.0f;
            const float pad_y = 4.0f;
            const float bar_h = 3.5f;
            const float pill_w = sz.x + pad_x * 2.0f;
            const float pill_h = sz.y + pad_y * 2.0f + bar_h + 3.0f;
            const ImVec2 box_min(scr->x - pill_w * 0.5f, scr->y - pill_h * 0.5f);
            const ImVec2 box_max(box_min.x + pill_w, box_min.y + pill_h);

            const ImU32 accent_col = is_smoke
                ? IM_COL32(0x38, 0xBD, 0xF8, 255)
                : (frac < 0.25f ? theme::kDanger : IM_COL32(0xF5, 0x9E, 0x0B, 255));
            const ImU32 text_col = is_smoke
                ? IM_COL32(0xEC, 0xFE, 0xFF, 255)
                : IM_COL32(0xFF, 0xF7, 0xED, 255);

            dl->AddRectFilled(box_min, box_max, IM_COL32(10, 14, 22, 215), 4.0f);
            dl->AddRect(box_min, box_max, accent_col, 4.0f, 0, 1.2f);
            draw_shadowed_text(dl, ImVec2(box_min.x + pad_x, box_min.y + pad_y), text_col, buf);

            const float prog_x0 = box_min.x + pad_x;
            const float prog_x1 = box_max.x - pad_x;
            const float prog_y = box_max.y - pad_y - bar_h;
            dl->AddRectFilled(ImVec2(prog_x0, prog_y), ImVec2(prog_x1, prog_y + bar_h),
                              theme::kBgElevated, 1.5f);
            dl->AddRectFilled(ImVec2(prog_x0, prog_y),
                              ImVec2(prog_x0 + (prog_x1 - prog_x0) * frac, prog_y + bar_h),
                              accent_col, 1.5f);
            continue;
        }

        if (is_bomb) {
            const float rem = std::max(0.0f, ent.bomb_blow_time - snap.curtime);
            const char site_char = (ent.bomb_site == 0) ? 'A' : 'B';
            if (ent.bomb_being_defused) {
                const float def_rem = std::max(0.0f, ent.bomb_defuse_countdown - snap.curtime);
                std::snprintf(buf, sizeof(buf), "C4 [%c] %.1fs | DEF %.1fs", site_char, rem, def_rem);
            } else {
                std::snprintf(buf, sizeof(buf), "C4 [%c] %.1fs [%.0fm]", site_char, rem, dist_m);
            }
            const ImVec2 sz = ImGui::CalcTextSize(buf);
            const ImVec2 box_min(scr->x - sz.x * 0.5f - 6.0f, scr->y - sz.y * 0.5f - 4.0f);
            const ImVec2 box_max(scr->x + sz.x * 0.5f + 6.0f, scr->y + sz.y * 0.5f + 4.0f);
            const ImU32 c4_col = ent.bomb_being_defused ? theme::kWarning : col;
            dl->AddRectFilled(box_min, box_max, IM_COL32(10, 14, 22, 210), 4.0f);
            dl->AddRect(box_min, box_max, c4_col, 4.0f, 0, 1.3f);
            draw_shadowed_text(dl, ImVec2(box_min.x + 6.0f, box_min.y + 4.0f), c4_col, buf);
            continue;
        }

        if (!ent.designer_name.empty()) {
            std::snprintf(buf, sizeof(buf), "%s [%.0fm]", ent.designer_name.c_str(), dist_m);
        } else {
            std::snprintf(buf, sizeof(buf), "Nesne [%.0fm]", dist_m);
        }

        const ImVec2 sz = ImGui::CalcTextSize(buf);
        const ImVec2 pos(scr->x - sz.x * 0.5f, scr->y - sz.y * 0.5f);

        dl->AddCircleFilled(ImVec2(scr->x, scr->y - sz.y * 0.5f - 4.0f), 2.5f, col, 10);
        draw_shadowed_text(dl, pos, col, buf);
    }
    (void)planted_c4;
}

void apply_native_glow_and_misc(
    const ProcessMemory& mem,
    const FrameSnapshot& snap,
    const GlowConfig& glow_cfg,
    const MiscConfig& misc_cfg,
    const OffsetRegistry& offsets
) {
#ifdef RITMADA_READ_ONLY_ONLY
    (void)mem;
    (void)snap;
    (void)glow_cfg;
    (void)misc_cfg;
    (void)offsets;
    return;
#else
    if (!mem.is_attached() || !mem.is_write_enabled() || !snap.in_game) {
        return;
    }

    // Native Glow
    if (glow_cfg.enabled && offsets.glow_gate().enabled &&
        offsets.m_iGlowType.value && offsets.m_glowColorOverride.value && offsets.m_bGlowing.value) {
        for (const PlayerEntity& p : snap.players) {
            if (!p.alive || p.dormant || p.health <= 0 || p.glow_addr == 0) {
                continue;
            }
            const bool is_teammate = (snap.local.team != 0 && p.team == snap.local.team);
            if (glow_cfg.enemies_only && is_teammate) {
                continue;
            }

            const Color4& col = is_teammate
                ? glow_cfg.team_color
                : ((!glow_cfg.visible_check_color || p.is_visible) ? glow_cfg.enemy_visible_color : glow_cfg.enemy_occluded_color);

            mem.write<std::int32_t>(p.glow_addr + *offsets.m_iGlowType.value, glow_cfg.glow_type);
            mem.write<std::uint32_t>(p.glow_addr + *offsets.m_glowColorOverride.value, pack_rgba_u32(col));
            mem.write<std::uint8_t>(p.glow_addr + *offsets.m_bGlowing.value, 1);
        }
    }

    // Misc Memory Writes (No-Flash & Viewmodel)
    if (offsets.misc_write_gate().enabled && snap.local.valid && snap.local.pawn_addr != 0) {
        if (misc_cfg.no_flash_enabled && offsets.m_flFlashMaxAlpha.value) {
            mem.write<float>(snap.local.pawn_addr + *offsets.m_flFlashMaxAlpha.value,
                             std::clamp(misc_cfg.no_flash_max_alpha, 0.0f, 255.0f));
        }

        if (misc_cfg.viewmodel_override) {
            if (offsets.m_flViewmodelOffsetX.value) {
                mem.write<float>(snap.local.pawn_addr + *offsets.m_flViewmodelOffsetX.value, misc_cfg.viewmodel_offset_x);
            }
            if (offsets.m_flViewmodelOffsetY.value) {
                mem.write<float>(snap.local.pawn_addr + *offsets.m_flViewmodelOffsetY.value, misc_cfg.viewmodel_offset_y);
            }
            if (offsets.m_flViewmodelOffsetZ.value) {
                mem.write<float>(snap.local.pawn_addr + *offsets.m_flViewmodelOffsetZ.value, misc_cfg.viewmodel_offset_z);
            }
            if (offsets.m_flViewmodelFOV.value) {
                mem.write<float>(snap.local.pawn_addr + *offsets.m_flViewmodelFOV.value, misc_cfg.viewmodel_fov);
            }
        }
    }
#endif
}

void MovementController::send_space_key(bool down) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = VK_SPACE;
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(VK_SPACE, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &in, sizeof(INPUT));
}

void MovementController::reset_state() {
    bhop_active_ = false;
    was_on_ground_ = false;
    current_landing_hit_ = true;
    if (space_injected_down_ || edge_jump_injected_down_) {
        send_space_key(false);
        space_injected_down_ = false;
        edge_jump_injected_down_ = false;
    }
}

void MovementController::update(const FrameSnapshot& snap,
                                const MiscConfig& cfg,
                                HWND cs2_hwnd,
                                bool menu_open) {
    if (cs2_hwnd == nullptr || GetForegroundWindow() != cs2_hwnd ||
        menu_open || !snap.in_game || !snap.local.alive ||
        (!cfg.bhop_enabled && !cfg.edge_jump_enabled)) {
        reset_state();
        return;
    }

    const bool on_ground = (snap.local.flags & kFlOnGround) != 0;

    // Edge Jump: trigger jump on ground -> air transition when edge_jump_key is held (or key == 0)
    if (cfg.edge_jump_enabled) {
        const bool ej_key_ok = (cfg.edge_jump_key <= 0) ||
                               ((GetAsyncKeyState(cfg.edge_jump_key) & 0x8000) != 0);
        if (ej_key_ok && was_on_ground_ && !on_ground) {
            if (!edge_jump_injected_down_ && !space_injected_down_) {
                send_space_key(true);
                edge_jump_injected_down_ = true;
            }
        } else if (edge_jump_injected_down_) {
            send_space_key(false);
            edge_jump_injected_down_ = false;
        }
    } else if (edge_jump_injected_down_) {
        send_space_key(false);
        edge_jump_injected_down_ = false;
    }

    // Bunnyhop with hitchance roll once per landing transition
    const int bhop_vk = (cfg.bhop_key > 0) ? cfg.bhop_key : VK_SPACE;
    const bool bhop_held = cfg.bhop_enabled && ((GetAsyncKeyState(bhop_vk) & 0x8000) != 0);
    if (bhop_held) {
        bhop_active_ = true;
        if (!was_on_ground_ && on_ground) {
            const int hc = std::clamp(cfg.bhop_hitchance_pct, 10, 100);
            if (hc >= 100) {
                current_landing_hit_ = true;
            } else {
                std::uniform_int_distribution<int> dist(1, 100);
                current_landing_hit_ = (dist(rng_) <= hc);
            }
        }

        if (on_ground && current_landing_hit_) {
            if (!space_injected_down_) {
                send_space_key(true);
                space_injected_down_ = true;
            }
        } else if (space_injected_down_) {
            send_space_key(false);
            space_injected_down_ = false;
        }
    } else {
        bhop_active_ = false;
        current_landing_hit_ = true;
        if (space_injected_down_) {
            send_space_key(false);
            space_injected_down_ = false;
        }
    }

    was_on_ground_ = on_ground;
}

} // namespace ritmada
