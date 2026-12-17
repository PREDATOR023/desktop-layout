#include "ui/widgets.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>

#include "ui/theme.hpp"

namespace ritmada::widgets {

namespace {

const char* rendered_text_end(const char* text) {
    if (!text) return nullptr;
    const char* p = text;
    while (*p != '\0') {
        if (p[0] == '#' && p[1] == '#') {
            return p;
        }
        ++p;
    }
    return p;
}

float lerp_f(float a, float b, float t) {
    return a + (b - a) * std::clamp(t, 0.0f, 1.0f);
}

ImU32 lerp_col(ImU32 c0, ImU32 c1, float t) {
    const ImVec4 v0 = ImGui::ColorConvertU32ToFloat4(c0);
    const ImVec4 v1 = ImGui::ColorConvertU32ToFloat4(c1);
    return ImGui::ColorConvertFloat4ToU32(ImVec4(
        lerp_f(v0.x, v1.x, t),
        lerp_f(v0.y, v1.y, t),
        lerp_f(v0.z, v1.z, t),
        lerp_f(v0.w, v1.w, t)
    ));
}

} // namespace

const char* vk_to_name(int vk) {
    if (vk <= 0) return "Yok";
    switch (vk) {
    case VK_LBUTTON:  return "Mouse 1";
    case VK_RBUTTON:  return "Mouse 2";
    case VK_MBUTTON:  return "Mouse 3";
    case VK_XBUTTON1: return "Mouse 4";
    case VK_XBUTTON2: return "Mouse 5";
    case VK_BACK:     return "Backspace";
    case VK_TAB:      return "Tab";
    case VK_RETURN:   return "Enter";
    case VK_SHIFT:
    case VK_LSHIFT:   return "LShift";
    case VK_RSHIFT:   return "RShift";
    case VK_CONTROL:
    case VK_LCONTROL: return "LCtrl";
    case VK_RCONTROL: return "RCtrl";
    case VK_MENU:
    case VK_LMENU:    return "LAlt";
    case VK_RMENU:    return "RAlt";
    case VK_CAPITAL:  return "CapsLock";
    case VK_ESCAPE:   return "ESC";
    case VK_SPACE:    return "Space";
    case VK_PRIOR:    return "PgUp";
    case VK_NEXT:     return "PgDn";
    case VK_END:      return "End";
    case VK_HOME:     return "Home";
    case VK_LEFT:     return "Left";
    case VK_UP:       return "Up";
    case VK_RIGHT:    return "Right";
    case VK_DOWN:     return "Down";
    case VK_INSERT:   return "Insert";
    case VK_DELETE:   return "Delete";
    case VK_F1:       return "F1";
    case VK_F2:       return "F2";
    case VK_F3:       return "F3";
    case VK_F4:       return "F4";
    case VK_F5:       return "F5";
    case VK_F6:       return "F6";
    case VK_F7:       return "F7";
    case VK_F8:       return "F8";
    case VK_F9:       return "F9";
    case VK_F10:      return "F10";
    case VK_F11:      return "F11";
    case VK_F12:      return "F12";
    default:
        break;
    }

    static char buf[16]{};
    if (vk >= '0' && vk <= '9') {
        buf[0] = static_cast<char>(vk);
        buf[1] = '\0';
        return buf;
    }
    if (vk >= 'A' && vk <= 'Z') {
        buf[0] = static_cast<char>(vk);
        buf[1] = '\0';
        return buf;
    }
    std::snprintf(buf, sizeof(buf), "VK 0x%02X", vk);
    return buf;
}

bool toggle_switch(const char* label, bool* v, const Color4& accent) {
    static std::unordered_map<ImGuiID, float> anim_map;

    ImGui::PushID(label);
    const ImGuiID id = ImGui::GetID("##toggle");

    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float row_h = 26.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    const bool clicked = ImGui::InvisibleButton("##toggle_btn", ImVec2(avail_w, row_h));
    const bool hovered = ImGui::IsItemHovered();
    if (clicked) {
        *v = !(*v);
    }

    float& anim = anim_map[id];
    const float target = *v ? 1.0f : 0.0f;
    const float dt = ImGui::GetIO().DeltaTime;
    anim = lerp_f(anim, target, std::min(1.0f, dt * 14.0f));
    if (std::fabs(anim - target) < 0.005f) {
        anim = target;
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();

    // Label on left
    const ImVec2 text_size = ImGui::CalcTextSize(label, nullptr, true);
    const float text_y = pos.y + (row_h - text_size.y) * 0.5f;
    const ImU32 label_col = *v ? theme::kTextPrimary : (hovered ? theme::kTextPrimary : theme::kTextMuted);
    dl->AddText(ImVec2(pos.x, text_y), label_col, label, rendered_text_end(label));

    // Pill switch on right
    const float pill_w = 36.0f;
    const float pill_h = 18.0f;
    const float pill_x = pos.x + avail_w - pill_w;
    const float pill_y = pos.y + (row_h - pill_h) * 0.5f;

    const ImU32 off_bg = hovered ? IM_COL32(0x23, 0x2D, 0x40, 0xFF) : theme::kBgElevated;
    const ImU32 on_bg  = theme::to_imu32(accent, 1.0f);
    const ImU32 bg_col = lerp_col(off_bg, on_bg, anim);

    dl->AddRectFilled(
        ImVec2(pill_x, pill_y),
        ImVec2(pill_x + pill_w, pill_y + pill_h),
        bg_col,
        pill_h * 0.5f
    );
    dl->AddRect(
        ImVec2(pill_x, pill_y),
        ImVec2(pill_x + pill_w, pill_y + pill_h),
        *v ? theme::to_imu32(accent, 0.9f) : theme::kBorder,
        pill_h * 0.5f,
        0,
        1.0f
    );

    const float knob_r = 6.5f;
    const float knob_x = lerp_f(pill_x + 9.0f, pill_x + pill_w - 9.0f, anim);
    const float knob_y = pill_y + pill_h * 0.5f;
    dl->AddCircleFilled(ImVec2(knob_x, knob_y), knob_r, IM_COL32(255, 255, 255, 245), 16);

    ImGui::PopID();
    return clicked;
}

bool slider_float_pill(const char* label, float* v, float min_v, float max_v,
                       const char* fmt, const Color4& accent) {
    ImGui::PushID(label);

    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float total_h = 34.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    char val_buf[64]{};
    std::snprintf(val_buf, sizeof(val_buf), fmt ? fmt : "%.2f", *v);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddText(ImVec2(pos.x, pos.y), theme::kTextMuted, label, rendered_text_end(label));

    const ImVec2 val_sz = ImGui::CalcTextSize(val_buf);
    dl->AddText(ImVec2(pos.x + avail_w - val_sz.x, pos.y), theme::kTextPrimary, val_buf);

    const float track_y = pos.y + 23.0f;
    const float track_h = 6.0f;

    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + 15.0f));
    ImGui::InvisibleButton("##slider_f", ImVec2(avail_w, 18.0f));
    const bool active  = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();

