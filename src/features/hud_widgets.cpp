#include "features/hud_widgets.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#include <imgui.h>

#include "ui/theme.hpp"

namespace ritmada {

namespace {

void draw_shadowed_text(ImDrawList* dl, ImVec2 pos, ImU32 col, const char* text) {
    dl->AddText(ImVec2(pos.x + 1.0f, pos.y + 1.0f), IM_COL32(0, 0, 0, 220), text);
    dl->AddText(pos, col, text);
}

const char* observer_mode_label(int mode) {
    switch (mode) {
    case 4: return "1st";
    case 5: return "3rd";
    case 6: return "Free";
    default: return "Spec";
    }
}

} // namespace

void render_hud_widgets(
    const FrameSnapshot& snap,
    const HudConfig& hud_cfg,
    const Color4& accent,
    const HudRuntimeInfo& info,
    float screen_w,
    float screen_h
) {
    if (screen_w <= 0.0f || screen_h <= 0.0f) {
        return;
    }

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (dl == nullptr) {
        return;
    }

    const ImU32 accent_col = theme::to_imu32(accent, 1.0f);

    // 1. Neverlose Watermark (top-right)
    if (hud_cfg.watermark) {
        std::string wm_text;
        char wm_buf[192]{};
        if (info.attached) {
            std::snprintf(wm_buf, sizeof(wm_buf),
                          "DisplayHost  |  PID %u  |  %.0f FPS  |  %s",
                          info.pid, info.fps,
                          info.write_enabled ? "WRITE ON" : "SAFE • READ-ONLY");
            wm_text = wm_buf;
            if (info.worker_hz > 0.0f) {
                char hz_buf[32]{};
                std::snprintf(hz_buf, sizeof(hz_buf), "  |  %.0f Hz", info.worker_hz);
                wm_text += hz_buf;
            }
        } else {
            std::snprintf(wm_buf, sizeof(wm_buf),
                          "DisplayHost  |  BEKLEMEDE  |  %.0f FPS",
                          info.fps);
            wm_text = wm_buf;
        }
        if (info.stream_proof) {
            wm_text += "  |  [SP]";
        }

        const ImVec2 sz = ImGui::CalcTextSize(wm_text.c_str());
        const float pad_x = 12.0f;
        const float pad_y = 7.0f;
        const float box_w = sz.x + pad_x * 2.0f;
        const float box_h = sz.y + pad_y * 2.0f;
        const float x0 = screen_w - box_w - 16.0f;
        const float y0 = 14.0f;

        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + box_w, y0 + box_h),
                          IM_COL32(9, 13, 22, 228), 6.0f);
        dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + box_w, y0 + box_h),
                    theme::kBorder, 6.0f, 0, 1.0f);
        dl->AddRectFilled(ImVec2(x0 + 6.0f, y0), ImVec2(x0 + box_w - 6.0f, y0 + 2.0f),
                          accent_col, 1.0f);
        dl->AddText(ImVec2(x0 + pad_x, y0 + pad_y), theme::kTextPrimary, wm_text.c_str());
    }

    // 2. Keybind List (left-middle)
    if (hud_cfg.keybind_list) {
        struct BindRow {
            const char* name;
            const char* state;
            bool active;
        };
        std::vector<BindRow> rows;
        if (info.rage_active)    rows.push_back({"Ragebot", "AKTİF", true});
        if (info.legit_active)   rows.push_back({"Legitbot", "HOLD", true});
        if (info.trigger_active) rows.push_back({"Triggerbot", "HOLD", true});
        if (info.bhop_active)    rows.push_back({"Bunnyhop", "AKTİF", true});
        if (info.skins_active)   rows.push_back({"Skin Changer", "AKTİF", true});

        if (!rows.empty()) {
            const float x0 = 16.0f;
            const float y0 = screen_h * 0.38f;
            const float box_w = 186.0f;
            const float header_h = 24.0f;
            const float row_h = 20.0f;
            const float box_h = header_h + 6.0f + static_cast<float>(rows.size()) * row_h;

            dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + box_w, y0 + box_h),
                              IM_COL32(9, 13, 22, 220), 6.0f);
            dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + box_w, y0 + box_h),
                        theme::kBorder, 6.0f, 0, 1.0f);
            dl->AddRectFilled(ImVec2(x0 + 6.0f, y0), ImVec2(x0 + box_w - 6.0f, y0 + 2.0f),
                              accent_col, 1.0f);
            dl->AddText(ImVec2(x0 + 10.0f, y0 + 5.0f), theme::kTextPrimary, "Tuş Atamaları");
            dl->AddLine(ImVec2(x0 + 1.0f, y0 + header_h), ImVec2(x0 + box_w - 1.0f, y0 + header_h),
                        theme::kBorder, 1.0f);

            float ry = y0 + header_h + 4.0f;
            for (const auto& r : rows) {
                dl->AddText(ImVec2(x0 + 10.0f, ry), theme::kTextPrimary, r.name);
                const ImVec2 st_sz = ImGui::CalcTextSize(r.state);
                dl->AddText(ImVec2(x0 + box_w - st_sz.x - 10.0f, ry), accent_col, r.state);
                ry += row_h;
            }
        }
    }

    // 3. Spectator List
    if (hud_cfg.spectator_list && snap.in_game && !snap.spectators.empty()) {
        const float x0 = 16.0f;
        const float y0 = 224.0f;
        const float box_w = 210.0f;
        const float header_h = 24.0f;
        const float row_h = 19.0f;
        const std::size_t shown = std::min<std::size_t>(snap.spectators.size(), 10);
        const float box_h = header_h + 6.0f + static_cast<float>(shown) * row_h;

        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + box_w, y0 + box_h),
                          IM_COL32(9, 13, 22, 220), 6.0f);
        dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + box_w, y0 + box_h),
                    theme::kBorder, 6.0f, 0, 1.0f);
        dl->AddRectFilled(ImVec2(x0 + 6.0f, y0), ImVec2(x0 + box_w - 6.0f, y0 + 2.0f),
                          accent_col, 1.0f);

        char hdr[48]{};
        std::snprintf(hdr, sizeof(hdr), "İzleyiciler (%zu)", snap.spectators.size());
        dl->AddText(ImVec2(x0 + 10.0f, y0 + 5.0f), theme::kTextPrimary, hdr);
        dl->AddLine(ImVec2(x0 + 1.0f, y0 + header_h), ImVec2(x0 + box_w - 1.0f, y0 + header_h),
                    theme::kBorder, 1.0f);

        float ry = y0 + header_h + 4.0f;
        for (std::size_t i = 0; i < shown; ++i) {
            const auto& sp = snap.spectators[i];
            dl->AddText(ImVec2(x0 + 10.0f, ry), theme::kTextPrimary, sp.name.c_str());
            const char* mode = observer_mode_label(sp.observer_mode);
            const ImVec2 msz = ImGui::CalcTextSize(mode);
            dl->AddText(ImVec2(x0 + box_w - msz.x - 10.0f, ry), theme::kTextMuted, mode);
            ry += row_h;
        }
    }

    // 4. C4 Bomb Timer Bar (top-center)
    const WorldEntity* c4 = nullptr;
    for (const auto& we : snap.world_entities) {
        if (we.kind == WorldEntityKind::PlantedC4 && we.bomb_ticking && !we.bomb_defused) {
            c4 = &we;
            break;
        }
    }
    if (c4 != nullptr && snap.in_game) {
        const float rem = std::max(0.0f, c4->bomb_blow_time - snap.curtime);
        const float frac = std::clamp(rem / 40.0f, 0.0f, 1.0f);
        const char site = (c4->bomb_site == 0) ? 'A' : 'B';

        const float bar_w = 290.0f;
        const float bar_h = 40.0f;
        const float x0 = (screen_w - bar_w) * 0.5f;
        const float y0 = 18.0f;

        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + bar_w, y0 + bar_h),
                          IM_COL32(9, 13, 22, 232), 6.0f);
        dl->AddRect(ImVec2(x0, y0), ImVec2(x0 + bar_w, y0 + bar_h),
                    theme::kBorder, 6.0f, 0, 1.0f);

        char c4_txt[96]{};
        if (c4->bomb_being_defused) {
            const float def_rem = std::max(0.0f, c4->bomb_defuse_countdown - snap.curtime);
            std::snprintf(c4_txt, sizeof(c4_txt), "C4 [%c]  %.1fs  •  İmha: %.1fs", site, rem, def_rem);
        } else {
            std::snprintf(c4_txt, sizeof(c4_txt), "C4 [%c]  Patlama: %.1fs", site, rem);
        }

        const ImU32 bar_col = (rem < 5.0f) ? theme::kDanger : (rem < 10.0f ? theme::kWarning : accent_col);
        dl->AddText(ImVec2(x0 + 10.0f, y0 + 7.0f), theme::kTextPrimary, c4_txt);

        const float prog_y = y0 + 27.0f;
        const float prog_w = bar_w - 20.0f;
        dl->AddRectFilled(ImVec2(x0 + 10.0f, prog_y), ImVec2(x0 + 10.0f + prog_w, prog_y + 5.0f),
                          theme::kBgElevated, 2.5f);
        dl->AddRectFilled(ImVec2(x0 + 10.0f, prog_y), ImVec2(x0 + 10.0f + prog_w * frac, prog_y + 5.0f),
                          bar_col, 2.5f);
    }

    // 5. Velocity Indicator (bottom-center)
    if (hud_cfg.velocity_indicator && snap.in_game && snap.local.alive) {
        char vel_buf[32]{};
        std::snprintf(vel_buf, sizeof(vel_buf), "%.0f u/s", snap.local.speed_2d);
        const ImVec2 sz = ImGui::CalcTextSize(vel_buf);
        const ImVec2 pos((screen_w - sz.x) * 0.5f, screen_h - 68.0f);
        const ImU32 vcol = (snap.local.speed_2d >= 260.0f) ? theme::kSuccess :
                           (snap.local.speed_2d >= 180.0f ? accent_col : theme::kTextPrimary);
        draw_shadowed_text(dl, pos, vcol, vel_buf);
    }

    const float cx = screen_w * 0.5f;
    const float cy = screen_h * 0.5f;

    // 6. Hitmarker & Hitsound
    {
        static int prev_total_hits = 0;
        static float hit_fade_timer = 0.0f;

        if (!snap.in_game || snap.local.total_hits_on_server < prev_total_hits) {
            prev_total_hits = snap.in_game ? snap.local.total_hits_on_server : 0;
            hit_fade_timer = 0.0f;
        } else if (snap.local.total_hits_on_server > prev_total_hits) {
            prev_total_hits = snap.local.total_hits_on_server;
            hit_fade_timer = 0.30f;
            if (hud_cfg.hitsound) {
                std::thread([] { Beep(1650, 28); }).detach();
            }
        }

        const float dt = std::clamp(ImGui::GetIO().DeltaTime, 0.0f, 0.1f);
        if (hit_fade_timer > 0.0f) {
            if (hud_cfg.hitmarker) {
                const float alpha_f = std::clamp(hit_fade_timer / 0.30f, 0.0f, 1.0f);
                const auto a = static_cast<std::uint8_t>(alpha_f * 255.0f);
                const ImU32 hm_col = IM_COL32(255, 255, 255, a);
                const ImU32 hm_bg = IM_COL32(0, 0, 0, static_cast<std::uint8_t>(alpha_f * 200.0f));
                constexpr float inner = 4.5f;
                constexpr float outer = 11.5f;

                const ImVec2 dirs[4] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}};
                for (const auto& d : dirs) {
                    const ImVec2 p0(cx + d.x * inner, cy + d.y * inner);
                    const ImVec2 p1(cx + d.x * outer, cy + d.y * outer);
                    dl->AddLine(p0, p1, hm_bg, 3.0f);
                    dl->AddLine(p0, p1, hm_col, 1.6f);
                }
            }
            hit_fade_timer = std::max(0.0f, hit_fade_timer - dt);
        }
    }

    // 7. Sniper Crosshair (AWP=9, G3SG1=11, SCAR-20=38, SSG08=40)
    if (hud_cfg.sniper_crosshair && snap.in_game && snap.local.alive && !snap.local.is_scoped) {
        const std::uint16_t wid = snap.local.active_weapon_id;
        if (wid == 9 || wid == 40 || wid == 11 || wid == 38) {
            constexpr float gap = 3.5f;
            constexpr float len = 9.0f;
            const ImU32 bg = IM_COL32(0, 0, 0, 210);
            const ImU32 fg = accent_col;
            dl->AddLine(ImVec2(cx - len, cy), ImVec2(cx - gap, cy), bg, 3.0f);
            dl->AddLine(ImVec2(cx + gap, cy), ImVec2(cx + len, cy), bg, 3.0f);
            dl->AddLine(ImVec2(cx, cy - len), ImVec2(cx, cy - gap), bg, 3.0f);
            dl->AddLine(ImVec2(cx, cy + gap), ImVec2(cx, cy + len), bg, 3.0f);

            dl->AddLine(ImVec2(cx - len, cy), ImVec2(cx - gap, cy), fg, 1.4f);
            dl->AddLine(ImVec2(cx + gap, cy), ImVec2(cx + len, cy), fg, 1.4f);
            dl->AddLine(ImVec2(cx, cy - len), ImVec2(cx, cy - gap), fg, 1.4f);
            dl->AddLine(ImVec2(cx, cy + gap), ImVec2(cx, cy + len), fg, 1.4f);
            dl->AddCircleFilled(ImVec2(cx, cy), 1.8f, bg, 8);
            dl->AddCircleFilled(ImVec2(cx, cy), 1.1f, fg, 8);
        }
    }

    // 8. Dynamic Recoil Crosshair
    if (hud_cfg.recoil_crosshair && snap.in_game && snap.local.alive &&
        snap.local.shots_fired >= 1 && snap.local.aim_punch.is_finite()) {
        const float dx = -(screen_w / 90.0f) * snap.local.aim_punch.yaw;
        const float dy = (screen_h / 90.0f) * snap.local.aim_punch.pitch;
        const ImVec2 rc_pos(cx + dx, cy + dy);
        dl->AddCircle(rc_pos, 4.5f, theme::with_alpha(accent_col, 140), 16, 1.4f);
        dl->AddCircleFilled(rc_pos, 2.6f, IM_COL32(0, 0, 0, 220), 12);
        dl->AddCircleFilled(rc_pos, 1.8f, accent_col, 12);
    }
}

} // namespace ritmada
