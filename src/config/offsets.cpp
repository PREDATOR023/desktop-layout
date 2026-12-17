#include "config/offsets.hpp"

#include "memory/pattern_scanner.hpp"
#include "memory/process_memory.hpp"
#include "stealth/obf_string.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <unordered_map>

namespace ritmada {

namespace {

OffsetEntry make_global(
    std::string name,
    std::string module_name,
    std::optional<std::uint32_t> val,
    std::string pattern = {},
    std::size_t disp_offset = 0,
    std::size_t instr_len = 0,
    bool is_composite_csgo_input = false
) {
    OffsetEntry e{};
    e.name = std::move(name);
    e.module_or_class = std::move(module_name);
    e.kind = AddressKind::ModuleRva;
    e.value = val;
    e.source = val.has_value() ? OffsetSource::VerifiedDefault : OffsetSource::Unset;
    e.pattern = std::move(pattern);
    e.disp_offset = disp_offset;
    e.instr_len = instr_len;
    e.is_composite_csgo_input = is_composite_csgo_input;
    return e;
}

OffsetEntry make_field(
    std::string name,
    std::string class_name,
    std::optional<std::uint32_t> val
) {
    OffsetEntry e{};
    e.name = std::move(name);
    e.module_or_class = std::move(class_name);
    e.kind = AddressKind::FieldOffset;
    e.value = val;
    e.source = val.has_value() ? OffsetSource::VerifiedDefault : OffsetSource::Unset;
    return e;
}

FeatureGate check_required(std::initializer_list<const OffsetEntry*> entries) {
    std::string missing;
    for (const OffsetEntry* e : entries) {
        if (!e || !e->value.has_value()) {
            if (!missing.empty()) {
                missing += ", ";
            }
            missing += (e ? e->name : "<null>");
        }
    }
    if (!missing.empty()) {
        return FeatureGate{false, "Missing offsets: " + missing};
    }
    return FeatureGate{true, "Ready"};
}

bool read_json_file(const std::filesystem::path& path, nlohmann::json& out_json, std::string& out_error) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        out_error = "Failed to open file: " + path.string();
        return false;
    }

    std::ostringstream ss;
    ss << file.rdbuf();
    out_json = nlohmann::json::parse(ss.str(), nullptr, false);
    if (out_json.is_discarded() || !out_json.is_object()) {
        out_error = "Malformed JSON object in: " + path.string();
        return false;
    }
    return true;
}

void apply_global_from_json(const nlohmann::json& mod_obj, OffsetEntry& entry) {
    const auto it = mod_obj.find(entry.name);
    if (it == mod_obj.end()) {
        return;
    }
    if (it->is_null()) {
        entry.value = std::nullopt;
        entry.source = OffsetSource::Unset;
    } else if (it->is_number_unsigned()) {
        const auto v = it->get<std::uint64_t>();
        if (v <= 0xFFFFFFFFULL) {
            entry.value = static_cast<std::uint32_t>(v);
            entry.source = OffsetSource::DumperJson;
        }
    } else if (it->is_number_integer()) {
        const auto v = it->get<std::int64_t>();
        if (v >= 0 && v <= 0xFFFFFFFFLL) {
            entry.value = static_cast<std::uint32_t>(v);
            entry.source = OffsetSource::DumperJson;
        }
    }
}

} // namespace

