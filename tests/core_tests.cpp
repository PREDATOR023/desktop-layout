#include "config/app_config.hpp"
#include "config/offsets.hpp"
#include "features/rage_controller.hpp"
#include "features/skin_changer.hpp"
#include "game/entity_snapshot.hpp"
#include "game/math.hpp"
#include "memory/pattern_scanner.hpp"
#include "stealth/native_api.hpp"
#include "stealth/obf_string.hpp"

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

int g_total = 0;
int g_passed = 0;
int g_failed = 0;

bool near_f(float a, float b, float eps = 1e-3f) {
    return std::fabs(a - b) <= eps;
}

#define TEST(name)                                                         \
    static void test_##name();                                             \
    struct TestReg_##name {                                                \
        TestReg_##name() {                                                 \
            ++g_total;                                                     \
            try {                                                          \
                test_##name();                                             \
                ++g_passed;                                                \
                std::cout << "[PASS] " << #name << "\n";                   \
            } catch (const std::exception& e) {                            \
                ++g_failed;                                                \
                std::cout << "[FAIL] " << #name << ": " << e.what() << "\n"; \
            } catch (...) {                                                \
                ++g_failed;                                                \
                std::cout << "[FAIL] " << #name << ": unknown exception\n"; \
            }                                                              \
        }                                                                  \
    } g_test_reg_##name;                                                   \
    static void test_##name()

