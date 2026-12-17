#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include "config/app_config.hpp"
#include "config/offsets.hpp"
#include "features/combat_controller.hpp"
#include "features/esp_renderer.hpp"
#include "features/hud_widgets.hpp"
#include "features/radar_widget.hpp"
#include "features/rage_controller.hpp"
#include "features/skin_changer.hpp"
#include "features/world_and_glow.hpp"
#include "game/entity_snapshot.hpp"
#include "game/snapshot_worker.hpp"
#include "memory/process_memory.hpp"
#include "stealth/obf_string.hpp"
#include "ui/dx11_renderer.hpp"
#include "ui/menu.hpp"
#include "ui/overlay_window.hpp"
#include "ui/theme.hpp"

namespace {

int run_self_check() {
    using namespace ritmada;

#ifdef RITMADA_READ_ONLY_ONLY
    const char* compile_mode = "READ_ONLY_SAFE";
#else
    const char* compile_mode = "FULL";
#endif

    std::cout << "[DisplayHost v5.0] --self-check baslatiliyor (compile_mode="
              << compile_mode << ", salt-okunur)...\n";
    ProcessMemory mem;
    OffsetRegistry offsets = OffsetRegistry::make_verified_14201_defaults();

    const auto proc_name = OBF_WS(L"cs2.exe");
    if (!mem.attach(proc_name.view(), false)) {
        std::cout << "Durum: target process calismiyor (bekleme modu hazir).\n";
        std::cout << "Varsayilan dogrulanmis build: 1.42.0.1 (2000952)\n";
        return 0;
    }

    std::cout << "Baglandi: PID=" << mem.pid()
              << " write_enabled=" << (mem.is_write_enabled() ? "true" : "false") << "\n";
    if (auto client = mem.get_module(OBF_WS(L"client.dll"))) {
        std::cout << "Mod0: base=0x" << std::hex << client->base
                  << " size=0x" << client->size << std::dec << "\n";
    }
    if (auto engine = mem.get_module(OBF_WS(L"engine2.dll"))) {
        std::cout << "Mod1: base=0x" << std::hex << engine->base
                  << " size=0x" << engine->size << std::dec << "\n";
    }

    offsets.validate_live_pe(mem);
    std::cout << "PE Dogrulama: " << (offsets.validation.pe_matched ? "ESLESME OK" : "UYUMSUZ")
              << " (" << offsets.validation.status_message << ")\n";

    const std::size_t aob_count = offsets.rescan_aob_from_process(mem);
    const std::size_t schema_count = offsets.load_live_schema_from_process(mem);
    std::cout << "Canli AOB cozuldu: " << aob_count
              << " | Canli Schema cozuldu: " << schema_count << "\n";

    std::size_t verified_cnt = 0;
    std::size_t missing_cnt = 0;
    for (const auto* e : offsets.all_entries()) {
        if (e->value.has_value()) {
            ++verified_cnt;
        } else {
            ++missing_cnt;
            std::cout << "  [EKSIK] " << e->module_or_class << "::" << e->name << "\n";
        }
    }
    std::cout << "Offset ozeti: dogrulanmis=" << verified_cnt
              << ", eksik(nullopt)=" << missing_cnt << "\n";
    std::cout << "Hazirlik kapilari: ESP=" << (offsets.esp_gate().enabled ? "OK" : "KAPALI")
              << " Rage=" << (offsets.rage_gate().enabled ? "OK" : "KAPALI")
              << " World=" << (offsets.world_esp_gate().enabled ? "OK" : "KAPALI")
              << " Glow=" << (offsets.glow_gate().enabled ? "OK" : "KAPALI")
              << " Skins=" << (offsets.skin_changer_gate().enabled ? "OK" : "KAPALI")
              << " Hitmarker=" << (offsets.hitmarker_gate().enabled ? "OK" : "KAPALI")
              << " SoundESP=" << (offsets.sound_esp_gate().enabled ? "OK" : "KAPALI") << "\n";

    const FrameSnapshot snap = capture_frame_snapshot(mem, offsets, true);
    std::cout << "Snapshot: in_game=" << (snap.in_game ? "true" : "false")
              << " map=" << (snap.map_name.empty() ? "<none>" : snap.map_name)
              << " local_valid=" << (snap.local.valid ? "true" : "false")
              << " hp=" << snap.local.health
              << " team=" << snap.local.team
              << " speed2d=" << snap.local.speed_2d
              << " weapon_id=" << snap.local.active_weapon_id
              << " total_hits=" << snap.local.total_hits_on_server
              << " players=" << snap.players.size()
              << " spectators=" << snap.spectators.size()
              << " world_entities=" << snap.world_entities.size() << "\n";

    mem.detach();
    return 0;
}

bool was_key_pressed(int vk, bool& prev_down) {
    if (vk <= 0) {
        prev_down = false;
        return false;
    }
    const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
    const bool edge = down && !prev_down;
    prev_down = down;
    return edge;
}

} // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--self-check") {
            return run_self_check();
        }
    }

    using namespace ritmada;

    AppConfig cfg;
    {
        std::string err;
        const std::filesystem::path default_cfg = std::filesystem::path("configs") / "default.json";
        if (std::filesystem::exists(default_cfg)) {
            load_config(default_cfg, cfg, err);
        }
#ifdef RITMADA_READ_ONLY_ONLY
        cfg.misc.write_features_armed = false;
        cfg.glow.enabled = false;
        cfg.skins.enabled = false;
        cfg.misc.no_flash_enabled = false;
        cfg.misc.viewmodel_override = false;
#endif
        cfg.clamp();
    }

    if (cfg.menu.hide_console) {
        if (HWND con = GetConsoleWindow()) {
            ShowWindow(con, SW_HIDE);
        }
        FreeConsole();
    }

    OffsetRegistry offsets = OffsetRegistry::make_verified_14201_defaults();
    {
        std::string err;
        if (std::filesystem::exists("config/offsets.json")) {
            offsets.load_from_dumper_dir("config", err);
        }
    }

    OverlayWindow overlay;
    overlay.set_relative_z_order(cfg.menu.relative_z_order);
    if (!overlay.create()) {
        return 1;
    }
    overlay.set_stream_proof(cfg.menu.stream_proof);

    Dx11Renderer renderer;
    if (!renderer.init(overlay.hwnd(), overlay.width(), overlay.height())) {
        overlay.destroy();
        return 1;
    }

    theme::apply_tactical_theme(Color4{0.31f, 0.51f, 1.00f, 1.0f});

    ProcessMemory mem;
    SnapshotWorker worker;
    TacticalMenu menu;
    CombatController combat;
    RageController rage;
    SkinChanger skin_changer;
    MovementController movement;

    MenuRuntimeState menu_state;
    menu_state.menu_open = cfg.menu.visible;
    menu_state.current_profile = cfg.menu.active_profile;
    menu_state.accent_color = Color4{0.31f, 0.51f, 1.00f, 1.0f};
    menu_state.stream_proof = overlay.is_stream_proof();
    menu_state.relative_z_order = overlay.is_relative_z_order();

    overlay.set_click_through(!menu_state.menu_open);

    bool prev_toggle_down = false;
    bool prev_exit_down = false;
    bool prev_panic_down = false;
    auto last_attach_try = std::chrono::steady_clock::now() - std::chrono::seconds(5);
    auto last_frame_time = std::chrono::steady_clock::now();

    bool quit = false;
    while (!quit && !menu_state.request_exit) {
        if (!overlay.poll_events(quit)) {
            break;
        }

        const auto now = std::chrono::steady_clock::now();
        const float dt_sec = std::chrono::duration<float>(now - last_frame_time).count();
        last_frame_time = now;

        if (was_key_pressed(cfg.menu.toggle_key, prev_toggle_down)) {
            menu_state.menu_open = !menu_state.menu_open;
            cfg.menu.visible = menu_state.menu_open;
            overlay.set_click_through(!menu_state.menu_open);
        }
        if (was_key_pressed(menu_state.exit_key, prev_exit_down) ||
            was_key_pressed(cfg.menu.panic_key, prev_panic_down)) {
            break;
        }

        if (cfg.menu.stream_proof != overlay.is_stream_proof()) {
            overlay.set_stream_proof(cfg.menu.stream_proof);
            menu_state.stream_proof = overlay.is_stream_proof();
        }
        if (cfg.menu.relative_z_order != overlay.is_relative_z_order()) {
            overlay.set_relative_z_order(cfg.menu.relative_z_order);
            menu_state.relative_z_order = overlay.is_relative_z_order();
        }

        if (mem.is_attached() && !mem.check_alive()) {
            worker.stop();
            menu_state.attached = false;
            menu_state.pid = 0;
            menu_state.client_base = 0;
            menu_state.write_enabled = false;
            menu_state.worker_hz = 0.0f;
            combat.reset_state();
            rage.reset_state();
            movement.reset_state();
        }

        if (!mem.is_attached() && (now - last_attach_try) >= std::chrono::seconds(2)) {
            last_attach_try = now;
            const auto proc_name = OBF_WS(L"cs2.exe");
#ifdef RITMADA_READ_ONLY_ONLY
            const bool want_write = false;
#else
            const bool want_write = cfg.misc.write_features_armed;
#endif
            if (mem.attach(proc_name.view(), want_write)) {
                menu_state.attached = true;
                menu_state.pid = mem.pid();
                menu_state.write_enabled = mem.is_write_enabled();
                if (auto client = mem.get_module(OBF_WS(L"client.dll"))) {
                    menu_state.client_base = client->base;
                }
                offsets.validate_live_pe(mem);
                offsets.rescan_aob_from_process(mem);
                offsets.load_live_schema_from_process(mem);
                worker.start(&mem, offsets);
                menu_state.last_status_msg = "Hedef surec baglandi ve imzalar dogrulandi.";
            }
        }

#ifndef RITMADA_READ_ONLY_ONLY
        if (mem.is_attached() && cfg.misc.write_features_armed != mem.is_write_enabled()) {
            worker.stop();
            if (mem.set_write_access(cfg.misc.write_features_armed)) {
                menu_state.write_enabled = mem.is_write_enabled();
                menu_state.last_status_msg = menu_state.write_enabled
                    ? "Bellege yazma izni acildi (Glow / Skins / Misc)."
                    : "Salt-okunur moda gecildi.";
            } else {
                cfg.misc.write_features_armed = mem.is_write_enabled();
                menu_state.write_enabled = mem.is_write_enabled();
                menu_state.last_status_msg = "Bellege yazma izni degistirilemedi.";
            }
            worker.start(&mem, offsets);
        }
#else
        cfg.misc.write_features_armed = false;
        menu_state.write_enabled = false;
#endif

        if (menu_state.request_quick_save) {
            menu_state.request_quick_save = false;
            std::string err;
            const std::string prof = menu_state.current_profile.empty() ? "default" : menu_state.current_profile;
            if (save_config_atomic(std::filesystem::path("configs") / (prof + ".json"), cfg, err)) {
                menu_state.last_status_msg = "Hizli kayit basarili: " + prof;
            } else {
                menu_state.last_status_msg = "Kayit hatasi: " + err;
            }
        }
        if (menu_state.request_rescan_aob) {
            menu_state.request_rescan_aob = false;
            if (mem.is_attached()) {
                offsets.validate_live_pe(mem);
                const std::size_t n = offsets.rescan_aob_from_process(mem);
                worker.update_offsets(offsets);
                menu_state.last_status_msg = "AOB taramasi tamamlandi: " + std::to_string(n) + " imza cozuldu.";
            } else {
                menu_state.last_status_msg = "AOB taramasi icin baglanti gerekli.";
            }
        }
        if (menu_state.request_rescan_schema) {
            menu_state.request_rescan_schema = false;
            if (mem.is_attached()) {
                const std::size_t n = offsets.load_live_schema_from_process(mem);
                worker.update_offsets(offsets);
                menu_state.last_status_msg = "Canli SchemaSystem okundu: " + std::to_string(n) + " alan guncellendi.";
            } else {
                menu_state.last_status_msg = "Schema taramasi icin baglanti gerekli.";
            }
        }
        if (menu_state.request_reload_json) {
            menu_state.request_reload_json = false;
            std::string err;
            if (offsets.load_from_dumper_dir("config", err)) {
                worker.update_offsets(offsets);
                menu_state.last_status_msg = "config/ icinden dumper JSON yuklendi.";
            } else {
                menu_state.last_status_msg = "JSON yuklenemedi: " + err;
            }
        }
        if (menu_state.request_skin_apply) {
            menu_state.request_skin_apply = false;
            skin_changer.mark_dirty();
            menu_state.last_status_msg = "Skin ayarlari aktif silahlara uygulanacak.";
        }
        if (menu_state.request_force_skin_update) {
            menu_state.request_force_skin_update = false;
            if (mem.is_attached() && mem.is_write_enabled()) {
                skin_changer.mark_dirty();
                if (skin_changer.force_full_update(mem, offsets)) {
                    menu_state.last_status_msg = "Force Full Update gonderildi (deltaTick = -1).";
                } else {
                    menu_state.last_status_msg = "Force Full Update basarisiz.";
                }
            } else {
                menu_state.last_status_msg = "Force Update icin surec bagli ve Bellege Yazma acik olmali.";
            }
        }

        HWND cs2_hwnd = mem.is_attached() ? mem.find_main_window() : nullptr;
        if (cs2_hwnd) {
            const int prev_w = overlay.width();
            const int prev_h = overlay.height();
            overlay.sync_to_target(cs2_hwnd);
            if (overlay.width() != prev_w || overlay.height() != prev_h) {
                renderer.resize(overlay.width(), overlay.height());
            }
        }

        FrameSnapshot empty_snap;
        std::shared_ptr<const FrameSnapshot> latest_snap;
        if (mem.is_attached()) {
            latest_snap = worker.latest();
            menu_state.worker_hz = worker.poll_hz();
        }
        const FrameSnapshot& snap = latest_snap ? *latest_snap : empty_snap;

        menu_state.fps = renderer.fps();

#ifndef RITMADA_READ_ONLY_ONLY
        if (mem.is_attached() && mem.is_write_enabled() && snap.in_game) {
            apply_native_glow_and_misc(mem, snap, cfg.glow, cfg.misc, offsets);
            skin_changer.update(mem, snap, cfg.skins, offsets);
        }
#endif

        rage.update(snap, cfg.rage, offsets, cs2_hwnd, menu_state.menu_open);
        if (!rage.is_active()) {
            combat.update(snap, cfg.combat, offsets, cs2_hwnd, menu_state.menu_open, dt_sec);
        } else {
            combat.reset_state();
        }
        movement.update(snap, cfg.misc, cs2_hwnd, menu_state.menu_open);

        if (renderer.begin_frame()) {
            const float sw = static_cast<float>(overlay.width());
            const float sh = static_cast<float>(overlay.height());

            if (snap.attached && snap.in_game && (!cs2_hwnd || overlay.is_target_visible())) {
                render_esp(snap, cfg.visuals, offsets, sw, sh);
                render_world_esp(snap, cfg.world, offsets, sw, sh);
                render_radar_and_hud(snap, cfg.radar, cfg.combat, cfg.visuals, offsets, sw, sh);

                HudRuntimeInfo hud_info{};
                hud_info.attached = menu_state.attached;
                hud_info.pid = menu_state.pid;
                hud_info.fps = menu_state.fps;
                hud_info.write_enabled = menu_state.write_enabled;
                hud_info.stream_proof = menu_state.stream_proof;
                hud_info.worker_hz = menu_state.worker_hz;
                hud_info.rage_active = rage.is_active();
                hud_info.legit_active = cfg.combat.aim_enabled && !rage.is_active();
                hud_info.trigger_active = cfg.combat.trigger_enabled;
                hud_info.bhop_active = movement.bhop_active();
                hud_info.skins_active = cfg.skins.enabled && mem.is_write_enabled() && skin_changer.applied_weapon_count() > 0;
                render_hud_widgets(snap, cfg.hud, menu_state.accent_color, hud_info, sw, sh);
            }

            if (menu_state.menu_open) {
                menu.render(cfg, offsets, snap, menu_state, renderer.mono_font());
            }

            renderer.end_frame();
        }

        if (!mem.is_attached()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        }
    }

    worker.stop();
    rage.reset_state();
    combat.reset_state();
    movement.reset_state();
    renderer.shutdown();
    overlay.destroy();
    mem.detach();
    return 0;
}