    bool changed = false;
    if (active && ImGui::IsMouseDown(ImGuiMouseButton_Left) && max_v > min_v) {
        const float mouse_x = ImGui::GetIO().MousePos.x;
        const float t = std::clamp((mouse_x - pos.x) / std::max(1.0f, avail_w), 0.0f, 1.0f);
        const float next_v = min_v + t * (max_v - min_v);
        if (std::fabs(next_v - *v) > 1e-6f) {
            *v = next_v;
            changed = true;
        }
    }

    const float frac = (max_v > min_v)
        ? std::clamp((*v - min_v) / (max_v - min_v), 0.0f, 1.0f)
        : 0.0f;
    const float fill_x = pos.x + frac * avail_w;

    dl->AddRectFilled(
        ImVec2(pos.x, track_y),
        ImVec2(pos.x + avail_w, track_y + track_h),
        theme::kBgElevated,
        track_h * 0.5f
    );
    dl->AddRect(
        ImVec2(pos.x, track_y),
        ImVec2(pos.x + avail_w, track_y + track_h),
        theme::kBorder,
        track_h * 0.5f
    );
    if (frac > 0.0f) {
        dl->AddRectFilled(
            ImVec2(pos.x, track_y),
            ImVec2(fill_x, track_y + track_h),
            theme::to_imu32(accent, 1.0f),
            track_h * 0.5f
        );
    }

