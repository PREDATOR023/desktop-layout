#pragma once

#include <cstdint>
#include <imgui.h>
#include "config/app_config.hpp"

namespace ritmada::theme {

// Neverlose dark palette
inline constexpr ImU32 kBgPrimary   = IM_COL32(0x0D, 0x0F, 0x16, 0xF8); // #0D0F16
inline constexpr ImU32 kBgCard      = IM_COL32(0x11, 0x13, 0x1B, 0xFF); // #11131B
inline constexpr ImU32 kBgSidebar   = IM_COL32(0x12, 0x15, 0x1E, 0xFF); // #12151E
inline constexpr ImU32 kBgElevated  = IM_COL32(0x18, 0x1B, 0x25, 0xFF); // #181B25
inline constexpr ImU32 kBorder      = IM_COL32(0x20, 0x23, 0x2E, 0xFF); // #20232E
inline constexpr ImU32 kTextPrimary = IM_COL32(0xD9, 0xDB, 0xE2, 0xFF); // #D9DBE2
inline constexpr ImU32 kTextMuted   = IM_COL32(0x92, 0x96, 0xA2, 0xFF); // #9296A2
inline constexpr ImU32 kSuccess     = IM_COL32(0x22, 0xC5, 0x5E, 0xFF); // #22C55E
inline constexpr ImU32 kWarning     = IM_COL32(0xF5, 0x9E, 0x0B, 0xFF); // #F59E0B
inline constexpr ImU32 kDanger      = IM_COL32(0xEF, 0x44, 0x44, 0xFF); // #EF4444
inline constexpr Color4 kDefaultAccent{0.306f, 0.514f, 1.00f, 1.0f};      // #4E83FF

inline ImVec4 to_imvec4(const Color4& c, float alpha_mul = 1.0f) {
    return ImVec4(c.r, c.g, c.b, c.a * alpha_mul);
}

inline ImU32 to_imu32(const Color4& c, float alpha_mul = 1.0f) {
    return ImGui::ColorConvertFloat4ToU32(to_imvec4(c, alpha_mul));
}

inline ImU32 with_alpha(ImU32 col, uint8_t alpha) {
    return (col & ~IM_COL32_A_MASK) | (static_cast<ImU32>(alpha) << IM_COL32_A_SHIFT);
}

void apply_tactical_theme(const Color4& accent);

} // namespace ritmada::theme