#define EXPECT_TRUE(cond)                                                  \
    do {                                                                   \
        if (!(cond)) {                                                     \
            throw std::runtime_error("EXPECT_TRUE failed: " #cond);        \
        }                                                                  \
    } while (0)

#define EXPECT_FALSE(cond) EXPECT_TRUE(!(cond))

#define EXPECT_NEAR(a, b, eps)                                             \
    do {                                                                   \
        if (!near_f((a), (b), (eps))) {                                    \
            throw std::runtime_error(                                      \
                std::string("EXPECT_NEAR failed: ") + std::to_string(a) +  \
                " vs " + std::to_string(b));                               \
        }                                                                  \
    } while (0)

// ---------------- Math Tests ----------------

TEST(Math_WorldToScreen_BasicAndEdgeCases) {
    ritmada::Mat4x4 vm{};
    // Identity-like projection where z is depth (w = z):
    // ndc_x = x / z, ndc_y = y / z
    vm.m[0] = 1.0f;
    vm.m[5] = 1.0f;
    vm.m[14] = 1.0f;

    // Center point (0, 0, 10) -> (960, 540)
    const auto center = ritmada::world_to_screen({0.0f, 0.0f, 10.0f}, vm, 1920.0f, 1080.0f);
    EXPECT_TRUE(center.has_value());
    EXPECT_NEAR(center->x, 960.0f, 0.01f);
    EXPECT_NEAR(center->y, 540.0f, 0.01f);

    // Top-right NDC (+1, +1) -> (1920, 0)
    const auto top_right = ritmada::world_to_screen({5.0f, 5.0f, 5.0f}, vm, 1920.0f, 1080.0f);
    EXPECT_TRUE(top_right.has_value());
    EXPECT_NEAR(top_right->x, 1920.0f, 0.01f);
    EXPECT_NEAR(top_right->y, 0.0f, 0.01f);

    // Behind camera (w <= 0.001)
    EXPECT_FALSE(ritmada::world_to_screen({0.0f, 0.0f, 0.0f}, vm, 1920.0f, 1080.0f).has_value());
    EXPECT_FALSE(ritmada::world_to_screen({0.0f, 0.0f, -5.0f}, vm, 1920.0f, 1080.0f).has_value());

    // Zero / negative viewport
    EXPECT_FALSE(ritmada::world_to_screen({0.0f, 0.0f, 10.0f}, vm, 0.0f, 1080.0f).has_value());
    EXPECT_FALSE(ritmada::world_to_screen({0.0f, 0.0f, 10.0f}, vm, 1920.0f, -1.0f).has_value());

    // NaN world position
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(ritmada::world_to_screen({nan, 0.0f, 10.0f}, vm, 1920.0f, 1080.0f).has_value());
}

TEST(Math_AnglesAndSmoothingWrap) {
    const auto n = ritmada::normalize_angles({95.0f, 270.0f, 45.0f});
    EXPECT_NEAR(n.pitch, 89.0f, 0.001f);
    EXPECT_NEAR(n.yaw, -90.0f, 0.001f);
    EXPECT_NEAR(n.roll, 0.0f, 0.001f);

    // calc_angle along +Y -> yaw = +90, pitch = 0
    const auto a_y = ritmada::calc_angle({0.0f, 0.0f, 0.0f}, {0.0f, 100.0f, 0.0f});
    EXPECT_NEAR(a_y.pitch, 0.0f, 0.01f);
    EXPECT_NEAR(a_y.yaw, 90.0f, 0.01f);

    // calc_angle upward (+Z) -> negative pitch in Source
    const auto a_up = ritmada::calc_angle({0.0f, 0.0f, 0.0f}, {100.0f, 0.0f, 100.0f});
    EXPECT_NEAR(a_up.pitch, -45.0f, 0.01f);
    EXPECT_NEAR(a_up.yaw, 0.0f, 0.01f);

    // Shortest-arc FOV across +-180
    const float fov = ritmada::angle_fov_degrees({0.0f, 175.0f, 0.0f}, {0.0f, -175.0f, 0.0f});
    EXPECT_NEAR(fov, 10.0f, 0.01f);

    // Smooth step across +-180: 175 -> -175 with factor 2.0 should go to 180 (or -180)
    const auto step = ritmada::smooth_angle_step({0.0f, 175.0f, 0.0f}, {0.0f, -175.0f, 0.0f}, 2.0f);
    EXPECT_NEAR(std::fabs(step.yaw), 180.0f, 0.01f);
}

TEST(Math_WorldToRadar) {
    bool clamped = false;
    // Local at origin facing +X (yaw = 0). Target straight ahead at (500, 0, 0).
    // Radar range 1000, radius 100px -> (0, -50)
    const auto p1 = ritmada::world_to_radar({0.0f, 0.0f, 0.0f}, 0.0f, {500.0f, 0.0f, 0.0f}, 1000.0f, 100.0f, clamped);
    EXPECT_FALSE(clamped);
    EXPECT_NEAR(p1.x, 0.0f, 0.01f);
    EXPECT_NEAR(p1.y, -50.0f, 0.01f);

    // Far target -> clamped to radius 100
    const auto p2 = ritmada::world_to_radar({0.0f, 0.0f, 0.0f}, 0.0f, {5000.0f, 0.0f, 0.0f}, 1000.0f, 100.0f, clamped);
    EXPECT_TRUE(clamped);
    EXPECT_NEAR(p2.x, 0.0f, 0.01f);
    EXPECT_NEAR(p2.y, -100.0f, 0.01f);
}

// ---------------- PatternScanner Tests ----------------

TEST(PatternScanner_ParseAndUniqueMatch) {
    const auto pat = ritmada::parse_ida_pattern("48 8B 05 ? ?? ? ? 41 89");
    EXPECT_TRUE(pat.has_value());
    EXPECT_TRUE(pat->bytes.size() == 9);
    EXPECT_FALSE(pat->mask[3]);
    EXPECT_FALSE(pat->mask[4]);

    EXPECT_FALSE(ritmada::parse_ida_pattern("").has_value());
    EXPECT_FALSE(ritmada::parse_ida_pattern("ZZ 11").has_value());

    // Build haystack with 1 match at offset 4:
    // 48 8B 05 10 00 00 00 41 89  (instr_len=7, disp_offset=3, disp=+0x10)
    const std::vector<std::uint8_t> buf = {
        0x90, 0x90, 0x90, 0x90,
        0x48, 0x8B, 0x05, 0x10, 0x00, 0x00, 0x00, 0x41, 0x89,
        0xC3
    };

    const auto match = ritmada::find_unique(buf, *pat);
    EXPECT_TRUE(match.has_value());
    EXPECT_TRUE(*match == 4);

    // RIP-relative RVA: section_rva=0x1000, match=4, instr_len=7, disp=0x10 => 0x101B
    const auto rva = ritmada::resolve_rip_relative(buf, 0x1000U, *match, 3, 7);
    EXPECT_TRUE(rva.has_value());
    EXPECT_TRUE(*rva == 0x101BU);

    // Duplicate match -> find_unique returns nullopt
    std::vector<std::uint8_t> dup = buf;
    dup.insert(dup.end(), buf.begin(), buf.end());
    EXPECT_TRUE(ritmada::find_all(dup, *pat).size() == 2);
    EXPECT_FALSE(ritmada::find_unique(dup, *pat).has_value());
}

// ---------------- OffsetRegistry Tests ----------------

TEST(OffsetRegistry_DefaultsAndGates) {
    const auto reg = ritmada::OffsetRegistry::make_verified_14201_defaults();
    EXPECT_TRUE(reg.entity_entry_stride == 0x70U);
    EXPECT_TRUE(reg.dwEntityList.value.has_value() && *reg.dwEntityList.value == 0x23B46C8U);
    EXPECT_FALSE(reg.dwLocalPlayerPawn.value.has_value());
    EXPECT_FALSE(reg.dwPlantedC4.value.has_value());
    EXPECT_FALSE(reg.m_aimPunchAngle.value.has_value());

    EXPECT_TRUE(reg.esp_gate().enabled);
    EXPECT_TRUE(reg.skeleton_gate().enabled);
    EXPECT_TRUE(reg.radar_gate().enabled);
    EXPECT_TRUE(reg.aim_gate().enabled);
    EXPECT_TRUE(reg.trigger_gate().enabled);
    EXPECT_TRUE(reg.rcs_gate().enabled);

    auto broken = reg;
    broken.dwEntityList.value = std::nullopt;
    EXPECT_FALSE(broken.esp_gate().enabled);
    EXPECT_FALSE(broken.skeleton_gate().enabled);
    EXPECT_FALSE(broken.aim_gate().enabled);
}

TEST(OffsetRegistry_JsonLoadAndMalformedResilience) {
    const auto tmp_dir = std::filesystem::temp_directory_path() / "ritmada_offset_tests";
    std::filesystem::create_directories(tmp_dir);

    // Valid offsets.json with explicit 0 and null
    const auto valid_path = tmp_dir / "offsets.json";
    {
        std::ofstream out(valid_path, std::ios::binary | std::ios::trunc);
        out << R"({
            "client.dll": {
                "dwEntityList": 0,
                "dwLocalPlayerPawn": null,
                "dwViewMatrix": 123456
            },
            "engine2.dll": {
                "dwBuildNumber": 14201
            }
        })";
    }

    auto reg = ritmada::OffsetRegistry::make_verified_14201_defaults();
    std::string err;
    EXPECT_TRUE(reg.load_from_offsets_json(valid_path, err));
    EXPECT_TRUE(reg.dwEntityList.value.has_value());
    EXPECT_TRUE(*reg.dwEntityList.value == 0U);
    EXPECT_FALSE(reg.dwLocalPlayerPawn.value.has_value());
    EXPECT_TRUE(reg.dwViewMatrix.value.has_value() && *reg.dwViewMatrix.value == 123456U);
    EXPECT_TRUE(reg.dwBuildNumber.value.has_value() && *reg.dwBuildNumber.value == 14201U);

    // Malformed JSON
    const auto bad_path = tmp_dir / "bad.json";
    {
        std::ofstream out(bad_path, std::ios::binary | std::ios::trunc);
        out << "{ not valid json !!!";
    }
    EXPECT_FALSE(reg.load_from_offsets_json(bad_path, err));
    EXPECT_FALSE(err.empty());

    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
}