    const float knob_r = (active || hovered) ? 7.0f : 5.5f;
    dl->AddCircleFilled(ImVec2(fill_x, track_y + track_h * 0.5f), knob_r + 1.5f,
                        theme::to_imu32(accent, 0.28f), 16);
    dl->AddCircleFilled(ImVec2(fill_x, track_y + track_h * 0.5f), knob_r,
                        IM_COL32(255, 255, 255, 255), 16);

    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y));
    ImGui::Dummy(ImVec2(avail_w, total_h));
    ImGui::PopID();
    return changed;
}

bool slider_int_pill(const char* label, int* v, int min_v, int max_v,
                     const char* fmt, const Color4& accent) {
    float fv = static_cast<float>(*v);
    ImGui::PushID(label);

    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float total_h = 34.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    char val_buf[64]{};
    std::snprintf(val_buf, sizeof(val_buf), fmt ? fmt : "%d", *v);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddText(ImVec2(pos.x, pos.y), theme::kTextMuted, label, rendered_text_end(label));

    const ImVec2 val_sz = ImGui::CalcTextSize(val_buf);
    dl->AddText(ImVec2(pos.x + avail_w - val_sz.x, pos.y), theme::kTextPrimary, val_buf);

    const float track_y = pos.y + 23.0f;
    const float track_h = 6.0f;

    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + 15.0f));
    ImGui::InvisibleButton("##slider_i", ImVec2(avail_w, 18.0f));
    const bool active  = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();

    bool changed = false;
    if (active && ImGui::IsMouseDown(ImGuiMouseButton_Left) && max_v > min_v) {
        const float mouse_x = ImGui::GetIO().MousePos.x;
        const float t = std::clamp((mouse_x - pos.x) / std::max(1.0f, avail_w), 0.0f, 1.0f);
        const int next_v = static_cast<int>(std::lround(static_cast<float>(min_v) + t * static_cast<float>(max_v - min_v)));
        if (next_v != *v) {
            *v = next_v;
            changed = true;
        }
    }

    fv = static_cast<float>(*v);
    const float frac = (max_v > min_v)
        ? std::clamp((fv - static_cast<float>(min_v)) / static_cast<float>(max_v - min_v), 0.0f, 1.0f)
        : 0.0f;
    const float fill_x = pos.x + frac * avail_w;

    dl->AddRectFilled(
        ImVec2(pos.x, track_y),
        ImVec2(pos.x + avail_w, track_y + track_h),
        theme::kBgElevated,
        track_h * 0.5f
    );
    dl->AddRect(
        ImVec2(pos.x, track_y),
        ImVec2(pos.x + avail_w, track_y + track_h),
        theme::kBorder,
        track_h * 0.5f
    );
    if (frac > 0.0f) {
        dl->AddRectFilled(
            ImVec2(pos.x, track_y),
            ImVec2(fill_x, track_y + track_h),
            theme::to_imu32(accent, 1.0f),
            track_h * 0.5f
        );
    }

    const float knob_r = (active || hovered) ? 7.0f : 5.5f;
    dl->AddCircleFilled(ImVec2(fill_x, track_y + track_h * 0.5f), knob_r + 1.5f,
                        theme::to_imu32(accent, 0.28f), 16);
    dl->AddCircleFilled(ImVec2(fill_x, track_y + track_h * 0.5f), knob_r,
                        IM_COL32(255, 255, 255, 255), 16);

    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y));
    ImGui::Dummy(ImVec2(avail_w, total_h));
    ImGui::PopID();
    return changed;
}

