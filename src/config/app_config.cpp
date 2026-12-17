#include "config/app_config.hpp"

#include <windows.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace ritmada {

namespace {

float clamp_finite(float val, float lo, float hi, float fallback) {
    if (!std::isfinite(val)) {
        return fallback;
    }
    return std::clamp(val, lo, hi);
}

void clamp_color(Color4& c) {
    c.r = clamp_finite(c.r, 0.0f, 1.0f, 1.0f);
    c.g = clamp_finite(c.g, 0.0f, 1.0f, 1.0f);
    c.b = clamp_finite(c.b, 0.0f, 1.0f, 1.0f);
    c.a = clamp_finite(c.a, 0.0f, 1.0f, 1.0f);
}

nlohmann::json color_to_json(const Color4& c) {
    return nlohmann::json{{"r", c.r}, {"g", c.g}, {"b", c.b}, {"a", c.a}};
}

void color_from_json(const nlohmann::json& j, Color4& c) {
    if (!j.is_object()) {
        return;
    }
    if (j.contains("r") && j["r"].is_number()) c.r = j["r"].get<float>();
    if (j.contains("g") && j["g"].is_number()) c.g = j["g"].get<float>();
    if (j.contains("b") && j["b"].is_number()) c.b = j["b"].get<float>();
    if (j.contains("a") && j["a"].is_number()) c.a = j["a"].get<float>();
}

template <typename T>
void read_field(const nlohmann::json& j, const char* key, T& out) {
    const auto it = j.find(key);
    if (it == j.end() || it->is_null()) {
        return;
    }
    if constexpr (std::is_same_v<T, bool>) {
        if (it->is_boolean()) out = it->get<bool>();
    } else if constexpr (std::is_same_v<T, int>) {
        if (it->is_number_integer()) out = it->get<int>();
    } else if constexpr (std::is_same_v<T, float>) {
        if (it->is_number()) out = it->get<float>();
    } else if constexpr (std::is_same_v<T, std::string>) {
        if (it->is_string()) out = it->get<std::string>();
    }
}

bool is_safe_profile_name(std::string_view name) {
    if (name.empty() || name.size() > 64) {
        return false;
    }
    for (char c : name) {
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|') {
            return false;
        }
    }
    return name != "." && name != "..";
}

} // namespace

WeaponGroup weapon_id_to_group(std::uint16_t weapon_id) {
    switch (weapon_id) {
        case 1:  // Deagle
        case 2:  // Dual Berettas
        case 3:  // Five-SeveN
        case 4:  // Glock-18
        case 30: // Tec-9
        case 32: // P2000
        case 36: // P250
        case 61: // USP-S
        case 63: // CZ75-Auto
        case 64: // R8 Revolver
            return WeaponGroup::Pistols;
        case 9:  // AWP
            return WeaponGroup::Awp;
        case 40: // SSG 08
            return WeaponGroup::Scout;
        case 11: // G3SG1
        case 38: // SCAR-20
            return WeaponGroup::AutoSniper;
        case 7:  // AK-47
        case 8:  // AUG
        case 10: // FAMAS
        case 13: // Galil AR
        case 16: // M4A4
        case 39: // SG 553
        case 60: // M4A1-S
            return WeaponGroup::Rifles;
        case 14: // M249
        case 17: // MAC-10
        case 19: // P90
        case 23: // MP5-SD
        case 24: // UMP-45
        case 25: // XM1014
        case 26: // PP-Bizon
        case 27: // MAG-7
        case 28: // Negev
        case 29: // Sawed-Off
        case 33: // MP7
        case 34: // MP9
        case 35: // Nova
            return WeaponGroup::SmgHeavy;
        default:
            return WeaponGroup::Global;
    }
}

std::string_view weapon_group_name(WeaponGroup group) {
    switch (group) {
        case WeaponGroup::Global: return "Global";
        case WeaponGroup::Pistols: return "Pistols";
        case WeaponGroup::Rifles: return "Rifles";
        case WeaponGroup::Awp: return "AWP";
        case WeaponGroup::Scout: return "Scout";
        case WeaponGroup::AutoSniper: return "Auto-Sniper";
        case WeaponGroup::SmgHeavy: return "SMG & Heavy";
        default: return "Global";
    }
}

const LegitWeaponProfile& CombatConfig::resolve_legit_profile(std::uint16_t weapon_id) const {
    const WeaponGroup grp = weapon_id_to_group(weapon_id);
    const std::size_t idx = static_cast<std::size_t>(grp);
    if (grp != WeaponGroup::Global && idx < legit_profiles.size() && legit_profiles[idx].override_global) {
        return legit_profiles[idx];
    }
    return legit_profiles[0];
}

const RageWeaponProfile& RageConfig::resolve_profile(std::uint16_t weapon_id) const {
    const WeaponGroup grp = weapon_id_to_group(weapon_id);
    const std::size_t idx = static_cast<std::size_t>(grp);
    if (grp != WeaponGroup::Global && idx < profiles.size() && profiles[idx].override_global) {
        return profiles[idx];
    }
    return profiles[0];
}

WeaponSkinConfig& SkinChangerConfig::find_or_add(std::uint16_t weapon_id) {
    for (auto& item : items) {
        if (item.weapon_id == weapon_id) {
            return item;
        }
    }
    WeaponSkinConfig entry{};
    entry.weapon_id = weapon_id;
    items.push_back(std::move(entry));
    return items.back();
}

const WeaponSkinConfig* SkinChangerConfig::find(std::uint16_t weapon_id) const {
    for (const auto& item : items) {
        if (item.weapon_id == weapon_id) {
            return &item;
        }
    }
    return nullptr;
}

