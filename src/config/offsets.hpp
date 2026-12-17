#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace ritmada {

class ProcessMemory;

enum class OffsetSource {
    Unset,
    VerifiedDefault,
    DumperJson,
    LiveAobScan,
    LiveSchemaSystem
};

enum class AddressKind {
    ModuleRva,
    FieldOffset
};

struct OffsetEntry {
    std::string name;
    std::string module_or_class;
    AddressKind kind = AddressKind::ModuleRva;
    std::optional<std::uint32_t> value;
    OffsetSource source = OffsetSource::Unset;

    std::string pattern;
    std::size_t disp_offset = 0;
    std::size_t instr_len = 0;
    bool is_composite_csgo_input = false;
};

struct BuildValidation {
    bool pe_checked = false;
    bool pe_matched = false;
    std::uint32_t live_timestamp = 0;
    std::uint32_t live_size_of_image = 0;
    std::optional<std::uint32_t> live_build_number;
    std::string status_message;
};

struct FeatureGate {
    bool enabled = false;
    std::string reason;
};

struct OffsetRegistry {
    std::uint32_t entity_entry_stride = 0x70;

    // client.dll globals
    OffsetEntry dwEntityList;
    OffsetEntry dwLocalPlayerController;
    OffsetEntry dwLocalPlayerPawn;
    OffsetEntry dwViewMatrix;
    OffsetEntry dwCSGOInput;
    OffsetEntry dwViewAngles;
    OffsetEntry dwGlobalVars;
    OffsetEntry dwPlantedC4;

    // engine2.dll globals
    OffsetEntry dwBuildNumber;
    OffsetEntry dwWindowWidth;
    OffsetEntry dwWindowHeight;
    OffsetEntry dwNetworkGameClient;

    // Schema field offsets
    OffsetEntry m_nDeltaTick;
    OffsetEntry m_curtime;
    OffsetEntry m_designerName;

    OffsetEntry m_iszPlayerName;
    OffsetEntry m_hPlayerPawn;
    OffsetEntry m_bPawnIsAlive;
    OffsetEntry m_iPawnHealth;
    OffsetEntry m_iPawnArmor;
    OffsetEntry m_pInGameMoneyServices;
    OffsetEntry m_hObserverPawn;
    OffsetEntry m_bPawnHasDefuser;
    OffsetEntry m_bPawnHasHelmet;
    OffsetEntry m_iAccount;

    OffsetEntry m_pGameSceneNode;
    OffsetEntry m_iHealth;
    OffsetEntry m_iMaxHealth;
    OffsetEntry m_lifeState;
    OffsetEntry m_iTeamNum;
    OffsetEntry m_fFlags;
    OffsetEntry m_vecAbsVelocity;
    OffsetEntry m_hOwnerEntity;

    OffsetEntry m_vecViewOffset;
    OffsetEntry m_Glow;
    OffsetEntry m_iGlowType;
    OffsetEntry m_glowColorOverride;
    OffsetEntry m_bGlowing;

    OffsetEntry m_vecAbsOrigin;
    OffsetEntry m_bDormant;
    OffsetEntry m_modelState;
    OffsetEntry m_boneArrayOffset;
    OffsetEntry m_MeshGroupMask;

    OffsetEntry m_pWeaponServices;
    OffsetEntry m_pObserverServices;
    OffsetEntry m_vOldOrigin;
    OffsetEntry m_hController;
    OffsetEntry m_hMyWeapons;
    OffsetEntry m_hActiveWeapon;
    OffsetEntry m_iObserverMode;
    OffsetEntry m_hObserverTarget;
    OffsetEntry m_iClip1;

    OffsetEntry m_AttributeManager;
    OffsetEntry m_Item;
    OffsetEntry m_iItemDefinitionIndex;
    OffsetEntry m_iItemIDHigh;
    OffsetEntry m_iAccountID;
    OffsetEntry m_szCustomName;
    OffsetEntry m_nFallbackPaintKit;
    OffsetEntry m_nFallbackSeed;
    OffsetEntry m_flFallbackWear;
    OffsetEntry m_nFallbackStatTrak;