bool hotkey_picker(const char* label, int* vk_code, const Color4& accent) {
    static ImGuiID active_picker_id = 0;
    static bool skip_initial_lbutton = false;

    ImGui::PushID(label);
    const ImGuiID id = ImGui::GetID("##hotkey");
    const bool is_listening = (active_picker_id == id);

    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float row_h = 26.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    const char* key_text = is_listening ? "Tuşa Basın..." : vk_to_name(*vk_code);
    const ImVec2 key_sz = ImGui::CalcTextSize(key_text);
    const float pill_w = std::max(84.0f, key_sz.x + 20.0f);
    const float pill_h = 22.0f;
    const float pill_x = pos.x + avail_w - pill_w;
    const float pill_y = pos.y + (row_h - pill_h) * 0.5f;

    ImGui::SetCursorScreenPos(ImVec2(pill_x, pill_y));
    const bool clicked = ImGui::InvisibleButton("##hk_btn", ImVec2(pill_w, pill_h));
    const bool hovered = ImGui::IsItemHovered();

    bool changed = false;
    if (clicked) {
        active_picker_id = id;
        skip_initial_lbutton = true;
    } else if (is_listening) {
        if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0) {
            skip_initial_lbutton = false;
        }
        if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
            *vk_code = 0;
            active_picker_id = 0;
            changed = true;
        } else {
            for (int vk = 1; vk < 255; ++vk) {
                if (vk == VK_LBUTTON && skip_initial_lbutton) {
                    continue;
                }
                if (vk == VK_ESCAPE) {
                    continue;
                }
                if (GetAsyncKeyState(vk) & 0x8000) {
                    *vk_code = vk;
                    active_picker_id = 0;
                    changed = true;
                    break;
                }
            }
        }
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 label_sz = ImGui::CalcTextSize(label, nullptr, true);
    dl->AddText(
        ImVec2(pos.x, pos.y + (row_h - label_sz.y) * 0.5f),
        theme::kTextMuted,
        label,
        rendered_text_end(label)
    );

    const ImU32 pill_bg = is_listening
        ? theme::to_imu32(accent, 0.25f)
        : (hovered ? IM_COL32(0x1E, 0x29, 0x3B, 0xFF) : theme::kBgElevated);
    const ImU32 pill_border = is_listening ? theme::to_imu32(accent, 1.0f) : theme::kBorder;

    dl->AddRectFilled(ImVec2(pill_x, pill_y), ImVec2(pill_x + pill_w, pill_y + pill_h), pill_bg, 5.0f);
    dl->AddRect(ImVec2(pill_x, pill_y), ImVec2(pill_x + pill_w, pill_y + pill_h), pill_border, 5.0f);
    dl->AddText(
        ImVec2(pill_x + (pill_w - key_sz.x) * 0.5f, pill_y + (pill_h - key_sz.y) * 0.5f),
        is_listening ? theme::kTextPrimary : theme::kTextPrimary,
        key_text
    );

    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y));
    ImGui::Dummy(ImVec2(avail_w, row_h));
    ImGui::PopID();
    return changed;
}

bool begin_card(const char* title, const ImVec2& size) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(theme::kBgCard));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(theme::kBorder));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));

    const bool open = ImGui::BeginChild(title, size, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY,
                                        ImGuiWindowFlags_NoScrollbar);
    if (open) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(theme::kTextPrimary));
        ImGui::TextUnformatted(title);
        ImGui::PopStyleColor();

        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x;
        ImGui::GetWindowDrawList()->AddLine(
            ImVec2(p0.x, p0.y + 2.0f),
            ImVec2(p0.x + w, p0.y + 2.0f),
            theme::kBorder,
            1.0f
        );
        ImGui::Dummy(ImVec2(0.0f, 8.0f));
    }
    return open;
}

