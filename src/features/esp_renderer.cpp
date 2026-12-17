#include "features/esp_renderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

#include <imgui.h>

#include "features/skin_changer.hpp"
#include "game/math.hpp"
#include "ui/theme.hpp"

namespace ritmada {

namespace {

constexpr float kUnitToMeters = 0.01905f;
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;

int weapon_max_clip(std::uint16_t id) {
    switch (id) {
    case 1:  return 7;   // Deagle
    case 2:  return 30;  // Dualies
    case 3:  return 20;  // Five-SeveN
    case 4:  return 20;  // Glock
    case 7:  return 30;  // AK-47
    case 8:  return 30;  // AUG
    case 9:  return 5;   // AWP
    case 10: return 25;  // FAMAS
    case 11: return 20;  // G3SG1
    case 13: return 35;  // Galil
    case 14: return 100; // M249
    case 16: return 30;  // M4A4
    case 17: return 30;  // MAC-10
    case 19: return 50;  // P90
    case 23: return 30;  // MP5-SD
    case 24: return 25;  // UMP-45
    case 25: return 7;   // XM1014
    case 26: return 64;  // Bizon
    case 27: return 5;   // MAG-7
    case 28: return 150; // Negev
    case 29: return 7;   // Sawed-Off
    case 30: return 18;  // Tec-9
    case 32: return 13;  // P2000
    case 33: return 30;  // MP7
    case 34: return 30;  // MP9
    case 35: return 8;   // Nova
    case 36: return 13;  // P250
    case 38: return 20;  // SCAR-20
    case 39: return 30;  // SG 553
    case 40: return 10;  // SSG 08
    case 60: return 20;  // M4A1-S
    case 61: return 12;  // USP-S
    case 63: return 12;  // CZ75
    case 64: return 8;   // R8
    default: return 30;
    }
}

void draw_shadowed_text(ImDrawList* dl, ImVec2 pos, ImU32 col, const char* text) {
    dl->AddText(ImVec2(pos.x + 1.0f, pos.y + 1.0f), IM_COL32(0, 0, 0, 220), text);
    dl->AddText(pos, col, text);
}

constexpr std::array<std::pair<int, int>, 14> kSkeletonSegments = {{
    {6, 5},   // Head -> Neck
    {5, 4},   // Neck -> Chest
    {4, 2},   // Chest -> MidSpine
    {2, 0},   // MidSpine -> Pelvis
    {5, 8},   // Neck -> L_Shoulder
    {8, 9},   // L_Shoulder -> L_Elbow
    {9, 10},  // L_Elbow -> L_Hand
    {5, 13},  // Neck -> R_Shoulder
    {13, 14}, // R_Shoulder -> R_Elbow
    {14, 15}, // R_Elbow -> R_Hand
    {0, 23},  // Pelvis -> L_Knee
    {23, 24}, // L_Knee -> L_Foot
    {0, 26},  // Pelvis -> R_Knee
    {26, 27}  // R_Knee -> R_Foot
}};

void draw_3d_box(ImDrawList* dl,
                 const Vec3& origin,
                 float top_z,
                 const Mat4x4& vm,
                 float screen_w,
                 float screen_h,
                 ImU32 col,
                 float thickness) {
    constexpr float kExt = 16.0f;
    const std::array<Vec3, 8> corners = {{
        {origin.x - kExt, origin.y - kExt, origin.z},
        {origin.x + kExt, origin.y - kExt, origin.z},
        {origin.x + kExt, origin.y + kExt, origin.z},
        {origin.x - kExt, origin.y + kExt, origin.z},
        {origin.x - kExt, origin.y - kExt, top_z},
        {origin.x + kExt, origin.y - kExt, top_z},
        {origin.x + kExt, origin.y + kExt, top_z},
        {origin.x - kExt, origin.y + kExt, top_z}
    }};

    std::array<ImVec2, 8> pts{};
    for (std::size_t i = 0; i < 8; ++i) {
        const auto s = world_to_screen(corners[i], vm, screen_w, screen_h);
        if (!s.has_value()) {
            return;
        }
        pts[i] = ImVec2(s->x, s->y);
    }

    constexpr std::array<std::pair<int, int>, 12> edges = {{
        {0, 1}, {1, 2}, {2, 3}, {3, 0},
        {4, 5}, {5, 6}, {6, 7}, {7, 4},
        {0, 4}, {1, 5}, {2, 6}, {3, 7}
    }};
    for (const auto& [a, b] : edges) {
        dl->AddLine(pts[a], pts[b], IM_COL32(0, 0, 0, 180), thickness + 1.2f);
        dl->AddLine(pts[a], pts[b], col, thickness);
    }
}

void draw_offscreen_arrow(ImDrawList* dl,
                          const Vec3& local_pos,
                          float local_yaw_deg,
                          const Vec3& target_pos,
                          float radius_px,
                          float screen_w,
                          float screen_h,
                          ImU32 col) {
    const float dx = target_pos.x - local_pos.x;
    const float dy = target_pos.y - local_pos.y;
    const float target_yaw = std::atan2(dy, dx) / kDegToRad;
    float rel_deg = local_yaw_deg - target_yaw;
    while (rel_deg > 180.0f) rel_deg -= 360.0f;
    while (rel_deg < -180.0f) rel_deg += 360.0f;

    // 0 deg = straight ahead (screen up = -pi/2)
    const float screen_ang = (rel_deg - 90.0f) * kDegToRad;
    const float cx = screen_w * 0.5f;
    const float cy = screen_h * 0.5f;
    const float r = std::clamp(radius_px, 60.0f, std::min(cx, cy) - 24.0f);

    const ImVec2 tip(cx + std::cos(screen_ang) * r, cy + std::sin(screen_ang) * r);
    const float back_r = r - 14.0f;
    const float spread = 0.08f;
    const ImVec2 left(cx + std::cos(screen_ang - spread) * back_r, cy + std::sin(screen_ang - spread) * back_r);
    const ImVec2 right(cx + std::cos(screen_ang + spread) * back_r, cy + std::sin(screen_ang + spread) * back_r);

    dl->AddTriangleFilled(tip, left, right, col);
    dl->AddTriangle(tip, left, right, IM_COL32(0, 0, 0, 220), 1.3f);
}

} // namespace

void render_esp(const FrameSnapshot& snap,
                const VisualsConfig& cfg,
                const OffsetRegistry& offsets,
                float screen_w,
                float screen_h) {
    if (!cfg.enabled || !offsets.esp_gate().enabled || !snap.in_game) {
        return;
    }
    if (screen_w <= 0.0f || screen_h <= 0.0f) {
        return;
    }

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (dl == nullptr) {
        return;
    }

    const bool can_draw_skeleton = cfg.show_skeleton && offsets.skeleton_gate().enabled;

    for (const PlayerEntity& p : snap.players) {
        if (!p.alive || (!cfg.show_dormant && p.dormant) || p.health <= 0) {
            continue;
        }
        const bool is_teammate = (snap.local.team != 0 && p.team == snap.local.team);
        if (!cfg.show_teammates && is_teammate) {
            continue;
        }
        if (!is_plausible_world_pos(p.origin)) {
            continue;
        }

        const float dx = p.origin.x - snap.local.origin.x;
        const float dy = p.origin.y - snap.local.origin.y;
        const float dz = p.origin.z - snap.local.origin.z;
        const float dist_m = std::sqrt(dx * dx + dy * dy + dz * dz) * kUnitToMeters;
        if (dist_m > cfg.max_distance_m) {
            continue;
        }

        // Sound / Footstep Sonar ESP
        if (cfg.sound_esp && offsets.sound_esp_gate().enabled && snap.curtime > 0.0f) {
            const float age = snap.curtime - p.emit_sound_time;
            const float dur = std::max(0.05f, cfg.sound_ring_duration_s);
            if (age >= 0.0f && age <= dur) {
                constexpr int kRingSegments = 24;
                const float t = std::clamp(age / dur, 0.0f, 1.0f);
                const float radius = 10.0f + t * 44.0f;
                const float alpha = std::clamp(1.0f - t, 0.0f, 1.0f);
                const ImU32 ring_col = theme::to_imu32(cfg.sound_ring_color, alpha);
                const float ring_z = p.origin.z + 2.0f;
                for (int i = 0; i < kRingSegments; ++i) {
                    const float a0 = (static_cast<float>(i) / static_cast<float>(kRingSegments)) * 2.0f * kPi;
                    const float a1 = (static_cast<float>(i + 1) / static_cast<float>(kRingSegments)) * 2.0f * kPi;
                    const Vec3 w0{p.origin.x + std::cos(a0) * radius, p.origin.y + std::sin(a0) * radius, ring_z};
                    const Vec3 w1{p.origin.x + std::cos(a1) * radius, p.origin.y + std::sin(a1) * radius, ring_z};
                    const auto s0 = world_to_screen(w0, snap.view_matrix, screen_w, screen_h);
                    const auto s1 = world_to_screen(w1, snap.view_matrix, screen_w, screen_h);
                    if (s0.has_value() && s1.has_value()) {
                        dl->AddLine(ImVec2(s0->x, s0->y), ImVec2(s1->x, s1->y), ring_col, 1.8f);
                    }
                }
            }
        }

        const Color4& team_or_enemy = is_teammate
            ? cfg.team_color
            : (p.is_visible ? cfg.enemy_visible_color : cfg.enemy_occluded_color);
        const ImU32 base_col = theme::to_imu32(team_or_enemy, 1.0f);

        const Vec3 head_top = is_plausible_world_pos(p.eye_pos)
            ? Vec3{p.eye_pos.x, p.eye_pos.y, p.eye_pos.z + 8.5f}
            : Vec3{p.origin.x, p.origin.y, p.origin.z + 72.0f};

        const auto feet_opt = world_to_screen(p.origin, snap.view_matrix, screen_w, screen_h);
        const auto head_opt = world_to_screen(head_top, snap.view_matrix, screen_w, screen_h);

        const bool on_screen = feet_opt.has_value() && head_opt.has_value() &&
                               feet_opt->x >= 0.0f && feet_opt->x <= screen_w &&
                               feet_opt->y >= 0.0f && head_opt->y <= screen_h;

        if (!on_screen) {
            if (cfg.offscreen_arrows && !is_teammate) {
                draw_offscreen_arrow(dl, snap.local.origin, snap.local.view_angles.yaw,
                                     p.origin, cfg.offscreen_radius_px, screen_w, screen_h, base_col);
            }
            continue;
        }

        const Vec2 feet_s = *feet_opt;
        const Vec2 head_s = *head_opt;

        const float box_h = std::max(10.0f, feet_s.y - head_s.y);
        const float box_w = box_h * 0.52f;
        const float x0 = feet_s.x - box_w * 0.5f;
        const float y0 = head_s.y;
        const float x1 = x0 + box_w;
        const float y1 = feet_s.y;

        if (cfg.show_snaplines) {
            dl->AddLine(
                ImVec2(screen_w * 0.5f, screen_h),
                ImVec2(feet_s.x, y1),
                theme::to_imu32(team_or_enemy, 0.75f),
                1.2f
            );
        }

        if (cfg.box_style != BoxStyle::None) {
            if (cfg.box_fill && cfg.box_style != BoxStyle::Box3D) {
                if (cfg.box_gradient_fill) {
                    const ImU32 top_col = theme::to_imu32(team_or_enemy, 0.28f);
                    const ImU32 bot_col = theme::to_imu32(team_or_enemy, 0.04f);
                    dl->AddRectFilledMultiColor(
                        ImVec2(x0, y0),
                        ImVec2(x1, y1),
                        top_col,
                        top_col,
                        bot_col,
                        bot_col
                    );
                } else {
                    dl->AddRectFilled(
                        ImVec2(x0, y0),
                        ImVec2(x1, y1),
                        theme::to_imu32(team_or_enemy, 0.14f)
                    );
                }
            }

            if (cfg.box_style == BoxStyle::Full) {
                dl->AddRect(ImVec2(x0 - 1.0f, y0 - 1.0f), ImVec2(x1 + 1.0f, y1 + 1.0f),
                            IM_COL32(0, 0, 0, 190), 0.0f, 0, 1.0f);
                dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), base_col, 0.0f, 0, cfg.box_thickness);
            } else if (cfg.box_style == BoxStyle::Corner) {
                const float cl = std::max(4.0f, box_w * 0.26f);
                const auto draw_corner = [&](ImVec2 a, ImVec2 b, ImVec2 c) {
                    dl->AddLine(a, b, IM_COL32(0, 0, 0, 190), cfg.box_thickness + 1.4f);
                    dl->AddLine(b, c, IM_COL32(0, 0, 0, 190), cfg.box_thickness + 1.4f);
                    dl->AddLine(a, b, base_col, cfg.box_thickness);
                    dl->AddLine(b, c, base_col, cfg.box_thickness);
                };
                draw_corner(ImVec2(x0, y0 + cl), ImVec2(x0, y0), ImVec2(x0 + cl, y0));
                draw_corner(ImVec2(x1 - cl, y0), ImVec2(x1, y0), ImVec2(x1, y0 + cl));
                draw_corner(ImVec2(x0, y1 - cl), ImVec2(x0, y1), ImVec2(x0 + cl, y1));
                draw_corner(ImVec2(x1 - cl, y1), ImVec2(x1, y1), ImVec2(x1, y1 - cl));
            } else if (cfg.box_style == BoxStyle::Box3D) {
                draw_3d_box(dl, p.origin, head_top.z, snap.view_matrix, screen_w, screen_h,
                            base_col, cfg.box_thickness);
            }
        }