void AppConfig::clamp() {
    // Visuals
    const int box_int = static_cast<int>(visuals.box_style);
    if (box_int < 0 || box_int > 3) {
        visuals.box_style = BoxStyle::Corner;
    }
    visuals.offscreen_radius_px = clamp_finite(visuals.offscreen_radius_px, 60.0f, 600.0f, 180.0f);
    visuals.max_distance_m = clamp_finite(visuals.max_distance_m, 10.0f, 500.0f, 150.0f);
    visuals.box_thickness = clamp_finite(visuals.box_thickness, 1.0f, 5.0f, 1.5f);
    clamp_color(visuals.enemy_color);
    clamp_color(visuals.enemy_visible_color);
    clamp_color(visuals.enemy_occluded_color);
    clamp_color(visuals.team_color);
    clamp_color(visuals.skeleton_color);
    visuals.sound_ring_duration_s = clamp_finite(visuals.sound_ring_duration_s, 0.3f, 3.0f, 1.3f);
    clamp_color(visuals.sound_ring_color);
    visuals.eye_line_length = clamp_finite(visuals.eye_line_length, 10.0f, 300.0f, 80.0f);

    // Glow
    glow.glow_type = std::clamp(glow.glow_type, 0, 3);
    clamp_color(glow.enemy_visible_color);
    clamp_color(glow.enemy_occluded_color);
    clamp_color(glow.team_color);

    // World
    world.max_world_distance_m = clamp_finite(world.max_world_distance_m, 10.0f, 300.0f, 80.0f);
    clamp_color(world.bomb_color);
    clamp_color(world.weapon_color);
    clamp_color(world.grenade_color);

    // Radar
    radar.pos_x = clamp_finite(radar.pos_x, 0.0f, 4096.0f, 24.0f);
    radar.pos_y = clamp_finite(radar.pos_y, 0.0f, 4096.0f, 24.0f);
    radar.size_px = clamp_finite(radar.size_px, 80.0f, 450.0f, 180.0f);
    radar.range_units = clamp_finite(radar.range_units, 500.0f, 8000.0f, 2500.0f);
    radar.dot_radius_px = clamp_finite(radar.dot_radius_px, 2.0f, 8.0f, 3.5f);
    radar.bg_alpha = clamp_finite(radar.bg_alpha, 0.0f, 1.0f, 0.72f);

    // Combat
    const int bone_int = static_cast<int>(combat.aim_bone);
    if (bone_int < 0 || bone_int > 2) {
        combat.aim_bone = AimBone::Head;
    }
    combat.aim_key = std::clamp(combat.aim_key, 1, 254);
    {
        const int aim_mode_int = static_cast<int>(combat.aim_mode);
        if (aim_mode_int < 0 || aim_mode_int > 2) {
            combat.aim_mode = KeybindMode::Hold;
        }
        const int trig_mode_int = static_cast<int>(combat.trigger_mode);
        if (trig_mode_int < 0 || trig_mode_int > 2) {
            combat.trigger_mode = KeybindMode::Hold;
        }
    }
    combat.aim_fov_deg = clamp_finite(combat.aim_fov_deg, 0.5f, 30.0f, 4.0f);
    combat.aim_smooth = clamp_finite(combat.aim_smooth, 1.0f, 30.0f, 6.0f);
    combat.aim_deadzone_deg = clamp_finite(combat.aim_deadzone_deg, 0.0f, 5.0f, 0.35f);
    combat.aim_max_speed_deg = clamp_finite(combat.aim_max_speed_deg, 0.5f, 90.0f, 12.0f);
    combat.aim_humanize_jitter = clamp_finite(combat.aim_humanize_jitter, 0.0f, 1.0f, 0.12f);
    combat.sensitivity_scale = clamp_finite(combat.sensitivity_scale, 0.1f, 5.0f, 1.0f);
    combat.kill_delay_ms = std::clamp(combat.kill_delay_ms, 0, 2000);
    combat.velocity_lead_ms = clamp_finite(combat.velocity_lead_ms, 0.0f, 200.0f, 0.0f);
    combat.trigger_key = std::clamp(combat.trigger_key, 1, 254);
    combat.trigger_delay_ms = std::clamp(combat.trigger_delay_ms, 0, 500);
    combat.trigger_delay_jitter_ms = std::clamp(combat.trigger_delay_jitter_ms, 0, 150);
    combat.rcs_strength = clamp_finite(combat.rcs_strength, 0.0f, 1.0f, 0.85f);
    combat.rcs_scale_x = clamp_finite(combat.rcs_scale_x, 0.0f, 2.0f, 1.0f);
    combat.rcs_scale_y = clamp_finite(combat.rcs_scale_y, 0.0f, 2.0f, 1.0f);
    combat.rcs_min_shots = std::clamp(combat.rcs_min_shots, 1, 10);
    for (auto& lp : combat.legit_profiles) {
        const int lbone = static_cast<int>(lp.bone);
        if (lbone < 0 || lbone > 2) {
            lp.bone = AimBone::Head;
        }
        lp.fov_deg = clamp_finite(lp.fov_deg, 0.5f, 30.0f, 4.0f);
        lp.smooth = clamp_finite(lp.smooth, 1.0f, 30.0f, 6.0f);
        lp.deadzone_deg = clamp_finite(lp.deadzone_deg, 0.0f, 5.0f, 0.35f);
        lp.max_speed_deg = clamp_finite(lp.max_speed_deg, 0.5f, 90.0f, 12.0f);
        lp.rcs_scale_x = clamp_finite(lp.rcs_scale_x, 0.0f, 2.0f, 1.0f);
        lp.rcs_scale_y = clamp_finite(lp.rcs_scale_y, 0.0f, 2.0f, 1.0f);
    }

    // Rage
    rage.key = std::clamp(rage.key, 1, 254);
    {
        const int rage_mode_int = static_cast<int>(rage.mode);
        if (rage_mode_int < 0 || rage_mode_int > 2) {
            rage.mode = KeybindMode::Hold;
        }
    }
    rage.velocity_lead_ms = clamp_finite(rage.velocity_lead_ms, 0.0f, 200.0f, 0.0f);
    rage.rcs_scale_x = clamp_finite(rage.rcs_scale_x, 0.0f, 2.0f, 1.0f);
    rage.rcs_scale_y = clamp_finite(rage.rcs_scale_y, 0.0f, 2.0f, 1.0f);
    const int prio_int = static_cast<int>(rage.priority);
    if (prio_int < 0 || prio_int > 3) {
        rage.priority = TargetPriority::CrosshairFov;
    }
    for (auto& p : rage.profiles) {
        const int pbone = static_cast<int>(p.primary_bone);
        if (pbone < 0 || pbone > 2) {
            p.primary_bone = AimBone::Head;
        }
        p.baim_if_hp_below = std::clamp(p.baim_if_hp_below, 0, 100);
        p.fov_deg = clamp_finite(p.fov_deg, 1.0f, 180.0f, 25.0f);
        p.smooth = clamp_finite(p.smooth, 1.0f, 20.0f, 1.0f);
        p.hitchance_pct = std::clamp(p.hitchance_pct, 0, 100);
        p.min_damage = std::clamp(p.min_damage, 1, 120);
    }

    // Skins
    for (auto& item : skins.items) {
        item.paint_kit = std::clamp(item.paint_kit, 0, 20000);
        item.seed = std::clamp(item.seed, 0, 1000);
        item.wear = clamp_finite(item.wear, 0.0001f, 1.0f, 0.001f);
        item.stat_trak = std::clamp(item.stat_trak, -1, 999999);
        if (item.custom_name.size() > 31) {
            item.custom_name.resize(31);
        }
    }

    // HUD
    hud.watermark_x = clamp_finite(hud.watermark_x, 0.0f, 4096.0f, 16.0f);
    hud.watermark_y = clamp_finite(hud.watermark_y, 0.0f, 4096.0f, 16.0f);
    hud.keybind_x = clamp_finite(hud.keybind_x, 0.0f, 4096.0f, 16.0f);
    hud.keybind_y = clamp_finite(hud.keybind_y, 0.0f, 4096.0f, 320.0f);
    hud.spectator_x = clamp_finite(hud.spectator_x, 0.0f, 4096.0f, 16.0f);
    hud.spectator_y = clamp_finite(hud.spectator_y, 0.0f, 4096.0f, 520.0f);

    // Misc
    misc.no_flash_max_alpha = clamp_finite(misc.no_flash_max_alpha, 0.0f, 255.0f, 40.0f);
    misc.viewmodel_fov = clamp_finite(misc.viewmodel_fov, 54.0f, 90.0f, 68.0f);
    misc.viewmodel_offset_x = clamp_finite(misc.viewmodel_offset_x, -5.0f, 5.0f, 2.5f);
    misc.viewmodel_offset_y = clamp_finite(misc.viewmodel_offset_y, -5.0f, 5.0f, 0.0f);
    misc.viewmodel_offset_z = clamp_finite(misc.viewmodel_offset_z, -5.0f, 5.0f, -1.5f);
    misc.bhop_key = std::clamp(misc.bhop_key, 1, 254);
    misc.bhop_hitchance_pct = std::clamp(misc.bhop_hitchance_pct, 0, 100);
    misc.edge_jump_key = std::clamp(misc.edge_jump_key, 0, 254);

    // Menu
    menu.toggle_key = std::clamp(menu.toggle_key, 1, 254);
    menu.panic_key = std::clamp(menu.panic_key, 0, 254);
    menu.active_tab = std::clamp(menu.active_tab, 0, 7);
    menu.ui_scale = clamp_finite(menu.ui_scale, 0.75f, 2.0f, 1.0f);
    if (menu.active_profile.empty()) {
        menu.active_profile = "default";
    }
}

