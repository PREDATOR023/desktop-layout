#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ritmada {

enum class BoxStyle {
    None = 0,
    Full = 1,
    Corner = 2,
    Box3D = 3
};

enum class AimBone {
    Head = 0,
    Neck = 1,
    Chest = 2
};

enum class KeybindMode : int {
    Hold = 0,
    Toggle = 1,
    AlwaysOn = 2
};

enum class TargetPriority {
    CrosshairFov = 0,
    LowestDistance = 1,
    LowestHp = 2,
    ThreatScore = 3
};

enum class WeaponGroup {
    Global = 0,
    Pistols = 1,
    Rifles = 2,
    Awp = 3,
    Scout = 4,
    AutoSniper = 5,
    SmgHeavy = 6,
    Count = 7
};

WeaponGroup weapon_id_to_group(std::uint16_t weapon_id);
std::string_view weapon_group_name(WeaponGroup group);

struct Color4 {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
};

struct VisualsConfig {
    bool enabled = true;
    bool show_teammates = false;
    bool show_dormant = false;
    BoxStyle box_style = BoxStyle::Corner;
    bool show_skeleton = true;
    bool show_health_bar = true;
    bool show_armor_bar = false;
    bool show_name = true;
    bool show_distance = true;
    bool show_weapon = true;
    bool show_snaplines = false;
    bool show_head_dot = false;
    bool box_fill = true;
    bool show_flags = true;
    bool show_ammo_bar = true;
    bool show_money = true;
    bool offscreen_arrows = true;
    float offscreen_radius_px = 180.0f;
    float max_distance_m = 150.0f;
    float box_thickness = 1.5f;
    Color4 enemy_color = {0.95f, 0.25f, 0.30f, 1.0f};
    Color4 enemy_visible_color = {0.22f, 0.90f, 0.55f, 1.0f};
    Color4 enemy_occluded_color = {0.96f, 0.30f, 0.35f, 1.0f};
    Color4 team_color = {0.25f, 0.70f, 0.95f, 1.0f};
    Color4 skeleton_color = {1.0f, 1.0f, 1.0f, 0.85f};
    bool sound_esp = true;
    float sound_ring_duration_s = 1.3f;
    Color4 sound_ring_color = {0.00f, 0.71f, 1.00f, 0.85f};
    bool show_eye_line = false;
    float eye_line_length = 80.0f;
    bool show_hp_text = true;
    bool skeleton_head_circle = true;
    bool box_gradient_fill = true;
};

struct GlowConfig {
    bool enabled = false;
    bool enemies_only = true;
    bool visible_check_color = true;
    int glow_type = 3;
    Color4 enemy_visible_color = {0.22f, 0.90f, 0.55f, 0.95f};
    Color4 enemy_occluded_color = {0.96f, 0.30f, 0.35f, 0.95f};
    Color4 team_color = {0.25f, 0.70f, 0.95f, 0.75f};
};

struct WorldConfig {
    bool bomb_timer_enabled = true;
    bool bomb_world_marker = true;
    bool dropped_weapons = true;
    bool grenades = true;
    bool smoke_timers = true;
    bool molotov_timers = true;
    float max_world_distance_m = 80.0f;
    Color4 bomb_color = {1.0f, 0.45f, 0.15f, 1.0f};
    Color4 weapon_color = {0.75f, 0.85f, 0.95f, 0.90f};
    Color4 grenade_color = {1.0f, 0.85f, 0.25f, 0.95f};
};

struct RadarConfig {
    bool enabled = true;
    float pos_x = 24.0f;
    float pos_y = 24.0f;
    float size_px = 180.0f;
    float range_units = 2500.0f;
    bool show_teammates = false;
    float dot_radius_px = 3.5f;
    float bg_alpha = 0.72f;
    bool circular = false;
    bool show_enemy_cones = true;
    bool show_elevation_arrows = true;
    bool show_bomb_icon = true;
    bool show_names = false;
    bool show_map_header = true;
};

struct LegitWeaponProfile {
    bool override_global = false;
    AimBone bone = AimBone::Head;
    bool hit_head = true;
    bool hit_neck = true;
    bool hit_chest = true;
    bool hit_stomach = false;
    float fov_deg = 4.0f;
    float smooth = 6.0f;
    float deadzone_deg = 0.35f;
    float max_speed_deg = 12.0f;
    float rcs_scale_x = 1.0f;
    float rcs_scale_y = 1.0f;
};

struct CombatConfig {
    bool aim_enabled = false;
    int aim_key = 0x06; // VK_XBUTTON2
    KeybindMode aim_mode = KeybindMode::Hold;
    AimBone aim_bone = AimBone::Head;
    float aim_fov_deg = 4.0f;
    float aim_smooth = 6.0f;
    float aim_deadzone_deg = 0.35f;
    float aim_max_speed_deg = 12.0f;
    float aim_humanize_jitter = 0.12f;
    bool aim_target_team = false;
    bool aim_visible_only = true;
    bool show_fov_circle = true;
    float sensitivity_scale = 1.0f;
    bool smoke_check = true;
    bool flash_check = true;
    int kill_delay_ms = 280;
    float velocity_lead_ms = 0.0f;

