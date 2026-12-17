#include "ui/theme.hpp"

namespace ritmada::theme {

void apply_tactical_theme(const Color4& accent) {
    ImGuiStyle& style = ImGui::GetStyle();

    style.WindowPadding     = ImVec2(0.0f, 0.0f);
    style.FramePadding      = ImVec2(9.0f, 5.0f);
    style.CellPadding       = ImVec2(8.0f, 5.0f);
    style.ItemSpacing       = ImVec2(8.0f, 7.0f);
    style.ItemInnerSpacing  = ImVec2(6.0f, 4.0f);
    style.ScrollbarSize     = 7.0f;
    style.GrabMinSize       = 9.0f;

    style.WindowBorderSize  = 1.0f;
    style.ChildBorderSize   = 1.0f;
    style.PopupBorderSize   = 1.0f;
    style.FrameBorderSize   = 1.0f;

    style.WindowRounding    = 8.0f;
    style.ChildRounding     = 6.0f;
    style.FrameRounding     = 4.0f;
    style.PopupRounding     = 6.0f;
    style.ScrollbarRounding = 4.0f;
    style.GrabRounding      = 4.0f;
    style.TabRounding       = 4.0f;

    style.AntiAliasedLines       = true;
    style.AntiAliasedLinesUseTex = true;
    style.AntiAliasedFill        = true;

    const ImVec4 bg_primary   = ImGui::ColorConvertU32ToFloat4(kBgPrimary);
    const ImVec4 bg_card      = ImGui::ColorConvertU32ToFloat4(kBgCard);
    const ImVec4 bg_elevated  = ImGui::ColorConvertU32ToFloat4(kBgElevated);
    const ImVec4 border       = ImGui::ColorConvertU32ToFloat4(kBorder);
    const ImVec4 text_primary = ImGui::ColorConvertU32ToFloat4(kTextPrimary);
    const ImVec4 text_muted   = ImGui::ColorConvertU32ToFloat4(kTextMuted);

    const ImVec4 accent_full   = to_imvec4(accent, 1.0f);
    const ImVec4 accent_hover  = ImVec4(
        accent.r + (1.0f - accent.r) * 0.14f,
        accent.g + (1.0f - accent.g) * 0.14f,
        accent.b + (1.0f - accent.b) * 0.14f,
        1.0f
    );
    const ImVec4 accent_dim    = to_imvec4(accent, 0.24f);
    const ImVec4 accent_active = to_imvec4(accent, 0.85f);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text]                 = text_primary;
    colors[ImGuiCol_TextDisabled]         = text_muted;
    colors[ImGuiCol_WindowBg]             = bg_primary;
    colors[ImGuiCol_ChildBg]              = bg_card;
    colors[ImGuiCol_PopupBg]              = bg_elevated;
    colors[ImGuiCol_Border]               = border;
    colors[ImGuiCol_BorderShadow]         = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

    colors[ImGuiCol_FrameBg]              = bg_elevated;
    colors[ImGuiCol_FrameBgHovered]       = ImVec4(0.13f, 0.15f, 0.21f, 1.0f);
    colors[ImGuiCol_FrameBgActive]        = ImVec4(0.16f, 0.19f, 0.27f, 1.0f);

    colors[ImGuiCol_TitleBg]              = bg_card;
    colors[ImGuiCol_TitleBgActive]        = bg_card;
    colors[ImGuiCol_TitleBgCollapsed]     = bg_card;
    colors[ImGuiCol_MenuBarBg]            = bg_card;

    colors[ImGuiCol_ScrollbarBg]          = bg_card;
    colors[ImGuiCol_ScrollbarGrab]        = border;
    colors[ImGuiCol_ScrollbarGrabHovered] = text_muted;
    colors[ImGuiCol_ScrollbarGrabActive]  = accent_full;

    colors[ImGuiCol_CheckMark]            = accent_full;
    colors[ImGuiCol_SliderGrab]           = accent_full;
    colors[ImGuiCol_SliderGrabActive]     = accent_hover;

    colors[ImGuiCol_Button]               = bg_elevated;
    colors[ImGuiCol_ButtonHovered]        = ImVec4(0.14f, 0.17f, 0.24f, 1.0f);
    colors[ImGuiCol_ButtonActive]         = accent_active;

    colors[ImGuiCol_Header]               = accent_dim;
    colors[ImGuiCol_HeaderHovered]        = to_imvec4(accent, 0.38f);
    colors[ImGuiCol_HeaderActive]         = to_imvec4(accent, 0.55f);

    colors[ImGuiCol_Separator]            = border;
    colors[ImGuiCol_SeparatorHovered]     = accent_full;
    colors[ImGuiCol_SeparatorActive]      = accent_hover;

    colors[ImGuiCol_ResizeGrip]           = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_ResizeGripHovered]    = accent_dim;
    colors[ImGuiCol_ResizeGripActive]     = accent_full;

    colors[ImGuiCol_Tab]                  = bg_card;
    colors[ImGuiCol_TabHovered]           = bg_elevated;
    colors[ImGuiCol_TabSelected]          = accent_dim;
    colors[ImGuiCol_TabDimmed]            = bg_card;
    colors[ImGuiCol_TabDimmedSelected]    = bg_elevated;

    colors[ImGuiCol_TableHeaderBg]        = bg_elevated;
    colors[ImGuiCol_TableBorderStrong]    = border;
    colors[ImGuiCol_TableBorderLight]     = ImVec4(border.x, border.y, border.z, 0.55f);
    colors[ImGuiCol_TableRowBg]           = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_TableRowBgAlt]        = ImVec4(1.0f, 1.0f, 1.0f, 0.02f);

    colors[ImGuiCol_TextSelectedBg]       = accent_dim;
    colors[ImGuiCol_NavHighlight]         = accent_full;
}

} // namespace ritmada::theme