// ---------------- V2 Tests ----------------

TEST(OffsetRegistry_V2DefaultsAndGates) {
    const auto reg = ritmada::OffsetRegistry::make_verified_14201_defaults();
    EXPECT_TRUE(reg.dwNetworkGameClient.value.has_value() && *reg.dwNetworkGameClient.value == 0x9AFB70U);
    EXPECT_TRUE(reg.m_nDeltaTick.value.has_value() && *reg.m_nDeltaTick.value == 0x24CU);
    EXPECT_TRUE(reg.m_curtime.value.has_value() && *reg.m_curtime.value == 0x30U);
    EXPECT_TRUE(reg.m_designerName.value.has_value() && *reg.m_designerName.value == 0x20U);
    EXPECT_TRUE(reg.m_Glow.value.has_value() && *reg.m_Glow.value == 0xDE8U);
    EXPECT_TRUE(reg.m_entitySpottedState.value.has_value() && *reg.m_entitySpottedState.value == 0x1EB8U);
    EXPECT_TRUE(reg.m_bSpottedByMask.value.has_value() && *reg.m_bSpottedByMask.value == 0xCU);
    EXPECT_TRUE(reg.m_nFallbackPaintKit.value.has_value() && *reg.m_nFallbackPaintKit.value == 0x18A8U);
    EXPECT_TRUE(reg.m_bBombTicking.value.has_value() && *reg.m_bBombTicking.value == 0x1288U);

    EXPECT_TRUE(reg.rage_gate().enabled);
    EXPECT_TRUE(reg.glow_gate().enabled);
    EXPECT_TRUE(reg.skin_changer_gate().enabled);
    EXPECT_TRUE(reg.world_esp_gate().enabled);
    EXPECT_TRUE(reg.spectator_gate().enabled);
    EXPECT_TRUE(reg.misc_write_gate().enabled);

    auto broken = reg;
    broken.dwNetworkGameClient.value = std::nullopt;
    EXPECT_FALSE(broken.skin_changer_gate().enabled);

    broken = reg;
    broken.m_Glow.value = std::nullopt;
    EXPECT_FALSE(broken.glow_gate().enabled);

    broken = reg;
    broken.m_bBombTicking.value = std::nullopt;
    EXPECT_FALSE(broken.world_esp_gate().enabled);

    broken = reg;
    broken.m_bSpottedByMask.value = std::nullopt;
    EXPECT_FALSE(broken.rage_gate().enabled);
}

