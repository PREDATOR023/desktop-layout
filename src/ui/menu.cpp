#include "ui/menu.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <vector>

#include "features/skin_changer.hpp"
#include "stealth/obf_string.hpp"
#include "ui/icons.hpp"
#include "ui/theme.hpp"
#include "ui/widgets.hpp"

namespace ritmada {

namespace {

bool icontains(const char* haystack, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    if (!haystack || haystack[0] == '\0') return false;
    const std::string h(haystack);
    const std::string n(needle);
    auto it = std::search(
        h.begin(), h.end(),
        n.begin(), n.end(),
        [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) ==
                   std::tolower(static_cast<unsigned char>(b));
        }
    );
    return it != h.end();
}

const char* source_label(OffsetSource src) {
    switch (src) {
    case OffsetSource::VerifiedDefault:  return "1.42.0.1";
    case OffsetSource::LiveAobScan:      return "AOB";
    case OffsetSource::LiveSchemaSystem: return "Schema";
    case OffsetSource::DumperJson:       return "JSON";
    case OffsetSource::Unset:
    default:                             return "Eksik";
    }
}

ImU32 source_bg_col(OffsetSource src) {
    switch (src) {
    case OffsetSource::VerifiedDefault:
    case OffsetSource::LiveAobScan:      return theme::with_alpha(theme::kSuccess, 42);
    case OffsetSource::LiveSchemaSystem: return IM_COL32(0x3B, 0x82, 0xF6, 42);
    case OffsetSource::DumperJson:       return theme::with_alpha(theme::kWarning, 42);
    case OffsetSource::Unset:
    default:                             return theme::with_alpha(theme::kDanger, 48);
    }
}

ImU32 source_txt_col(OffsetSource src) {
    switch (src) {
    case OffsetSource::VerifiedDefault:
    case OffsetSource::LiveAobScan:      return theme::kSuccess;
    case OffsetSource::LiveSchemaSystem: return IM_COL32(0x60, 0xA5, 0xFA, 0xFF);
    case OffsetSource::DumperJson:       return theme::kWarning;
    case OffsetSource::Unset:
    default:                             return theme::kDanger;
    }
}

void draw_gate_banner(const char* title, const FeatureGate& gate) {
    if (gate.enabled) {
        return;
    }
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(theme::with_alpha(theme::kDanger, 32)));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(theme::with_alpha(theme::kDanger, 140)));
    ImGui::BeginChild(title, ImVec2(0.0f, 36.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(10.0f, 8.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(theme::kDanger));
    ImGui::Text("%s Kapalı: %s", title,
                gate.reason.empty() ? "Gerekli offset eksik" : gate.reason.c_str());
    ImGui::PopStyleColor();
    ImGui::EndChild();
    ImGui::PopStyleColor(2);
    ImGui::Spacing();
}

template <typename Container>
WeaponSkinConfig& get_or_create_skin(Container& weapons, std::uint16_t weapon_id) {
    if constexpr (requires { weapons[weapon_id]; }) {
        WeaponSkinConfig& entry = weapons[weapon_id];
        entry.weapon_id = weapon_id;
        return entry;
    } else {
        for (auto& w : weapons) {
            if (w.weapon_id == weapon_id) {
                return w;
            }
        }
        WeaponSkinConfig fresh{};
        fresh.weapon_id = weapon_id;
        weapons.push_back(fresh);
        return weapons.back();
    }
}

} // namespace

void TacticalMenu::render(AppConfig& cfg,
                          OffsetRegistry& offsets,
                          const FrameSnapshot& snap,
                          MenuRuntimeState& state,
                          ImFont* mono_font) {
    if (!state.menu_open) {
        return;
    }

    theme::apply_tactical_theme(state.accent_color);

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(980.0f, 650.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(
        ImVec2(vp->Pos.x + (vp->Size.x - 980.0f) * 0.5f, vp->Pos.y + (vp->Size.y - 650.0f) * 0.5f),
        ImGuiCond_FirstUseEver
    );
    ImGui::SetNextWindowSizeConstraints(ImVec2(860.0f, 560.0f), ImVec2(1440.0f, 960.0f));

    const ImGuiWindowFlags win_flags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoScrollWithMouse;

    if (!ImGui::Begin(OBF_S("Ritmada // CS2").c_str(), nullptr, win_flags)) {
        ImGui::End();
        return;
    }

    render_top_bar(offsets, state, state.accent_color);

    const float content_h = ImGui::GetContentRegionAvail().y;
    ImGui::BeginChild("##sidebar_wrap", ImVec2(196.0f, content_h), false, ImGuiWindowFlags_NoScrollbar);
    render_sidebar(snap, state, state.accent_color);
    ImGui::EndChild();

    ImGui::SameLine(0.0f, 0.0f);
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(p.x, p.y), ImVec2(p.x, p.y + content_h), theme::kBorder, 1.0f
        );
        ImGui::Dummy(ImVec2(1.0f, content_h));
    }
    ImGui::SameLine(0.0f, 0.0f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 14.0f));
    ImGui::BeginChild("##main_content", ImVec2(0.0f, content_h), false, ImGuiWindowFlags_AlwaysUseWindowPadding);

    switch (active_tab_) {
    case Tab::Ragebot:
        render_rage_tab(cfg, offsets, state.accent_color);
        break;
    case Tab::Legitbot:
        render_legit_tab(cfg, offsets, state.accent_color);
        break;
    case Tab::Players:
        render_players_tab(cfg, state.accent_color);
        break;
    case Tab::WorldGlow:
        render_world_glow_tab(cfg, offsets, state.accent_color);
        break;
    case Tab::RadarHud:
        render_radar_hud_tab(cfg, state.accent_color);
        break;
    case Tab::SkinChanger:
        render_skin_changer_tab(cfg, offsets, state, state.accent_color);
        break;
    case Tab::MovementView:
        render_movement_view_tab(cfg, offsets, state, state.accent_color);
        break;
    case Tab::OffsetsLive:
        render_offsets_tab(offsets, state, mono_font, state.accent_color);
        break;
    case Tab::Configs:
        render_configs_tab(cfg, state);
        break;
    }

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::End();
}