OffsetRegistry OffsetRegistry::make_verified_14201_defaults() {
    OffsetRegistry r{};
    r.entity_entry_stride = 0x70;

    // client.dll globals (verified 1.42.0.1)
    r.dwEntityList = make_global(
        "dwEntityList", "client.dll", 0x23B46C8U,
        "48 8B 0D ? ? ? ? 48 89 7C 24 ? 8B FA C1 EB", 3, 7
    );
    r.dwLocalPlayerController = make_global(
        "dwLocalPlayerController", "client.dll", 0x2536300U,
        "48 8B 05 ? ? ? ? 41 89 BE", 3, 7
    );
    r.dwLocalPlayerPawn = make_global("dwLocalPlayerPawn", "client.dll", std::nullopt);
    r.dwViewMatrix = make_global(
        "dwViewMatrix", "client.dll", 0x25643D0U,
        "48 8D 0D ? ? ? ? 48 C1 E0 06", 3, 7
    );
    r.dwCSGOInput = make_global(
        "dwCSGOInput", "client.dll", 0x2574560U,
        "48 89 05 ? ? ? ? 0F 57 C0 0F 11 05", 3, 7
    );
    r.dwViewAngles = make_global(
        "dwViewAngles", "client.dll", 0x2574BE8U,
        "F2 42 0F 10 84 28 ? ? ? ?", 6, 10, true
    );
    r.dwGlobalVars = make_global(
        "dwGlobalVars", "client.dll", 0x222AAD0U,
        "48 89 15 ? ? ? ? 48 89 42", 3, 7
    );
    r.dwPlantedC4 = make_global("dwPlantedC4", "client.dll", std::nullopt);

    // engine2.dll globals (verified 1.42.0.1)
    r.dwBuildNumber = make_global(
        "dwBuildNumber", "engine2.dll", 0x6B2D18U,
        "89 05 ? ? ? ? 48 8D 0D ? ? ? ? FF 15 ? ? ? ? 48 8B 0D", 2, 6
    );
    r.dwWindowWidth = make_global(
        "dwWindowWidth", "engine2.dll", 0x9B42D0U,
        "8B 05 ? ? ? ? 89 07", 2, 6
    );
    r.dwWindowHeight = make_global(
        "dwWindowHeight", "engine2.dll", 0x9B42D4U,
        "8B 05 ? ? ? ? 89 03", 2, 6
    );
    r.dwNetworkGameClient = make_global(
        "dwNetworkGameClient", "engine2.dll", 0x9AFB70U,
        "48 8B 05 ? ? ? ? 48 85 C0 74 ? 83 B8 ? ? ? ? 06", 3, 7
    );

    // Schema fields (verified 1.42.0.1)
    r.m_nDeltaTick = make_field("m_nDeltaTick", "CNetworkGameClient", 0x24CU);
    r.m_curtime = make_field("m_curtime", "CGlobalVarsBase", 0x30U);
    r.m_designerName = make_field("m_designerName", "CEntityIdentity", 0x20U);

    r.m_iszPlayerName = make_field("m_iszPlayerName", "CBasePlayerController", 0x6FCU);
    r.m_hPlayerPawn = make_field("m_hPlayerPawn", "CCSPlayerController", 0x92CU);
    r.m_bPawnIsAlive = make_field("m_bPawnIsAlive", "CCSPlayerController", 0x934U);
    r.m_iPawnHealth = make_field("m_iPawnHealth", "CCSPlayerController", 0x938U);
    r.m_iPawnArmor = make_field("m_iPawnArmor", "CCSPlayerController", 0x93CU);
    r.m_pInGameMoneyServices = make_field("m_pInGameMoneyServices", "CCSPlayerController", 0x818U);
    r.m_hObserverPawn = make_field("m_hObserverPawn", "CCSPlayerController", 0x930U);
    r.m_bPawnHasDefuser = make_field("m_bPawnHasDefuser", "CCSPlayerController", 0x940U);
    r.m_bPawnHasHelmet = make_field("m_bPawnHasHelmet", "CCSPlayerController", 0x941U);
    r.m_iAccount = make_field("m_iAccount", "CCSPlayerController_InGameMoneyServices", 0x40U);

    r.m_pGameSceneNode = make_field("m_pGameSceneNode", "C_BaseEntity", 0x330U);
    r.m_iHealth = make_field("m_iHealth", "C_BaseEntity", 0x34CU);
    r.m_iMaxHealth = make_field("m_iMaxHealth", "C_BaseEntity", 0x348U);
    r.m_lifeState = make_field("m_lifeState", "C_BaseEntity", 0x354U);
    r.m_iTeamNum = make_field("m_iTeamNum", "C_BaseEntity", 0x3E7U);
    r.m_fFlags = make_field("m_fFlags", "C_BaseEntity", 0x3F4U);
    r.m_vecAbsVelocity = make_field("m_vecAbsVelocity", "C_BaseEntity", 0x3F8U);
    r.m_hOwnerEntity = make_field("m_hOwnerEntity", "C_BaseEntity", 0x520U);

    r.m_vecViewOffset = make_field("m_vecViewOffset", "C_BaseModelEntity", 0xF60U);
    r.m_Glow = make_field("m_Glow", "C_BaseModelEntity", 0xDE8U);
    r.m_iGlowType = make_field("m_iGlowType", "CGlowProperty", 0x30U);
    r.m_glowColorOverride = make_field("m_glowColorOverride", "CGlowProperty", 0x40U);
    r.m_bGlowing = make_field("m_bGlowing", "CGlowProperty", 0x51U);

    r.m_vecAbsOrigin = make_field("m_vecAbsOrigin", "CGameSceneNode", 0xC8U);
    r.m_bDormant = make_field("m_bDormant", "CGameSceneNode", 0x103U);
    r.m_modelState = make_field("m_modelState", "CSkeletonInstance", 0x140U);
    r.m_boneArrayOffset = make_field("m_boneArrayOffset", "CModelState", 0x80U);
    r.m_MeshGroupMask = make_field("m_MeshGroupMask", "CModelState", 0x208U);

    r.m_pWeaponServices = make_field("m_pWeaponServices", "C_BasePlayerPawn", 0x12F0U);
    r.m_pObserverServices = make_field("m_pObserverServices", "C_BasePlayerPawn", 0x1308U);
    r.m_vOldOrigin = make_field("m_vOldOrigin", "C_BasePlayerPawn", 0x14A4U);
    r.m_hController = make_field("m_hController", "C_BasePlayerPawn", 0x14BCU);
    r.m_hMyWeapons = make_field("m_hMyWeapons", "CPlayer_WeaponServices", 0x48U);
    r.m_hActiveWeapon = make_field("m_hActiveWeapon", "CPlayer_WeaponServices", 0x60U);
    r.m_iObserverMode = make_field("m_iObserverMode", "CPlayer_ObserverServices", 0x48U);
    r.m_hObserverTarget = make_field("m_hObserverTarget", "CPlayer_ObserverServices", 0x4CU);
    r.m_iClip1 = make_field("m_iClip1", "C_BasePlayerWeapon", 0x1928U);

    r.m_AttributeManager = make_field("m_AttributeManager", "C_EconEntity", 0x1290U);
    r.m_Item = make_field("m_Item", "C_AttributeContainer", 0x50U);
    r.m_iItemDefinitionIndex = make_field("m_iItemDefinitionIndex", "C_EconItemView", 0x1BAU);
    r.m_iItemIDHigh = make_field("m_iItemIDHigh", "C_EconItemView", 0x1D0U);
    r.m_iAccountID = make_field("m_iAccountID", "C_EconItemView", 0x1D8U);
    r.m_szCustomName = make_field("m_szCustomName", "C_EconItemView", 0x2F8U);
    r.m_nFallbackPaintKit = make_field("m_nFallbackPaintKit", "C_EconEntity", 0x18A8U);
    r.m_nFallbackSeed = make_field("m_nFallbackSeed", "C_EconEntity", 0x18ACU);
    r.m_flFallbackWear = make_field("m_flFallbackWear", "C_EconEntity", 0x18B0U);
    r.m_nFallbackStatTrak = make_field("m_nFallbackStatTrak", "C_EconEntity", 0x18B4U);

    r.m_pAimPunchServices = make_field("m_pAimPunchServices", "C_CSPlayerPawn", 0x1598U);
    r.m_predictableBaseAngle = make_field("m_predictableBaseAngle", "CCSPlayer_AimPunchServices", 0x50U);
    r.m_unpredictableBaseAngle = make_field("m_unpredictableBaseAngle", "CCSPlayer_AimPunchServices", 0xA4U);
    r.m_aimPunchAngle = make_field("m_aimPunchAngle", "C_CSPlayerPawn", std::nullopt);

    r.m_flFlashMaxAlpha = make_field("m_flFlashMaxAlpha", "C_CSPlayerPawnBase", 0x150CU);
    r.m_flFlashDuration = make_field("m_flFlashDuration", "C_CSPlayerPawnBase", 0x1510U);
    r.m_flViewmodelOffsetX = make_field("m_flViewmodelOffsetX", "C_CSPlayerPawn", 0x1DF0U);
    r.m_flViewmodelOffsetY = make_field("m_flViewmodelOffsetY", "C_CSPlayerPawn", 0x1DF4U);
    r.m_flViewmodelOffsetZ = make_field("m_flViewmodelOffsetZ", "C_CSPlayerPawn", 0x1DF8U);
    r.m_flViewmodelFOV = make_field("m_flViewmodelFOV", "C_CSPlayerPawn", 0x1DFCU);
    r.m_entitySpottedState = make_field("m_entitySpottedState", "C_CSPlayerPawn", 0x1EB8U);
    r.m_bSpotted = make_field("m_bSpotted", "EntitySpottedState_t", 0x8U);
    r.m_bSpottedByMask = make_field("m_bSpottedByMask", "EntitySpottedState_t", 0xCU);
    r.m_bIsScoped = make_field("m_bIsScoped", "C_CSPlayerPawn", 0x1ED0U);
    r.m_bIsDefusing = make_field("m_bIsDefusing", "C_CSPlayerPawn", 0x1ED2U);
    r.m_iShotsFired = make_field("m_iShotsFired", "C_CSPlayerPawn", 0x1EE8U);
    r.m_ArmorValue = make_field("m_ArmorValue", "C_CSPlayerPawn", 0x1F00U);
    r.m_angEyeAngles = make_field("m_angEyeAngles", "C_CSPlayerPawn", 0x3630U);
    r.m_iIDEntIndex = make_field("m_iIDEntIndex", "C_CSPlayerPawn", 0x370CU);

    r.m_bBombTicking = make_field("m_bBombTicking", "C_PlantedC4", 0x1288U);
    r.m_nBombSite = make_field("m_nBombSite", "C_PlantedC4", 0x128CU);
    r.m_flC4Blow = make_field("m_flC4Blow", "C_PlantedC4", 0x12B8U);
    r.m_bBeingDefused = make_field("m_bBeingDefused", "C_PlantedC4", 0x12C4U);
    r.m_flDefuseCountDown = make_field("m_flDefuseCountDown", "C_PlantedC4", 0x12D8U);
    r.m_bBombDefused = make_field("m_bBombDefused", "C_PlantedC4", 0x12DCU);

    // v3.0 read-only fields (verified 1.42.0.1)
    r.m_pBulletServices = make_field("m_pBulletServices", "C_CSPlayerPawn", 0x1570U);
    r.m_totalHitsOnServer = make_field("m_totalHitsOnServer", "CCSPlayer_BulletServices", 0x48U);
    r.m_flEmitSoundTime = make_field("m_flEmitSoundTime", "C_CSPlayerPawn", 0x1ED8U);
    r.m_nSmokeEffectTickBegin = make_field("m_nSmokeEffectTickBegin", "C_SmokeGrenadeProjectile", 0x1360U);
    r.m_bDidSmokeEffect = make_field("m_bDidSmokeEffect", "C_SmokeGrenadeProjectile", 0x1364U);
    r.m_vSmokeDetonationPos = make_field("m_vSmokeDetonationPos", "C_SmokeGrenadeProjectile", 0x1378U);
    r.m_bFireIsBurning = make_field("m_bFireIsBurning", "C_Inferno", 0x1708U);
    r.m_nFireLifetime = make_field("m_nFireLifetime", "C_Inferno", 0x1A50U);
    r.m_nFireEffectTickBegin = make_field("m_nFireEffectTickBegin", "C_Inferno", 0x1A5CU);

    // v5.0 fields (verified 1.42.0.1)
    r.m_szMapPath = make_field("m_szMapPath", "CNetworkGameClient", 0x210U);
    r.m_hHudModelArms = make_field("m_hHudModelArms", "C_CSPlayerPawn", 0x1DD8U);
    r.m_pOwner = make_field("m_pOwner", "CGameSceneNode", 0x30U);
    r.m_pParent = make_field("m_pParent", "CGameSceneNode", 0x38U);
    r.m_pChild = make_field("m_pChild", "CGameSceneNode", 0x40U);
    r.m_pNextSibling = make_field("m_pNextSibling", "CGameSceneNode", 0x48U);
    r.m_bRestoreCustomMaterialAfterPrecache = make_field("m_bRestoreCustomMaterialAfterPrecache", "C_EconItemView", 0x1B8U);
    r.m_iEntityQuality = make_field("m_iEntityQuality", "C_EconItemView", 0x1BCU);
    r.m_iItemIDLow = make_field("m_iItemIDLow", "C_EconItemView", 0x1D4U);
    r.m_bInitialized = make_field("m_bInitialized", "C_EconItemView", 0x1E8U);
    r.m_bDisallowSOC = make_field("m_bDisallowSOC", "C_EconItemView", 0x1E9U);
    r.m_OriginalOwnerXuidLow = make_field("m_OriginalOwnerXuidLow", "C_EconEntity", 0x18A0U);
    r.m_OriginalOwnerXuidHigh = make_field("m_OriginalOwnerXuidHigh", "C_EconEntity", 0x18A4U);

    return r;
}