TEST(AppConfig_V2WeaponGroupsAndRoundTrip) {
    EXPECT_TRUE(ritmada::weapon_id_to_group(7) == ritmada::WeaponGroup::Rifles);
    EXPECT_TRUE(ritmada::weapon_id_to_group(9) == ritmada::WeaponGroup::Awp);
    EXPECT_TRUE(ritmada::weapon_id_to_group(40) == ritmada::WeaponGroup::Scout);
    EXPECT_TRUE(ritmada::weapon_id_to_group(1) == ritmada::WeaponGroup::Pistols);
    EXPECT_TRUE(ritmada::weapon_id_to_group(11) == ritmada::WeaponGroup::AutoSniper);
    EXPECT_TRUE(ritmada::weapon_id_to_group(17) == ritmada::WeaponGroup::SmgHeavy);
    EXPECT_TRUE(ritmada::weapon_id_to_group(42) == ritmada::WeaponGroup::Global);

    ritmada::AppConfig cfg{};
    cfg.rage.profiles[0].fov_deg = 12.0f;
    const std::size_t awp_idx = static_cast<std::size_t>(ritmada::WeaponGroup::Awp);
    cfg.rage.profiles[awp_idx].override_global = false;
    cfg.rage.profiles[awp_idx].fov_deg = 45.0f;
    EXPECT_NEAR(cfg.rage.resolve_profile(9).fov_deg, 12.0f, 0.01f);

    cfg.rage.profiles[awp_idx].override_global = true;
    EXPECT_NEAR(cfg.rage.resolve_profile(9).fov_deg, 45.0f, 0.01f);
    EXPECT_NEAR(cfg.rage.resolve_profile(7).fov_deg, 12.0f, 0.01f);

    EXPECT_TRUE(cfg.skins.find(7) == nullptr);
    auto& ak = cfg.skins.find_or_add(7);
    ak.paint_kit = 180;
    ak.wear = 0.015f;
    ak.enabled = true;
    EXPECT_TRUE(cfg.skins.find(7) != nullptr);
    EXPECT_TRUE(cfg.skins.find(7)->paint_kit == 180);

    cfg.glow.enabled = true;
    cfg.world.bomb_timer_enabled = true;
    cfg.hud.spectator_list = true;
    cfg.misc.no_flash_enabled = true;
    cfg.misc.no_flash_max_alpha = 25.0f;
    cfg.skins.enabled = true;
    cfg.rage.enabled = true;
    cfg.rage.priority = ritmada::TargetPriority::LowestHp;

    const auto tmp_dir = std::filesystem::temp_directory_path() / "ritmada_cfg_v2_tests";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
    std::filesystem::create_directories(tmp_dir, ec);

    const auto profile_path = tmp_dir / "rage_v2.json";
    std::string err;
    EXPECT_TRUE(ritmada::save_config_atomic(profile_path, cfg, err));

    ritmada::AppConfig loaded{};
    EXPECT_TRUE(ritmada::load_config(profile_path, loaded, err));
    EXPECT_TRUE(loaded.glow.enabled);
    EXPECT_TRUE(loaded.world.bomb_timer_enabled);
    EXPECT_TRUE(loaded.hud.spectator_list);
    EXPECT_TRUE(loaded.misc.no_flash_enabled);
    EXPECT_NEAR(loaded.misc.no_flash_max_alpha, 25.0f, 0.01f);
    EXPECT_TRUE(loaded.skins.enabled);
    EXPECT_TRUE(loaded.skins.find(7) != nullptr && loaded.skins.find(7)->paint_kit == 180);
    EXPECT_TRUE(loaded.rage.enabled);
    EXPECT_TRUE(loaded.rage.priority == ritmada::TargetPriority::LowestHp);
    EXPECT_NEAR(loaded.rage.resolve_profile(9).fov_deg, 45.0f, 0.01f);

    std::filesystem::remove_all(tmp_dir, ec);
}

TEST(RageController_SelectTarget_FilteringAndPriority) {
    ritmada::FrameSnapshot snap{};
    snap.attached = true;
    snap.in_game = true;
    snap.local.valid = true;
    snap.local.alive = true;
    snap.local.team = 2;
    snap.local.origin = {0.0f, 0.0f, 0.0f};
    snap.local.eye_pos = {0.0f, 0.0f, 64.0f};
    snap.local.view_angles = {0.0f, 0.0f, 0.0f};

    ritmada::PlayerEntity e1{};
    e1.index = 1;
    e1.team = 3;
    e1.alive = true;
    e1.dormant = false;
    e1.health = 100;
    e1.is_visible = false;
    e1.origin = {300.0f, 0.0f, 0.0f};
    e1.bones_valid = true;
    e1.bones[6] = {300.0f, 0.0f, 64.0f};
    e1.bones[5] = {300.0f, 0.0f, 56.0f};
    e1.bones[4] = {300.0f, 0.0f, 40.0f};

    ritmada::PlayerEntity e2{};
    e2.index = 2;
    e2.team = 3;
    e2.alive = true;
    e2.dormant = false;
    e2.health = 25;
    e2.is_visible = true;
    e2.origin = {500.0f, 50.0f, 0.0f};
    e2.bones_valid = true;
    e2.bones[6] = {500.0f, 50.0f, 64.0f};
    e2.bones[5] = {500.0f, 50.0f, 56.0f};
    e2.bones[4] = {500.0f, 50.0f, 40.0f};

    snap.players.push_back(e1);
    snap.players.push_back(e2);

    ritmada::RageConfig cfg{};
    cfg.enabled = true;
    cfg.visible_only = true;
    cfg.priority = ritmada::TargetPriority::CrosshairFov;

    ritmada::RageWeaponProfile prof{};
    prof.primary_bone = ritmada::AimBone::Head;
    prof.allow_body_fallback = true;
    prof.baim_if_hp_below = 35;
    prof.fov_deg = 30.0f;

    // visible_only filters out e1 and picks e2; e2 has 25 HP < 35 so baim picks chest bone 4
    const auto r1 = ritmada::select_rage_target(snap, cfg, prof);
    EXPECT_TRUE(r1.found);
    EXPECT_TRUE(r1.player_index == 2);
    EXPECT_TRUE(r1.hitbox_bone == 4);

    // With visible_only = false and CrosshairFov, e1 (0 deg) wins over e2
    cfg.visible_only = false;
    cfg.priority = ritmada::TargetPriority::CrosshairFov;
    const auto r2 = ritmada::select_rage_target(snap, cfg, prof);
    EXPECT_TRUE(r2.found);
    EXPECT_TRUE(r2.player_index == 1);
    EXPECT_TRUE(r2.hitbox_bone == 6);

    // With LowestHp, e2 (25 HP) wins over e1 (100 HP)
    cfg.priority = ritmada::TargetPriority::LowestHp;
    const auto r3 = ritmada::select_rage_target(snap, cfg, prof);
    EXPECT_TRUE(r3.found);
    EXPECT_TRUE(r3.player_index == 2);
}