void TacticalMenu::render_top_bar(const OffsetRegistry& offsets,
                                  MenuRuntimeState& state,
                                  const Color4& accent) {
    const float bar_h = 54.0f;
    const ImVec2 bar_pos = ImGui::GetCursorScreenPos();
    const float bar_w = ImGui::GetContentRegionAvail().x;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(bar_pos, ImVec2(bar_pos.x + bar_w, bar_pos.y + bar_h),
                      theme::kBgCard, 8.0f, ImDrawFlags_RoundCornersTop);
    dl->AddLine(ImVec2(bar_pos.x, bar_pos.y + bar_h), ImVec2(bar_pos.x + bar_w, bar_pos.y + bar_h),
                theme::kBorder, 1.0f);
    dl->AddRectFilled(ImVec2(bar_pos.x + 14.0f, bar_pos.y + 15.0f),
                      ImVec2(bar_pos.x + 17.0f, bar_pos.y + bar_h - 15.0f),
                      theme::to_imu32(accent, 1.0f), 2.0f);

    // Active profile badge
    ImGui::SetCursorScreenPos(ImVec2(bar_pos.x + 26.0f, bar_pos.y + 15.0f));
    {
        char prof_badge[64]{};
        std::snprintf(prof_badge, sizeof(prof_badge), "Profil: %s", state.current_profile.c_str());
        widgets::status_pill(prof_badge, theme::kBgElevated, theme::kTextPrimary);
    }

    // Quick-Save icon button
    ImGui::SameLine(0.0f, 8.0f);
    ImGui::SetCursorPosY(bar_pos.y - ImGui::GetWindowPos().y + 14.0f);
    {
        const ImVec2 qs_pos = ImGui::GetCursorScreenPos();
        const bool qs_clicked = ImGui::InvisibleButton("##quick_save_btn", ImVec2(28.0f, 26.0f));
        const bool qs_hov = ImGui::IsItemHovered();
        dl->AddRectFilled(qs_pos, ImVec2(qs_pos.x + 28.0f, qs_pos.y + 26.0f),
                          qs_hov ? theme::to_imu32(accent, 0.25f) : theme::kBgElevated, 5.0f);
        dl->AddRect(qs_pos, ImVec2(qs_pos.x + 28.0f, qs_pos.y + 26.0f),
                    qs_hov ? theme::to_imu32(accent, 0.9f) : theme::kBorder, 5.0f);
        draw_icon(dl, Icon::Save, ImVec2(qs_pos.x + 14.0f, qs_pos.y + 13.0f), 14.0f,
                  qs_hov ? theme::kTextPrimary : theme::to_imu32(accent, 1.0f));
        if (qs_clicked) {
            state.request_quick_save = true;
            state.last_status_msg = "Hızlı kaydetme tetiklendi.";
        }
        if (qs_hov) {
            ImGui::SetTooltip("Aktif profili hızlı kaydet");
        }
    }

    ImGui::SameLine(0.0f, 10.0f);
    ImGui::SetCursorPosY(bar_pos.y - ImGui::GetWindowPos().y + 14.0f);
    ImGui::SetNextItemWidth(160.0f);
    if (ImGui::InputTextWithHint("##global_search", "Arama...", search_buf_, sizeof(search_buf_))) {
        if (icontains("Ragebot", search_buf_) || icontains("Auto", search_buf_)) active_tab_ = Tab::Ragebot;
        else if (icontains("Legitbot", search_buf_) || icontains("Trigger", search_buf_)) active_tab_ = Tab::Legitbot;
        else if (icontains("Players", search_buf_) || icontains("ESP", search_buf_)) active_tab_ = Tab::Players;
        else if (icontains("Glow", search_buf_) || icontains("World", search_buf_)) active_tab_ = Tab::WorldGlow;
        else if (icontains("Radar", search_buf_) || icontains("HUD", search_buf_)) active_tab_ = Tab::RadarHud;
        else if (icontains("Skin", search_buf_) || icontains("PaintKit", search_buf_)) active_tab_ = Tab::SkinChanger;
        else if (icontains("Bhop", search_buf_) || icontains("Viewmodel", search_buf_) || icontains("Flash", search_buf_) || icontains("Edge", search_buf_)) active_tab_ = Tab::MovementView;
        else if (icontains("Offset", search_buf_) || icontains("Schema", search_buf_)) active_tab_ = Tab::OffsetsLive;
        else if (icontains("Config", search_buf_) || icontains("Profil", search_buf_)) active_tab_ = Tab::Configs;
    }

    ImGui::SameLine(0.0f, 10.0f);
    ImGui::SetCursorPosY(bar_pos.y - ImGui::GetWindowPos().y + 15.0f);
    if (state.attached) {
        char pid_buf[64]{};
        std::snprintf(pid_buf, sizeof(pid_buf), "CS2 • %u", state.pid);
        widgets::status_pill(pid_buf, theme::with_alpha(theme::kSuccess, 40), theme::kSuccess);
    } else {
        widgets::status_pill("Hedef bekleniyor", theme::with_alpha(theme::kWarning, 40), theme::kWarning);
    }

    ImGui::SameLine(0.0f, 6.0f);
    ImGui::SetCursorPosY(bar_pos.y - ImGui::GetWindowPos().y + 15.0f);
    const BuildValidation& bv = offsets.validation;
    if (bv.pe_checked && bv.pe_matched) {
        widgets::status_pill("PE OK", theme::with_alpha(theme::kSuccess, 32), theme::kSuccess);
    } else if (bv.pe_checked) {
        widgets::status_pill("PE UYUMSUZ", theme::with_alpha(theme::kDanger, 36), theme::kDanger);
    } else {
        widgets::status_pill("PE ?", theme::with_alpha(theme::kWarning, 32), theme::kWarning);
    }

    ImGui::SameLine(0.0f, 6.0f);
    ImGui::SetCursorPosY(bar_pos.y - ImGui::GetWindowPos().y + 15.0f);
    if (state.write_enabled) {
        widgets::status_pill("WRITE ON", theme::with_alpha(theme::kWarning, 40), theme::kWarning);
    } else {
        widgets::status_pill("SAFE • READ-ONLY", theme::with_alpha(theme::kSuccess, 36), theme::kSuccess);
    }

    if (state.stream_proof) {
        ImGui::SameLine(0.0f, 6.0f);
        ImGui::SetCursorPosY(bar_pos.y - ImGui::GetWindowPos().y + 15.0f);
        const ImU32 sp_col = theme::to_imu32(accent, 1.0f);
        widgets::status_pill("SP", theme::with_alpha(sp_col, 40), sp_col);
    }

    ImGui::SameLine(0.0f, 6.0f);
    ImGui::SetCursorPosY(bar_pos.y - ImGui::GetWindowPos().y + 15.0f);
    if (state.relative_z_order) {
        widgets::status_pill("REL-Z", theme::with_alpha(theme::kSuccess, 36), theme::kSuccess);
    } else {
        widgets::status_pill("TOPMOST", theme::with_alpha(theme::kWarning, 40), theme::kWarning);
    }

    char right_buf[80]{};
    std::snprintf(right_buf, sizeof(right_buf), "%.0f FPS | INS / END", state.fps);
    const ImVec2 r_sz = ImGui::CalcTextSize(right_buf);
    dl->AddText(
        ImVec2(bar_pos.x + bar_w - r_sz.x - 14.0f, bar_pos.y + (bar_h - r_sz.y) * 0.5f),
        theme::kTextMuted,
        right_buf
    );

    ImGui::SetCursorScreenPos(ImVec2(bar_pos.x, bar_pos.y));
    ImGui::Dummy(ImVec2(bar_w, bar_h));
}

void TacticalMenu::render_sidebar(const FrameSnapshot& snap,
                                  const MenuRuntimeState& state,
                                  const Color4& accent) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float w = ImGui::GetContentRegionAvail().x;
    const float h = ImGui::GetContentRegionAvail().y;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), theme::kBgSidebar, 8.0f, ImDrawFlags_RoundCornersBottomLeft);

    // Top Neverlose logo + header
    draw_icon(dl, Icon::Logo, ImVec2(pos.x + 24.0f, pos.y + 22.0f), 20.0f, theme::to_imu32(accent, 1.0f));
    dl->AddText(ImVec2(pos.x + 42.0f, pos.y + 14.0f), theme::kTextPrimary, OBF_S("Neverlose // CS2").c_str());
    dl->AddLine(ImVec2(pos.x + 12.0f, pos.y + 42.0f), ImVec2(pos.x + w - 12.0f, pos.y + 42.0f), theme::kBorder, 1.0f);

    struct SideEntry {
        bool is_header;
        Tab id;
        Icon icon;
        const char* label;
    };
    static constexpr std::array<SideEntry, 14> kEntries = {{
        {true,  Tab::Ragebot,      Icon::Rage,    "AIMBOT"},
        {false, Tab::Ragebot,      Icon::Rage,    "Ragebot"},
        {false, Tab::Legitbot,     Icon::Legit,   "Legitbot"},
        {true,  Tab::Players,      Icon::Players, "VISUALS"},
        {false, Tab::Players,      Icon::Players, "Players"},
        {false, Tab::WorldGlow,    Icon::World,   "World & Glow"},
        {false, Tab::RadarHud,     Icon::Radar,   "Radar & HUD"},
        {true,  Tab::SkinChanger,  Icon::Skins,   "CHANGERS"},
        {false, Tab::SkinChanger,  Icon::Skins,   "Skin Changer"},
        {true,  Tab::MovementView, Icon::Misc,    "MISC"},
        {false, Tab::MovementView, Icon::Misc,    "Movement & View"},
        {true,  Tab::OffsetsLive,  Icon::Offsets, "SYSTEM"},
        {false, Tab::OffsetsLive,  Icon::Offsets, "Offsets & Live"},
        {false, Tab::Configs,      Icon::Configs, "Configs"}
    }};

    ImGui::SetCursorPos(ImVec2(10.0f, 48.0f));
    const float btn_w = w - 20.0f;
    for (const auto& e : kEntries) {
        if (e.is_header) {
            ImGui::Dummy(ImVec2(0.0f, 4.0f));
            ImGui::SetCursorPosX(14.0f);
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(theme::kTextMuted), "%s", e.label);
            ImGui::SetCursorPosX(10.0f);
            continue;
        }

        const bool selected = (active_tab_ == e.id);
        if (widgets::icon_nav_button(e.icon, e.label, selected, accent, btn_w)) {
            active_tab_ = e.id;
        }
        ImGui::SetCursorPosX(10.0f);
    }

    // Bottom footer card
    const float footer_h = 74.0f;
    const ImVec2 f0(pos.x + 10.0f, pos.y + h - footer_h - 10.0f);
    const ImVec2 f1(pos.x + w - 10.0f, pos.y + h - 10.0f);
    dl->AddRectFilled(f0, f1, theme::kBgElevated, 6.0f);
    dl->AddRect(f0, f1, theme::kBorder, 6.0f, 0, 1.0f);

#ifdef RITMADA_READ_ONLY_ONLY
    const char* safety_str = "COMPILE-SAFE";
    const ImU32 safety_col = theme::kSuccess;
#else
    const char* safety_str = state.write_enabled ? "WRITE ARMED" : "SAFE READ-ONLY";
    const ImU32 safety_col = state.write_enabled ? theme::kWarning : theme::kSuccess;