        if (can_draw_skeleton && p.bones_valid) {
            const ImU32 sk_col = theme::to_imu32(cfg.skeleton_color, 1.0f);
            if (cfg.skeleton_head_circle && is_plausible_world_pos(p.bones[6])) {
                if (const auto hc = world_to_screen(p.bones[6], snap.view_matrix, screen_w, screen_h)) {
                    const float hr = std::clamp(box_h * 0.065f, 3.0f, 12.0f);
                    dl->AddCircle(ImVec2(hc->x, hc->y), hr, sk_col, 16, 1.25f);
                }
            }
            for (const auto& [b0, b1] : kSkeletonSegments) {
                if (b0 < 0 || b1 < 0 ||
                    static_cast<std::size_t>(b0) >= kBoneCount ||
                    static_cast<std::size_t>(b1) >= kBoneCount) {
                    continue;
                }
                const Vec3& w0 = p.bones[static_cast<std::size_t>(b0)];
                const Vec3& w1 = p.bones[static_cast<std::size_t>(b1)];
                if (!is_plausible_world_pos(w0) || !is_plausible_world_pos(w1)) {
                    continue;
                }
                const auto s0 = world_to_screen(w0, snap.view_matrix, screen_w, screen_h);
                const auto s1 = world_to_screen(w1, snap.view_matrix, screen_w, screen_h);
                if (s0.has_value() && s1.has_value()) {
                    dl->AddLine(ImVec2(s0->x, s0->y), ImVec2(s1->x, s1->y), sk_col, 1.25f);
                }
            }
        }