TEST(SkinChanger_CatalogLookup) {
    const auto& kits = ritmada::get_paint_kit_catalog();
    EXPECT_FALSE(kits.empty());
    EXPECT_TRUE(kits[0].name != nullptr && std::string_view(kits[0].name).size() > 0);

    const auto& weapons = ritmada::get_weapon_catalog();
    EXPECT_FALSE(weapons.empty());

    const char* ak_name = ritmada::weapon_name_by_id(7);
    EXPECT_TRUE(ak_name != nullptr && std::string_view(ak_name).size() > 0);
}

// ---------------- AppConfig Tests ----------------

TEST(AppConfig_ClampAndAtomicPersistence) {
    ritmada::AppConfig cfg{};
    cfg.visuals.max_distance_m = 9999.0f;
    cfg.visuals.box_thickness = -5.0f;
    cfg.visuals.enemy_color.r = std::numeric_limits<float>::quiet_NaN();
    cfg.combat.aim_fov_deg = 100.0f;
    cfg.combat.aim_smooth = 0.0f;
    cfg.radar.size_px = 10.0f;
    cfg.clamp();

    EXPECT_NEAR(cfg.visuals.max_distance_m, 500.0f, 0.01f);
    EXPECT_NEAR(cfg.visuals.box_thickness, 1.0f, 0.01f);
    EXPECT_NEAR(cfg.visuals.enemy_color.r, 1.0f, 0.01f);
    EXPECT_NEAR(cfg.combat.aim_fov_deg, 30.0f, 0.01f);
    EXPECT_NEAR(cfg.combat.aim_smooth, 1.0f, 0.01f);
    EXPECT_NEAR(cfg.radar.size_px, 80.0f, 0.01f);

    const auto tmp_dir = std::filesystem::temp_directory_path() / "ritmada_cfg_tests";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
    std::filesystem::create_directories(tmp_dir, ec);

    cfg.visuals.show_teammates = true;
    cfg.combat.aim_fov_deg = 7.5f;
    cfg.menu.active_profile = "legit";

    const auto profile_path = tmp_dir / "legit.json";
    std::string err;
    EXPECT_TRUE(ritmada::save_config_atomic(profile_path, cfg, err));
    EXPECT_TRUE(std::filesystem::exists(profile_path));
    EXPECT_FALSE(std::filesystem::exists(tmp_dir / "legit.json.tmp"));

    ritmada::AppConfig loaded{};
    EXPECT_TRUE(ritmada::load_config(profile_path, loaded, err));
    EXPECT_TRUE(loaded.visuals.show_teammates);
    EXPECT_NEAR(loaded.combat.aim_fov_deg, 7.5f, 0.01f);
    EXPECT_TRUE(loaded.menu.active_profile == "legit");

    const auto profiles = ritmada::list_profiles(tmp_dir);
    EXPECT_TRUE(profiles.size() == 1 && profiles[0] == "legit");
    EXPECT_TRUE(ritmada::delete_profile(tmp_dir, "legit"));
    EXPECT_TRUE(ritmada::list_profiles(tmp_dir).empty());

    std::filesystem::remove_all(tmp_dir, ec);
}

// ---------------- V3 Tests ----------------

TEST(Math_HumanizedAimStep_DeadzoneAndSpeedCap) {
    // Inside deadzone -> returns normalized current unchanged
    const auto dz = ritmada::humanized_aim_step(
        {1.0f, 179.9f, 0.0f},
        {1.1f, -179.9f, 0.0f},
        4.0f,
        0.5f,
        12.0f
    );
    EXPECT_NEAR(dz.pitch, 1.0f, 0.001f);
    EXPECT_NEAR(dz.yaw, 179.9f, 0.001f);

    // Outside deadzone, capped by max_step_deg across +-180 wrap
    const auto capped = ritmada::humanized_aim_step(
        {0.0f, 170.0f, 0.0f},
        {0.0f, -170.0f, 0.0f},
        1.0f,
        0.2f,
        5.0f
    );
    EXPECT_NEAR(capped.pitch, 0.0f, 0.01f);
    EXPECT_NEAR(capped.yaw, 175.0f, 0.01f);

    // Normal smooth step without hitting cap
    const auto smooth = ritmada::humanized_aim_step(
        {0.0f, 0.0f, 0.0f},
        {4.0f, 8.0f, 0.0f},
        4.0f,
        0.1f,
        10.0f
    );
    EXPECT_NEAR(smooth.pitch, 1.0f, 0.01f);
    EXPECT_NEAR(smooth.yaw, 2.0f, 0.01f);
}