#endif

    draw_icon(dl, Icon::Shield, ImVec2(f0.x + 18.0f, f0.y + 18.0f), 14.0f, safety_col);
    dl->AddText(ImVec2(f0.x + 32.0f, f0.y + 11.0f), safety_col, safety_str);

    const char* map_str = snap.map_name.empty() ? "Harita: Menü" : snap.map_name.c_str();
    dl->AddText(ImVec2(f0.x + 10.0f, f0.y + 31.0f), theme::kTextPrimary, map_str);

    char perf_buf[64]{};
    std::snprintf(perf_buf, sizeof(perf_buf), "%.0f FPS / %.0f Hz", state.fps, state.worker_hz);
    dl->AddText(ImVec2(f0.x + 10.0f, f0.y + 49.0f), theme::kTextMuted, perf_buf);
}

void TacticalMenu::render_rage_tab(AppConfig& cfg, const OffsetRegistry& offsets, const Color4& accent) {
    draw_gate_banner("Ragebot", offsets.rage_gate());
    widgets::info_banner("##rage_ext_note",
                         "External SendInput Aim (Silent Aim ve Auto-Wall Internal hook gerektirir)",
                         theme::kWarning);

    RageConfig& r = cfg.rage;
    if (widgets::begin_card("Genel Ragebot")) {
        widgets::toggle_switch("Ragebot Aktif", &r.enabled, accent);
        widgets::hotkey_picker("Aktivasyon Tuşu (Yok = Her Zaman)", &r.key, accent);
        {
            const char* modes[] = {"Basılı Tut (Hold)", "Aç/Kapat (Toggle)", "Her Zaman (Always On)"};
            int mode_idx = static_cast<int>(r.mode);
            ImGui::SetNextItemWidth(220.0f);
            if (ImGui::Combo("Tuş Modu##rage_mode", &mode_idx, modes, 3)) {
                r.mode = static_cast<KeybindMode>(mode_idx);
                r.always_on = (r.mode == KeybindMode::AlwaysOn);
            }
        }
        widgets::toggle_switch("Her Zaman Aktif (Always On)", &r.always_on, accent);
        widgets::toggle_switch("Takım Arkadaşını Hedefle", &r.target_team, accent);
        widgets::toggle_switch("Sadece Görünür (Spotted)", &r.visible_only, accent);
        widgets::toggle_switch("Smoke Kontrolü (Smoke Check)", &r.smoke_check, accent);
        widgets::toggle_switch("Flash Kontrolü (Flash Check)", &r.flash_check, accent);
        widgets::slider_float_pill("Hız Öngörüsü (Velocity Lead)", &r.velocity_lead_ms, 0.0f, 150.0f, "%.0f ms", accent);

        const char* prios[] = {"En Yakın FOV", "En Yakın Mesafe", "En Düşük Can", "Akıllı Tehdit"};
        int prio_idx = static_cast<int>(r.priority);
        ImGui::SetNextItemWidth(220.0f);
        if (ImGui::Combo("Öncelik##rage_prio", &prio_idx, prios, 4)) {
            r.priority = static_cast<TargetPriority>(prio_idx);
        }
        widgets::toggle_switch("Entegre RCS", &r.rcs_enabled, accent);
        widgets::slider_float_pill("RCS X Ölçeği", &r.rcs_scale_x, 0.0f, 1.5f, "%.2f", accent);
        widgets::slider_float_pill("RCS Y Ölçeği", &r.rcs_scale_y, 0.0f, 1.5f, "%.2f", accent);
        widgets::end_card();
    }

    ImGui::Spacing();
    // Weapon group selector pills
    static constexpr std::array<WeaponGroup, 7> kGroups = {{
        WeaponGroup::Global, WeaponGroup::Pistols, WeaponGroup::Rifles,
        WeaponGroup::Awp, WeaponGroup::Scout, WeaponGroup::AutoSniper, WeaponGroup::SmgHeavy
    }};
    for (std::size_t i = 0; i < kGroups.size(); ++i) {
        if (i > 0) ImGui::SameLine(0.0f, 6.0f);
        const std::string gname(weapon_group_name(kGroups[i]));
        if (widgets::pill_button(gname.c_str(), rage_group_idx_ == static_cast<int>(i), accent)) {
            rage_group_idx_ = static_cast<int>(i);
        }
    }
    ImGui::Spacing();

    const WeaponGroup active_grp = kGroups[static_cast<std::size_t>(std::clamp(rage_group_idx_, 0, 6))];
    RageWeaponProfile& prof = r.profiles[static_cast<std::size_t>(active_grp)];

    const std::string card_title(weapon_group_name(active_grp));
    if (widgets::begin_card(card_title.c_str())) {
        if (active_grp != WeaponGroup::Global) {
            widgets::toggle_switch("Bu Silah Grubu İçin Özel Ayar (Override)", &prof.override_global, accent);
        }

        const char* bone_names[] = {"Kafa (Head)", "Boyun (Neck)", "Göğüs (Chest)"};
        int bone_idx = static_cast<int>(prof.primary_bone);
        ImGui::SetNextItemWidth(220.0f);
        if (ImGui::Combo("Birincil Hedef##rage_bone", &bone_idx, bone_names, 3)) {
            prof.primary_bone = static_cast<AimBone>(bone_idx);
        }

        widgets::toggle_switch("Gövde Yedeklemesi (Body Fallback)", &prof.allow_body_fallback, accent);
        widgets::slider_int_pill("Baim Can Eşiği (HP Altı)", &prof.baim_if_hp_below, 0, 100, "%d HP", accent);
        widgets::slider_float_pill("FOV Açısı", &prof.fov_deg, 1.0f, 180.0f, "%.1f°", accent);
        widgets::slider_float_pill("Yumuşatma (1 = Anlık)", &prof.smooth, 1.0f, 15.0f, "%.1f", accent);
        widgets::toggle_switch("Auto-Fire", &prof.auto_fire, accent);
        widgets::toggle_switch("Auto-Scope (Sniper)", &prof.auto_scope, accent);
        widgets::toggle_switch("Auto-Stop (Counter-Strafe)", &prof.auto_stop_hint, accent);
        widgets::end_card();
    }
}