        const Vec3 head_anchor = (p.bones_valid && is_plausible_world_pos(p.bones[6])) ? p.bones[6] : p.eye_pos;
        if (cfg.show_eye_line && is_plausible_world_pos(p.eye_pos)) {
            const Vec3 eye_end = p.eye_pos + angle_to_forward(p.eye_angles) * std::max(10.0f, cfg.eye_line_length);
            const auto e0 = world_to_screen(p.eye_pos, snap.view_matrix, screen_w, screen_h);
            const auto e1 = world_to_screen(eye_end, snap.view_matrix, screen_w, screen_h);
            if (e0.has_value() && e1.has_value()) {
                dl->AddLine(ImVec2(e0->x, e0->y), ImVec2(e1->x, e1->y), base_col, 1.5f);
                dl->AddCircleFilled(ImVec2(e1->x, e1->y), 2.3f, base_col, 10);
            }
        }
        if (cfg.show_head_dot && is_plausible_world_pos(head_anchor)) {
            if (const auto hc = world_to_screen(head_anchor, snap.view_matrix, screen_w, screen_h)) {
                const float r = std::clamp(box_h * 0.04f, 2.2f, 5.0f);
                dl->AddCircleFilled(ImVec2(hc->x, hc->y), r + 1.2f, IM_COL32(0, 0, 0, 200), 12);
                dl->AddCircleFilled(ImVec2(hc->x, hc->y), r, base_col, 12);
            }
        }