bool save_config_atomic(
    const std::filesystem::path& path,
    const AppConfig& cfg,
    std::string& out_error
) {
    AppConfig sanitized = cfg;
    sanitized.clamp();

    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            out_error = "Failed to create config directory: " + ec.message();
            return false;
        }
    }

    nlohmann::json legit_profiles_json = nlohmann::json::array();
    for (const auto& lp : sanitized.combat.legit_profiles) {
        legit_profiles_json.push_back({
            {"override_global", lp.override_global},
            {"bone", static_cast<int>(lp.bone)},
            {"hit_head", lp.hit_head},
            {"hit_neck", lp.hit_neck},
            {"hit_chest", lp.hit_chest},
            {"hit_stomach", lp.hit_stomach},
            {"fov_deg", lp.fov_deg},
            {"smooth", lp.smooth},
            {"deadzone_deg", lp.deadzone_deg},
            {"max_speed_deg", lp.max_speed_deg},
            {"rcs_scale_x", lp.rcs_scale_x},
            {"rcs_scale_y", lp.rcs_scale_y}
        });
    }

    nlohmann::json rage_profiles_json = nlohmann::json::array();
    for (const auto& p : sanitized.rage.profiles) {
        rage_profiles_json.push_back({
            {"override_global", p.override_global},
            {"primary_bone", static_cast<int>(p.primary_bone)},
            {"allow_body_fallback", p.allow_body_fallback},
            {"baim_if_hp_below", p.baim_if_hp_below},
            {"fov_deg", p.fov_deg},
            {"smooth", p.smooth},
            {"hitchance_pct", p.hitchance_pct},
            {"min_damage", p.min_damage},
            {"auto_scope", p.auto_scope},
            {"auto_stop_hint", p.auto_stop_hint},
            {"auto_fire", p.auto_fire}
        });
    }

    nlohmann::json skin_items_json = nlohmann::json::array();
    for (const auto& s : sanitized.skins.items) {
        skin_items_json.push_back({
            {"weapon_id", static_cast<int>(s.weapon_id)},
            {"paint_kit", s.paint_kit},
            {"seed", s.seed},
            {"wear", s.wear},
            {"stat_trak", s.stat_trak},
            {"custom_name", s.custom_name},
            {"enabled", s.enabled},
            {"legacy_model", s.legacy_model}
        });
    }

    nlohmann::json root = {
        {"visuals", {
            {"enabled", sanitized.visuals.enabled},
            {"show_teammates", sanitized.visuals.show_teammates},
            {"show_dormant", sanitized.visuals.show_dormant},
            {"box_style", static_cast<int>(sanitized.visuals.box_style)},
            {"show_skeleton", sanitized.visuals.show_skeleton},
            {"show_health_bar", sanitized.visuals.show_health_bar},
            {"show_armor_bar", sanitized.visuals.show_armor_bar},
            {"show_name", sanitized.visuals.show_name},
            {"show_distance", sanitized.visuals.show_distance},
            {"show_weapon", sanitized.visuals.show_weapon},
            {"show_snaplines", sanitized.visuals.show_snaplines},
            {"show_head_dot", sanitized.visuals.show_head_dot},
            {"box_fill", sanitized.visuals.box_fill},
            {"show_flags", sanitized.visuals.show_flags},
            {"show_ammo_bar", sanitized.visuals.show_ammo_bar},
            {"show_money", sanitized.visuals.show_money},
            {"offscreen_arrows", sanitized.visuals.offscreen_arrows},
            {"offscreen_radius_px", sanitized.visuals.offscreen_radius_px},
            {"max_distance_m", sanitized.visuals.max_distance_m},
            {"box_thickness", sanitized.visuals.box_thickness},
            {"enemy_color", color_to_json(sanitized.visuals.enemy_color)},
            {"enemy_visible_color", color_to_json(sanitized.visuals.enemy_visible_color)},
            {"enemy_occluded_color", color_to_json(sanitized.visuals.enemy_occluded_color)},
            {"team_color", color_to_json(sanitized.visuals.team_color)},
            {"skeleton_color", color_to_json(sanitized.visuals.skeleton_color)},
            {"sound_esp", sanitized.visuals.sound_esp},
            {"sound_ring_duration_s", sanitized.visuals.sound_ring_duration_s},
            {"sound_ring_color", color_to_json(sanitized.visuals.sound_ring_color)},
            {"show_eye_line", sanitized.visuals.show_eye_line},
            {"eye_line_length", sanitized.visuals.eye_line_length},
            {"show_hp_text", sanitized.visuals.show_hp_text},
            {"skeleton_head_circle", sanitized.visuals.skeleton_head_circle},
            {"box_gradient_fill", sanitized.visuals.box_gradient_fill}
        }},
        {"glow", {
            {"enabled", sanitized.glow.enabled},
            {"enemies_only", sanitized.glow.enemies_only},
            {"visible_check_color", sanitized.glow.visible_check_color},
            {"glow_type", sanitized.glow.glow_type},
            {"enemy_visible_color", color_to_json(sanitized.glow.enemy_visible_color)},
            {"enemy_occluded_color", color_to_json(sanitized.glow.enemy_occluded_color)},
            {"team_color", color_to_json(sanitized.glow.team_color)}
        }},
        {"world", {
            {"bomb_timer_enabled", sanitized.world.bomb_timer_enabled},
            {"bomb_world_marker", sanitized.world.bomb_world_marker},
            {"dropped_weapons", sanitized.world.dropped_weapons},
            {"grenades", sanitized.world.grenades},
            {"smoke_timers", sanitized.world.smoke_timers},
            {"molotov_timers", sanitized.world.molotov_timers},
            {"max_world_distance_m", sanitized.world.max_world_distance_m},
            {"bomb_color", color_to_json(sanitized.world.bomb_color)},
            {"weapon_color", color_to_json(sanitized.world.weapon_color)},
            {"grenade_color", color_to_json(sanitized.world.grenade_color)}
        }},
        {"radar", {
            {"enabled", sanitized.radar.enabled},
            {"pos_x", sanitized.radar.pos_x},
            {"pos_y", sanitized.radar.pos_y},
            {"size_px", sanitized.radar.size_px},
            {"range_units", sanitized.radar.range_units},
            {"show_teammates", sanitized.radar.show_teammates},
            {"dot_radius_px", sanitized.radar.dot_radius_px},
            {"bg_alpha", sanitized.radar.bg_alpha},
            {"circular", sanitized.radar.circular},
            {"show_enemy_cones", sanitized.radar.show_enemy_cones},
            {"show_elevation_arrows", sanitized.radar.show_elevation_arrows},
            {"show_bomb_icon", sanitized.radar.show_bomb_icon},
            {"show_names", sanitized.radar.show_names},
            {"show_map_header", sanitized.radar.show_map_header}
        }},
        {"combat", {
            {"aim_enabled", sanitized.combat.aim_enabled},
            {"aim_key", sanitized.combat.aim_key},
            {"aim_mode", static_cast<int>(sanitized.combat.aim_mode)},
            {"aim_bone", static_cast<int>(sanitized.combat.aim_bone)},
            {"aim_fov_deg", sanitized.combat.aim_fov_deg},
            {"aim_smooth", sanitized.combat.aim_smooth},
            {"aim_deadzone_deg", sanitized.combat.aim_deadzone_deg},
            {"aim_max_speed_deg", sanitized.combat.aim_max_speed_deg},
            {"aim_humanize_jitter", sanitized.combat.aim_humanize_jitter},
            {"aim_target_team", sanitized.combat.aim_target_team},
            {"aim_visible_only", sanitized.combat.aim_visible_only},
            {"show_fov_circle", sanitized.combat.show_fov_circle},
            {"sensitivity_scale", sanitized.combat.sensitivity_scale},
            {"smoke_check", sanitized.combat.smoke_check},
            {"flash_check", sanitized.combat.flash_check},
            {"kill_delay_ms", sanitized.combat.kill_delay_ms},
            {"velocity_lead_ms", sanitized.combat.velocity_lead_ms},
            {"trigger_enabled", sanitized.combat.trigger_enabled},
            {"trigger_key", sanitized.combat.trigger_key},
            {"trigger_mode", static_cast<int>(sanitized.combat.trigger_mode)},
            {"trigger_delay_ms", sanitized.combat.trigger_delay_ms},
            {"trigger_delay_jitter_ms", sanitized.combat.trigger_delay_jitter_ms},
            {"trigger_target_team", sanitized.combat.trigger_target_team},
            {"rcs_enabled", sanitized.combat.rcs_enabled},
            {"rcs_strength", sanitized.combat.rcs_strength},
            {"rcs_scale_x", sanitized.combat.rcs_scale_x},
            {"rcs_scale_y", sanitized.combat.rcs_scale_y},
            {"rcs_min_shots", sanitized.combat.rcs_min_shots},
            {"legit_profiles", legit_profiles_json}
        }},
        {"rage", {
            {"enabled", sanitized.rage.enabled},
            {"key", sanitized.rage.key},
            {"mode", static_cast<int>(sanitized.rage.mode)},
            {"always_on", sanitized.rage.always_on},
            {"target_team", sanitized.rage.target_team},
            {"visible_only", sanitized.rage.visible_only},
            {"smoke_check", sanitized.rage.smoke_check},
            {"flash_check", sanitized.rage.flash_check},
            {"velocity_lead_ms", sanitized.rage.velocity_lead_ms},
            {"silent_memory_aim", sanitized.rage.silent_memory_aim},
            {"rcs_enabled", sanitized.rage.rcs_enabled},
            {"rcs_scale_x", sanitized.rage.rcs_scale_x},
            {"rcs_scale_y", sanitized.rage.rcs_scale_y},
            {"priority", static_cast<int>(sanitized.rage.priority)},
            {"profiles", rage_profiles_json}
        }},
        {"skins", {
            {"enabled", sanitized.skins.enabled},
            {"force_full_update_on_change", sanitized.skins.force_full_update_on_change},
            {"items", skin_items_json}
        }},
        {"hud", {
            {"watermark", sanitized.hud.watermark},
            {"keybind_list", sanitized.hud.keybind_list},
            {"spectator_list", sanitized.hud.spectator_list},
            {"velocity_indicator", sanitized.hud.velocity_indicator},
            {"damage_indicator", sanitized.hud.damage_indicator},
            {"hitmarker", sanitized.hud.hitmarker},
            {"hitsound", sanitized.hud.hitsound},
            {"sniper_crosshair", sanitized.hud.sniper_crosshair},
            {"recoil_crosshair", sanitized.hud.recoil_crosshair},
            {"watermark_x", sanitized.hud.watermark_x},
            {"watermark_y", sanitized.hud.watermark_y},
            {"keybind_x", sanitized.hud.keybind_x},
            {"keybind_y", sanitized.hud.keybind_y},
            {"spectator_x", sanitized.hud.spectator_x},
            {"spectator_y", sanitized.hud.spectator_y}
        }},
        {"misc", {
            {"write_features_armed", sanitized.misc.write_features_armed},
            {"no_flash_enabled", sanitized.misc.no_flash_enabled},
            {"no_flash_max_alpha", sanitized.misc.no_flash_max_alpha},
            {"viewmodel_override", sanitized.misc.viewmodel_override},
            {"viewmodel_fov", sanitized.misc.viewmodel_fov},
            {"viewmodel_offset_x", sanitized.misc.viewmodel_offset_x},
            {"viewmodel_offset_y", sanitized.misc.viewmodel_offset_y},
            {"viewmodel_offset_z", sanitized.misc.viewmodel_offset_z},
            {"bhop_enabled", sanitized.misc.bhop_enabled},
            {"bhop_key", sanitized.misc.bhop_key},
            {"bhop_hitchance_pct", sanitized.misc.bhop_hitchance_pct},
            {"edge_jump_enabled", sanitized.misc.edge_jump_enabled},
            {"edge_jump_key", sanitized.misc.edge_jump_key}
        }},
        {"menu", {
            {"visible", sanitized.menu.visible},
            {"toggle_key", sanitized.menu.toggle_key},
            {"panic_key", sanitized.menu.panic_key},
            {"active_tab", sanitized.menu.active_tab},
            {"ui_scale", sanitized.menu.ui_scale},
            {"stream_proof", sanitized.menu.stream_proof},
            {"relative_z_order", sanitized.menu.relative_z_order},
            {"hide_console", sanitized.menu.hide_console},
            {"active_profile", sanitized.menu.active_profile}
        }}
    };

    std::filesystem::path tmp_path = path;
    tmp_path += L".tmp";

    {
        std::ofstream out(tmp_path, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            out_error = "Failed to open temporary config file for writing: " + tmp_path.string();
            return false;
        }
        const std::string serialized = root.dump(2);
        out.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
        out.flush();
        if (!out) {
            out_error = "Failed to write temporary config file: " + tmp_path.string();
            return false;
        }
    }

    if (!MoveFileExW(tmp_path.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        const DWORD err = GetLastError();
        std::filesystem::remove(tmp_path, ec);
        out_error = "MoveFileExW failed with error code " + std::to_string(err);
        return false;
    }

    out_error.clear();
    return true;
}

