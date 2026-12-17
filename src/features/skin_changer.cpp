#include "features/skin_changer.hpp"
#include "stealth/obf_string.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <type_traits>

namespace ritmada {

namespace {

constexpr std::uint32_t kEntityHandleMask = 0x7FFFU;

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

template <typename Container>
const WeaponSkinConfig* find_skin_config(const Container& weapons, std::uint16_t weapon_id) {
    if constexpr (requires { weapons.find(weapon_id); }) {
        const auto it = weapons.find(weapon_id);
        if (it != weapons.end()) {
            return &it->second;
        }
        return nullptr;
    } else {
        for (const auto& w : weapons) {
            if (w.weapon_id == weapon_id) {
                return &w;
            }
        }
        return nullptr;
    }
}

} // namespace

const std::vector<PaintKitInfo>& get_paint_kit_catalog() {
    static const std::vector<PaintKitInfo> kCatalog = {
        {38,   "Fade",                     "Covert"},
        {415,  "Doppler (Phase 1)",        "Covert"},
        {416,  "Doppler (Ruby)",           "Contraband"},
        {417,  "Doppler (Sapphire)",       "Contraband"},
        {418,  "Doppler (Phase 2)",        "Covert"},
        {419,  "Doppler (Phase 3)",        "Covert"},
        {420,  "Doppler (Phase 4)",        "Covert"},
        {421,  "Doppler (Black Pearl)",    "Contraband"},
        {561,  "Lore",                     "Covert"},
        {413,  "Marble Fade",              "Covert"},
        {409,  "Tiger Tooth",              "Covert"},
        {410,  "Damascus Steel",           "Classified"},
        {568,  "Gamma Doppler (Emerald)",  "Contraband"},
        {569,  "Gamma Doppler (Phase 1)",  "Covert"},
        {570,  "Gamma Doppler (Phase 2)",  "Covert"},
        {571,  "Gamma Doppler (Phase 3)",  "Covert"},
        {572,  "Gamma Doppler (Phase 4)",  "Covert"},
        {558,  "Autotronic",               "Covert"},
        {578,  "Bright Water",             "Classified"},
        {580,  "Freehand",                 "Classified"},
        {344,  "Dragon Lore",              "Covert"},
        {446,  "Medusa",                   "Covert"},
        {756,  "Gungnir",                  "Covert"},
        {890,  "The Prince",               "Covert"},
        {1026, "Desert Hydra",             "Covert"},
        {279,  "Asiimov (AWP)",            "Covert"},
        {255,  "Asiimov (M4A4)",           "Covert"},
        {359,  "Asiimov (P90)",            "Covert"},
        {801,  "Asiimov (AK-47)",          "Covert"},
        {309,  "Howl",                     "Contraband"},
        {180,  "Fire Serpent",             "Covert"},
        {302,  "Vulcan",                   "Covert"},
        {282,  "Redline (AK-47)",          "Classified"},
        {259,  "Redline (AWP)",            "Classified"},
        {660,  "Bloodsport (AK-47)",       "Covert"},
        {675,  "The Empress",              "Covert"},
        {707,  "Neon Rider (AK-47)",       "Covert"},
        {639,  "Neon Revolution",          "Covert"},
        {885,  "Wild Lotus",               "Covert"},
        {941,  "X-Ray (AK-47)",            "Covert"},
        {1140, "Nightwish",                "Covert"},
        {1223, "Head Shot",                "Covert"},
        {1277, "Inheritance",              "Covert"},
        {962,  "Printstream (Deagle)",     "Covert"},
        {984,  "Printstream (M4A1-S)",     "Covert"},
        {1171, "Printstream (USP-S)",      "Covert"},
        {475,  "Hyper Beast (AWP)",        "Covert"},
        {430,  "Hyper Beast (M4A1-S)",     "Covert"},
        {537,  "Hyper Beast (Nova)",       "Classified"},
        {504,  "Kill Confirmed",           "Covert"},
        {653,  "Neo-Noir (USP-S)",         "Covert"},
        {695,  "Neo-Noir (M4A4)",          "Covert"},
        {803,  "Neo-Noir (AWP)",           "Covert"},
        {988,  "Neo-Noir (Glock-18)",      "Covert"},
        {490,  "Frontside Misty",          "Classified"},
        {422,  "Elite Build (AK-47)",      "Mil-Spec"},
        {360,  "Cyrex (M4A1-S)",           "Covert"},
        {312,  "Cyrex (SCAR-20)",          "Classified"},
        {440,  "Hot Rod (M4A1-S)",         "Classified"},
        {445,  "Icarus Fell",              "Restricted"},
        {946,  "Blue Phosphor",            "Classified"},
        {711,  "Code Red",                 "Covert"},
        {37,   "Blaze (Desert Eagle)",     "Restricted"},
        {764,  "Fade (Glock-18 / R8)",     "Restricted"},
        {644,  "Decimator (M4A1-S)",       "Classified"},
        {691,  "Mortis",                   "Classified"},
        {736,  "Atheris",                  "Restricted"},
        {887,  "Containment Breach",       "Covert"},
        {917,  "Wildfire",                 "Covert"},
        {1058, "Fade (AWP)",               "Covert"},
        {1144, "Chromatic Aberration",     "Covert"}
    };
    return kCatalog;
}

const std::vector<WeaponDefInfo>& get_weapon_catalog() {
    static const std::vector<WeaponDefInfo> kWeapons = {
        {7,  "AK-47",         "Rifle"},
        {16, "M4A4",          "Rifle"},
        {60, "M4A1-S",        "Rifle"},
        {9,  "AWP",           "Sniper"},
        {40, "SSG 08",        "Sniper"},
        {13, "Galil AR",      "Rifle"},
        {10, "FAMAS",         "Rifle"},
        {8,  "AUG",           "Rifle"},
        {39, "SG 553",        "Rifle"},
        {11, "G3SG1",         "Sniper"},
        {38, "SCAR-20",       "Sniper"},
        {1,  "Desert Eagle",  "Pistol"},
        {61, "USP-S",         "Pistol"},
        {4,  "Glock-18",      "Pistol"},
        {32, "P2000",         "Pistol"},
        {36, "P250",          "Pistol"},
        {3,  "Five-SeveN",    "Pistol"},
        {30, "Tec-9",         "Pistol"},
        {63, "CZ75-Auto",     "Pistol"},
        {2,  "Dual Berettas", "Pistol"},
        {64, "R8 Revolver",   "Pistol"},
        {34, "MP9",           "SMG"},
        {17, "MAC-10",        "SMG"},
        {19, "P90",           "SMG"},
        {24, "UMP-45",        "SMG"},
        {33, "MP7",           "SMG"},
        {23, "MP5-SD",        "SMG"},
        {26, "PP-Bizon",      "SMG"},
        {25, "XM1014",        "Heavy"},
        {27, "MAG-7",         "Heavy"},
        {35, "Nova",          "Heavy"},
        {29, "Sawed-Off",     "Heavy"},
        {14, "M249",          "Heavy"},
        {28, "Negev",         "Heavy"}
    };
    return kWeapons;
}

const char* weapon_name_by_id(std::uint16_t id) {
    switch (id) {
    case 1:  return "Desert Eagle";
    case 2:  return "Dual Berettas";
    case 3:  return "Five-SeveN";
    case 4:  return "Glock-18";
    case 7:  return "AK-47";
    case 8:  return "AUG";
    case 9:  return "AWP";
    case 10: return "FAMAS";
    case 11: return "G3SG1";
    case 13: return "Galil AR";
    case 14: return "M249";
    case 16: return "M4A4";
    case 17: return "MAC-10";
    case 19: return "P90";
    case 23: return "MP5-SD";
    case 24: return "UMP-45";
    case 25: return "XM1014";
    case 26: return "PP-Bizon";
    case 27: return "MAG-7";
    case 28: return "Negev";
    case 29: return "Sawed-Off";
    case 30: return "Tec-9";
    case 31: return "Zeus x27";
    case 32: return "P2000";
    case 33: return "MP7";
    case 34: return "MP9";
    case 35: return "Nova";
    case 36: return "P250";
    case 38: return "SCAR-20";
    case 39: return "SG 553";
    case 40: return "SSG 08";
    case 42:
    case 59: return "Knife";
    case 43: return "Flashbang";
    case 44: return "HE Grenade";
    case 45: return "Smoke";
    case 46: return "Molotov";
    case 47: return "Decoy";
    case 48: return "Incendiary";
    case 49: return "C4";
    case 60: return "M4A1-S";
    case 61: return "USP-S";
    case 63: return "CZ75-Auto";
    case 64: return "R8 Revolver";
    default:
        if (id >= 500) return "Knife";
        return "";
    }
}

Color4 rarity_color(const char* rarity) {
    if (!rarity) {
        return {0.69f, 0.76f, 0.85f, 1.0f};
    }
    if (std::strcmp(rarity, "Contraband") == 0) {
        return {0.89f, 0.68f, 0.22f, 1.0f};
    }
    if (std::strcmp(rarity, "Covert") == 0) {
        return {0.92f, 0.29f, 0.29f, 1.0f};
    }
    if (std::strcmp(rarity, "Classified") == 0) {
        return {0.83f, 0.17f, 0.90f, 1.0f};
    }
    if (std::strcmp(rarity, "Restricted") == 0) {
        return {0.53f, 0.28f, 1.00f, 1.0f};
    }
    if (std::strcmp(rarity, "Mil-Spec") == 0) {
        return {0.29f, 0.41f, 1.00f, 1.0f};
    }
    return {0.69f, 0.76f, 0.85f, 1.0f};
}

void SkinChanger::update(const ProcessMemory& mem,
                         const FrameSnapshot& snap,
                         const SkinChangerConfig& cfg,
                         const OffsetRegistry& offsets) {
    applied_count_ = 0;

#ifdef RITMADA_READ_ONLY_ONLY
    (void)mem;
    (void)snap;
    (void)cfg;
    (void)offsets;
    dirty_ = false;
    return;
#else
    if (!cfg.enabled || !mem.is_attached() || !mem.is_write_enabled() ||
        !offsets.skin_changer_gate().enabled || !snap.in_game ||
        !snap.local.valid || snap.local.pawn_addr == 0 || !offsets.dwEntityList.value) {
        return;
    }

    const auto client_mod = mem.get_module(OBF_WS(L"client.dll"));
    if (!client_mod) {
        return;
    }
    const auto entity_list_opt = mem.read<std::uintptr_t>(client_mod->base + *offsets.dwEntityList.value);
    if (!entity_list_opt || *entity_list_opt < 0x10000ULL) {
        return;
    }
    const std::uintptr_t entity_list_addr = *entity_list_opt;

    if (!offsets.m_pWeaponServices.value || !offsets.m_hMyWeapons.value ||
        !offsets.m_AttributeManager.value || !offsets.m_Item.value ||
        !offsets.m_iItemDefinitionIndex.value || !offsets.m_nFallbackPaintKit.value ||
        !offsets.m_iItemIDHigh.value) {
        return;
    }

    const auto weapon_services = mem.read<std::uintptr_t>(snap.local.pawn_addr + *offsets.m_pWeaponServices.value);
    if (!weapon_services || *weapon_services < 0x10000ULL) {
        return;
    }

    const std::uintptr_t my_weapons_addr = *weapon_services + *offsets.m_hMyWeapons.value;
    const auto count_opt = mem.read<std::int32_t>(my_weapons_addr);
    const auto data_opt = mem.read<std::uintptr_t>(my_weapons_addr + 0x8);
    if (!count_opt || !data_opt || *data_opt < 0x10000ULL) {
        return;
    }

    struct AppliedWeaponMask {
        std::uintptr_t weapon_ent = 0;
        std::uint64_t mask = 2ULL;
    };
    std::vector<AppliedWeaponMask> applied_masks;

    const int count = std::clamp(*count_opt, 0, 16);
    for (int i = 0; i < count; ++i) {
        const auto handle_opt = mem.read<std::uint32_t>(*data_opt + static_cast<std::uintptr_t>(i) * 4ULL);
        if (!handle_opt) {
            continue;
        }
        const std::uintptr_t weapon_ent = resolve_entity_handle(
            mem, entity_list_addr, *handle_opt, offsets.entity_entry_stride
        );
        if (weapon_ent == 0) {
            continue;
        }

        const std::uintptr_t item_base = weapon_ent + *offsets.m_AttributeManager.value + *offsets.m_Item.value;
        const auto def_opt = mem.read<std::uint16_t>(item_base + *offsets.m_iItemDefinitionIndex.value);
        if (!def_opt || *def_opt == 0) {
            continue;
        }

        const WeaponSkinConfig* skin = cfg.find(*def_opt);
        if (!skin || !skin->enabled || skin->paint_kit <= 0) {
            continue;
        }

        const std::uint64_t mesh_mask = skin->legacy_model ? 2ULL : 1ULL;
        applied_masks.push_back({weapon_ent, mesh_mask});

        const auto cur_kit = mem.read<std::int32_t>(weapon_ent + *offsets.m_nFallbackPaintKit.value);
        const auto cur_high = mem.read<std::int32_t>(item_base + *offsets.m_iItemIDHigh.value);

        if (!dirty_ && cur_kit.value_or(0) == skin->paint_kit && cur_high.value_or(0) == -1) {
            ++applied_count_;
            continue;
        }

        if (offsets.m_bInitialized.value) {
            mem.write<std::uint8_t>(item_base + *offsets.m_bInitialized.value, 0);
        }
        if (offsets.m_bRestoreCustomMaterialAfterPrecache.value) {
            mem.write<std::uint8_t>(item_base + *offsets.m_bRestoreCustomMaterialAfterPrecache.value, 0);
        }
        if (offsets.m_bDisallowSOC.value) {
            mem.write<std::uint8_t>(item_base + *offsets.m_bDisallowSOC.value, 1);
        }
        if (offsets.m_OriginalOwnerXuidLow.value) {
            mem.write<std::uint32_t>(weapon_ent + *offsets.m_OriginalOwnerXuidLow.value, 0U);
        }
        if (offsets.m_OriginalOwnerXuidHigh.value) {
            mem.write<std::uint32_t>(weapon_ent + *offsets.m_OriginalOwnerXuidHigh.value, 0U);
        }
        if (offsets.m_iEntityQuality.value) {
            const std::int32_t quality = (skin->stat_trak >= 0) ? 9 : 4;
            mem.write<std::int32_t>(item_base + *offsets.m_iEntityQuality.value, quality);
        }
        if (offsets.m_iItemIDLow.value) {
            mem.write<std::int32_t>(item_base + *offsets.m_iItemIDLow.value, 0);
        }

        mem.write<std::int32_t>(item_base + *offsets.m_iItemIDHigh.value, -1);
        mem.write<std::int32_t>(weapon_ent + *offsets.m_nFallbackPaintKit.value, skin->paint_kit);

        if (offsets.m_nFallbackSeed.value) {
            mem.write<std::int32_t>(weapon_ent + *offsets.m_nFallbackSeed.value, skin->seed);
        }
        if (offsets.m_flFallbackWear.value) {
            mem.write<float>(weapon_ent + *offsets.m_flFallbackWear.value,
                             std::clamp(skin->wear, 0.0001f, 1.0f));
        }
        if (offsets.m_nFallbackStatTrak.value && skin->stat_trak >= 0) {
            mem.write<std::int32_t>(weapon_ent + *offsets.m_nFallbackStatTrak.value, skin->stat_trak);
            if (offsets.m_iAccountID.value) {
                mem.write<std::uint32_t>(item_base + *offsets.m_iAccountID.value, 1337u);
            }
        }
        if (offsets.m_szCustomName.value && !skin->custom_name.empty()) {
            std::array<char, 32> name_buf{};
            const std::size_t copy_len = std::min<std::size_t>(skin->custom_name.size(), 31);
            std::memcpy(name_buf.data(), skin->custom_name.data(), copy_len);
            name_buf[copy_len] = '\0';
            mem.write_bytes(item_base + *offsets.m_szCustomName.value, name_buf.data(), name_buf.size());
        }
        if (offsets.m_MeshGroupMask.value && offsets.m_pGameSceneNode.value && offsets.m_modelState.value) {
            const auto scene_node = mem.read<std::uintptr_t>(weapon_ent + *offsets.m_pGameSceneNode.value);
            if (scene_node && *scene_node >= 0x10000ULL) {
                mem.write<std::uint64_t>(
                    *scene_node + *offsets.m_modelState.value + *offsets.m_MeshGroupMask.value,
                    mesh_mask
                );
            }
        }

        ++applied_count_;
    }

    // AnimGraph2: walk local_pawn + m_hHudModelArms -> CGameSceneNode (m_pParent -> m_pChild -> m_pNextSibling, max 16 steps)
    if (!applied_masks.empty() &&
        offsets.m_hHudModelArms.value && offsets.m_pGameSceneNode.value &&
        offsets.m_pChild.value && offsets.m_pNextSibling.value &&
        offsets.m_modelState.value && offsets.m_MeshGroupMask.value) {
        const auto arms_handle = mem.read<std::uint32_t>(snap.local.pawn_addr + *offsets.m_hHudModelArms.value);
        if (arms_handle) {
            const std::uintptr_t arms_ent = resolve_entity_handle(
                mem, entity_list_addr, *arms_handle, offsets.entity_entry_stride
            );
            if (arms_ent != 0) {
                const auto arms_scene = mem.read<std::uintptr_t>(arms_ent + *offsets.m_pGameSceneNode.value);
                if (arms_scene && *arms_scene >= 0x10000ULL) {
                    std::uintptr_t root_scene = *arms_scene;
                    if (offsets.m_pParent.value) {
                        const auto parent_scene = mem.read<std::uintptr_t>(root_scene + *offsets.m_pParent.value);
                        if (parent_scene && *parent_scene >= 0x10000ULL) {
                            root_scene = *parent_scene;
                        }
                    }

                    auto child = mem.read<std::uintptr_t>(root_scene + *offsets.m_pChild.value);
                    for (int step = 0; step < 16 && child && *child >= 0x10000ULL; ++step) {
                        std::uint64_t target_mask = applied_masks.front().mask;
                        bool matched_owner = !offsets.m_pOwner.value.has_value();
                        if (offsets.m_pOwner.value) {
                            const auto owner = mem.read<std::uintptr_t>(*child + *offsets.m_pOwner.value);
                            if (owner && *owner >= 0x10000ULL) {
                                for (const auto& entry : applied_masks) {
                                    if (entry.weapon_ent == *owner) {
                                        target_mask = entry.mask;
                                        matched_owner = true;
                                        break;
                                    }
                                }
                            }
                        }
                        if (matched_owner) {
                            mem.write<std::uint64_t>(
                                *child + *offsets.m_modelState.value + *offsets.m_MeshGroupMask.value,
                                target_mask
                            );
                        }
                        child = mem.read<std::uintptr_t>(*child + *offsets.m_pNextSibling.value);
                    }
                }
            }
        }
    }

    dirty_ = false;
#endif
}

bool SkinChanger::force_full_update(const ProcessMemory& mem, const OffsetRegistry& offsets) {
#ifdef RITMADA_READ_ONLY_ONLY
    (void)mem;
    (void)offsets;
    return false;
#else
    if (!mem.is_attached() || !mem.is_write_enabled() ||
        !offsets.dwNetworkGameClient.value || !offsets.m_nDeltaTick.value) {
        return false;
    }

    const auto engine2 = mem.get_module(OBF_WS(L"engine2.dll"));
    if (!engine2 || engine2->base == 0) {
        return false;
    }

    const auto net_client = mem.read<std::uintptr_t>(engine2->base + *offsets.dwNetworkGameClient.value);
    if (!net_client || *net_client < 0x10000ULL) {
        return false;
    }

    dirty_ = true;
    return mem.write<std::int32_t>(*net_client + *offsets.m_nDeltaTick.value, -1);
#endif
}

} // namespace ritmada
