#pragma once

#include "config/offsets.hpp"
#include "game/math.hpp"
#include "memory/process_memory.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ritmada {

inline constexpr std::size_t kBoneCount = 28;

struct PlayerEntity {
    std::uint32_t index = 0;
    std::uint64_t controller_addr = 0;
    std::uint64_t pawn_addr = 0;
    std::uint64_t glow_addr = 0;
    std::string name;
    int health = 0;
    int max_health = 100;
    int armor = 0;
    int team = 0;
    bool alive = false;
    bool dormant = false;
    bool is_scoped = false;
    bool is_defusing = false;
    bool is_flashed = false;
    bool is_visible = false;
    bool has_defuser = false;
    bool has_helmet = false;
    int money = 0;
    std::uint16_t weapon_id = 0;
    int weapon_clip1 = -1;
    std::uint32_t spotted_by_mask = 0;
    std::uint32_t flags = 0;
    Vec3 origin{};
    Vec3 velocity{};
    float speed_2d = 0.0f;
    Vec3 eye_pos{};
    QAngle eye_angles{};
    float emit_sound_time = 0.0f;
    std::array<Vec3, kBoneCount> bones{};
    bool bones_valid = false;
};

struct LocalPlayerState {
    bool valid = false;
    std::uint32_t controller_index = 0;
    std::uint64_t controller_addr = 0;
    std::uint64_t pawn_addr = 0;
    int team = 0;
    int health = 0;
    bool alive = false;
    bool is_scoped = false;
    int shots_fired = 0;
    int total_hits_on_server = 0;
    int crosshair_entity_index = -1;
    std::uint16_t active_weapon_id = 0;
    int active_weapon_clip = -1;
    std::uint32_t flags = 0;
    float flash_duration = 0.0f;
    Vec3 origin{};
    Vec3 velocity{};
    float speed_2d = 0.0f;
    Vec3 eye_pos{};
    QAngle view_angles{};
    QAngle aim_punch{};
};

struct SpectatorEntry {
    std::string name;
    int observer_mode = 0;
};

enum class WorldEntityKind {
    Unknown = 0,
    PlantedC4 = 1,
    DroppedWeapon = 2,
    GrenadeProjectile = 3,
    SmokeCloud = 4,
    InfernoFire = 5
};

struct WorldEntity {
    std::uint32_t index = 0;
    std::uint64_t entity_addr = 0;
    WorldEntityKind kind = WorldEntityKind::Unknown;
    std::string designer_name;
    Vec3 origin{};
    std::uint16_t weapon_id = 0;
    bool bomb_ticking = false;
    int bomb_site = 0;
    float bomb_blow_time = 0.0f;
    float bomb_defuse_countdown = 0.0f;
    bool bomb_being_defused = false;
    bool bomb_defused = false;
    float effect_time_left = 0.0f;
    float effect_duration = 0.0f;
};

struct FrameSnapshot {
    bool attached = false;
    bool in_game = false;
    float curtime = 0.0f;
    std::uint32_t window_width = 0;
    std::uint32_t window_height = 0;
    std::string map_name;
    Mat4x4 view_matrix{};
    bool view_matrix_valid = false;
    LocalPlayerState local;
    std::vector<PlayerEntity> players;
    std::vector<SpectatorEntry> spectators;
    std::vector<WorldEntity> world_entities;
    std::uint64_t timestamp_ms = 0;
};

FrameSnapshot capture_frame_snapshot(
    const ProcessMemory& mem,
    const OffsetRegistry& offsets,
    bool include_world = true
);

} // namespace ritmada
