#pragma once

#include <imgui.h>

namespace ritmada {

enum class Icon {
    Logo,
    Rage,
    Legit,
    Players,
    World,
    Radar,
    Skins,
    Misc,
    Offsets,
    Configs,
    Search,
    Save,
    Gear,
    Shield,
    Check,
    Warning,
    Trash
};

void draw_icon(ImDrawList* dl, Icon icon, ImVec2 center, float size, ImU32 col);

} // namespace ritmada