TEST(OffsetRegistry_V3ReadOnlyOffsetsAndGates) {
    const auto reg = ritmada::OffsetRegistry::make_verified_14201_defaults();
    EXPECT_TRUE(reg.m_pBulletServices.value.has_value() && *reg.m_pBulletServices.value == 0x1570U);
    EXPECT_TRUE(reg.m_totalHitsOnServer.value.has_value() && *reg.m_totalHitsOnServer.value == 0x48U);
    EXPECT_TRUE(reg.m_flEmitSoundTime.value.has_value() && *reg.m_flEmitSoundTime.value == 0x1ED8U);
    EXPECT_TRUE(reg.m_nSmokeEffectTickBegin.value.has_value() && *reg.m_nSmokeEffectTickBegin.value == 0x1360U);
    EXPECT_TRUE(reg.m_bDidSmokeEffect.value.has_value() && *reg.m_bDidSmokeEffect.value == 0x1364U);
    EXPECT_TRUE(reg.m_vSmokeDetonationPos.value.has_value() && *reg.m_vSmokeDetonationPos.value == 0x1378U);
    EXPECT_TRUE(reg.m_bFireIsBurning.value.has_value() && *reg.m_bFireIsBurning.value == 0x1708U);
    EXPECT_TRUE(reg.m_nFireLifetime.value.has_value() && *reg.m_nFireLifetime.value == 0x1A50U);
    EXPECT_TRUE(reg.m_nFireEffectTickBegin.value.has_value() && *reg.m_nFireEffectTickBegin.value == 0x1A5CU);

    EXPECT_TRUE(reg.hitmarker_gate().enabled);
    EXPECT_TRUE(reg.sound_esp_gate().enabled);

    auto broken = reg;
    broken.m_totalHitsOnServer.value = std::nullopt;
    EXPECT_FALSE(broken.hitmarker_gate().enabled);

    broken = reg;
    broken.m_flEmitSoundTime.value = std::nullopt;
    EXPECT_FALSE(broken.sound_esp_gate().enabled);
}

TEST(AppConfig_V3HumanizerAndStreamproofRoundTrip) {
    ritmada::AppConfig cfg{};
    cfg.combat.aim_deadzone_deg = 99.0f;
    cfg.combat.aim_max_speed_deg = 0.01f;
    cfg.combat.aim_humanize_jitter = 5.0f;
    cfg.combat.trigger_delay_jitter_ms = 999;
    cfg.visuals.sound_ring_duration_s = 10.0f;
    cfg.clamp();

    EXPECT_NEAR(cfg.combat.aim_deadzone_deg, 5.0f, 0.01f);
    EXPECT_NEAR(cfg.combat.aim_max_speed_deg, 0.5f, 0.01f);
    EXPECT_NEAR(cfg.combat.aim_humanize_jitter, 1.0f, 0.01f);
    EXPECT_TRUE(cfg.combat.trigger_delay_jitter_ms == 150);
    EXPECT_NEAR(cfg.visuals.sound_ring_duration_s, 3.0f, 0.01f);

    cfg.combat.aim_deadzone_deg = 0.45f;
    cfg.combat.aim_max_speed_deg = 15.0f;
    cfg.combat.aim_humanize_jitter = 0.25f;
    cfg.combat.trigger_delay_jitter_ms = 40;
    cfg.visuals.sound_esp = false;
    cfg.visuals.sound_ring_duration_s = 1.8f;
    cfg.visuals.sound_ring_color = {0.1f, 0.2f, 0.3f, 0.9f};
    cfg.world.smoke_timers = false;
    cfg.world.molotov_timers = false;
    cfg.hud.hitmarker = false;
    cfg.hud.hitsound = true;
    cfg.hud.sniper_crosshair = false;
    cfg.hud.recoil_crosshair = false;
    cfg.menu.stream_proof = true;

    const auto tmp_dir = std::filesystem::temp_directory_path() / "ritmada_cfg_v3_tests";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
    std::filesystem::create_directories(tmp_dir, ec);

    const auto profile_path = tmp_dir / "v3_roundtrip.json";
    std::string err;
    EXPECT_TRUE(ritmada::save_config_atomic(profile_path, cfg, err));

    ritmada::AppConfig loaded{};
    EXPECT_TRUE(ritmada::load_config(profile_path, loaded, err));
    EXPECT_NEAR(loaded.combat.aim_deadzone_deg, 0.45f, 0.01f);
    EXPECT_NEAR(loaded.combat.aim_max_speed_deg, 15.0f, 0.01f);
    EXPECT_NEAR(loaded.combat.aim_humanize_jitter, 0.25f, 0.01f);
    EXPECT_TRUE(loaded.combat.trigger_delay_jitter_ms == 40);
    EXPECT_FALSE(loaded.visuals.sound_esp);
    EXPECT_NEAR(loaded.visuals.sound_ring_duration_s, 1.8f, 0.01f);
    EXPECT_NEAR(loaded.visuals.sound_ring_color.r, 0.1f, 0.01f);
    EXPECT_FALSE(loaded.world.smoke_timers);
    EXPECT_FALSE(loaded.world.molotov_timers);
    EXPECT_FALSE(loaded.hud.hitmarker);
    EXPECT_TRUE(loaded.hud.hitsound);
    EXPECT_FALSE(loaded.hud.sniper_crosshair);
    EXPECT_FALSE(loaded.hud.recoil_crosshair);
    EXPECT_TRUE(loaded.menu.stream_proof);

    std::filesystem::remove_all(tmp_dir, ec);
}

