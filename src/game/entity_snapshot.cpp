#include "game/entity_snapshot.hpp"
#include "stealth/obf_string.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string_view>

namespace ritmada {

namespace {

constexpr std::uint32_t kEntityHandleMask = 0x7FFFU;
constexpr std::size_t kBoneStrideBytes = 0x20U;
constexpr float kMaxBoneDistanceFromOrigin = 120.0f;

std::uintptr_t resolve_entity_handle(
    const ProcessMemory& mem,
    std::uintptr_t entity_list,
    std::uint32_t handle,
    std::uint32_t entry_stride
) {
    if (entity_list == 0 || handle == 0 || handle == 0xFFFFFFFFU) {
        return 0;
    }

    const std::uint32_t index = handle & kEntityHandleMask;
    const std::uintptr_t list_entry_ptr = entity_list + 8ULL * (index >> 9U) + 16ULL;
    const auto list_entry = mem.read<std::uintptr_t>(list_entry_ptr);
    if (!list_entry || *list_entry < 0x10000ULL) {
        return 0;
    }

    const std::uintptr_t entity_slot =
        *list_entry + static_cast<std::uintptr_t>(entry_stride) * (index & 0x1FFU);
    const auto entity = mem.read<std::uintptr_t>(entity_slot);
    if (!entity || *entity < 0x10000ULL) {
        return 0;
    }
    return *entity;
}

bool read_pawn_bones(
    const ProcessMemory& mem,
    std::uintptr_t scene_node,
    const OffsetRegistry& offsets,
    const Vec3& origin,
    std::array<Vec3, kBoneCount>& out_bones
) {
    if (scene_node == 0 || !offsets.m_modelState.value.has_value() || !offsets.m_boneArrayOffset.value.has_value()) {
        return false;
    }

    const std::uintptr_t bone_ptr_addr =
        scene_node + *offsets.m_modelState.value + *offsets.m_boneArrayOffset.value;
    const auto bone_array = mem.read<std::uintptr_t>(bone_ptr_addr);
    if (!bone_array || *bone_array < 0x10000ULL) {
        return false;
    }

    std::array<std::uint8_t, kBoneCount * kBoneStrideBytes> raw{};
    if (!mem.read_bytes(*bone_array, raw.data(), raw.size())) {
        return false;
    }

    for (std::size_t i = 0; i < kBoneCount; ++i) {
        Vec3 pos{};
        std::memcpy(&pos, raw.data() + i * kBoneStrideBytes, sizeof(Vec3));
        if (!pos.is_finite() || pos.distance_to(origin) > kMaxBoneDistanceFromOrigin) {
            return false;
        }
        out_bones[i] = pos;
    }
    return true;
}

void read_active_weapon_info(
    const ProcessMemory& mem,
    std::uintptr_t pawn_addr,
    std::uintptr_t entity_list,
    const OffsetRegistry& offsets,
    std::uint16_t& out_weapon_id,
    int& out_clip1
) {
    out_weapon_id = 0;
    out_clip1 = -1;

    if (!offsets.m_pWeaponServices.value.has_value() ||
        !offsets.m_hActiveWeapon.value.has_value()) {
        return;
    }

    const auto weapon_services = mem.read<std::uintptr_t>(pawn_addr + *offsets.m_pWeaponServices.value);
    if (!weapon_services || *weapon_services < 0x10000ULL) {
        return;
    }

    const auto active_handle = mem.read<std::uint32_t>(*weapon_services + *offsets.m_hActiveWeapon.value);
    if (!active_handle) {
        return;
    }

    const std::uintptr_t weapon_ent = resolve_entity_handle(
        mem, entity_list, *active_handle, offsets.entity_entry_stride
    );
    if (weapon_ent == 0) {
        return;
    }

    if (offsets.m_AttributeManager.value.has_value() &&
        offsets.m_Item.value.has_value() &&
        offsets.m_iItemDefinitionIndex.value.has_value()) {
        const std::uintptr_t item_def_addr =
            weapon_ent + *offsets.m_AttributeManager.value + *offsets.m_Item.value + *offsets.m_iItemDefinitionIndex.value;
        out_weapon_id = mem.read<std::uint16_t>(item_def_addr).value_or(0);
    }

    if (offsets.m_iClip1.value.has_value()) {
        out_clip1 = mem.read<std::int32_t>(weapon_ent + *offsets.m_iClip1.value).value_or(-1);
    }
}

bool starts_with(std::string_view s, std::string_view prefix) {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}

bool ends_with(std::string_view s, std::string_view suffix) {
    return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}

} // namespace

FrameSnapshot capture_frame_snapshot(
    const ProcessMemory& mem,
    const OffsetRegistry& offsets,
    bool include_world
) {
    FrameSnapshot snap{};
    snap.timestamp_ms = static_cast<std::uint64_t>(GetTickCount64());
    snap.attached = mem.is_attached();
    if (!snap.attached) {
        return snap;
    }

    const auto client_mod = mem.get_module(OBF_WS(L"client.dll"));
    if (!client_mod) {
        return snap;
    }

    if (const auto engine_mod = mem.get_module(OBF_WS(L"engine2.dll"))) {
        if (offsets.dwWindowWidth.value.has_value()) {
            if (const auto w = mem.read<std::uint32_t>(engine_mod->base + *offsets.dwWindowWidth.value)) {
                snap.window_width = *w;
            }
        }
        if (offsets.dwWindowHeight.value.has_value()) {
            if (const auto h = mem.read<std::uint32_t>(engine_mod->base + *offsets.dwWindowHeight.value)) {
                snap.window_height = *h;
            }
        }
        if (offsets.dwNetworkGameClient.value.has_value() && offsets.m_szMapPath.value.has_value()) {
            if (const auto ngc = mem.read<std::uintptr_t>(engine_mod->base + *offsets.dwNetworkGameClient.value);
                ngc && *ngc >= 0x10000ULL) {
                if (const auto map_path_ptr = mem.read<std::uintptr_t>(*ngc + *offsets.m_szMapPath.value);
                    map_path_ptr && *map_path_ptr >= 0x10000ULL) {
                    std::string raw_map = mem.read_c_string(*map_path_ptr, 96);
                    if (starts_with(raw_map, "maps/")) {
                        raw_map.erase(0, 5);
                    }
                    if (ends_with(raw_map, ".vpk")) {
                        raw_map.erase(raw_map.size() - 4);
                    }
                    snap.map_name = std::move(raw_map);
                }
            }
        }
    }

    if (offsets.dwViewMatrix.value.has_value()) {
        if (const auto vm = mem.read<Mat4x4>(client_mod->base + *offsets.dwViewMatrix.value)) {
            if (vm->is_finite()) {
                snap.view_matrix = *vm;
                snap.view_matrix_valid = true;
            }
        }
    }

    if (offsets.dwGlobalVars.value.has_value() && offsets.m_curtime.value.has_value()) {
        if (const auto gv = mem.read<std::uintptr_t>(client_mod->base + *offsets.dwGlobalVars.value)) {
            if (*gv >= 0x10000ULL) {
                const float ct = mem.read<float>(*gv + *offsets.m_curtime.value).value_or(0.0f);
                if (std::isfinite(ct)) {
                    snap.curtime = ct;
                }
            }
        }
    }

    if (!offsets.dwEntityList.value.has_value()) {
        return snap;
    }

    const auto entity_list_opt = mem.read<std::uintptr_t>(client_mod->base + *offsets.dwEntityList.value);
    if (!entity_list_opt || *entity_list_opt < 0x10000ULL) {
        return snap;
    }
    const std::uintptr_t entity_list = *entity_list_opt;

    // Local player
    std::uintptr_t local_controller = 0;
    if (offsets.dwLocalPlayerController.value.has_value()) {
        if (const auto lc = mem.read<std::uintptr_t>(client_mod->base + *offsets.dwLocalPlayerController.value)) {
            if (*lc >= 0x10000ULL) {
                local_controller = *lc;
            }
        }
    }

    std::uintptr_t local_pawn = 0;
    if (local_controller != 0 && offsets.m_hPlayerPawn.value.has_value()) {
        if (const auto pawn_handle = mem.read<std::uint32_t>(local_controller + *offsets.m_hPlayerPawn.value)) {
            local_pawn = resolve_entity_handle(
                mem, entity_list, *pawn_handle, offsets.entity_entry_stride
            );
        }
    }
    if (local_pawn == 0 && offsets.dwLocalPlayerPawn.value.has_value()) {
        if (const auto lp = mem.read<std::uintptr_t>(client_mod->base + *offsets.dwLocalPlayerPawn.value)) {
            if (*lp >= 0x10000ULL) {
                local_pawn = *lp;
            }
        }
    }

    if (local_pawn != 0) {
        snap.in_game = true;
        snap.local.valid = true;
        snap.local.controller_addr = local_controller;
        snap.local.pawn_addr = local_pawn;

        if (offsets.m_iTeamNum.value.has_value()) {
            snap.local.team = mem.read<std::uint8_t>(local_pawn + *offsets.m_iTeamNum.value).value_or(0);
        }
        if (offsets.m_iHealth.value.has_value()) {
            snap.local.health = mem.read<std::int32_t>(local_pawn + *offsets.m_iHealth.value).value_or(0);
        }
        if (offsets.m_lifeState.value.has_value()) {
            const auto ls = mem.read<std::uint8_t>(local_pawn + *offsets.m_lifeState.value).value_or(1);
            snap.local.alive = (ls == 0 && snap.local.health > 0);
        }
        if (offsets.m_iShotsFired.value.has_value()) {
            snap.local.shots_fired = mem.read<std::int32_t>(local_pawn + *offsets.m_iShotsFired.value).value_or(0);
        }
        if (offsets.m_pBulletServices.value.has_value() && offsets.m_totalHitsOnServer.value.has_value()) {
            const auto bullet_svc = mem.read<std::uintptr_t>(local_pawn + *offsets.m_pBulletServices.value);
            if (bullet_svc && *bullet_svc >= 0x10000ULL) {
                snap.local.total_hits_on_server =
                    mem.read<std::int32_t>(*bullet_svc + *offsets.m_totalHitsOnServer.value).value_or(0);
            }
        }
        if (offsets.m_iIDEntIndex.value.has_value()) {
            snap.local.crosshair_entity_index = mem.read<std::int32_t>(local_pawn + *offsets.m_iIDEntIndex.value).value_or(-1);
        }
        if (offsets.m_bIsScoped.value.has_value()) {
            snap.local.is_scoped = mem.read<std::uint8_t>(local_pawn + *offsets.m_bIsScoped.value).value_or(0) != 0;
        }
        if (offsets.m_fFlags.value.has_value()) {
            snap.local.flags = mem.read<std::uint32_t>(local_pawn + *offsets.m_fFlags.value).value_or(0);
        }
        if (offsets.m_vecAbsVelocity.value.has_value()) {
            const auto vel = mem.read<Vec3>(local_pawn + *offsets.m_vecAbsVelocity.value).value_or(Vec3{});
            if (vel.is_finite()) {
                snap.local.velocity = vel;
                snap.local.speed_2d = std::sqrt(vel.x * vel.x + vel.y * vel.y);
            }
        }
        if (offsets.m_flFlashDuration.value.has_value()) {
            const float fd = mem.read<float>(local_pawn + *offsets.m_flFlashDuration.value).value_or(0.0f);
            if (std::isfinite(fd)) {
                snap.local.flash_duration = fd;
            }
        }
        read_active_weapon_info(
            mem, local_pawn, entity_list, offsets,
            snap.local.active_weapon_id, snap.local.active_weapon_clip
        );

        std::uintptr_t local_scene = 0;
        if (offsets.m_pGameSceneNode.value.has_value()) {
            local_scene = mem.read<std::uintptr_t>(local_pawn + *offsets.m_pGameSceneNode.value).value_or(0);
        }
        if (local_scene >= 0x10000ULL && offsets.m_vecAbsOrigin.value.has_value()) {
            snap.local.origin = mem.read<Vec3>(local_scene + *offsets.m_vecAbsOrigin.value).value_or(Vec3{});
        } else if (offsets.m_vOldOrigin.value.has_value()) {
            snap.local.origin = mem.read<Vec3>(local_pawn + *offsets.m_vOldOrigin.value).value_or(Vec3{});
        }

        Vec3 view_offset{};
        if (offsets.m_vecViewOffset.value.has_value()) {
            view_offset = mem.read<Vec3>(local_pawn + *offsets.m_vecViewOffset.value).value_or(Vec3{});
        }
        snap.local.eye_pos = snap.local.origin + view_offset;

        if (offsets.dwViewAngles.value.has_value()) {
            if (const auto va = mem.read<QAngle>(client_mod->base + *offsets.dwViewAngles.value)) {
                if (va->is_finite()) {
                    snap.local.view_angles = normalize_angles(*va);
                }
            }
        }

        if (offsets.m_aimPunchAngle.value.has_value()) {
            if (const auto punch = mem.read<QAngle>(local_pawn + *offsets.m_aimPunchAngle.value)) {
                if (punch->is_finite()) {
                    snap.local.aim_punch = *punch;
                }
            }
        } else if (offsets.m_pAimPunchServices.value.has_value() && offsets.m_predictableBaseAngle.value.has_value()) {
            const auto services = mem.read<std::uintptr_t>(local_pawn + *offsets.m_pAimPunchServices.value);
            if (services && *services >= 0x10000ULL) {
                if (const auto punch = mem.read<QAngle>(*services + *offsets.m_predictableBaseAngle.value)) {
                    if (punch->is_finite()) {
                        snap.local.aim_punch = *punch;
                    }
                }
            }
        }
    }

    // Iterate player controllers (indices 1..64)
    snap.players.reserve(32);
    for (std::uint32_t i = 1; i <= 64; ++i) {
        const auto list_entry = mem.read<std::uintptr_t>(entity_list + 8ULL * (i >> 9U) + 16ULL);
        if (!list_entry || *list_entry < 0x10000ULL) {
            continue;
        }

        const auto controller_addr = mem.read<std::uintptr_t>(
            *list_entry + static_cast<std::uintptr_t>(offsets.entity_entry_stride) * (i & 0x1FFU)
        );
        if (!controller_addr || *controller_addr < 0x10000ULL) {
            continue;
        }
        if (*controller_addr == local_controller) {
            snap.local.controller_index = i;
            continue;
        }

        // Check spectator state for dead/observing controllers
        if (local_pawn != 0 &&
            offsets.m_hObserverPawn.value.has_value() &&
            offsets.m_pObserverServices.value.has_value() &&
            offsets.m_hObserverTarget.value.has_value()) {
            const auto obs_pawn_handle = mem.read<std::uint32_t>(*controller_addr + *offsets.m_hObserverPawn.value);
            if (obs_pawn_handle) {
                const std::uintptr_t obs_pawn = resolve_entity_handle(
                    mem, entity_list, *obs_pawn_handle, offsets.entity_entry_stride
                );
                if (obs_pawn != 0) {
                    const auto obs_services = mem.read<std::uintptr_t>(obs_pawn + *offsets.m_pObserverServices.value);
                    if (obs_services && *obs_services >= 0x10000ULL) {
                        const auto obs_target = mem.read<std::uint32_t>(*obs_services + *offsets.m_hObserverTarget.value);
                        if (obs_target && resolve_entity_handle(mem, entity_list, *obs_target, offsets.entity_entry_stride) == local_pawn) {
                            SpectatorEntry spec{};
                            if (offsets.m_iszPlayerName.value.has_value()) {
                                spec.name = mem.read_c_string(*controller_addr + *offsets.m_iszPlayerName.value, 64);
                            }
                            if (offsets.m_iObserverMode.value.has_value()) {
                                spec.observer_mode = mem.read<std::int32_t>(*obs_services + *offsets.m_iObserverMode.value).value_or(0);
                            }
                            snap.spectators.push_back(std::move(spec));
                        }
                    }
                }
            }
        }

        if (!offsets.m_hPlayerPawn.value.has_value()) {
            continue;
        }
        const auto pawn_handle = mem.read<std::uint32_t>(*controller_addr + *offsets.m_hPlayerPawn.value);
        if (!pawn_handle) {
            continue;
        }

        const std::uintptr_t pawn_addr = resolve_entity_handle(
            mem, entity_list, *pawn_handle, offsets.entity_entry_stride
        );
        if (pawn_addr == 0 || pawn_addr == local_pawn) {
            continue;
        }

        PlayerEntity player{};
        player.index = i;
        player.controller_addr = *controller_addr;
        player.pawn_addr = pawn_addr;
        if (offsets.m_Glow.value.has_value()) {
            player.glow_addr = pawn_addr + *offsets.m_Glow.value;
        }

        if (offsets.m_iszPlayerName.value.has_value()) {
            player.name = mem.read_c_string(*controller_addr + *offsets.m_iszPlayerName.value, 64);
        }

        if (offsets.m_iHealth.value.has_value()) {
            player.health = mem.read<std::int32_t>(pawn_addr + *offsets.m_iHealth.value).value_or(0);
        } else if (offsets.m_iPawnHealth.value.has_value()) {
            player.health = mem.read<std::int32_t>(*controller_addr + *offsets.m_iPawnHealth.value).value_or(0);
        }

        if (offsets.m_iMaxHealth.value.has_value()) {
            player.max_health = mem.read<std::int32_t>(pawn_addr + *offsets.m_iMaxHealth.value).value_or(100);
        }
        if (player.max_health <= 0) {
            player.max_health = 100;
        }

        if (offsets.m_ArmorValue.value.has_value()) {
            player.armor = mem.read<std::int32_t>(pawn_addr + *offsets.m_ArmorValue.value).value_or(0);
        } else if (offsets.m_iPawnArmor.value.has_value()) {
            player.armor = mem.read<std::int32_t>(*controller_addr + *offsets.m_iPawnArmor.value).value_or(0);
        }

        if (offsets.m_iTeamNum.value.has_value()) {
            player.team = mem.read<std::uint8_t>(pawn_addr + *offsets.m_iTeamNum.value).value_or(0);
        }

        if (offsets.m_lifeState.value.has_value()) {
            const auto ls = mem.read<std::uint8_t>(pawn_addr + *offsets.m_lifeState.value).value_or(1);
            player.alive = (ls == 0 && player.health > 0);
        } else if (offsets.m_bPawnIsAlive.value.has_value()) {
            const auto alive_flag = mem.read<std::uint8_t>(*controller_addr + *offsets.m_bPawnIsAlive.value).value_or(0);
            player.alive = (alive_flag != 0 && player.health > 0);
        }

        if (offsets.m_bIsScoped.value.has_value()) {
            player.is_scoped = mem.read<std::uint8_t>(pawn_addr + *offsets.m_bIsScoped.value).value_or(0) != 0;
        }
        if (offsets.m_bIsDefusing.value.has_value()) {
            player.is_defusing = mem.read<std::uint8_t>(pawn_addr + *offsets.m_bIsDefusing.value).value_or(0) != 0;
        }
        if (offsets.m_flFlashDuration.value.has_value()) {
            const float fd = mem.read<float>(pawn_addr + *offsets.m_flFlashDuration.value).value_or(0.0f);
            player.is_flashed = (std::isfinite(fd) && fd > 0.1f);
        }
        if (offsets.m_bPawnHasDefuser.value.has_value()) {
            player.has_defuser = mem.read<std::uint8_t>(*controller_addr + *offsets.m_bPawnHasDefuser.value).value_or(0) != 0;
        }
        if (offsets.m_bPawnHasHelmet.value.has_value()) {
            player.has_helmet = mem.read<std::uint8_t>(*controller_addr + *offsets.m_bPawnHasHelmet.value).value_or(0) != 0;
        }
        if (offsets.m_pInGameMoneyServices.value.has_value() && offsets.m_iAccount.value.has_value()) {
            const auto money_svc = mem.read<std::uintptr_t>(*controller_addr + *offsets.m_pInGameMoneyServices.value);
            if (money_svc && *money_svc >= 0x10000ULL) {
                player.money = mem.read<std::int32_t>(*money_svc + *offsets.m_iAccount.value).value_or(0);
            }
        }
        if (offsets.m_entitySpottedState.value.has_value() && offsets.m_bSpottedByMask.value.has_value()) {
            player.spotted_by_mask = mem.read<std::uint32_t>(
                pawn_addr + *offsets.m_entitySpottedState.value + *offsets.m_bSpottedByMask.value
            ).value_or(0);
        }
        if (offsets.m_fFlags.value.has_value()) {
            player.flags = mem.read<std::uint32_t>(pawn_addr + *offsets.m_fFlags.value).value_or(0);
        }
        if (offsets.m_vecAbsVelocity.value.has_value()) {
            const auto vel = mem.read<Vec3>(pawn_addr + *offsets.m_vecAbsVelocity.value).value_or(Vec3{});
            if (vel.is_finite()) {
                player.velocity = vel;
                player.speed_2d = std::sqrt(vel.x * vel.x + vel.y * vel.y);
            }
        }

        std::uintptr_t scene_node = 0;
        if (offsets.m_pGameSceneNode.value.has_value()) {
            scene_node = mem.read<std::uintptr_t>(pawn_addr + *offsets.m_pGameSceneNode.value).value_or(0);
        }

        if (scene_node >= 0x10000ULL) {
            if (offsets.m_bDormant.value.has_value()) {
                player.dormant = mem.read<std::uint8_t>(scene_node + *offsets.m_bDormant.value).value_or(0) != 0;
            }
            if (offsets.m_vecAbsOrigin.value.has_value()) {
                player.origin = mem.read<Vec3>(scene_node + *offsets.m_vecAbsOrigin.value).value_or(Vec3{});
            }
        } else if (offsets.m_vOldOrigin.value.has_value()) {
            player.origin = mem.read<Vec3>(pawn_addr + *offsets.m_vOldOrigin.value).value_or(Vec3{});
        }

        if (!is_plausible_world_pos(player.origin)) {
            continue;
        }

        Vec3 view_offset{};
        if (offsets.m_vecViewOffset.value.has_value()) {
            view_offset = mem.read<Vec3>(pawn_addr + *offsets.m_vecViewOffset.value).value_or(Vec3{});
        }
        player.eye_pos = player.origin + view_offset;

        if (offsets.m_angEyeAngles.value.has_value()) {
            if (const auto ea = mem.read<QAngle>(pawn_addr + *offsets.m_angEyeAngles.value)) {
                if (ea->is_finite()) {
                    player.eye_angles = normalize_angles(*ea);
                }
            }
        }
        if (offsets.m_flEmitSoundTime.value.has_value()) {
            const float est = mem.read<float>(pawn_addr + *offsets.m_flEmitSoundTime.value).value_or(0.0f);
            if (std::isfinite(est)) {
                player.emit_sound_time = est;
            }
        }

        read_active_weapon_info(
            mem, pawn_addr, entity_list, offsets,
            player.weapon_id, player.weapon_clip1
        );
        player.bones_valid = read_pawn_bones(mem, scene_node, offsets, player.origin, player.bones);

        snap.players.push_back(std::move(player));
    }

    if (snap.local.controller_index >= 1 && snap.local.controller_index <= 64) {
        const std::uint32_t local_bit = 1U << (snap.local.controller_index - 1U);
        for (auto& p : snap.players) {
            p.is_visible = (p.spotted_by_mask & local_bit) != 0;
        }
    }

    if (include_world && offsets.m_designerName.value.has_value()) {
        std::uint32_t cached_chunk = 0xFFFFFFFFU;
        std::uintptr_t cached_list_entry = 0;

        for (std::uint32_t i = 65; i <= 512; ++i) {
            const std::uint32_t chunk = i >> 9U;
            if (chunk != cached_chunk) {
                cached_chunk = chunk;
                cached_list_entry = mem.read<std::uintptr_t>(entity_list + 8ULL * chunk + 16ULL).value_or(0);
            }
            if (cached_list_entry < 0x10000ULL) {
                continue;
            }

            const auto ent_addr = mem.read<std::uintptr_t>(
                cached_list_entry + static_cast<std::uintptr_t>(offsets.entity_entry_stride) * (i & 0x1FFU)
            );
            if (!ent_addr || *ent_addr < 0x10000ULL) {
                continue;
            }

            const auto identity = mem.read<std::uintptr_t>(*ent_addr + 0x10ULL);
            if (!identity || *identity < 0x10000ULL) {
                continue;
            }
            const auto name_ptr = mem.read<std::uintptr_t>(*identity + *offsets.m_designerName.value);
            if (!name_ptr || *name_ptr < 0x10000ULL) {
                continue;
            }
            const std::string dname = mem.read_c_string(*name_ptr, 64);
            if (dname.empty()) {
                continue;
            }

            auto read_scene_origin = [&]() -> Vec3 {
                if (offsets.m_pGameSceneNode.value.has_value() && offsets.m_vecAbsOrigin.value.has_value()) {
                    const auto scene_node = mem.read<std::uintptr_t>(*ent_addr + *offsets.m_pGameSceneNode.value).value_or(0);
                    if (scene_node >= 0x10000ULL) {
                        return mem.read<Vec3>(scene_node + *offsets.m_vecAbsOrigin.value).value_or(Vec3{});
                    }
                }
                return Vec3{};
            };

            WorldEntityKind kind = WorldEntityKind::Unknown;
            if (dname == "planted_c4") {
                kind = WorldEntityKind::PlantedC4;
            } else if (dname.find("smokegrenade_projectile") != std::string::npos) {
                bool did_smoke = false;
                if (offsets.m_bDidSmokeEffect.value.has_value()) {
                    did_smoke = mem.read<std::uint8_t>(*ent_addr + *offsets.m_bDidSmokeEffect.value).value_or(0) != 0;
                }
                if (did_smoke) {
                    const std::int32_t tick_begin = offsets.m_nSmokeEffectTickBegin.value.has_value()
                        ? mem.read<std::int32_t>(*ent_addr + *offsets.m_nSmokeEffectTickBegin.value).value_or(0)
                        : 0;
                    const float elapsed = snap.curtime - static_cast<float>(tick_begin) * (1.0f / 64.0f);
                    const float left = std::max(0.0f, 20.0f - elapsed);
                    if (left > 0.0f) {
                        Vec3 pos{};
                        bool pos_ok = false;
                        if (offsets.m_vSmokeDetonationPos.value.has_value()) {
                            const auto det_pos = mem.read<Vec3>(*ent_addr + *offsets.m_vSmokeDetonationPos.value);
                            if (det_pos && is_plausible_world_pos(*det_pos)) {
                                pos = *det_pos;
                                pos_ok = true;
                            }
                        }
                        if (!pos_ok) {
                            pos = read_scene_origin();
                            pos_ok = is_plausible_world_pos(pos);
                        }
                        if (pos_ok) {
                            WorldEntity we{};
                            we.index = i;
                            we.entity_addr = *ent_addr;
                            we.kind = WorldEntityKind::SmokeCloud;
                            we.designer_name = dname;
                            we.origin = pos;
                            we.effect_time_left = left;
                            we.effect_duration = 20.0f;
                            snap.world_entities.push_back(std::move(we));
                        }
                    }
                    continue;
                }
                kind = WorldEntityKind::GrenadeProjectile;
            } else if (dname.find("inferno") != std::string::npos) {
                bool is_burning = false;
                if (offsets.m_bFireIsBurning.value.has_value()) {
                    is_burning = mem.read<std::uint8_t>(*ent_addr + *offsets.m_bFireIsBurning.value).value_or(0) != 0;
                }
                if (is_burning) {
                    const std::int32_t tick_begin = offsets.m_nFireEffectTickBegin.value.has_value()
                        ? mem.read<std::int32_t>(*ent_addr + *offsets.m_nFireEffectTickBegin.value).value_or(0)
                        : 0;
                    float lifetime = 7.0f;
                    if (offsets.m_nFireLifetime.value.has_value()) {
                        const float raw_lt = mem.read<float>(*ent_addr + *offsets.m_nFireLifetime.value).value_or(7.0f);
                        if (std::isfinite(raw_lt) && raw_lt > 0.0f) {
                            lifetime = raw_lt;
                        }
                    }
                    const float elapsed = snap.curtime - static_cast<float>(tick_begin) * (1.0f / 64.0f);
                    const float left = std::max(0.0f, lifetime - elapsed);
                    if (left > 0.0f) {
                        const Vec3 origin = read_scene_origin();
                        if (is_plausible_world_pos(origin)) {
                            WorldEntity we{};
                            we.index = i;
                            we.entity_addr = *ent_addr;
                            we.kind = WorldEntityKind::InfernoFire;
                            we.designer_name = dname;
                            we.origin = origin;
                            we.effect_time_left = left;
                            we.effect_duration = lifetime;
                            snap.world_entities.push_back(std::move(we));
                        }
                    }
                }
                continue;
            } else if (ends_with(dname, "_projectile")) {
                kind = WorldEntityKind::GrenadeProjectile;
            } else if (starts_with(dname, "weapon_")) {
                if (offsets.m_hOwnerEntity.value.has_value()) {
                    const auto owner = mem.read<std::uint32_t>(*ent_addr + *offsets.m_hOwnerEntity.value).value_or(0xFFFFFFFFU);
                    if (owner == 0xFFFFFFFFU) {
                        kind = WorldEntityKind::DroppedWeapon;
                    }
                }
            }

            if (kind == WorldEntityKind::Unknown) {
                continue;
            }

            const Vec3 origin = read_scene_origin();
            if (!is_plausible_world_pos(origin)) {
                continue;
            }

            WorldEntity we{};
            we.index = i;
            we.entity_addr = *ent_addr;
            we.kind = kind;
            we.designer_name = dname;
            we.origin = origin;

            if (kind == WorldEntityKind::DroppedWeapon) {
                if (offsets.m_AttributeManager.value.has_value() &&
                    offsets.m_Item.value.has_value() &&
                    offsets.m_iItemDefinitionIndex.value.has_value()) {
                    we.weapon_id = mem.read<std::uint16_t>(
                        *ent_addr + *offsets.m_AttributeManager.value + *offsets.m_Item.value + *offsets.m_iItemDefinitionIndex.value
                    ).value_or(0);
                }
            } else if (kind == WorldEntityKind::PlantedC4) {
                if (offsets.m_bBombTicking.value.has_value()) {
                    we.bomb_ticking = mem.read<std::uint8_t>(*ent_addr + *offsets.m_bBombTicking.value).value_or(0) != 0;
                }
                if (offsets.m_nBombSite.value.has_value()) {
                    we.bomb_site = mem.read<std::int32_t>(*ent_addr + *offsets.m_nBombSite.value).value_or(0);
                }
                if (offsets.m_flC4Blow.value.has_value()) {
                    const float blow = mem.read<float>(*ent_addr + *offsets.m_flC4Blow.value).value_or(0.0f);
                    we.bomb_blow_time = std::isfinite(blow) ? blow : 0.0f;
                }
                if (offsets.m_bBeingDefused.value.has_value()) {
                    we.bomb_being_defused = mem.read<std::uint8_t>(*ent_addr + *offsets.m_bBeingDefused.value).value_or(0) != 0;
                }
                if (offsets.m_flDefuseCountDown.value.has_value()) {
                    const float dc = mem.read<float>(*ent_addr + *offsets.m_flDefuseCountDown.value).value_or(0.0f);
                    we.bomb_defuse_countdown = std::isfinite(dc) ? dc : 0.0f;
                }
                if (offsets.m_bBombDefused.value.has_value()) {
                    we.bomb_defused = mem.read<std::uint8_t>(*ent_addr + *offsets.m_bBombDefused.value).value_or(0) != 0;
                }
            }

            snap.world_entities.push_back(std::move(we));
        }
    }

    return snap;
}

} // namespace ritmada