void OffsetRegistry::validate_live_pe(const ProcessMemory& mem) {
    validation = BuildValidation{};
    if (!mem.is_attached()) {
        validation.status_message = "Not attached to process";
        return;
    }

    const auto client_mod = mem.get_module(OBF_WS(L"client.dll"));
    if (!client_mod) {
        validation.status_message = "client.dll not loaded";
        return;
    }

    const PeHeaderInfo live_pe = mem.read_pe_header(client_mod->base);
    if (!live_pe.valid) {
        validation.status_message = "Failed to read client.dll PE header";
        return;
    }

    validation.pe_checked = true;
    validation.live_timestamp = live_pe.time_date_stamp;
    validation.live_size_of_image = live_pe.size_of_image;
    validation.pe_matched = (live_pe.size_of_image == client_mod->size || client_mod->size == 0);

    if (dwBuildNumber.value.has_value()) {
        if (const auto engine_mod = mem.get_module(OBF_WS(L"engine2.dll"))) {
            if (const auto build_num = mem.read<std::uint32_t>(engine_mod->base + *dwBuildNumber.value)) {
                validation.live_build_number = *build_num;
            }
        }
    }

    std::ostringstream ss;
    ss << "client.dll TS=0x" << std::hex << validation.live_timestamp
       << " ImageSize=0x" << validation.live_size_of_image;
    if (validation.live_build_number.has_value()) {
        ss << " Build=" << std::dec << *validation.live_build_number;
    }
    validation.status_message = ss.str();
}