void end_card() {
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
}

void status_pill(const char* text, ImU32 bg_col, ImU32 text_col) {
    const ImVec2 txt_sz = ImGui::CalcTextSize(text);
    const float pad_x = 10.0f;
    const float pad_y = 4.0f;
    const ImVec2 pill_sz(txt_sz.x + pad_x * 2.0f, txt_sz.y + pad_y * 2.0f);
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, ImVec2(pos.x + pill_sz.x, pos.y + pill_sz.y), bg_col, pill_sz.y * 0.5f);
    dl->AddText(ImVec2(pos.x + pad_x, pos.y + pad_y), text_col, text);
    ImGui::Dummy(pill_sz);
}

bool color_edit_row(const char* label, Color4* col) {
    ImGui::PushID(label);
    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float row_h = 24.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 lbl_sz = ImGui::CalcTextSize(label, nullptr, true);
    dl->AddText(
        ImVec2(pos.x, pos.y + (row_h - lbl_sz.y) * 0.5f),
        theme::kTextMuted,
        label,
        rendered_text_end(label)
    );

    const float swatch_w = 34.0f;
    const float swatch_h = 18.0f;
    const float sx = pos.x + avail_w - swatch_w;
    const float sy = pos.y + (row_h - swatch_h) * 0.5f;

    ImGui::SetCursorScreenPos(ImVec2(sx, sy));
    const ImVec4 c4(col->r, col->g, col->b, col->a);
    bool changed = false;
    if (ImGui::ColorButton("##swatch", c4, ImGuiColorEditFlags_AlphaPreviewHalf | ImGuiColorEditFlags_NoTooltip,
                           ImVec2(swatch_w, swatch_h))) {
        ImGui::OpenPopup("##color_popup");
    }

    if (ImGui::BeginPopup("##color_popup")) {
        float arr[4] = {col->r, col->g, col->b, col->a};
        if (ImGui::ColorPicker4("##picker", arr, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_DisplayRGB)) {
            col->r = arr[0];
            col->g = arr[1];
            col->b = arr[2];
            col->a = arr[3];
            changed = true;
        }
        ImGui::EndPopup();
    }

    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y));
    ImGui::Dummy(ImVec2(avail_w, row_h));
    ImGui::PopID();
    return changed;
}

bool pill_button(const char* label, bool selected, const Color4& accent, const ImVec2& size) {
    const ImVec2 txt_sz = ImGui::CalcTextSize(label, nullptr, true);
    const float w = (size.x > 0.0f) ? size.x : (txt_sz.x + 18.0f);
    const float h = (size.y > 0.0f) ? size.y : 26.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    const bool clicked = ImGui::InvisibleButton(label, ImVec2(w, h));
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImU32 bg = selected
        ? theme::to_imu32(accent, 0.24f)
        : (hovered ? IM_COL32(0x1B, 0x26, 0x3D, 0xFF) : theme::kBgElevated);
    const ImU32 border = selected ? theme::to_imu32(accent, 0.95f) : theme::kBorder;
    const ImU32 txt_col = selected ? theme::kTextPrimary : (hovered ? theme::kTextPrimary : theme::kTextMuted);

    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), bg, 4.0f);
    dl->AddRect(pos, ImVec2(pos.x + w, pos.y + h), border, 4.0f, 0, 1.0f);
    dl->AddText(
        ImVec2(pos.x + (w - txt_sz.x) * 0.5f, pos.y + (h - txt_sz.y) * 0.5f),
        txt_col,
        label,
        rendered_text_end(label)
    );
    return clicked;
}