void TacticalMenu::render_legit_tab(AppConfig& cfg, const OffsetRegistry& offsets, const Color4& accent) {
    CombatConfig& c = cfg.combat;
    draw_gate_banner("Aim Assist", offsets.aim_gate());
    draw_gate_banner("Triggerbot", offsets.trigger_gate());
    draw_gate_banner("RCS", offsets.rcs_gate());

    // Per-weapon group selector pills
    static constexpr std::array<WeaponGroup, 7> kLegitGroups = {{
        WeaponGroup::Global, WeaponGroup::Pistols, WeaponGroup::Rifles,
        WeaponGroup::Awp, WeaponGroup::Scout, WeaponGroup::AutoSniper, WeaponGroup::SmgHeavy
    }};
    for (std::size_t i = 0; i < kLegitGroups.size(); ++i) {
        if (i > 0) ImGui::SameLine(0.0f, 6.0f);
        const std::string gname(weapon_group_name(kLegitGroups[i]));
        if (widgets::pill_button(gname.c_str(), legit_group_idx_ == static_cast<int>(i), accent)) {
            legit_group_idx_ = static_cast<int>(i);
        }
    }
    ImGui::Spacing();

    const WeaponGroup active_grp = kLegitGroups[static_cast<std::size_t>(std::clamp(legit_group_idx_, 0, 6))];
    LegitWeaponProfile& lprof = c.legit_profiles[static_cast<std::size_t>(active_grp)];

    const float total_w = ImGui::GetContentRegionAvail().x;
    const float left_w = std::floor(total_w * 0.54f);
    const float right_w = total_w - left_w - 12.0f;

    ImGui::BeginChild("##legit_left", ImVec2(left_w, 0.0f), false);
    if (widgets::begin_card("Legit Aim Assist")) {
        widgets::toggle_switch("Aim Assist Aktif", &c.aim_enabled, accent);
        widgets::hotkey_picker("Aim Tuşu", &c.aim_key, accent);
        {
            const char* modes[] = {"Basılı Tut (Hold)", "Aç/Kapat (Toggle)", "Her Zaman (Always On)"};
            int mode_idx = static_cast<int>(c.aim_mode);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::Combo("##aim_mode", &mode_idx, modes, 3)) {
                c.aim_mode = static_cast<KeybindMode>(mode_idx);
            }
        }
        widgets::toggle_switch("Sadece Görünür (Spotted)", &c.aim_visible_only, accent);
        widgets::toggle_switch("Takım Arkadaşını Hedefle", &c.aim_target_team, accent);
        widgets::toggle_switch("Smoke Kontrolü (Smoke Check)", &c.smoke_check, accent);
        widgets::toggle_switch("Flash Kontrolü (Flash Check)", &c.flash_check, accent);
        widgets::slider_int_pill("Kill Delay (ms)", &c.kill_delay_ms, 0, 1000, "%d ms", accent);
        widgets::slider_float_pill("Hız Öngörüsü (Velocity Lead)", &c.velocity_lead_ms, 0.0f, 150.0f, "%.0f ms", accent);
        widgets::end_card();
    }

    ImGui::Spacing();
    if (widgets::begin_card("VAC-Live Humanizer & Silah Profili")) {
        if (active_grp != WeaponGroup::Global) {
            widgets::toggle_switch("Bu Silah Grubu İçin Özel Ayar (Override)", &lprof.override_global, accent);
        }
        const char* bone_names[] = {"Kafa (Head)", "Boyun (Neck)", "Göğüs (Chest)"};
        int bone_idx = static_cast<int>(lprof.bone);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##lprof_bone", &bone_idx, bone_names, 3)) {
            lprof.bone = static_cast<AimBone>(bone_idx);
        }
        widgets::slider_float_pill("FOV Açısı", &lprof.fov_deg, 0.5f, 25.0f, "%.1f°", accent);
        widgets::slider_float_pill("Yumuşatma (Smooth)", &lprof.smooth, 1.0f, 25.0f, "%.1f", accent);
        widgets::slider_float_pill("Deadzone (°)", &lprof.deadzone_deg, 0.0f, 1.5f, "%.2f°", accent);
        widgets::slider_float_pill("Maks. Hız (°/frame)", &lprof.max_speed_deg, 0.2f, 6.0f, "%.2f°", accent);
        widgets::slider_float_pill("Mikro-Jitter", &c.aim_humanize_jitter, 0.0f, 0.15f, "%.3f", accent);
        widgets::slider_float_pill("Hassasiyet Ölçeği", &c.sensitivity_scale, 0.2f, 4.0f, "%.2f", accent);
        widgets::end_card();
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, 12.0f);
    ImGui::BeginChild("##legit_right", ImVec2(right_w, 0.0f), false);
    if (widgets::begin_card("Hedef Hitbox Seçimi")) {
        widgets::hitbox_mannequin(
            "##legit_mannequin",
            lprof.hit_head,
            lprof.hit_neck,
            lprof.hit_chest,
            lprof.hit_stomach,
            accent
        );
        widgets::end_card();
    }

    ImGui::Spacing();
    if (widgets::begin_card("Triggerbot")) {
        widgets::toggle_switch("Triggerbot Aktif", &c.trigger_enabled, accent);
        widgets::hotkey_picker("Trigger Tuşu", &c.trigger_key, accent);
        {
            const char* modes[] = {"Basılı Tut (Hold)", "Aç/Kapat (Toggle)", "Her Zaman (Always On)"};
            int mode_idx = static_cast<int>(c.trigger_mode);
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::Combo("##trigger_mode", &mode_idx, modes, 3)) {
                c.trigger_mode = static_cast<KeybindMode>(mode_idx);
            }
        }
        widgets::toggle_switch("Takım Arkadaşını Tetikle", &c.trigger_target_team, accent);
        widgets::slider_int_pill("Ateş Gecikmesi", &c.trigger_delay_ms, 0, 250, "%d ms", accent);
        widgets::slider_int_pill("Trigger Gecikme Varyansı (ms)", &c.trigger_delay_jitter_ms, 0, 100, "%d ms", accent);
        widgets::end_card();
    }

    ImGui::Spacing();
    if (widgets::begin_card("Recoil Control (RCS)")) {
        widgets::toggle_switch("RCS Aktif", &c.rcs_enabled, accent);
        widgets::slider_float_pill("RCS Gücü", &c.rcs_strength, 0.0f, 1.5f, "%.2f", accent);
        widgets::slider_float_pill("Profil RCS X", &lprof.rcs_scale_x, 0.0f, 1.5f, "%.2f", accent);
        widgets::slider_float_pill("Profil RCS Y", &lprof.rcs_scale_y, 0.0f, 1.5f, "%.2f", accent);
        widgets::slider_int_pill("Başlangıç Mermisi", &c.rcs_min_shots, 1, 5, "%d. atış", accent);
        widgets::end_card();
    }
    ImGui::EndChild();
}

void TacticalMenu::render_players_tab(AppConfig& cfg, const Color4& accent) {
    VisualsConfig& v = cfg.visuals;
    const float total_w = ImGui::GetContentRegionAvail().x;
    const float left_w = std::floor(total_w * 0.56f);
    const float right_w = total_w - left_w - 14.0f;

    ImGui::BeginChild("##vis_left", ImVec2(left_w, 0.0f), false);
    if (widgets::begin_card("ESP Genel & Kutu")) {
        widgets::toggle_switch("ESP Aktif", &v.enabled, accent);
        widgets::toggle_switch("Takım Arkadaşlarını Göster", &v.show_teammates, accent);
        widgets::toggle_switch("Dormant Oyuncuları Göster", &v.show_dormant, accent);

        const char* box_styles[] = {"Yok", "Tam Kutu", "Köşe Kutu", "3D Kutu"};
        int style_idx = static_cast<int>(v.box_style);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##box_style", &style_idx, box_styles, 4)) {
            v.box_style = static_cast<BoxStyle>(style_idx);
        }

        widgets::toggle_switch("Kutu Dolgusu (Fill)", &v.box_fill, accent);
        widgets::toggle_switch("Gradient Kutu Dolgusu", &v.box_gradient_fill, accent);
        widgets::slider_float_pill("Kutu Kalınlığı", &v.box_thickness, 1.0f, 4.0f, "%.1f px", accent);
        widgets::slider_float_pill("Maksimum Mesafe", &v.max_distance_m, 20.0f, 300.0f, "%.0f m", accent);
        widgets::end_card();
    }

    ImGui::Spacing();
    if (widgets::begin_card("Bilgi, Bayrak & İskelet")) {
        widgets::toggle_switch("Can Çubuğu", &v.show_health_bar, accent);
        widgets::toggle_switch("Sayısal Can (HP)", &v.show_hp_text, accent);
        widgets::toggle_switch("Zırh Çubuğu", &v.show_armor_bar, accent);
        widgets::toggle_switch("Mermi Çubuğu (Ammo)", &v.show_ammo_bar, accent);
        widgets::toggle_switch("Oyuncu İsmi", &v.show_name, accent);
        widgets::toggle_switch("Silah İsmi", &v.show_weapon, accent);
        widgets::toggle_switch("Mesafe (m)", &v.show_distance, accent);
        widgets::toggle_switch("Durum Bayrakları (Flags)", &v.show_flags, accent);
        widgets::toggle_switch("Para ($)", &v.show_money, accent);
        widgets::toggle_switch("Kafa Noktası", &v.show_head_dot, accent);
        widgets::toggle_switch("İskelet (Skeleton)", &v.show_skeleton, accent);
        widgets::toggle_switch("İskelet Kafa Halkası", &v.skeleton_head_circle, accent);
        widgets::toggle_switch("Düşman Bakış Çizgisi (Eye-Line)", &v.show_eye_line, accent);
        if (v.show_eye_line) {
            widgets::slider_float_pill("Bakış Çizgisi Uzunluğu", &v.eye_line_length, 20.0f, 150.0f, "%.0f u", accent);
        }
        widgets::toggle_switch("Snaplines", &v.show_snaplines, accent);
        widgets::toggle_switch("Ekran Dışı Oklar (OOF)", &v.offscreen_arrows, accent);
        if (v.offscreen_arrows) {
            widgets::slider_float_pill("OOF Yarıçapı", &v.offscreen_radius_px, 80.0f, 400.0f, "%.0f px", accent);
        }
        widgets::toggle_switch("Ses / Adım ESP (Sonar)", &v.sound_esp, accent);
        if (v.sound_esp) {
            widgets::slider_float_pill("Halka Süresi", &v.sound_ring_duration_s, 0.3f, 3.0f, "%.1f sn", accent);
        }
        widgets::end_card();
    }

    ImGui::Spacing();
    if (widgets::begin_card("Renkler")) {
        widgets::color_edit_row("Düşman (Görünür)", &v.enemy_visible_color);
        widgets::color_edit_row("Düşman (Duvar Arkası)", &v.enemy_occluded_color);
        widgets::color_edit_row("Takım Rengi", &v.team_color);
        widgets::color_edit_row("İskelet Rengi", &v.skeleton_color);
        widgets::color_edit_row("Ses Halkası Rengi", &v.sound_ring_color);
        widgets::end_card();
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, 14.0f);
    ImGui::BeginChild("##vis_right", ImVec2(right_w, 0.0f), false);
    render_esp_preview(v, accent);
    ImGui::EndChild();
}