        if (cfg.show_health_bar) {
            const float hp_frac = std::clamp(static_cast<float>(p.health) / 100.0f, 0.0f, 1.0f);
            const float bx = x0 - 6.0f;
            dl->AddRectFilled(ImVec2(bx - 3.0f, y0 - 1.0f), ImVec2(bx + 1.0f, y1 + 1.0f), IM_COL32(0, 0, 0, 200));
            const ImU32 hp_col = IM_COL32(
                static_cast<int>(255.0f * (1.0f - hp_frac)),
                static_cast<int>(255.0f * hp_frac),
                40,
                255
            );
            dl->AddRectFilled(ImVec2(bx - 2.0f, y1 - box_h * hp_frac), ImVec2(bx, y1), hp_col);
            if (cfg.show_hp_text && p.health < 100) {
                char hp_buf[16]{};
                std::snprintf(hp_buf, sizeof(hp_buf), "%d", p.health);
                const ImVec2 hsz = ImGui::CalcTextSize(hp_buf);
                const float ty = std::clamp(y1 - box_h * hp_frac - hsz.y * 0.5f, y0, y1 - hsz.y);
                draw_shadowed_text(dl, ImVec2(bx - hsz.x - 5.0f, ty), theme::kTextPrimary, hp_buf);
            }
        } else if (cfg.show_hp_text) {
            char hp_buf[16]{};
            std::snprintf(hp_buf, sizeof(hp_buf), "%d HP", p.health);
            const ImVec2 hsz = ImGui::CalcTextSize(hp_buf);
            draw_shadowed_text(dl, ImVec2(x0 - hsz.x - 5.0f, y0), theme::kTextPrimary, hp_buf);
        }

