#pragma once

#include <imgui.h>
#include "config/app_config.hpp"
#include "ui/icons.hpp"

namespace ritmada::widgets {

bool toggle_switch(const char* label, bool* v, const Color4& accent);
bool slider_float_pill(const char* label, float* v, float min_v, float max_v,
                       const char* fmt, const Color4& accent);
bool slider_int_pill(const char* label, int* v, int min_v, int max_v,
                     const char* fmt, const Color4& accent);
bool hotkey_picker(const char* label, int* vk_code, const Color4& accent);
bool begin_card(const char* title, const ImVec2& size = ImVec2(0.0f, 0.0f));
void end_card();
void status_pill(const char* text, ImU32 bg_col, ImU32 text_col);
bool pill_button(const char* label, bool selected, const Color4& accent, const ImVec2& size = ImVec2(0.0f, 26.0f));
void info_banner(const char* id, const char* text, ImU32 col);
bool color_edit_row(const char* label, Color4* col);
const char* vk_to_name(int vk);

bool icon_nav_button(Icon icon, const char* label, bool selected, const Color4& accent, float width);
bool hitbox_mannequin(const char* id, bool& head, bool& neck, bool& chest, bool& stomach, const Color4& accent);
bool skin_card(const char* id, const char* name, int kit_id, const char* rarity,
               bool selected, const Color4& rarity_col, const Color4& accent, const ImVec2& size);

} // namespace ritmada::widgets