void TacticalMenu::render_esp_preview(const VisualsConfig& vis, const Color4& accent) {
    if (widgets::begin_card("Canlı ESP Önizleme")) {
        const float card_w = ImGui::GetContentRegionAvail().x;
        const float canvas_h = 310.0f;
        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const ImVec2 p1(p0.x + card_w, p0.y + canvas_h);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p0, p1, theme::kBgPrimary, 6.0f);
        dl->AddRect(p0, p1, theme::kBorder, 6.0f);

        for (float gx = p0.x + 24.0f; gx < p1.x; gx += 24.0f) {
            dl->AddLine(ImVec2(gx, p0.y), ImVec2(gx, p1.y), IM_COL32(255, 255, 255, 8), 1.0f);
        }
        for (float gy = p0.y + 24.0f; gy < p1.y; gy += 24.0f) {
            dl->AddLine(ImVec2(p0.x, gy), ImVec2(p1.x, gy), IM_COL32(255, 255, 255, 8), 1.0f);
        }

        const float cx = p0.x + card_w * 0.5f;
        const float box_w = 104.0f;
        const float box_h = 200.0f;
        const float bx0 = cx - box_w * 0.5f;
        const float by0 = p0.y + 46.0f;
        const float bx1 = bx0 + box_w;
        const float by1 = by0 + box_h;

        const ImVec2 head_c(cx, by0 + 20.0f);
        const ImVec2 neck(cx, by0 + 36.0f);
        const ImVec2 chest(cx, by0 + 68.0f);
        const ImVec2 pelvis(cx, by0 + 106.0f);
        const ImVec2 l_sh(cx - 24.0f, by0 + 44.0f);
        const ImVec2 r_sh(cx + 24.0f, by0 + 44.0f);
        const ImVec2 l_el(cx - 32.0f, by0 + 76.0f);
        const ImVec2 r_el(cx + 30.0f, by0 + 76.0f);
        const ImVec2 l_hn(cx - 26.0f, by0 + 104.0f);
        const ImVec2 r_hn(cx + 22.0f, by0 + 104.0f);
        const ImVec2 l_kn(cx - 16.0f, by0 + 148.0f);
        const ImVec2 r_kn(cx + 16.0f, by0 + 148.0f);
        const ImVec2 l_ft(cx - 20.0f, by1 - 6.0f);
        const ImVec2 r_ft(cx + 20.0f, by1 - 6.0f);

        dl->AddCircle(head_c, 13.0f, IM_COL32(255, 255, 255, 22), 20, 1.5f);
        dl->AddRectFilled(ImVec2(cx - 20.0f, by0 + 38.0f), ImVec2(cx + 20.0f, by0 + 110.0f),
                          IM_COL32(255, 255, 255, 14), 6.0f);

        if (vis.enabled) {
            const Color4& active_col = preview_visible_ ? vis.enemy_visible_color : vis.enemy_occluded_color;
            const ImU32 base_col = theme::to_imu32(active_col, 1.0f);

            if (vis.show_snaplines) {
                dl->AddLine(ImVec2(cx, p1.y - 2.0f), ImVec2(cx, by1),
                            theme::to_imu32(active_col, 0.75f), 1.3f);
            }

            if (vis.box_style != BoxStyle::None) {
                if (vis.box_fill && vis.box_style != BoxStyle::Box3D) {
                    if (vis.box_gradient_fill) {
                        const ImU32 top_col = theme::to_imu32(active_col, 0.28f);
                        const ImU32 bot_col = theme::to_imu32(active_col, 0.04f);
                        dl->AddRectFilledMultiColor(ImVec2(bx0, by0), ImVec2(bx1, by1),
                                                    top_col, top_col, bot_col, bot_col);
                    } else {
                        dl->AddRectFilled(ImVec2(bx0, by0), ImVec2(bx1, by1),
                                          theme::to_imu32(active_col, 0.14f));
                    }
                }
                if (vis.box_style == BoxStyle::Full) {
                    dl->AddRect(ImVec2(bx0 - 1.0f, by0 - 1.0f), ImVec2(bx1 + 1.0f, by1 + 1.0f),
                                IM_COL32(0, 0, 0, 180), 0.0f, 0, 1.0f);
                    dl->AddRect(ImVec2(bx0, by0), ImVec2(bx1, by1), base_col, 0.0f, 0, vis.box_thickness);
                } else if (vis.box_style == BoxStyle::Corner) {
                    const float cl = box_w * 0.26f;
                    const auto draw_corner = [&](ImVec2 a, ImVec2 b, ImVec2 c) {
                        dl->AddLine(a, b, IM_COL32(0, 0, 0, 190), vis.box_thickness + 1.5f);
                        dl->AddLine(b, c, IM_COL32(0, 0, 0, 190), vis.box_thickness + 1.5f);
                        dl->AddLine(a, b, base_col, vis.box_thickness);
                        dl->AddLine(b, c, base_col, vis.box_thickness);
                    };
                    draw_corner(ImVec2(bx0, by0 + cl), ImVec2(bx0, by0), ImVec2(bx0 + cl, by0));
                    draw_corner(ImVec2(bx1 - cl, by0), ImVec2(bx1, by0), ImVec2(bx1, by0 + cl));
                    draw_corner(ImVec2(bx0, by1 - cl), ImVec2(bx0, by1), ImVec2(bx0 + cl, by1));
                    draw_corner(ImVec2(bx1 - cl, by1), ImVec2(bx1, by1), ImVec2(bx1, by1 - cl));
                } else if (vis.box_style == BoxStyle::Box3D) {
                    const float dx = 14.0f;
                    const float dy = 8.0f;
                    dl->AddRect(ImVec2(bx0 + dx, by0 - dy), ImVec2(bx1 + dx, by1 - dy), base_col, 0.0f, 0, vis.box_thickness);
                    dl->AddRect(ImVec2(bx0 - dx, by0 + dy), ImVec2(bx1 - dx, by1 + dy), base_col, 0.0f, 0, vis.box_thickness);
                    dl->AddLine(ImVec2(bx0 - dx, by0 + dy), ImVec2(bx0 + dx, by0 - dy), base_col, vis.box_thickness);
                    dl->AddLine(ImVec2(bx1 - dx, by0 + dy), ImVec2(bx1 + dx, by0 - dy), base_col, vis.box_thickness);
                    dl->AddLine(ImVec2(bx0 - dx, by1 + dy), ImVec2(bx0 + dx, by1 - dy), base_col, vis.box_thickness);
                    dl->AddLine(ImVec2(bx1 - dx, by1 + dy), ImVec2(bx1 + dx, by1 - dy), base_col, vis.box_thickness);
                }
            }

            if (vis.show_skeleton) {
                const ImU32 sk_col = theme::to_imu32(vis.skeleton_color, 1.0f);
                if (vis.skeleton_head_circle) {
                    dl->AddCircle(head_c, 12.0f, sk_col, 18, 1.4f);
                }
                dl->AddLine(head_c, neck, sk_col, 1.4f);
                dl->AddLine(neck, chest, sk_col, 1.4f);
                dl->AddLine(chest, pelvis, sk_col, 1.4f);
                dl->AddLine(neck, l_sh, sk_col, 1.4f);
                dl->AddLine(l_sh, l_el, sk_col, 1.4f);
                dl->AddLine(l_el, l_hn, sk_col, 1.4f);
                dl->AddLine(neck, r_sh, sk_col, 1.4f);
                dl->AddLine(r_sh, r_el, sk_col, 1.4f);
                dl->AddLine(r_el, r_hn, sk_col, 1.4f);
                dl->AddLine(pelvis, l_kn, sk_col, 1.4f);
                dl->AddLine(l_kn, l_ft, sk_col, 1.4f);
                dl->AddLine(pelvis, r_kn, sk_col, 1.4f);
                dl->AddLine(r_kn, r_ft, sk_col, 1.4f);
            }

            if (vis.show_eye_line) {
                const float eye_len = std::clamp(vis.eye_line_length * 0.45f, 14.0f, 56.0f);
                const ImVec2 eye_end(head_c.x + eye_len, head_c.y - eye_len * 0.22f);
                dl->AddLine(head_c, eye_end, base_col, 1.6f);
                dl->AddCircleFilled(eye_end, 2.5f, base_col, 10);
            }

            if (vis.show_head_dot) {
                dl->AddCircleFilled(head_c, 4.0f, IM_COL32(0, 0, 0, 200), 12);
                dl->AddCircleFilled(head_c, 2.6f, base_col, 12);
            }

            if (vis.show_health_bar) {
                const float hp_frac = std::clamp(preview_hp_ / 100.0f, 0.0f, 1.0f);
                const float bar_x = bx0 - 6.0f;
                dl->AddRectFilled(ImVec2(bar_x - 3.0f, by0 - 1.0f), ImVec2(bar_x + 1.0f, by1 + 1.0f), IM_COL32(0, 0, 0, 190));
                const ImU32 hp_col = IM_COL32(static_cast<int>(255.0f * (1.0f - hp_frac)),
                                              static_cast<int>(255.0f * hp_frac), 40, 255);
                dl->AddRectFilled(ImVec2(bar_x - 2.0f, by1 - box_h * hp_frac), ImVec2(bar_x, by1), hp_col);
                if (vis.show_hp_text) {
                    char hp_buf[16]{};
                    std::snprintf(hp_buf, sizeof(hp_buf), "%d", preview_hp_);
                    const ImVec2 hsz = ImGui::CalcTextSize(hp_buf);
                    dl->AddText(ImVec2(bar_x - hsz.x - 5.0f, by1 - box_h * hp_frac - hsz.y * 0.5f),
                                theme::kTextPrimary, hp_buf);
                }
            } else if (vis.show_hp_text) {
                char hp_buf[16]{};
                std::snprintf(hp_buf, sizeof(hp_buf), "%d HP", preview_hp_);
                const ImVec2 hsz = ImGui::CalcTextSize(hp_buf);
                dl->AddText(ImVec2(bx0 - hsz.x - 6.0f, by0), theme::kTextPrimary, hp_buf);
            }

            if (vis.show_armor_bar) {
                const float ar_frac = std::clamp(preview_armor_ / 100.0f, 0.0f, 1.0f);
                const float bar_x = bx1 + 4.0f;
                dl->AddRectFilled(ImVec2(bar_x - 1.0f, by0 - 1.0f), ImVec2(bar_x + 3.0f, by1 + 1.0f), IM_COL32(0, 0, 0, 190));
                dl->AddRectFilled(ImVec2(bar_x, by1 - box_h * ar_frac), ImVec2(bar_x + 2.0f, by1), IM_COL32(0x00, 0xB4, 0xFF, 255));
            }

            if (vis.show_flags) {
                const float fx = bx1 + (vis.show_armor_bar ? 9.0f : 5.0f);
                dl->AddText(ImVec2(fx, by0), theme::kSuccess, "KIT");
                dl->AddText(ImVec2(fx, by0 + 12.0f), theme::kTextPrimary, "HK");
                if (vis.show_money) {
                    dl->AddText(ImVec2(fx, by0 + 24.0f), theme::kSuccess, "$4250");
                }
            }

            if (vis.show_name) {
                const char* nm = "Target_01";
                const ImVec2 nsz = ImGui::CalcTextSize(nm);
                dl->AddText(ImVec2(cx - nsz.x * 0.5f, by0 - nsz.y - 5.0f), theme::kTextPrimary, nm);
            }

            float bottom_y = by1 + 4.0f;
            if (vis.show_ammo_bar) {
                dl->AddRectFilled(ImVec2(bx0 - 1.0f, bottom_y), ImVec2(bx1 + 1.0f, bottom_y + 4.0f), IM_COL32(0, 0, 0, 200));
                dl->AddRectFilled(ImVec2(bx0, bottom_y + 1.0f), ImVec2(bx0 + box_w * 0.72f, bottom_y + 3.0f),
                                  IM_COL32(0x00, 0xB4, 0xFF, 255));
                bottom_y += 7.0f;
            }
            if (vis.show_weapon) {
                const char* wp = "AK-47";
                const ImVec2 wsz = ImGui::CalcTextSize(wp);
                dl->AddText(ImVec2(cx - wsz.x * 0.5f, bottom_y), theme::kTextPrimary, wp);
                bottom_y += wsz.y + 1.0f;
            }
            if (vis.show_distance) {
                const char* dist = "24m";
                const ImVec2 dsz = ImGui::CalcTextSize(dist);
                dl->AddText(ImVec2(cx - dsz.x * 0.5f, bottom_y), theme::kTextMuted, dist);
            }
        }

        ImGui::Dummy(ImVec2(card_w, canvas_h + 6.0f));
        widgets::toggle_switch("Önizleme: Görünür Durum", &preview_visible_, accent);
        widgets::slider_int_pill("Önizleme Can", &preview_hp_, 1, 100, "%d HP", accent);
        widgets::slider_int_pill("Önizleme Zırh", &preview_armor_, 0, 100, "%d AP", accent);
        widgets::end_card();
    }
}