// ---------------- V4 Stealth Tests ----------------

TEST(Stealth_ObfString_DecryptAndZero) {
    auto s = OBF_S("client.dll");
    EXPECT_TRUE(s.view() == "client.dll");
    EXPECT_TRUE(s.str() == "client.dll");

    const char* raw_ptr = s.c_str();
    auto moved = std::move(s);
    EXPECT_TRUE(moved.view() == "client.dll");
    EXPECT_TRUE(raw_ptr[0] == '\0');

    auto ws = OBF_WS(L"engine2.dll");
    EXPECT_TRUE(ws.view() == L"engine2.dll");
    EXPECT_TRUE(ws.str() == L"engine2.dll");

    const wchar_t* wraw_ptr = ws.c_str();
    auto wmoved = std::move(ws);
    EXPECT_TRUE(wmoved.view() == L"engine2.dll");
    EXPECT_TRUE(wraw_ptr[0] == L'\0');
}

TEST(Stealth_NativeApi_InitAndSelfRead) {
    EXPECT_TRUE(ritmada::stealth::NativeApi::init());
    EXPECT_TRUE(ritmada::stealth::NativeApi::is_ready());

    const std::uint64_t sentinel = 0xCAFEBABE12345678ULL;
    std::uint64_t read_back = 0;
    std::size_t bytes_read = 0;

    EXPECT_TRUE(ritmada::stealth::NativeApi::read_virtual_memory(
        GetCurrentProcess(),
        reinterpret_cast<std::uintptr_t>(&sentinel),
        &read_back,
        sizeof(read_back),
        &bytes_read
    ));
    EXPECT_TRUE(bytes_read == sizeof(read_back));
    EXPECT_TRUE(read_back == sentinel);
}

TEST(AppConfig_V4StealthDefaultsAndRoundTrip) {
    ritmada::AppConfig defaults{};
    EXPECT_TRUE(defaults.menu.stream_proof);
    EXPECT_TRUE(defaults.menu.relative_z_order);
    EXPECT_TRUE(defaults.menu.hide_console);

    ritmada::AppConfig cfg{};
    cfg.menu.stream_proof = false;
    cfg.menu.relative_z_order = false;
    cfg.menu.hide_console = false;

    const auto tmp_dir = std::filesystem::temp_directory_path() / "ritmada_cfg_v4_tests";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
    std::filesystem::create_directories(tmp_dir, ec);

    const auto profile_path = tmp_dir / "v4_roundtrip.json";
    std::string err;
    EXPECT_TRUE(ritmada::save_config_atomic(profile_path, cfg, err));

    ritmada::AppConfig loaded{};
    EXPECT_TRUE(ritmada::load_config(profile_path, loaded, err));
    EXPECT_FALSE(loaded.menu.stream_proof);
    EXPECT_FALSE(loaded.menu.relative_z_order);
    EXPECT_FALSE(loaded.menu.hide_console);

    std::filesystem::remove_all(tmp_dir, ec);
}

// ---------------- V5 Tests ----------------

TEST(Math_RayIntersectsSphere_SmokeCheck) {
    // Ray along +X passing through sphere at (200, 0, 0) with radius 144
    EXPECT_TRUE(ritmada::ray_intersects_sphere({0.0f, 0.0f, 0.0f}, {500.0f, 0.0f, 0.0f}, {200.0f, 0.0f, 0.0f}, 144.0f));
    // Ray along +X missing sphere offset by 200 in Y
    EXPECT_FALSE(ritmada::ray_intersects_sphere({0.0f, 0.0f, 0.0f}, {500.0f, 0.0f, 0.0f}, {200.0f, 200.0f, 0.0f}, 144.0f));
    // Segment ends before sphere
    EXPECT_FALSE(ritmada::ray_intersects_sphere({0.0f, 0.0f, 0.0f}, {40.0f, 0.0f, 0.0f}, {200.0f, 0.0f, 0.0f}, 144.0f));

    // angle_to_forward: yaw=0, pitch=0 -> +X
    const auto fwd_x = ritmada::angle_to_forward({0.0f, 0.0f, 0.0f});
    EXPECT_NEAR(fwd_x.x, 1.0f, 0.001f);
    EXPECT_NEAR(fwd_x.y, 0.0f, 0.001f);
    EXPECT_NEAR(fwd_x.z, 0.0f, 0.001f);

    // yaw=90, pitch=0 -> +Y
    const auto fwd_y = ritmada::angle_to_forward({0.0f, 90.0f, 0.0f});
    EXPECT_NEAR(fwd_y.x, 0.0f, 0.001f);
    EXPECT_NEAR(fwd_y.y, 1.0f, 0.001f);
    EXPECT_NEAR(fwd_y.z, 0.0f, 0.001f);
}