std::size_t OffsetRegistry::rescan_aob_from_process(const ProcessMemory& mem) {
    if (!mem.is_attached()) {
        return 0;
    }

    struct ModuleSection {
        std::uintptr_t base = 0;
        std::uint32_t rva = 0;
        std::vector<std::uint8_t> bytes;
        bool loaded = false;
    };

    auto load_text = [&](std::wstring_view mod_name) -> ModuleSection {
        ModuleSection sec{};
        const auto mod = mem.get_module(mod_name);
        if (!mod) {
            return sec;
        }
        auto data = mem.read_section(mod->base, ".text", sec.rva);
        if (!data) {
            return sec;
        }
        sec.base = mod->base;
        sec.bytes = std::move(*data);
        sec.loaded = true;
        return sec;
    };

    const ModuleSection client_text = load_text(OBF_WS(L"client.dll"));
    const ModuleSection engine_text = load_text(OBF_WS(L"engine2.dll"));

    std::array<OffsetEntry*, 12> globals = {
        &dwEntityList,
        &dwLocalPlayerController,
        &dwLocalPlayerPawn,
        &dwViewMatrix,
        &dwCSGOInput,
        &dwViewAngles,
        &dwGlobalVars,
        &dwPlantedC4,
        &dwBuildNumber,
        &dwWindowWidth,
        &dwWindowHeight,
        &dwNetworkGameClient
    };

    std::size_t updated = 0;
    for (OffsetEntry* entry : globals) {
        if (!entry || entry->pattern.empty() || entry->is_composite_csgo_input) {
            continue;
        }

        const ModuleSection& sec = (entry->module_or_class == "engine2.dll") ? engine_text : client_text;
        if (!sec.loaded) {
            continue;
        }

        const auto pat = parse_ida_pattern(entry->pattern);
        if (!pat) {
            continue;
        }

        const auto match = find_unique(sec.bytes, *pat);
        if (!match) {
            continue;
        }

        const auto rva = resolve_rip_relative(sec.bytes, sec.rva, *match, entry->disp_offset, entry->instr_len);
        if (rva) {
            entry->value = *rva;
            entry->source = OffsetSource::LiveAobScan;
            ++updated;
        }
    }

    // Resolve composite dwViewAngles = dwCSGOInput + disp32
    if (client_text.loaded && dwCSGOInput.value.has_value() && !dwViewAngles.pattern.empty()) {
        if (const auto pat = parse_ida_pattern(dwViewAngles.pattern)) {
            if (const auto match = find_unique(client_text.bytes, *pat)) {
                if (const auto disp = read_disp32(client_text.bytes, *match, dwViewAngles.disp_offset)) {
                    const std::int64_t combined =
                        static_cast<std::int64_t>(*dwCSGOInput.value) + static_cast<std::int64_t>(*disp);
                    if (combined >= 0 && combined <= 0xFFFFFFFFLL) {
                        dwViewAngles.value = static_cast<std::uint32_t>(combined);
                        dwViewAngles.source = OffsetSource::LiveAobScan;
                        ++updated;
                    }
                }
            }
        }
    }

    return updated;
}