void TacticalMenu::render_world_glow_tab(AppConfig& cfg, const OffsetRegistry& offsets, const Color4& accent) {
    if (!cfg.misc.write_features_armed) {
        widgets::info_banner("##glow_write_warn",
                             "Belleğe Yazma kapalı — Native Glow için Movement & View sekmesinden etkinleştirin.",
                             theme::kWarning);
    }
    draw_gate_banner("Native Glow", offsets.glow_gate());
    draw_gate_banner("World ESP", offsets.world_esp_gate());

    GlowConfig& g = cfg.glow;
    if (widgets::begin_card("Native Glow (Bellek Yazma)")) {
        widgets::toggle_switch("Native Glow Aktif", &g.enabled, accent);
        widgets::toggle_switch("Sadece Düşmanlar", &g.enemies_only, accent);
        widgets::toggle_switch("Görünürlük Rengi (Visible/Occluded)", &g.visible_check_color, accent);
        widgets::color_edit_row("Düşman (Görünür)", &g.enemy_visible_color);
        widgets::color_edit_row("Düşman (Duvar Arkası)", &g.enemy_occluded_color);
        widgets::color_edit_row("Takım Rengi", &g.team_color);
        widgets::end_card();
    }

    ImGui::Spacing();
    WorldConfig& w = cfg.world;
    if (widgets::begin_card("World ESP")) {
        widgets::toggle_switch("Yerdeki Silahlar", &w.dropped_weapons, accent);
        widgets::toggle_switch("Bombalar / Projektiller", &w.grenades, accent);
        widgets::toggle_switch("Kurulmuş C4 İşaretçisi", &w.bomb_world_marker, accent);
        widgets::toggle_switch("Smoke Zamanlayıcı", &w.smoke_timers, accent);
        widgets::toggle_switch("Molotov/Inferno Zamanlayıcı", &w.molotov_timers, accent);
        widgets::slider_float_pill("Maksimum Mesafe", &w.max_world_distance_m, 10.0f, 200.0f, "%.0f m", accent);
        widgets::color_edit_row("Silah Rengi", &w.weapon_color);
        widgets::color_edit_row("Bomba Rengi", &w.grenade_color);
        widgets::color_edit_row("C4 Rengi", &w.bomb_color);
        widgets::end_card();
    }
}

void TacticalMenu::render_radar_hud_tab(AppConfig& cfg, const Color4& accent) {
    RadarConfig& r = cfg.radar;
    if (widgets::begin_card("2D Taktik Radar")) {
        widgets::toggle_switch("Radar Aktif", &r.enabled, accent);
        widgets::toggle_switch("Yuvarlak Radar", &r.circular, accent);
        widgets::toggle_switch("Takım Arkadaşlarını Göster", &r.show_teammates, accent);
        widgets::toggle_switch("Düşman Bakış Konileri", &r.show_enemy_cones, accent);
        widgets::toggle_switch("Yükseklik Okları (▲/▼)", &r.show_elevation_arrows, accent);
        widgets::toggle_switch("Bomba Simgesi", &r.show_bomb_icon, accent);
        widgets::toggle_switch("Radar İsimleri", &r.show_names, accent);
        widgets::toggle_switch("Harita Başlığı", &r.show_map_header, accent);
        widgets::slider_float_pill("Radar Boyutu", &r.size_px, 120.0f, 320.0f, "%.0f px", accent);
        widgets::slider_float_pill("Menzil (Unit)", &r.range_units, 500.0f, 6000.0f, "%.0f u", accent);
        widgets::slider_float_pill("Konum X", &r.pos_x, 0.0f, 1600.0f, "%.0f px", accent);
        widgets::slider_float_pill("Konum Y", &r.pos_y, 0.0f, 900.0f, "%.0f px", accent);
        widgets::slider_float_pill("Nokta Yarıçapı", &r.dot_radius_px, 2.0f, 7.0f, "%.1f px", accent);
        widgets::slider_float_pill("Arka Plan Opaklığı", &r.bg_alpha, 0.15f, 1.0f, "%.2f", accent);
        widgets::end_card();
    }

    ImGui::Spacing();
    HudConfig& h = cfg.hud;
    if (widgets::begin_card("HUD Bileşenleri & FOV")) {
        widgets::toggle_switch("Neverlose Watermark", &h.watermark, accent);
        widgets::toggle_switch("Tuş Atamaları Listesi (Keybinds)", &h.keybind_list, accent);
        widgets::toggle_switch("İzleyici Listesi (Spectators)", &h.spectator_list, accent);
        widgets::toggle_switch("C4 Bomba Zamanlayıcı", &cfg.world.bomb_timer_enabled, accent);
        widgets::toggle_switch("Hız Göstergesi (Velocity)", &h.velocity_indicator, accent);
        widgets::toggle_switch("Hitmarker", &h.hitmarker, accent);
        widgets::toggle_switch("Hitsound", &h.hitsound, accent);
        widgets::toggle_switch("Sniper Crosshair", &h.sniper_crosshair, accent);
        widgets::toggle_switch("Dynamic Recoil Crosshair", &h.recoil_crosshair, accent);
        widgets::toggle_switch("Aim FOV Çemberini Göster", &cfg.combat.show_fov_circle, accent);
        widgets::end_card();
    }
}

