#pragma once

#include <cstdint>
#include <vector>

#include "config/app_config.hpp"
#include "config/offsets.hpp"
#include "game/entity_snapshot.hpp"
#include "memory/process_memory.hpp"

namespace ritmada {

struct PaintKitInfo {
    int id;
    const char* name;
    const char* rarity;
};

struct WeaponDefInfo {
    std::uint16_t id;
    const char* name;
    const char* category;
};

const std::vector<PaintKitInfo>& get_paint_kit_catalog();
const std::vector<WeaponDefInfo>& get_weapon_catalog();
const char* weapon_name_by_id(std::uint16_t id);
Color4 rarity_color(const char* rarity);

class SkinChanger {
public:
    void update(const ProcessMemory& mem,
                const FrameSnapshot& snap,
                const SkinChangerConfig& cfg,
                const OffsetRegistry& offsets);

    bool force_full_update(const ProcessMemory& mem, const OffsetRegistry& offsets);

    void mark_dirty() { dirty_ = true; }
    int applied_weapon_count() const { return applied_count_; }

private:
    int applied_count_ = 0;
    bool dirty_ = true;
};

} // namespace ritmada