    bool trigger_enabled = false;
    int trigger_key = 0x05; // VK_XBUTTON1
    KeybindMode trigger_mode = KeybindMode::Hold;
    int trigger_delay_ms = 25;
    int trigger_delay_jitter_ms = 25;
    bool trigger_target_team = false;

    bool rcs_enabled = false;
    float rcs_strength = 0.85f;
    float rcs_scale_x = 1.0f;
    float rcs_scale_y = 1.0f;
    int rcs_min_shots = 2;

    std::array<LegitWeaponProfile, static_cast<std::size_t>(WeaponGroup::Count)> legit_profiles{};

    const LegitWeaponProfile& resolve_legit_profile(std::uint16_t weapon_id) const;
};

struct RageWeaponProfile {
    bool override_global = false;
    AimBone primary_bone = AimBone::Head;
    bool allow_body_fallback = true;
    int baim_if_hp_below = 35;
    float fov_deg = 25.0f;
    float smooth = 1.0f;
    int hitchance_pct = 75;
    int min_damage = 50;
    bool auto_scope = true;
    bool auto_stop_hint = true;
    bool auto_fire = false;
};

struct RageConfig {
    bool enabled = false;
    int key = 0x06; // VK_XBUTTON2
    KeybindMode mode = KeybindMode::Hold;
    bool always_on = false;
    bool target_team = false;
    bool visible_only = true;
    bool smoke_check = false;
    bool flash_check = false;
    float velocity_lead_ms = 0.0f;
    bool silent_memory_aim = false;
    bool rcs_enabled = true;
    float rcs_scale_x = 1.0f;
    float rcs_scale_y = 1.0f;
    TargetPriority priority = TargetPriority::CrosshairFov;
    std::array<RageWeaponProfile, static_cast<std::size_t>(WeaponGroup::Count)> profiles{};

    const RageWeaponProfile& resolve_profile(std::uint16_t weapon_id) const;
};

struct WeaponSkinConfig {
    std::uint16_t weapon_id = 7;
    int paint_kit = 0;
    int seed = 0;
    float wear = 0.001f;
    int stat_trak = -1;
    std::string custom_name;
    bool enabled = false;
    bool legacy_model = true;
};

struct SkinChangerConfig {
    bool enabled = false;
    bool force_full_update_on_change = true;
    std::vector<WeaponSkinConfig> items;

    WeaponSkinConfig& find_or_add(std::uint16_t weapon_id);
    const WeaponSkinConfig* find(std::uint16_t weapon_id) const;
};

struct HudConfig {
    bool watermark = true;
    bool keybind_list = true;
    bool spectator_list = true;
    bool velocity_indicator = false;
    bool damage_indicator = false;
    bool hitmarker = true;
    bool hitsound = false;
    bool sniper_crosshair = true;
    bool recoil_crosshair = true;
    float watermark_x = 16.0f;
    float watermark_y = 16.0f;
    float keybind_x = 16.0f;
    float keybind_y = 320.0f;
    float spectator_x = 16.0f;
    float spectator_y = 520.0f;
};

struct MiscConfig {
    bool write_features_armed = false;
    bool no_flash_enabled = false;
    float no_flash_max_alpha = 40.0f;
    bool viewmodel_override = false;
    float viewmodel_fov = 68.0f;
    float viewmodel_offset_x = 2.5f;
    float viewmodel_offset_y = 0.0f;
    float viewmodel_offset_z = -1.5f;
    bool bhop_enabled = false;
    int bhop_key = 0x20; // VK_SPACE
    int bhop_hitchance_pct = 82;
    bool edge_jump_enabled = false;
    int edge_jump_key = 0;
};

struct MenuConfig {
    bool visible = true;
    int toggle_key = 0x2D; // VK_INSERT
    int panic_key = 0x2E;  // VK_DELETE
    int active_tab = 0;
    float ui_scale = 1.0f;
    bool stream_proof = true;
    bool relative_z_order = true;
    bool hide_console = true;
    std::string active_profile = "default";
};

struct AppConfig {
    VisualsConfig visuals;
    GlowConfig glow;
    WorldConfig world;
    RadarConfig radar;
    CombatConfig combat;
    RageConfig rage;
    SkinChangerConfig skins;
    HudConfig hud;
    MiscConfig misc;
    MenuConfig menu;

    void clamp();
};

bool save_config_atomic(
    const std::filesystem::path& path,
    const AppConfig& cfg,
    std::string& out_error
);

bool load_config(
    const std::filesystem::path& path,
    AppConfig& out_cfg,
    std::string& out_error
);

std::vector<std::string> list_profiles(const std::filesystem::path& dir);

bool delete_profile(const std::filesystem::path& dir, std::string_view name);

} // namespace ritmada