void TacticalMenu::render_skin_changer_tab(AppConfig& cfg,
                                           const OffsetRegistry& offsets,
                                           MenuRuntimeState& state,
                                           const Color4& accent) {
#ifdef RITMADA_READ_ONLY_ONLY
    (void)cfg;
    (void)offsets;
    (void)state;
    (void)accent;
    if (widgets::begin_card("Salt-Okunur Güvenli Derleme (Compile-Time Read-Only)")) {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        draw_icon(ImGui::GetWindowDrawList(), Icon::Shield, ImVec2(p.x + 12.0f, p.y + 12.0f), 20.0f, theme::kSuccess);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 30.0f);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(theme::kSuccess),
                           "Bu ikili dosya (display_host_safe.exe) derleme zamanı Salt-Okunur Güvenli modda.");
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(theme::kTextMuted),
                           "Belleğe sıfır yazma (zero memory writes) garantisi nedeniyle Skin Changer devre dışıdır.");
        widgets::end_card();
    }
    return;
#else
    if (!cfg.misc.write_features_armed) {
        widgets::info_banner("##skin_write_warn",
                             "Belleğe Yazma (Memory Writes) kapalı — Movement & View sekmesinden etkinleştirin.",
                             theme::kWarning);
    }
    widgets::info_banner("##skin_honest_note",
                         "Fallback PaintKit (Knife model değişimi Internal gerektirir)",
                         theme::kTextMuted);
    draw_gate_banner("Skin Changer", offsets.skin_changer_gate());

    SkinChangerConfig& sc = cfg.skins;
    if (widgets::begin_card("Skin Changer Kontrol")) {
        widgets::toggle_switch("Skin Changer Aktif", &sc.enabled, accent);
        if (ImGui::Button("Silahlara Uygula")) {
            state.request_skin_apply = true;
            state.last_status_msg = "Skin ayarları aktif silahlara uygulanıyor.";
        }
        ImGui::SameLine();
        if (ImGui::Button("Force Full Update (deltaTick = -1)")) {
            state.request_force_skin_update = true;
        }
        widgets::end_card();
    }

    ImGui::Spacing();
    const float total_w = ImGui::GetContentRegionAvail().x;
    const float left_w = std::floor(total_w * 0.30f);
    const float right_w = total_w - left_w - 12.0f;
    const float pane_h = ImGui::GetContentRegionAvail().y;

    // Left: weapon selector list
    ImGui::BeginChild("##skin_weapons_pane", ImVec2(left_w, pane_h), true);
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##wep_search", "Silah ara...", skin_weapon_search_, sizeof(skin_weapon_search_));
    ImGui::Spacing();

    const auto& weapons = get_weapon_catalog();
    for (const auto& w : weapons) {
        if (!icontains(w.name, skin_weapon_search_) && !icontains(w.category, skin_weapon_search_)) {
            continue;
        }
        const bool sel = (selected_skin_weapon_ == w.id);
        char lbl[96]{};
        std::snprintf(lbl, sizeof(lbl), "%s  [%s]", w.name, w.category);
        if (ImGui::Selectable(lbl, sel)) {
            selected_skin_weapon_ = w.id;
        }
    }
    ImGui::EndChild();

    ImGui::SameLine(0.0f, 12.0f);

    // Right: PaintKit visual card grid + settings for selected weapon
    ImGui::BeginChild("##skin_kits_pane", ImVec2(right_w, pane_h), true);
    WeaponSkinConfig& wcfg = sc.find_or_add(selected_skin_weapon_);
    ImGui::Text("Seçili Silah: %s", weapon_name_by_id(selected_skin_weapon_));
    widgets::toggle_switch("Bu Silah İçin Skin Aktif", &wcfg.enabled, accent);
    widgets::toggle_switch("Legacy UV (Mask=2) / CS2 Model (Mask=1)", &wcfg.legacy_model, accent);

    // Wear presets
    if (widgets::pill_button("FN", wcfg.wear <= 0.02f, accent, ImVec2(42.0f, 24.0f))) wcfg.wear = 0.001f;
    ImGui::SameLine(0.0f, 6.0f);
    if (widgets::pill_button("MW", wcfg.wear > 0.02f && wcfg.wear <= 0.10f, accent, ImVec2(42.0f, 24.0f))) wcfg.wear = 0.07f;
    ImGui::SameLine(0.0f, 6.0f);
    if (widgets::pill_button("FT", wcfg.wear > 0.10f && wcfg.wear <= 0.25f, accent, ImVec2(42.0f, 24.0f))) wcfg.wear = 0.18f;
    ImGui::SameLine(0.0f, 6.0f);
    if (widgets::pill_button("WW", wcfg.wear > 0.25f && wcfg.wear <= 0.42f, accent, ImVec2(42.0f, 24.0f))) wcfg.wear = 0.38f;
    ImGui::SameLine(0.0f, 6.0f);
    if (widgets::pill_button("BS", wcfg.wear > 0.42f, accent, ImVec2(42.0f, 24.0f))) wcfg.wear = 0.75f;

    widgets::slider_float_pill("Aşınma (Wear)", &wcfg.wear, 0.0001f, 1.0f, "%.4f", accent);
    ImGui::SetNextItemWidth(120.0f);
    ImGui::InputInt("Seed", &wcfg.seed);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(120.0f);
    ImGui::InputInt("StatTrak (-1 = Kapalı)", &wcfg.stat_trak);

    char name_buf[32]{};
    std::strncpy(name_buf, wcfg.custom_name.c_str(), sizeof(name_buf) - 1);
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::InputTextWithHint("##nametag", "Özel İsim Etiketi (NameTag)...", name_buf, sizeof(name_buf))) {
        wcfg.custom_name = name_buf;
    }

    ImGui::Spacing();
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##kit_search", "PaintKit ara (ör. Doppler, Fade, Asiimov)...",
                             skin_kit_search_, sizeof(skin_kit_search_));

    ImGui::BeginChild("##kit_list", ImVec2(0.0f, 0.0f), true);
    const float grid_w = ImGui::GetContentRegionAvail().x;
    const float card_gap = 8.0f;
    const float card_w = std::max(130.0f, std::floor((grid_w - card_gap) * 0.5f));
    const ImVec2 card_sz(card_w, 72.0f);

    const auto& kits = get_paint_kit_catalog();
    int col_idx = 0;
    for (const auto& k : kits) {
        if (!icontains(k.name, skin_kit_search_) && !icontains(k.rarity, skin_kit_search_)) {
            continue;
        }
        if (col_idx > 0 && (col_idx % 2) != 0) {
            ImGui::SameLine(0.0f, card_gap);
        }
        const bool sel = (wcfg.paint_kit == k.id);
        char cid[32]{};
        std::snprintf(cid, sizeof(cid), "kit_%d", k.id);
        if (widgets::skin_card(cid, k.name, k.id, k.rarity, sel, rarity_color(k.rarity), accent, card_sz)) {
            wcfg.paint_kit = k.id;
            wcfg.enabled = true;
        }
        ++col_idx;
    }
    ImGui::EndChild();
    ImGui::EndChild();
#endif
}