std::size_t OffsetRegistry::load_live_schema_from_process(const ProcessMemory& mem) {
    if (!mem.is_attached()) {
        return 0;
    }

    const auto schema_mod = mem.get_module(OBF_WS(L"schemasystem.dll"));
    if (!schema_mod) {
        return 0;
    }

    constexpr std::uint32_t kSchemaSystemRva = 0x76710U;
    constexpr std::uintptr_t kTypeScopesOffset = 0x190U;
    constexpr std::uintptr_t kTypeScopeNameOffset = 0x08U;
    constexpr std::uintptr_t kTypeScopeClassesHashOffset = 0x560U;
    constexpr std::uintptr_t kClassFieldCountOffset = 0x24U;
    constexpr std::uintptr_t kClassFieldsPtrOffset = 0x30U;
    constexpr std::size_t kSchemaFieldStride = 0x20U;

    const std::uintptr_t schema_sys = schema_mod->base + kSchemaSystemRva;
    const auto scope_count = mem.read<std::int32_t>(schema_sys + kTypeScopesOffset);
    const auto scope_data = mem.read<std::uintptr_t>(schema_sys + kTypeScopesOffset + 0x08U);
    if (!scope_count || !scope_data || *scope_count <= 0 || *scope_count > 128) {
        return 0;
    }

    std::uintptr_t client_scope = 0;
    for (std::int32_t i = 0; i < *scope_count; ++i) {
        const auto scope_ptr = mem.read<std::uintptr_t>(*scope_data + static_cast<std::uintptr_t>(i) * sizeof(std::uintptr_t));
        if (!scope_ptr || *scope_ptr < 0x10000ULL) {
            continue;
        }
        const std::string scope_name = mem.read_c_string(*scope_ptr + kTypeScopeNameOffset, 64);
        if (scope_name == "client.dll") {
            client_scope = *scope_ptr;
            break;
        }
    }

    if (client_scope == 0) {
        return 0;
    }

    // Build lookup map of (class_name -> list of field OffsetEntry*)
    const std::vector<OffsetEntry*> schema_entries = {
        &m_nDeltaTick, &m_curtime, &m_designerName,
        &m_iszPlayerName, &m_hPlayerPawn, &m_bPawnIsAlive, &m_iPawnHealth, &m_iPawnArmor,
        &m_pInGameMoneyServices, &m_hObserverPawn, &m_bPawnHasDefuser, &m_bPawnHasHelmet, &m_iAccount,
        &m_pGameSceneNode, &m_iHealth, &m_iMaxHealth, &m_lifeState, &m_iTeamNum,
        &m_fFlags, &m_vecAbsVelocity, &m_hOwnerEntity,
        &m_vecViewOffset, &m_Glow, &m_iGlowType, &m_glowColorOverride, &m_bGlowing,
        &m_vecAbsOrigin, &m_bDormant, &m_modelState, &m_boneArrayOffset, &m_MeshGroupMask,
        &m_pWeaponServices, &m_pObserverServices, &m_vOldOrigin, &m_hController,
        &m_hMyWeapons, &m_hActiveWeapon, &m_iObserverMode, &m_hObserverTarget, &m_iClip1,
        &m_AttributeManager, &m_Item, &m_iItemDefinitionIndex, &m_iItemIDHigh, &m_iAccountID, &m_szCustomName,
        &m_nFallbackPaintKit, &m_nFallbackSeed, &m_flFallbackWear, &m_nFallbackStatTrak,
        &m_pAimPunchServices, &m_predictableBaseAngle, &m_unpredictableBaseAngle, &m_aimPunchAngle,
        &m_flFlashMaxAlpha, &m_flFlashDuration,
        &m_flViewmodelOffsetX, &m_flViewmodelOffsetY, &m_flViewmodelOffsetZ, &m_flViewmodelFOV,
        &m_entitySpottedState, &m_bSpotted, &m_bSpottedByMask,
        &m_bIsScoped, &m_bIsDefusing, &m_iShotsFired, &m_ArmorValue, &m_angEyeAngles, &m_iIDEntIndex,
        &m_bBombTicking, &m_nBombSite, &m_flC4Blow, &m_bBeingDefused, &m_flDefuseCountDown, &m_bBombDefused,
        &m_pBulletServices, &m_totalHitsOnServer, &m_flEmitSoundTime,
        &m_nSmokeEffectTickBegin, &m_bDidSmokeEffect, &m_vSmokeDetonationPos,
        &m_bFireIsBurning, &m_nFireLifetime, &m_nFireEffectTickBegin,
        &m_szMapPath, &m_hHudModelArms,
        &m_pOwner, &m_pParent, &m_pChild, &m_pNextSibling,
        &m_bRestoreCustomMaterialAfterPrecache, &m_iEntityQuality, &m_iItemIDLow,
        &m_bInitialized, &m_bDisallowSOC,
        &m_OriginalOwnerXuidLow, &m_OriginalOwnerXuidHigh
    };

    std::unordered_map<std::string, std::vector<OffsetEntry*>> by_class;
    for (OffsetEntry* e : schema_entries) {
        if (e && e->name != "m_boneArrayOffset") {
            by_class[e->module_or_class].push_back(e);
        }
    }

    // Walk CUtlTSHash buckets (256 buckets, each bucket head node at +0x10/+0x18 depending on layout;
    // in Source 2 CUtlTSHash: MemoryPool + 256 HashBucket_t of 0x18 bytes each, m_pFirst at +0x08 / +0x10).
    constexpr std::size_t kBucketCount = 256;
    constexpr std::uintptr_t kHashHeaderSize = 0x80U;
    constexpr std::size_t kBucketStride = 0x18U;
    std::size_t updated = 0;

    for (std::size_t b = 0; b < kBucketCount; ++b) {
        const std::uintptr_t bucket_addr =
            client_scope + kTypeScopeClassesHashOffset + kHashHeaderSize + b * kBucketStride;
        auto node = mem.read<std::uintptr_t>(bucket_addr + 0x10U);
        std::size_t guard = 0;
        while (node && *node >= 0x10000ULL && guard < 256) {
            ++guard;
            const auto class_info = mem.read<std::uintptr_t>(*node + 0x10U);
            const auto next_node = mem.read<std::uintptr_t>(*node + 0x08U);

            if (class_info && *class_info >= 0x10000ULL) {
                const auto name_ptr = mem.read<std::uintptr_t>(*class_info + 0x08U);
                if (name_ptr && *name_ptr >= 0x10000ULL) {
                    const std::string cls_name = mem.read_c_string(*name_ptr, 96);
                    const auto cls_it = by_class.find(cls_name);
                    if (cls_it != by_class.end()) {
                        const auto field_count = mem.read<std::uint16_t>(*class_info + kClassFieldCountOffset);
                        const auto fields_ptr = mem.read<std::uintptr_t>(*class_info + kClassFieldsPtrOffset);
                        if (field_count && fields_ptr && *fields_ptr >= 0x10000ULL && *field_count <= 512) {
                            for (std::uint16_t f = 0; f < *field_count; ++f) {
                                const std::uintptr_t f_addr = *fields_ptr + static_cast<std::uintptr_t>(f) * kSchemaFieldStride;
                                const auto f_name_ptr = mem.read<std::uintptr_t>(f_addr);
                                const auto f_offset = mem.read<std::int32_t>(f_addr + 0x10U);
                                if (!f_name_ptr || *f_name_ptr < 0x10000ULL || !f_offset || *f_offset < 0) {
                                    continue;
                                }
                                const std::string f_name = mem.read_c_string(*f_name_ptr, 96);
                                for (OffsetEntry* target : cls_it->second) {
                                    if (target->name == f_name) {
                                        target->value = static_cast<std::uint32_t>(*f_offset);
                                        target->source = OffsetSource::LiveSchemaSystem;
                                        ++updated;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            node = next_node;
        }
    }

    return updated;
}

bool OffsetRegistry::load_from_offsets_json(const std::filesystem::path& file_path, std::string& out_error) {
    nlohmann::json root;
    if (!read_json_file(file_path, root, out_error)) {
        return false;
    }

    if (const auto it = root.find("client.dll"); it != root.end() && it->is_object()) {
        apply_global_from_json(*it, dwEntityList);
        apply_global_from_json(*it, dwLocalPlayerController);
        apply_global_from_json(*it, dwLocalPlayerPawn);
        apply_global_from_json(*it, dwViewMatrix);
        apply_global_from_json(*it, dwCSGOInput);
        apply_global_from_json(*it, dwViewAngles);
        apply_global_from_json(*it, dwGlobalVars);
        apply_global_from_json(*it, dwPlantedC4);
    }

    if (const auto it = root.find("engine2.dll"); it != root.end() && it->is_object()) {
        apply_global_from_json(*it, dwBuildNumber);
        apply_global_from_json(*it, dwWindowWidth);
        apply_global_from_json(*it, dwWindowHeight);
        apply_global_from_json(*it, dwNetworkGameClient);
    }

    out_error.clear();
    return true;
}

bool OffsetRegistry::load_from_dumper_dir(const std::filesystem::path& dir, std::string& out_error) {
    const std::filesystem::path offsets_path = dir / "offsets.json";
    if (!load_from_offsets_json(offsets_path, out_error)) {
        return false;
    }

    const std::filesystem::path client_dll_path = dir / "client_dll.json";
    if (std::filesystem::exists(client_dll_path)) {
        nlohmann::json schema_root;
        std::string schema_err;
        if (!read_json_file(client_dll_path, schema_root, schema_err)) {
            out_error = schema_err;
            return false;
        }

        const auto mod_it = schema_root.find("client.dll");
        if (mod_it != schema_root.end() && mod_it->is_object()) {
            const auto classes_it = mod_it->find("classes");
            if (classes_it != mod_it->end() && classes_it->is_object()) {
                const std::vector<OffsetEntry*> schema_entries = {
                    &m_nDeltaTick, &m_curtime, &m_designerName,
                    &m_iszPlayerName, &m_hPlayerPawn, &m_bPawnIsAlive, &m_iPawnHealth, &m_iPawnArmor,
                    &m_pInGameMoneyServices, &m_hObserverPawn, &m_bPawnHasDefuser, &m_bPawnHasHelmet, &m_iAccount,
                    &m_pGameSceneNode, &m_iHealth, &m_iMaxHealth, &m_lifeState, &m_iTeamNum,
                    &m_fFlags, &m_vecAbsVelocity, &m_hOwnerEntity,
                    &m_vecViewOffset, &m_Glow, &m_iGlowType, &m_glowColorOverride, &m_bGlowing,
                    &m_vecAbsOrigin, &m_bDormant, &m_modelState, &m_boneArrayOffset, &m_MeshGroupMask,
                    &m_pWeaponServices, &m_pObserverServices, &m_vOldOrigin, &m_hController,
                    &m_hMyWeapons, &m_hActiveWeapon, &m_iObserverMode, &m_hObserverTarget, &m_iClip1,
                    &m_AttributeManager, &m_Item, &m_iItemDefinitionIndex, &m_iItemIDHigh, &m_iAccountID, &m_szCustomName,
                    &m_nFallbackPaintKit, &m_nFallbackSeed, &m_flFallbackWear, &m_nFallbackStatTrak,
                    &m_pAimPunchServices, &m_predictableBaseAngle, &m_unpredictableBaseAngle, &m_aimPunchAngle,
                    &m_flFlashMaxAlpha, &m_flFlashDuration,
                    &m_flViewmodelOffsetX, &m_flViewmodelOffsetY, &m_flViewmodelOffsetZ, &m_flViewmodelFOV,
                    &m_entitySpottedState, &m_bSpotted, &m_bSpottedByMask,
                    &m_bIsScoped, &m_bIsDefusing, &m_iShotsFired, &m_ArmorValue, &m_angEyeAngles, &m_iIDEntIndex,
                    &m_bBombTicking, &m_nBombSite, &m_flC4Blow, &m_bBeingDefused, &m_flDefuseCountDown, &m_bBombDefused,
                    &m_pBulletServices, &m_totalHitsOnServer, &m_flEmitSoundTime,
                    &m_nSmokeEffectTickBegin, &m_bDidSmokeEffect, &m_vSmokeDetonationPos,
                    &m_bFireIsBurning, &m_nFireLifetime, &m_nFireEffectTickBegin,
                    &m_szMapPath, &m_hHudModelArms,
                    &m_pOwner, &m_pParent, &m_pChild, &m_pNextSibling,
                    &m_bRestoreCustomMaterialAfterPrecache, &m_iEntityQuality, &m_iItemIDLow,
                    &m_bInitialized, &m_bDisallowSOC,
                    &m_OriginalOwnerXuidLow, &m_OriginalOwnerXuidHigh
                };

                for (OffsetEntry* entry : schema_entries) {
                    if (!entry || entry->name == "m_boneArrayOffset") {
                        continue;
                    }
                    const auto cls_it = classes_it->find(entry->module_or_class);
                    if (cls_it == classes_it->end() || !cls_it->is_object()) {
                        continue;
                    }
                    const auto fields_it = cls_it->find("fields");
                    if (fields_it == cls_it->end() || !fields_it->is_object()) {
                        continue;
                    }
                    const auto f_it = fields_it->find(entry->name);
                    if (f_it == fields_it->end()) {
                        continue;
                    }
                    if (f_it->is_null()) {
                        entry->value = std::nullopt;
                        entry->source = OffsetSource::Unset;
                    } else if (f_it->is_number_unsigned()) {
                        const auto v = f_it->get<std::uint64_t>();
                        if (v <= 0xFFFFFFFFULL) {
                            entry->value = static_cast<std::uint32_t>(v);
                            entry->source = OffsetSource::DumperJson;
                        }
                    }
                }
            }
        }
    }

    out_error.clear();
    return true;
}

std::vector<const OffsetEntry*> OffsetRegistry::all_entries() const {
    return {
        &dwEntityList,
        &dwLocalPlayerController,
        &dwLocalPlayerPawn,
        &dwViewMatrix,
        &dwCSGOInput,
        &dwViewAngles,
        &dwGlobalVars,
        &dwPlantedC4,
        &dwBuildNumber,
        &dwWindowWidth,
        &dwWindowHeight,
        &dwNetworkGameClient,
        &m_nDeltaTick,
        &m_curtime,
        &m_designerName,
        &m_iszPlayerName,
        &m_hPlayerPawn,
        &m_bPawnIsAlive,
        &m_iPawnHealth,
        &m_iPawnArmor,
        &m_pInGameMoneyServices,
        &m_hObserverPawn,
        &m_bPawnHasDefuser,
        &m_bPawnHasHelmet,
        &m_iAccount,
        &m_pGameSceneNode,
        &m_iHealth,
        &m_iMaxHealth,
        &m_lifeState,
        &m_iTeamNum,
        &m_fFlags,
        &m_vecAbsVelocity,
        &m_hOwnerEntity,
        &m_vecViewOffset,
        &m_Glow,
        &m_iGlowType,
        &m_glowColorOverride,
        &m_bGlowing,
        &m_vecAbsOrigin,
        &m_bDormant,
        &m_modelState,
        &m_boneArrayOffset,
        &m_MeshGroupMask,
        &m_pWeaponServices,
        &m_pObserverServices,
        &m_vOldOrigin,
        &m_hController,
        &m_hMyWeapons,
        &m_hActiveWeapon,
        &m_iObserverMode,
        &m_hObserverTarget,
        &m_iClip1,
        &m_AttributeManager,
        &m_Item,
        &m_iItemDefinitionIndex,
        &m_iItemIDHigh,
        &m_iAccountID,
        &m_szCustomName,
        &m_nFallbackPaintKit,
        &m_nFallbackSeed,
        &m_flFallbackWear,
        &m_nFallbackStatTrak,
        &m_pAimPunchServices,
        &m_predictableBaseAngle,
        &m_unpredictableBaseAngle,
        &m_aimPunchAngle,
        &m_flFlashMaxAlpha,
        &m_flFlashDuration,
        &m_flViewmodelOffsetX,
        &m_flViewmodelOffsetY,
        &m_flViewmodelOffsetZ,
        &m_flViewmodelFOV,
        &m_entitySpottedState,
        &m_bSpotted,
        &m_bSpottedByMask,
        &m_bIsScoped,
        &m_bIsDefusing,
        &m_iShotsFired,
        &m_ArmorValue,
        &m_angEyeAngles,
        &m_iIDEntIndex,
        &m_bBombTicking,
        &m_nBombSite,
        &m_flC4Blow,
        &m_bBeingDefused,
        &m_flDefuseCountDown,
        &m_bBombDefused,
        &m_pBulletServices,
        &m_totalHitsOnServer,
        &m_flEmitSoundTime,
        &m_nSmokeEffectTickBegin,
        &m_bDidSmokeEffect,
        &m_vSmokeDetonationPos,
        &m_bFireIsBurning,
        &m_nFireLifetime,
        &m_nFireEffectTickBegin,
        &m_szMapPath,
        &m_hHudModelArms,
        &m_pOwner,
        &m_pParent,
        &m_pChild,
        &m_pNextSibling,
        &m_bRestoreCustomMaterialAfterPrecache,
        &m_iEntityQuality,
        &m_iItemIDLow,
        &m_bInitialized,
        &m_bDisallowSOC,
        &m_OriginalOwnerXuidLow,
        &m_OriginalOwnerXuidHigh
    };
}

FeatureGate OffsetRegistry::esp_gate() const {
    return check_required({
        &dwEntityList,
        &dwLocalPlayerController,
        &dwViewMatrix,
        &m_hPlayerPawn,
        &m_bPawnIsAlive,
        &m_iPawnHealth,
        &m_iszPlayerName,
        &m_pGameSceneNode,
        &m_iHealth,
        &m_lifeState,
        &m_iTeamNum,
        &m_vecAbsOrigin,
        &m_vecViewOffset,
        &m_bDormant
    });
}

FeatureGate OffsetRegistry::skeleton_gate() const {
    const FeatureGate base = esp_gate();
    if (!base.enabled) {
        return base;
    }
    return check_required({
        &m_modelState,
        &m_boneArrayOffset
    });
}

FeatureGate OffsetRegistry::radar_gate() const {
    return check_required({
        &dwEntityList,
        &dwLocalPlayerController,
        &dwViewAngles,
        &m_hPlayerPawn,
        &m_iTeamNum,
        &m_vecAbsOrigin,
        &m_lifeState,
        &m_bDormant
    });
}

FeatureGate OffsetRegistry::aim_gate() const {
    return check_required({
        &dwEntityList,
        &dwLocalPlayerController,
        &dwViewAngles,
        &m_hPlayerPawn,
        &m_pGameSceneNode,
        &m_vecAbsOrigin,
        &m_vecViewOffset,
        &m_iTeamNum,
        &m_lifeState,
        &m_bDormant,
        &m_modelState,
        &m_boneArrayOffset
    });
}

FeatureGate OffsetRegistry::trigger_gate() const {
    return check_required({
        &dwEntityList,
        &dwLocalPlayerController,
        &m_hPlayerPawn,
        &m_iTeamNum,
        &m_lifeState,
        &m_iIDEntIndex
    });
}

FeatureGate OffsetRegistry::rcs_gate() const {
    const FeatureGate base = check_required({
        &dwLocalPlayerController,
        &dwViewAngles,
        &m_hPlayerPawn,
        &m_iShotsFired
    });
    if (!base.enabled) {
        return base;
    }
    if (m_aimPunchAngle.value.has_value()) {
        return FeatureGate{true, "Ready"};
    }
    if (m_pAimPunchServices.value.has_value() && m_predictableBaseAngle.value.has_value()) {
        return FeatureGate{true, "Ready"};
    }
    return FeatureGate{false, "Missing offsets: m_aimPunchAngle or (m_pAimPunchServices + m_predictableBaseAngle)"};
}

FeatureGate OffsetRegistry::rage_gate() const {
    const FeatureGate base = aim_gate();
    if (!base.enabled) {
        return base;
    }
    return check_required({
        &m_entitySpottedState,
        &m_bSpottedByMask,
        &m_iShotsFired
    });
}

FeatureGate OffsetRegistry::glow_gate() const {
    return check_required({
        &dwEntityList,
        &dwLocalPlayerController,
        &m_hPlayerPawn,
        &m_iTeamNum,
        &m_lifeState,
        &m_Glow,
        &m_iGlowType,
        &m_glowColorOverride,
        &m_bGlowing
    });
}

FeatureGate OffsetRegistry::skin_changer_gate() const {
    return check_required({
        &dwEntityList,
        &dwLocalPlayerController,
        &m_hPlayerPawn,
        &m_pWeaponServices,
        &m_hMyWeapons,
        &m_AttributeManager,
        &m_Item,
        &m_iItemDefinitionIndex,
        &m_iItemIDHigh,
        &m_nFallbackPaintKit,
        &m_nFallbackSeed,
        &m_flFallbackWear,
        &m_nFallbackStatTrak,
        &dwNetworkGameClient,
        &m_nDeltaTick
    });
}

FeatureGate OffsetRegistry::world_esp_gate() const {
    return check_required({
        &dwEntityList,
        &dwViewMatrix,
        &dwGlobalVars,
        &m_curtime,
        &m_pGameSceneNode,
        &m_vecAbsOrigin,
        &m_designerName,
        &m_hOwnerEntity,
        &m_bBombTicking,
        &m_flC4Blow,
        &m_bBeingDefused,
        &m_flDefuseCountDown,
        &m_bBombDefused
    });
}

FeatureGate OffsetRegistry::spectator_gate() const {
    return check_required({
        &dwEntityList,
        &dwLocalPlayerController,
        &m_hPlayerPawn,
        &m_iszPlayerName,
        &m_hObserverPawn,
        &m_pObserverServices,
        &m_iObserverMode,
        &m_hObserverTarget
    });
}

FeatureGate OffsetRegistry::misc_write_gate() const {
    return check_required({
        &dwEntityList,
        &dwLocalPlayerController,
        &m_hPlayerPawn,
        &m_flFlashMaxAlpha,
        &m_flViewmodelOffsetX,
        &m_flViewmodelOffsetY,
        &m_flViewmodelOffsetZ,
        &m_flViewmodelFOV
    });
}

FeatureGate OffsetRegistry::hitmarker_gate() const {
    return check_required({
        &dwLocalPlayerController,
        &dwEntityList,
        &m_hPlayerPawn,
        &m_pBulletServices,
        &m_totalHitsOnServer
    });
}

FeatureGate OffsetRegistry::sound_esp_gate() const {
    const FeatureGate base = esp_gate();
    if (!base.enabled) {
        return base;
    }
    return check_required({
        &dwGlobalVars,
        &m_curtime,
        &m_flEmitSoundTime
    });
}

} // namespace ritmada