void info_banner(const char* id, const char* text, ImU32 col) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(theme::with_alpha(col, 28)));
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::ColorConvertU32ToFloat4(theme::with_alpha(col, 130)));
    ImGui::BeginChild(id, ImVec2(0.0f, 34.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(10.0f, 8.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(col));
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
    ImGui::EndChild();
    ImGui::PopStyleColor(2);
    ImGui::Spacing();
}

bool icon_nav_button(Icon icon, const char* label, bool selected, const Color4& accent, float width) {
    ImGui::PushID(label);
    const float btn_w = (width > 0.0f) ? width : ImGui::GetContentRegionAvail().x;
    const float btn_h = 31.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();

    const bool clicked = ImGui::InvisibleButton("##nav_btn", ImVec2(btn_w, btn_h));
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (selected) {
        dl->AddRectFilled(pos, ImVec2(pos.x + btn_w, pos.y + btn_h),
                          theme::to_imu32(accent, 0.16f), 6.0f);
        dl->AddRect(pos, ImVec2(pos.x + btn_w, pos.y + btn_h),
                    theme::to_imu32(accent, 0.35f), 6.0f, 0, 1.0f);
        dl->AddRectFilled(ImVec2(pos.x, pos.y + 6.0f),
                          ImVec2(pos.x + 3.0f, pos.y + btn_h - 6.0f),
                          theme::to_imu32(accent, 1.0f), 2.0f);
    } else if (hovered) {
        dl->AddRectFilled(pos, ImVec2(pos.x + btn_w, pos.y + btn_h),
                          theme::kBgElevated, 6.0f);
    }

    const ImU32 icon_col = selected
        ? theme::to_imu32(accent, 1.0f)
        : (hovered ? theme::kTextPrimary : theme::kTextMuted);
    const ImU32 text_col = selected
        ? theme::kTextPrimary
        : (hovered ? theme::kTextPrimary : theme::kTextMuted);

    draw_icon(dl, icon, ImVec2(pos.x + 20.0f, pos.y + btn_h * 0.5f), 14.0f, icon_col);

    const ImVec2 txt_sz = ImGui::CalcTextSize(label, nullptr, true);
    dl->AddText(
        ImVec2(pos.x + 36.0f, pos.y + (btn_h - txt_sz.y) * 0.5f),
        text_col,
        label,
        rendered_text_end(label)
    );

    ImGui::PopID();
    return clicked;
}

bool hitbox_mannequin(const char* id, bool& head, bool& neck, bool& chest, bool& stomach, const Color4& accent) {
    ImGui::PushID(id);
    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float canvas_w = std::max(200.0f, avail_w);
    const float canvas_h = 224.0f;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1(p0.x + canvas_w, p0.y + canvas_h);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, p1, theme::kBgPrimary, 6.0f);
    dl->AddRect(p0, p1, theme::kBorder, 6.0f, 0, 1.0f);

    // Subtle tactical grid
    for (float gx = p0.x + 24.0f; gx < p1.x; gx += 24.0f) {
        dl->AddLine(ImVec2(gx, p0.y), ImVec2(gx, p1.y), IM_COL32(255, 255, 255, 6), 1.0f);
    }
    for (float gy = p0.y + 24.0f; gy < p1.y; gy += 24.0f) {
        dl->AddLine(ImVec2(p0.x, gy), ImVec2(p1.x, gy), IM_COL32(255, 255, 255, 6), 1.0f);
    }

    const float cx = p0.x + canvas_w * 0.36f;
    const float top = p0.y + 18.0f;

    // Non-interactive silhouette limbs (arms + legs)
    const ImU32 limb_fill = IM_COL32(0x18, 0x1B, 0x25, 0xCC);
    const ImU32 limb_edge = theme::kBorder;
    // Left arm
    dl->AddRectFilled(ImVec2(cx - 42.0f, top + 44.0f), ImVec2(cx - 26.0f, top + 114.0f), limb_fill, 5.0f);
    dl->AddRect(ImVec2(cx - 42.0f, top + 44.0f), ImVec2(cx - 26.0f, top + 114.0f), limb_edge, 5.0f);
    // Right arm
    dl->AddRectFilled(ImVec2(cx + 26.0f, top + 44.0f), ImVec2(cx + 42.0f, top + 114.0f), limb_fill, 5.0f);
    dl->AddRect(ImVec2(cx + 26.0f, top + 44.0f), ImVec2(cx + 42.0f, top + 114.0f), limb_edge, 5.0f);
    // Left leg
    dl->AddRectFilled(ImVec2(cx - 21.0f, top + 124.0f), ImVec2(cx - 4.0f, top + 190.0f), limb_fill, 5.0f);
    dl->AddRect(ImVec2(cx - 21.0f, top + 124.0f), ImVec2(cx - 4.0f, top + 190.0f), limb_edge, 5.0f);
    // Right leg
    dl->AddRectFilled(ImVec2(cx + 4.0f, top + 124.0f), ImVec2(cx + 21.0f, top + 190.0f), limb_fill, 5.0f);
    dl->AddRect(ImVec2(cx + 4.0f, top + 124.0f), ImVec2(cx + 21.0f, top + 190.0f), limb_edge, 5.0f);

    bool changed = false;
    auto draw_zone_rect = [&](const char* zid, const ImVec2& z0, const ImVec2& z1, float rounding, bool& active, bool is_circle) {
        ImGui::SetCursorScreenPos(z0);
        const bool clk = ImGui::InvisibleButton(zid, ImVec2(z1.x - z0.x, z1.y - z0.y));
        const bool hov = ImGui::IsItemHovered();
        if (clk) {
            active = !active;
            changed = true;
        }
        const ImU32 fill = active
            ? theme::to_imu32(accent, hov ? 0.55f : 0.40f)
            : (hov ? IM_COL32(0x26, 0x2B, 0x3A, 0xFF) : theme::kBgElevated);
        const ImU32 edge = active
            ? theme::to_imu32(accent, 1.0f)
            : (hov ? theme::kTextMuted : theme::kBorder);

        if (is_circle) {
            const ImVec2 c((z0.x + z1.x) * 0.5f, (z0.y + z1.y) * 0.5f);
            const float rad = (z1.x - z0.x) * 0.5f;
            if (active) {
                dl->AddCircleFilled(c, rad + 3.0f, theme::to_imu32(accent, 0.20f), 20);
            }
            dl->AddCircleFilled(c, rad, fill, 20);
            dl->AddCircle(c, rad, edge, 20, 1.4f);
        } else {
            if (active) {
                dl->AddRectFilled(ImVec2(z0.x - 2.0f, z0.y - 2.0f), ImVec2(z1.x + 2.0f, z1.y + 2.0f),
                                  theme::to_imu32(accent, 0.18f), rounding + 2.0f);
            }
            dl->AddRectFilled(z0, z1, fill, rounding);
            dl->AddRect(z0, z1, edge, rounding, 0, 1.3f);
        }
    };

    // Clickable hitbox zones
    draw_zone_rect("##hz_head",    ImVec2(cx - 15.0f, top + 0.0f),  ImVec2(cx + 15.0f, top + 30.0f),  15.0f, head, true);
    draw_zone_rect("##hz_neck",    ImVec2(cx - 9.0f,  top + 31.0f), ImVec2(cx + 9.0f,  top + 43.0f),  3.0f,  neck, false);
    draw_zone_rect("##hz_chest",   ImVec2(cx - 24.0f, top + 45.0f), ImVec2(cx + 24.0f, top + 84.0f),  5.0f,  chest, false);
    draw_zone_rect("##hz_stomach", ImVec2(cx - 22.0f, top + 86.0f), ImVec2(cx + 22.0f, top + 122.0f), 5.0f,  stomach, false);

    // Right-side interactive legend pills
    const float lx = p0.x + canvas_w * 0.62f;
    const float lw = std::max(84.0f, canvas_w * 0.34f);
    struct ZoneLegend {
        const char* label;
        bool* flag;
        float y_off;
    };
    ZoneLegend legends[4] = {
        {"Kafa (Head)",    &head,    top + 6.0f},
        {"Boyun (Neck)",   &neck,    top + 44.0f},
        {"Göğüs (Chest)",  &chest,   top + 82.0f},
        {"Karın (Stomach)",&stomach, top + 120.0f}
    };
    for (int i = 0; i < 4; ++i) {
        ImGui::SetCursorScreenPos(ImVec2(lx, legends[i].y_off));
        if (pill_button(legends[i].label, *legends[i].flag, accent, ImVec2(lw, 28.0f))) {
            *legends[i].flag = !(*legends[i].flag);
            changed = true;
        }
    }

    ImGui::SetCursorScreenPos(p0);
    ImGui::Dummy(ImVec2(canvas_w, canvas_h));
    ImGui::PopID();
    return changed;
}