void TacticalMenu::render_movement_view_tab(AppConfig& cfg,
                                            const OffsetRegistry& offsets,
                                            MenuRuntimeState& state,
                                            const Color4& accent) {
    MiscConfig& m = cfg.misc;
    if (widgets::begin_card("Bellek Yazma Güvenliği (Write Mode)")) {
        widgets::info_banner("##write_warn",
                             "Dikkat: Bellek yazma (Glow, Skin, No-Flash, Viewmodel) VAC riski taşır.",
                             theme::kWarning);
        widgets::toggle_switch("Belleğe Yazmayı Etkinleştir (Memory Writes)", &m.write_features_armed, accent);
        widgets::hotkey_picker("Panic Key (Anında Kapat)", &cfg.menu.panic_key, accent);
        widgets::toggle_switch("Streamproof (OBS/Kayıt Gizle)", &cfg.menu.stream_proof, accent);
        widgets::toggle_switch("Göreli Z-Sırası (TOPMOST Yok)", &cfg.menu.relative_z_order, accent);
        widgets::toggle_switch("Konsolu Gizle (Release)", &cfg.menu.hide_console, accent);
        if (ImGui::Button("VAC-Safe Salt-Okunur Mod")) {
            cfg.misc.write_features_armed = false;
            cfg.glow.enabled = false;
            cfg.skins.enabled = false;
            cfg.misc.no_flash_enabled = false;
            cfg.misc.viewmodel_override = false;
            state.last_status_msg = "VAC-Safe Salt-Okunur Mod etkinleştirildi.";
        }
        widgets::end_card();
    }

    ImGui::Spacing();
    if (widgets::begin_card("Hareket (Movement)")) {
        widgets::toggle_switch("Bunnyhop (Space Basılı Tut)", &m.bhop_enabled, accent);
        if (m.bhop_enabled) {
            widgets::slider_int_pill("Bunnyhop Hitchance (%)", &m.bhop_hitchance_pct, 10, 100, "%d%%", accent);
        }
        widgets::toggle_switch("Edge Jump", &m.edge_jump_enabled, accent);
        if (m.edge_jump_enabled) {
            widgets::hotkey_picker("Edge Jump Tuşu", &m.edge_jump_key, accent);
        }
        widgets::end_card();
    }

    ImGui::Spacing();
    draw_gate_banner("Misc Writes", offsets.misc_write_gate());
    if (widgets::begin_card("Görünüm & Flash (Bellek Yazma)")) {
        widgets::toggle_switch("No-Flash Aktif", &m.no_flash_enabled, accent);
        widgets::slider_float_pill("Maksimum Flash Alpha", &m.no_flash_max_alpha, 0.0f, 255.0f, "%.0f", accent);
        widgets::toggle_switch("Viewmodel Değiştirici", &m.viewmodel_override, accent);
        widgets::slider_float_pill("Viewmodel X", &m.viewmodel_offset_x, -5.0f, 5.0f, "%.2f", accent);
        widgets::slider_float_pill("Viewmodel Y", &m.viewmodel_offset_y, -5.0f, 5.0f, "%.2f", accent);
        widgets::slider_float_pill("Viewmodel Z", &m.viewmodel_offset_z, -5.0f, 5.0f, "%.2f", accent);
        widgets::slider_float_pill("Viewmodel FOV", &m.viewmodel_fov, 54.0f, 95.0f, "%.1f", accent);
        widgets::end_card();
    }
}

void TacticalMenu::render_offsets_tab(const OffsetRegistry& offsets,
                                      MenuRuntimeState& state,
                                      ImFont* mono_font,
                                      const Color4& /*accent*/) {
    if (widgets::begin_card("Modül & PE Doğrulama")) {
        const BuildValidation& bv = offsets.validation;
        if (mono_font) ImGui::PushFont(mono_font);
        ImGui::Text("client.dll Base : 0x%llX", static_cast<unsigned long long>(state.client_base));
        ImGui::Text("TimeDateStamp   : 0x%08X", bv.live_timestamp);
        ImGui::Text("SizeOfImage     : 0x%08X", bv.live_size_of_image);
        if (!bv.status_message.empty()) {
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(theme::kTextMuted), "Durum: %s", bv.status_message.c_str());
        }
        if (mono_font) ImGui::PopFont();

        ImGui::Spacing();
        if (ImGui::Button("AOB Yeniden Tara")) state.request_rescan_aob = true;
        ImGui::SameLine();
        if (ImGui::Button("Canlı Schema Oku")) state.request_rescan_schema = true;
        ImGui::SameLine();
        if (ImGui::Button("cs2-dumper JSON Yükle")) state.request_reload_json = true;
        widgets::end_card();
    }

    ImGui::Spacing();
    const float table_h = ImGui::GetContentRegionAvail().y;
    const ImGuiTableFlags tflags = ImGuiTableFlags_Borders |
                                   ImGuiTableFlags_RowBg |
                                   ImGuiTableFlags_ScrollY |
                                   ImGuiTableFlags_SizingStretchProp;

    if (ImGui::BeginTable("##offsets_table", 5, tflags, ImVec2(0.0f, table_h))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Offset / Sembol", ImGuiTableColumnFlags_WidthStretch, 0.36f);
        ImGui::TableSetupColumn("Modül / Sınıf", ImGuiTableColumnFlags_WidthStretch, 0.20f);
        ImGui::TableSetupColumn("Tür", ImGuiTableColumnFlags_WidthFixed, 68.0f);
        ImGui::TableSetupColumn("Hex Değer", ImGuiTableColumnFlags_WidthFixed, 110.0f);
        ImGui::TableSetupColumn("Kaynak", ImGuiTableColumnFlags_WidthFixed, 92.0f);
        ImGui::TableHeadersRow();

        const auto entries = offsets.all_entries();
        for (const OffsetEntry* e : entries) {
            if (!e) continue;
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            if (mono_font) ImGui::PushFont(mono_font);
            ImGui::TextUnformatted(e->name.c_str());
            ImGui::TableNextColumn();
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(theme::kTextMuted), "%s", e->module_or_class.c_str());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(e->kind == AddressKind::ModuleRva ? "RVA" : "Offset");
            ImGui::TableNextColumn();
            if (e->value.has_value()) {
                ImGui::Text("0x%X", *e->value);
            } else {
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(theme::kDanger), "nullopt");
            }
            if (mono_font) ImGui::PopFont();
            ImGui::TableNextColumn();
            widgets::status_pill(source_label(e->source), source_bg_col(e->source), source_txt_col(e->source));
        }
        ImGui::EndTable();
    }
}

void TacticalMenu::render_configs_tab(AppConfig& cfg, MenuRuntimeState& state) {
    const Color4& accent = state.accent_color;
    const std::filesystem::path cfg_dir("configs");

    if (widgets::begin_card("Profil Yönetimi (configs/)")) {
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(theme::kTextMuted),
                           "Aktif Profil: %s", state.current_profile.c_str());
        ImGui::Spacing();

        ImGui::SetNextItemWidth(220.0f);
        ImGui::InputTextWithHint("##new_prof", "Yeni profil adı...", new_profile_buf_, sizeof(new_profile_buf_));
        ImGui::SameLine();
        if (ImGui::Button("Kaydet / Oluştur")) {
            const std::string target_name = (new_profile_buf_[0] != '\0')
                ? std::string(new_profile_buf_)
                : state.current_profile;
            std::string err;
            if (save_config_atomic(cfg_dir / (target_name + ".json"), cfg, err)) {
                state.current_profile = target_name;
                cfg.menu.active_profile = target_name;
                state.last_status_msg = "Profil kaydedildi: " + target_name;
                std::memset(new_profile_buf_, 0, sizeof(new_profile_buf_));
            } else {
                state.last_status_msg = "Profil kaydedilemedi: " + err;
            }
        }

        ImGui::Spacing();
        const std::vector<std::string> profiles = list_profiles(cfg_dir);
        for (const auto& prof : profiles) {
            ImGui::PushID(prof.c_str());
            const bool is_cur = (prof == state.current_profile);
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(
                ImGui::ColorConvertU32ToFloat4(is_cur ? theme::kSuccess : theme::kTextPrimary),
                "%s%s", prof.c_str(), is_cur ? " (Aktif)" : ""
            );
            ImGui::SameLine(ImGui::GetContentRegionAvail().x - 130.0f);
            if (ImGui::Button("Yükle")) {
                std::string err;
                if (load_config(cfg_dir / (prof + ".json"), cfg, err)) {
                    state.current_profile = prof;
                    cfg.menu.active_profile = prof;
                    state.last_status_msg = "Profil yüklendi: " + prof;
                } else {
                    state.last_status_msg = "Profil yüklenemedi: " + err;
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Sil")) {
                if (delete_profile(cfg_dir, prof)) {
                    state.last_status_msg = "Profil silindi: " + prof;
                }
            }
            ImGui::PopID();
        }
        widgets::end_card();
    }

    ImGui::Spacing();
    if (widgets::begin_card("Menü & Görünüm")) {
        if (widgets::color_edit_row("Vurgu Rengi (Accent)", &state.accent_color)) {
            theme::apply_tactical_theme(state.accent_color);
        }
        widgets::hotkey_picker("Menü Aç/Kapat Tuşu", &cfg.menu.toggle_key, accent);
        widgets::hotkey_picker("Çıkış Tuşu", &state.exit_key, accent);
        widgets::toggle_switch("Streamproof (OBS/Kayıt Gizle)", &cfg.menu.stream_proof, accent);
        widgets::toggle_switch("Göreli Z-Sırası (TOPMOST Yok)", &cfg.menu.relative_z_order, accent);
        widgets::toggle_switch("Konsolu Gizle (Release)", &cfg.menu.hide_console, accent);

        ImGui::Spacing();
        if (ImGui::Button("VAC-Safe Salt-Okunur Mod")) {
            cfg.misc.write_features_armed = false;
            cfg.glow.enabled = false;
            cfg.skins.enabled = false;
            cfg.misc.no_flash_enabled = false;
            cfg.misc.viewmodel_override = false;
            state.last_status_msg = "VAC-Safe Salt-Okunur Mod etkinleştirildi.";
        }
        ImGui::SameLine();
        if (ImGui::Button("Programdan Çık")) {
            state.request_exit = true;
        }
        widgets::end_card();
    }

    if (!state.last_status_msg.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(theme::kTextMuted), "%s", state.last_status_msg.c_str());
    }
}

} // namespace ritmada
