#pragma once

#include <cstdint>
#include <string>

#include <imgui.h>

#include "config/app_config.hpp"
#include "config/offsets.hpp"
#include "game/entity_snapshot.hpp"

namespace ritmada {

struct MenuRuntimeState {
    bool attached = false;
    std::uint32_t pid = 0;
    std::uintptr_t client_base = 0;
    float fps = 0.0f;
    bool menu_open = true;
    std::string last_status_msg;
    std::string current_profile = "default";
    Color4 accent_color{0.306f, 0.514f, 1.00f, 1.0f}; // #4E83FF
    int exit_key = 0x23;
    bool write_enabled = false;
    bool stream_proof = false;
    bool relative_z_order = true;
    float worker_hz = 0.0f;
    bool request_rescan_aob = false;
    bool request_reload_json = false;
    bool request_rescan_schema = false;
    bool request_force_skin_update = false;
    bool request_quick_save = false;
    bool request_skin_apply = false;
    bool request_exit = false;
};

class TacticalMenu {
public:
    void render(AppConfig& cfg,
                OffsetRegistry& offsets,
                const FrameSnapshot& snap,
                MenuRuntimeState& state,
                ImFont* mono_font);

private:
    enum class Tab : int {
        Ragebot = 0,
        Legitbot = 1,
        Players = 2,
        WorldGlow = 3,
        RadarHud = 4,
        SkinChanger = 5,
        MovementView = 6,
        OffsetsLive = 7,
        Configs = 8
    };

    void render_top_bar(const OffsetRegistry& offsets, MenuRuntimeState& state, const Color4& accent);
    void render_sidebar(const FrameSnapshot& snap, const MenuRuntimeState& state, const Color4& accent);
    void render_rage_tab(AppConfig& cfg, const OffsetRegistry& offsets, const Color4& accent);
    void render_legit_tab(AppConfig& cfg, const OffsetRegistry& offsets, const Color4& accent);
    void render_players_tab(AppConfig& cfg, const Color4& accent);
    void render_esp_preview(const VisualsConfig& vis, const Color4& accent);
    void render_world_glow_tab(AppConfig& cfg, const OffsetRegistry& offsets, const Color4& accent);
    void render_radar_hud_tab(AppConfig& cfg, const Color4& accent);
    void render_skin_changer_tab(AppConfig& cfg, const OffsetRegistry& offsets, MenuRuntimeState& state, const Color4& accent);
    void render_movement_view_tab(AppConfig& cfg, const OffsetRegistry& offsets, MenuRuntimeState& state, const Color4& accent);
    void render_offsets_tab(const OffsetRegistry& offsets, MenuRuntimeState& state, ImFont* mono_font, const Color4& accent);
    void render_configs_tab(AppConfig& cfg, MenuRuntimeState& state);

    Tab active_tab_ = Tab::Players;
    int rage_group_idx_ = 0;
    int legit_group_idx_ = 0;
    std::uint16_t selected_skin_weapon_ = 7; // AK-47
    char search_buf_[64] = {};
    char skin_weapon_search_[64] = {};
    char skin_kit_search_[64] = {};
    char new_profile_buf_[64] = {};
    int preview_hp_ = 82;
    int preview_armor_ = 65;
    bool preview_visible_ = true;
};

} // namespace ritmada