    OffsetEntry m_pAimPunchServices;
    OffsetEntry m_predictableBaseAngle;
    OffsetEntry m_unpredictableBaseAngle;
    OffsetEntry m_aimPunchAngle;

    OffsetEntry m_flFlashMaxAlpha;
    OffsetEntry m_flFlashDuration;
    OffsetEntry m_flViewmodelOffsetX;
    OffsetEntry m_flViewmodelOffsetY;
    OffsetEntry m_flViewmodelFOV;
    OffsetEntry m_flViewmodelOffsetZ;
    OffsetEntry m_entitySpottedState;
    OffsetEntry m_bSpotted;
    OffsetEntry m_bSpottedByMask;
    OffsetEntry m_bIsScoped;
    OffsetEntry m_bIsDefusing;
    OffsetEntry m_iShotsFired;
    OffsetEntry m_ArmorValue;
    OffsetEntry m_angEyeAngles;
    OffsetEntry m_iIDEntIndex;

    OffsetEntry m_bBombTicking;
    OffsetEntry m_nBombSite;
    OffsetEntry m_flC4Blow;
    OffsetEntry m_bBeingDefused;
    OffsetEntry m_flDefuseCountDown;
    OffsetEntry m_bBombDefused;

    // v3.0 read-only fields
    OffsetEntry m_pBulletServices;
    OffsetEntry m_totalHitsOnServer;
    OffsetEntry m_flEmitSoundTime;
    OffsetEntry m_nSmokeEffectTickBegin;
    OffsetEntry m_bDidSmokeEffect;
    OffsetEntry m_vSmokeDetonationPos;
    OffsetEntry m_bFireIsBurning;
    OffsetEntry m_nFireLifetime;
    OffsetEntry m_nFireEffectTickBegin;

    // v5.0 fields (verified 1.42.0.1)
    OffsetEntry m_szMapPath;
    OffsetEntry m_hHudModelArms;
    OffsetEntry m_pOwner;
    OffsetEntry m_pParent;
    OffsetEntry m_pChild;
    OffsetEntry m_pNextSibling;
    OffsetEntry m_bRestoreCustomMaterialAfterPrecache;
    OffsetEntry m_iEntityQuality;
    OffsetEntry m_iItemIDLow;
    OffsetEntry m_bInitialized;
    OffsetEntry m_bDisallowSOC;
    OffsetEntry m_OriginalOwnerXuidLow;
    OffsetEntry m_OriginalOwnerXuidHigh;

    BuildValidation validation;

    static OffsetRegistry make_verified_14201_defaults();

    void validate_live_pe(const ProcessMemory& mem);
    std::size_t rescan_aob_from_process(const ProcessMemory& mem);
    std::size_t load_live_schema_from_process(const ProcessMemory& mem);

    bool load_from_dumper_dir(const std::filesystem::path& dir, std::string& out_error);
    bool load_from_offsets_json(const std::filesystem::path& file_path, std::string& out_error);

    std::vector<const OffsetEntry*> all_entries() const;

    FeatureGate esp_gate() const;
    FeatureGate skeleton_gate() const;
    FeatureGate radar_gate() const;
    FeatureGate aim_gate() const;
    FeatureGate trigger_gate() const;
    FeatureGate rcs_gate() const;
    FeatureGate rage_gate() const;
    FeatureGate glow_gate() const;
    FeatureGate skin_changer_gate() const;
    FeatureGate world_esp_gate() const;
    FeatureGate spectator_gate() const;
    FeatureGate misc_write_gate() const;
    FeatureGate hitmarker_gate() const;
    FeatureGate sound_esp_gate() const;
};

} // namespace ritmada