TEST(OffsetRegistry_V5MapAndSkinOffsets) {
    const auto reg = ritmada::OffsetRegistry::make_verified_14201_defaults();
    EXPECT_TRUE(reg.m_szMapPath.value.has_value() && *reg.m_szMapPath.value == 0x210U);
    EXPECT_TRUE(reg.m_hHudModelArms.value.has_value() && *reg.m_hHudModelArms.value == 0x1DD8U);
    EXPECT_TRUE(reg.m_pOwner.value.has_value() && *reg.m_pOwner.value == 0x30U);
    EXPECT_TRUE(reg.m_pParent.value.has_value() && *reg.m_pParent.value == 0x38U);
    EXPECT_TRUE(reg.m_pChild.value.has_value() && *reg.m_pChild.value == 0x40U);
    EXPECT_TRUE(reg.m_pNextSibling.value.has_value() && *reg.m_pNextSibling.value == 0x48U);
    EXPECT_TRUE(reg.m_bRestoreCustomMaterialAfterPrecache.value.has_value() && *reg.m_bRestoreCustomMaterialAfterPrecache.value == 0x1B8U);
    EXPECT_TRUE(reg.m_iEntityQuality.value.has_value() && *reg.m_iEntityQuality.value == 0x1BCU);
    EXPECT_TRUE(reg.m_iItemIDLow.value.has_value() && *reg.m_iItemIDLow.value == 0x1D4U);
    EXPECT_TRUE(reg.m_bInitialized.value.has_value() && *reg.m_bInitialized.value == 0x1E8U);
    EXPECT_TRUE(reg.m_bDisallowSOC.value.has_value() && *reg.m_bDisallowSOC.value == 0x1E9U);
    EXPECT_TRUE(reg.m_OriginalOwnerXuidLow.value.has_value() && *reg.m_OriginalOwnerXuidLow.value == 0x18A0U);
    EXPECT_TRUE(reg.m_OriginalOwnerXuidHigh.value.has_value() && *reg.m_OriginalOwnerXuidHigh.value == 0x18A4U);
}

TEST(AppConfig_V5LegitProfilesSmokeFlashAndBhopHitchance) {
    ritmada::AppConfig cfg{};
    cfg.combat.smoke_check = true;
    cfg.combat.flash_check = true;
    cfg.combat.kill_delay_ms = 320;
    cfg.combat.aim_mode = ritmada::KeybindMode::Toggle;
    cfg.misc.bhop_hitchance_pct = 150; // clamped to 100
    cfg.misc.edge_jump_enabled = true;
    cfg.misc.edge_jump_key = 0x56;
    cfg.radar.circular = true;
    cfg.menu.panic_key = 0x2E;

    const std::size_t rifle_idx = static_cast<std::size_t>(ritmada::WeaponGroup::Rifles);
    cfg.combat.legit_profiles[0].fov_deg = 4.0f;
    cfg.combat.legit_profiles[rifle_idx].override_global = true;
    cfg.combat.legit_profiles[rifle_idx].fov_deg = 2.5f;
    cfg.combat.legit_profiles[rifle_idx].smooth = 8.0f;

    auto& ak_skin = cfg.skins.find_or_add(7);
    ak_skin.paint_kit = 180;
    ak_skin.legacy_model = false;

    cfg.clamp();
    EXPECT_TRUE(cfg.misc.bhop_hitchance_pct == 100);
    EXPECT_NEAR(cfg.combat.resolve_legit_profile(7).fov_deg, 2.5f, 0.01f);
    EXPECT_NEAR(cfg.combat.resolve_legit_profile(9).fov_deg, 4.0f, 0.01f);

    const auto tmp_dir = std::filesystem::temp_directory_path() / "ritmada_cfg_v5_tests";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
    std::filesystem::create_directories(tmp_dir, ec);

    const auto profile_path = tmp_dir / "v5_roundtrip.json";
    std::string err;
    EXPECT_TRUE(ritmada::save_config_atomic(profile_path, cfg, err));

    ritmada::AppConfig loaded{};
    EXPECT_TRUE(ritmada::load_config(profile_path, loaded, err));
    EXPECT_TRUE(loaded.combat.smoke_check);
    EXPECT_TRUE(loaded.combat.flash_check);
    EXPECT_TRUE(loaded.combat.kill_delay_ms == 320);
    EXPECT_TRUE(loaded.combat.aim_mode == ritmada::KeybindMode::Toggle);
    EXPECT_TRUE(loaded.misc.bhop_hitchance_pct == 100);
    EXPECT_TRUE(loaded.misc.edge_jump_enabled);
    EXPECT_TRUE(loaded.misc.edge_jump_key == 0x56);
    EXPECT_TRUE(loaded.radar.circular);
    EXPECT_TRUE(loaded.menu.panic_key == 0x2E);
    EXPECT_NEAR(loaded.combat.resolve_legit_profile(7).fov_deg, 2.5f, 0.01f);
    EXPECT_TRUE(loaded.skins.find(7) != nullptr && !loaded.skins.find(7)->legacy_model);

    std::filesystem::remove_all(tmp_dir, ec);
}

} // namespace

int main() {
    std::cout << "\nSummary: " << g_passed << "/" << g_total << " tests passed";
    if (g_failed > 0) {
        std::cout << " (" << g_failed << " failed)";
    }
    std::cout << "\n";
    return g_failed == 0 ? 0 : 1;
}