bool skin_card(const char* id, const char* name, int kit_id, const char* rarity,
               bool selected, const Color4& rarity_col, const Color4& accent, const ImVec2& size) {
    ImGui::PushID(id);
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float w = (size.x > 0.0f) ? size.x : 160.0f;
    const float h = (size.y > 0.0f) ? size.y : 78.0f;

    const bool clicked = ImGui::InvisibleButton("##skin_card_btn", ImVec2(w, h));
    const bool hovered = ImGui::IsItemHovered();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImU32 bg = selected
        ? theme::to_imu32(accent, 0.16f)
        : (hovered ? IM_COL32(0x1E, 0x22, 0x2E, 0xFF) : theme::kBgElevated);
    const ImU32 border = selected
        ? theme::to_imu32(accent, 1.0f)
        : (hovered ? theme::kTextMuted : theme::kBorder);

    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), bg, 6.0f);
    dl->AddRect(pos, ImVec2(pos.x + w, pos.y + h), border, 6.0f, 0, selected ? 1.5f : 1.0f);

    // Bottom rarity color strip
    const float strip_h = 4.0f;
    dl->AddRectFilled(
        ImVec2(pos.x + 1.0f, pos.y + h - strip_h - 1.0f),
        ImVec2(pos.x + w - 1.0f, pos.y + h - 1.0f),
        theme::to_imu32(rarity_col, 1.0f),
        4.0f,
        ImDrawFlags_RoundCornersBottom
    );

    // Kit ID badge in top-right
    char badge[24]{};
    std::snprintf(badge, sizeof(badge), "#%d", kit_id);
    const ImVec2 b_sz = ImGui::CalcTextSize(badge);
    const float bw = b_sz.x + 10.0f;
    const float bh = b_sz.y + 4.0f;
    const ImVec2 b_pos(pos.x + w - bw - 8.0f, pos.y + 8.0f);
    dl->AddRectFilled(b_pos, ImVec2(b_pos.x + bw, b_pos.y + bh), theme::kBgPrimary, 4.0f);
    dl->AddText(ImVec2(b_pos.x + 5.0f, b_pos.y + 2.0f), theme::kTextMuted, badge);

    // Skin name (clipped to card width)
    const ImVec2 clip_min(pos.x + 10.0f, pos.y + 8.0f);
    const ImVec2 clip_max(b_pos.x - 6.0f, pos.y + h - strip_h - 6.0f);
    dl->PushClipRect(clip_min, ImVec2(pos.x + w - 10.0f, clip_max.y), true);
    dl->AddText(nullptr, 0.0f, ImVec2(pos.x + 10.0f, pos.y + 10.0f),
                selected ? theme::kTextPrimary : theme::kTextPrimary,
                name ? name : "Unknown", nullptr, std::max(40.0f, (b_pos.x - 14.0f) - pos.x));
    dl->AddText(ImVec2(pos.x + 10.0f, pos.y + h - strip_h - 22.0f),
                theme::to_imu32(rarity_col, 0.95f),
                rarity ? rarity : "");
    dl->PopClipRect();

    ImGui::PopID();
    return clicked;
}

} // namespace ritmada::widgets