bool load_config(
    const std::filesystem::path& path,
    AppConfig& out_cfg,
    std::string& out_error
) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        out_error = "Failed to open config file: " + path.string();
        return false;
    }

    std::ostringstream ss;
    ss << in.rdbuf();
    const nlohmann::json root = nlohmann::json::parse(ss.str(), nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        out_error = "Malformed JSON in config file: " + path.string();
        return false;
    }

    AppConfig cfg{};

    if (const auto it = root.find("visuals"); it != root.end() && it->is_object()) {
        const auto& v = *it;
        read_field(v, "enabled", cfg.visuals.enabled);
        read_field(v, "show_teammates", cfg.visuals.show_teammates);
        read_field(v, "show_dormant", cfg.visuals.show_dormant);
        int box_int = static_cast<int>(cfg.visuals.box_style);
        read_field(v, "box_style", box_int);
        cfg.visuals.box_style = static_cast<BoxStyle>(box_int);
        read_field(v, "show_skeleton", cfg.visuals.show_skeleton);
        read_field(v, "show_health_bar", cfg.visuals.show_health_bar);
        read_field(v, "show_armor_bar", cfg.visuals.show_armor_bar);
        read_field(v, "show_name", cfg.visuals.show_name);
        read_field(v, "show_distance", cfg.visuals.show_distance);
        read_field(v, "show_weapon", cfg.visuals.show_weapon);
        read_field(v, "show_snaplines", cfg.visuals.show_snaplines);
        read_field(v, "show_head_dot", cfg.visuals.show_head_dot);
        read_field(v, "box_fill", cfg.visuals.box_fill);
        read_field(v, "show_flags", cfg.visuals.show_flags);
        read_field(v, "show_ammo_bar", cfg.visuals.show_ammo_bar);
        read_field(v, "show_money", cfg.visuals.show_money);
        read_field(v, "offscreen_arrows", cfg.visuals.offscreen_arrows);
        read_field(v, "offscreen_radius_px", cfg.visuals.offscreen_radius_px);
        read_field(v, "max_distance_m", cfg.visuals.max_distance_m);
        read_field(v, "box_thickness", cfg.visuals.box_thickness);
        if (v.contains("enemy_color")) color_from_json(v["enemy_color"], cfg.visuals.enemy_color);
        if (v.contains("enemy_visible_color")) color_from_json(v["enemy_visible_color"], cfg.visuals.enemy_visible_color);
        if (v.contains("enemy_occluded_color")) color_from_json(v["enemy_occluded_color"], cfg.visuals.enemy_occluded_color);
        if (v.contains("team_color")) color_from_json(v["team_color"], cfg.visuals.team_color);
        if (v.contains("skeleton_color")) color_from_json(v["skeleton_color"], cfg.visuals.skeleton_color);
        read_field(v, "sound_esp", cfg.visuals.sound_esp);
        read_field(v, "sound_ring_duration_s", cfg.visuals.sound_ring_duration_s);
        if (v.contains("sound_ring_color")) color_from_json(v["sound_ring_color"], cfg.visuals.sound_ring_color);
        read_field(v, "show_eye_line", cfg.visuals.show_eye_line);
        read_field(v, "eye_line_length", cfg.visuals.eye_line_length);
        read_field(v, "show_hp_text", cfg.visuals.show_hp_text);
        read_field(v, "skeleton_head_circle", cfg.visuals.skeleton_head_circle);
        read_field(v, "box_gradient_fill", cfg.visuals.box_gradient_fill);
    }

    if (const auto it = root.find("glow"); it != root.end() && it->is_object()) {
        const auto& g = *it;
        read_field(g, "enabled", cfg.glow.enabled);
        read_field(g, "enemies_only", cfg.glow.enemies_only);
        read_field(g, "visible_check_color", cfg.glow.visible_check_color);
        read_field(g, "glow_type", cfg.glow.glow_type);
        if (g.contains("enemy_visible_color")) color_from_json(g["enemy_visible_color"], cfg.glow.enemy_visible_color);
        if (g.contains("enemy_occluded_color")) color_from_json(g["enemy_occluded_color"], cfg.glow.enemy_occluded_color);
        if (g.contains("team_color")) color_from_json(g["team_color"], cfg.glow.team_color);
    }

    if (const auto it = root.find("world"); it != root.end() && it->is_object()) {
        const auto& w = *it;
        read_field(w, "bomb_timer_enabled", cfg.world.bomb_timer_enabled);
        read_field(w, "bomb_world_marker", cfg.world.bomb_world_marker);
        read_field(w, "dropped_weapons", cfg.world.dropped_weapons);
        read_field(w, "grenades", cfg.world.grenades);
        read_field(w, "smoke_timers", cfg.world.smoke_timers);
        read_field(w, "molotov_timers", cfg.world.molotov_timers);
        read_field(w, "max_world_distance_m", cfg.world.max_world_distance_m);
        if (w.contains("bomb_color")) color_from_json(w["bomb_color"], cfg.world.bomb_color);
        if (w.contains("weapon_color")) color_from_json(w["weapon_color"], cfg.world.weapon_color);
        if (w.contains("grenade_color")) color_from_json(w["grenade_color"], cfg.world.grenade_color);
    }

    if (const auto it = root.find("radar"); it != root.end() && it->is_object()) {
        const auto& r = *it;
        read_field(r, "enabled", cfg.radar.enabled);
        read_field(r, "pos_x", cfg.radar.pos_x);
        read_field(r, "pos_y", cfg.radar.pos_y);
        read_field(r, "size_px", cfg.radar.size_px);
        read_field(r, "range_units", cfg.radar.range_units);
        read_field(r, "show_teammates", cfg.radar.show_teammates);
        read_field(r, "dot_radius_px", cfg.radar.dot_radius_px);
        read_field(r, "bg_alpha", cfg.radar.bg_alpha);
        read_field(r, "circular", cfg.radar.circular);
        read_field(r, "show_enemy_cones", cfg.radar.show_enemy_cones);
        read_field(r, "show_elevation_arrows", cfg.radar.show_elevation_arrows);
        read_field(r, "show_bomb_icon", cfg.radar.show_bomb_icon);
        read_field(r, "show_names", cfg.radar.show_names);
        read_field(r, "show_map_header", cfg.radar.show_map_header);
    }

    if (const auto it = root.find("combat"); it != root.end() && it->is_object()) {
        const auto& c = *it;
        read_field(c, "aim_enabled", cfg.combat.aim_enabled);
        read_field(c, "aim_key", cfg.combat.aim_key);
        int aim_mode_int = static_cast<int>(cfg.combat.aim_mode);
        read_field(c, "aim_mode", aim_mode_int);
        cfg.combat.aim_mode = static_cast<KeybindMode>(aim_mode_int);
        int bone_int = static_cast<int>(cfg.combat.aim_bone);
        read_field(c, "aim_bone", bone_int);
        cfg.combat.aim_bone = static_cast<AimBone>(bone_int);
        read_field(c, "aim_fov_deg", cfg.combat.aim_fov_deg);
        read_field(c, "aim_smooth", cfg.combat.aim_smooth);
        read_field(c, "aim_deadzone_deg", cfg.combat.aim_deadzone_deg);
        read_field(c, "aim_max_speed_deg", cfg.combat.aim_max_speed_deg);
        read_field(c, "aim_humanize_jitter", cfg.combat.aim_humanize_jitter);
        read_field(c, "aim_target_team", cfg.combat.aim_target_team);
        read_field(c, "aim_visible_only", cfg.combat.aim_visible_only);
        read_field(c, "show_fov_circle", cfg.combat.show_fov_circle);
        read_field(c, "sensitivity_scale", cfg.combat.sensitivity_scale);
        read_field(c, "smoke_check", cfg.combat.smoke_check);
        read_field(c, "flash_check", cfg.combat.flash_check);
        read_field(c, "kill_delay_ms", cfg.combat.kill_delay_ms);
        read_field(c, "velocity_lead_ms", cfg.combat.velocity_lead_ms);
        read_field(c, "trigger_enabled", cfg.combat.trigger_enabled);
        read_field(c, "trigger_key", cfg.combat.trigger_key);
        int trig_mode_int = static_cast<int>(cfg.combat.trigger_mode);
        read_field(c, "trigger_mode", trig_mode_int);
        cfg.combat.trigger_mode = static_cast<KeybindMode>(trig_mode_int);
        read_field(c, "trigger_delay_ms", cfg.combat.trigger_delay_ms);
        read_field(c, "trigger_delay_jitter_ms", cfg.combat.trigger_delay_jitter_ms);
        read_field(c, "trigger_target_team", cfg.combat.trigger_target_team);
        read_field(c, "rcs_enabled", cfg.combat.rcs_enabled);
        read_field(c, "rcs_strength", cfg.combat.rcs_strength);
        read_field(c, "rcs_scale_x", cfg.combat.rcs_scale_x);
        read_field(c, "rcs_scale_y", cfg.combat.rcs_scale_y);
        read_field(c, "rcs_min_shots", cfg.combat.rcs_min_shots);
        if (const auto lpit = c.find("legit_profiles"); lpit != c.end() && lpit->is_array()) {
            const std::size_t n = std::min(lpit->size(), cfg.combat.legit_profiles.size());
            for (std::size_t i = 0; i < n; ++i) {
                const auto& lpj = (*lpit)[i];
                if (!lpj.is_object()) continue;
                auto& lp = cfg.combat.legit_profiles[i];
                read_field(lpj, "override_global", lp.override_global);
                int lbone = static_cast<int>(lp.bone);
                read_field(lpj, "bone", lbone);
                lp.bone = static_cast<AimBone>(lbone);
                read_field(lpj, "hit_head", lp.hit_head);
                read_field(lpj, "hit_neck", lp.hit_neck);
                read_field(lpj, "hit_chest", lp.hit_chest);
                read_field(lpj, "hit_stomach", lp.hit_stomach);
                read_field(lpj, "fov_deg", lp.fov_deg);
                read_field(lpj, "smooth", lp.smooth);
                read_field(lpj, "deadzone_deg", lp.deadzone_deg);
                read_field(lpj, "max_speed_deg", lp.max_speed_deg);
                read_field(lpj, "rcs_scale_x", lp.rcs_scale_x);
                read_field(lpj, "rcs_scale_y", lp.rcs_scale_y);
            }
        }
    }

    if (const auto it = root.find("rage"); it != root.end() && it->is_object()) {
        const auto& rg = *it;
        read_field(rg, "enabled", cfg.rage.enabled);
        read_field(rg, "key", cfg.rage.key);
        int rage_mode_int = static_cast<int>(cfg.rage.mode);
        read_field(rg, "mode", rage_mode_int);
        cfg.rage.mode = static_cast<KeybindMode>(rage_mode_int);
        read_field(rg, "always_on", cfg.rage.always_on);
        read_field(rg, "target_team", cfg.rage.target_team);
        read_field(rg, "visible_only", cfg.rage.visible_only);
        read_field(rg, "smoke_check", cfg.rage.smoke_check);
        read_field(rg, "flash_check", cfg.rage.flash_check);
        read_field(rg, "velocity_lead_ms", cfg.rage.velocity_lead_ms);
        read_field(rg, "silent_memory_aim", cfg.rage.silent_memory_aim);
        read_field(rg, "rcs_enabled", cfg.rage.rcs_enabled);
        read_field(rg, "rcs_scale_x", cfg.rage.rcs_scale_x);
        read_field(rg, "rcs_scale_y", cfg.rage.rcs_scale_y);
        int prio_int = static_cast<int>(cfg.rage.priority);
        read_field(rg, "priority", prio_int);
        cfg.rage.priority = static_cast<TargetPriority>(prio_int);
        if (const auto pit = rg.find("profiles"); pit != rg.end() && pit->is_array()) {
            const std::size_t n = std::min(pit->size(), cfg.rage.profiles.size());
            for (std::size_t i = 0; i < n; ++i) {
                const auto& pj = (*pit)[i];
                if (!pj.is_object()) continue;
                auto& p = cfg.rage.profiles[i];
                read_field(pj, "override_global", p.override_global);
                int pbone = static_cast<int>(p.primary_bone);
                read_field(pj, "primary_bone", pbone);
                p.primary_bone = static_cast<AimBone>(pbone);
                read_field(pj, "allow_body_fallback", p.allow_body_fallback);
                read_field(pj, "baim_if_hp_below", p.baim_if_hp_below);
                read_field(pj, "fov_deg", p.fov_deg);
                read_field(pj, "smooth", p.smooth);
                read_field(pj, "hitchance_pct", p.hitchance_pct);
                read_field(pj, "min_damage", p.min_damage);
                read_field(pj, "auto_scope", p.auto_scope);
                read_field(pj, "auto_stop_hint", p.auto_stop_hint);
                read_field(pj, "auto_fire", p.auto_fire);
            }
        }
    }

    if (const auto it = root.find("skins"); it != root.end() && it->is_object()) {
        const auto& sk = *it;
        read_field(sk, "enabled", cfg.skins.enabled);
        read_field(sk, "force_full_update_on_change", cfg.skins.force_full_update_on_change);
        if (const auto iit = sk.find("items"); iit != sk.end() && iit->is_array()) {
            for (const auto& sj : *iit) {
                if (!sj.is_object()) continue;
                int wid = 0;
                read_field(sj, "weapon_id", wid);
                if (wid <= 0 || wid > 65535) continue;
                WeaponSkinConfig item{};
                item.weapon_id = static_cast<std::uint16_t>(wid);
                read_field(sj, "paint_kit", item.paint_kit);
                read_field(sj, "seed", item.seed);
                read_field(sj, "wear", item.wear);
                read_field(sj, "stat_trak", item.stat_trak);
                read_field(sj, "custom_name", item.custom_name);
                read_field(sj, "enabled", item.enabled);
                read_field(sj, "legacy_model", item.legacy_model);
                cfg.skins.items.push_back(std::move(item));
            }
        }
    }

    if (const auto it = root.find("hud"); it != root.end() && it->is_object()) {
        const auto& h = *it;
        read_field(h, "watermark", cfg.hud.watermark);
        read_field(h, "keybind_list", cfg.hud.keybind_list);
        read_field(h, "spectator_list", cfg.hud.spectator_list);
        read_field(h, "velocity_indicator", cfg.hud.velocity_indicator);
        read_field(h, "damage_indicator", cfg.hud.damage_indicator);
        read_field(h, "hitmarker", cfg.hud.hitmarker);
        read_field(h, "hitsound", cfg.hud.hitsound);
        read_field(h, "sniper_crosshair", cfg.hud.sniper_crosshair);
        read_field(h, "recoil_crosshair", cfg.hud.recoil_crosshair);
        read_field(h, "watermark_x", cfg.hud.watermark_x);
        read_field(h, "watermark_y", cfg.hud.watermark_y);
        read_field(h, "keybind_x", cfg.hud.keybind_x);
        read_field(h, "keybind_y", cfg.hud.keybind_y);
        read_field(h, "spectator_x", cfg.hud.spectator_x);
        read_field(h, "spectator_y", cfg.hud.spectator_y);
    }

    if (const auto it = root.find("misc"); it != root.end() && it->is_object()) {
        const auto& ms = *it;
        read_field(ms, "write_features_armed", cfg.misc.write_features_armed);
        read_field(ms, "no_flash_enabled", cfg.misc.no_flash_enabled);
        read_field(ms, "no_flash_max_alpha", cfg.misc.no_flash_max_alpha);
        read_field(ms, "viewmodel_override", cfg.misc.viewmodel_override);
        read_field(ms, "viewmodel_fov", cfg.misc.viewmodel_fov);
        read_field(ms, "viewmodel_offset_x", cfg.misc.viewmodel_offset_x);
        read_field(ms, "viewmodel_offset_y", cfg.misc.viewmodel_offset_y);
        read_field(ms, "viewmodel_offset_z", cfg.misc.viewmodel_offset_z);
        read_field(ms, "bhop_enabled", cfg.misc.bhop_enabled);
        read_field(ms, "bhop_key", cfg.misc.bhop_key);
        read_field(ms, "bhop_hitchance_pct", cfg.misc.bhop_hitchance_pct);
        read_field(ms, "edge_jump_enabled", cfg.misc.edge_jump_enabled);
        read_field(ms, "edge_jump_key", cfg.misc.edge_jump_key);
    }

    if (const auto it = root.find("menu"); it != root.end() && it->is_object()) {
        const auto& m = *it;
        read_field(m, "visible", cfg.menu.visible);
        read_field(m, "toggle_key", cfg.menu.toggle_key);
        read_field(m, "panic_key", cfg.menu.panic_key);
        read_field(m, "active_tab", cfg.menu.active_tab);
        read_field(m, "ui_scale", cfg.menu.ui_scale);
        read_field(m, "stream_proof", cfg.menu.stream_proof);
        read_field(m, "relative_z_order", cfg.menu.relative_z_order);
        read_field(m, "hide_console", cfg.menu.hide_console);
        read_field(m, "active_profile", cfg.menu.active_profile);
    }

    cfg.clamp();
    out_cfg = std::move(cfg);
    out_error.clear();
    return true;
}

std::vector<std::string> list_profiles(const std::filesystem::path& dir) {
    std::vector<std::string> profiles;
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) {
        return profiles;
    }

    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) {
            break;
        }
        if (entry.is_regular_file() && entry.path().extension() == ".json") {
            profiles.push_back(entry.path().stem().string());
        }
    }

    std::sort(profiles.begin(), profiles.end());
    return profiles;
}

bool delete_profile(const std::filesystem::path& dir, std::string_view name) {
    if (!is_safe_profile_name(name)) {
        return false;
    }
    const std::filesystem::path file_path = dir / (std::string(name) + ".json");
    std::error_code ec;
    return std::filesystem::remove(file_path, ec);
}

} // namespace ritmada