        if (cfg.show_armor_bar && p.armor > 0) {
            const float ar_frac = std::clamp(static_cast<float>(p.armor) / 100.0f, 0.0f, 1.0f);
            const float bx = x1 + 4.0f;
            dl->AddRectFilled(ImVec2(bx - 1.0f, y0 - 1.0f), ImVec2(bx + 3.0f, y1 + 1.0f), IM_COL32(0, 0, 0, 200));
            dl->AddRectFilled(ImVec2(bx, y1 - box_h * ar_frac), ImVec2(bx + 2.0f, y1), IM_COL32(0x00, 0xB4, 0xFF, 255));
        }

        // Right-side flags (SCOPED, DEF, KIT, HK, $money, FLASH)
        if (cfg.show_flags) {
            float flag_x = x1 + (cfg.show_armor_bar && p.armor > 0 ? 9.0f : 5.0f);
            float flag_y = y0;
            auto push_flag = [&](const char* txt, ImU32 col) {
                draw_shadowed_text(dl, ImVec2(flag_x, flag_y), col, txt);
                flag_y += 12.0f;
            };
            if (p.is_scoped) push_flag("SCOPED", IM_COL32(0x38, 0xBD, 0xF8, 255));
            if (p.is_defusing) push_flag("DEF", theme::kDanger);
            if (p.has_defuser) push_flag("KIT", theme::kSuccess);
            if (p.has_helmet) push_flag("HK", theme::kTextPrimary);
            else if (p.armor > 0) push_flag("K", theme::kTextMuted);
            if (p.is_flashed) push_flag("FLASH", theme::kWarning);
            if (cfg.show_money && p.money >= 0) {
                char mbuf[24]{};
                std::snprintf(mbuf, sizeof(mbuf), "$%d", p.money);
                push_flag(mbuf, theme::kSuccess);
            }
        }

        if (cfg.show_name && !p.name.empty()) {
            const ImVec2 nsz = ImGui::CalcTextSize(p.name.c_str());
            draw_shadowed_text(dl, ImVec2(feet_s.x - nsz.x * 0.5f, y0 - nsz.y - 3.0f),
                               theme::kTextPrimary, p.name.c_str());
        }

        float bottom_y = y1 + 3.0f;
        if (cfg.show_ammo_bar && p.weapon_clip1 >= 0) {
            const int max_clip = weapon_max_clip(p.weapon_id);
            const float clip_frac = std::clamp(static_cast<float>(p.weapon_clip1) / static_cast<float>(max_clip), 0.0f, 1.0f);
            dl->AddRectFilled(ImVec2(x0 - 1.0f, bottom_y), ImVec2(x1 + 1.0f, bottom_y + 4.0f), IM_COL32(0, 0, 0, 200));
            dl->AddRectFilled(ImVec2(x0, bottom_y + 1.0f), ImVec2(x0 + box_w * clip_frac, bottom_y + 3.0f),
                              IM_COL32(0x00, 0xB4, 0xFF, 255));
            bottom_y += 6.0f;
        }

        if (cfg.show_weapon && p.weapon_id != 0) {
            const char* wname = weapon_name_by_id(p.weapon_id);
            if (wname[0] != '\0') {
                const ImVec2 wsz = ImGui::CalcTextSize(wname);
                draw_shadowed_text(dl, ImVec2(feet_s.x - wsz.x * 0.5f, bottom_y),
                                   theme::kTextPrimary, wname);
                bottom_y += wsz.y + 1.0f;
            }
        }

        if (cfg.show_distance) {
            char dbuf[24]{};
            std::snprintf(dbuf, sizeof(dbuf), "%.0fm", dist_m);
            const ImVec2 dsz = ImGui::CalcTextSize(dbuf);
            draw_shadowed_text(dl, ImVec2(feet_s.x - dsz.x * 0.5f, bottom_y),
                               theme::kTextMuted, dbuf);
        }
    }
}

} // namespace ritmada
