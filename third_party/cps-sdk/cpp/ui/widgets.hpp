#pragma once
// Styled after the original Custom Nanosuit System menus.
#include <imgui.h>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace cps::ui {
struct Theme {
    ImVec4 accent{.17f, .42f, .98f, 1};
    ImU32 panel = IM_COL32(16, 18, 23, 214), panel_border = IM_COL32(255, 255, 255, 18),
          row = IM_COL32(34, 37, 44, 200), row_hover = IM_COL32(48, 52, 62, 220);
    ImU32 text = IM_COL32(236, 238, 242, 255), dim = IM_COL32(150, 156, 168, 255), rule = IM_COL32(236, 238, 242, 235),
          track = IM_COL32(110, 114, 124, 170);
    ImU32 error = IM_COL32(255, 112, 92, 255), warning = IM_COL32(240, 190, 80, 255);

    ImU32 accent_u32() const {
        return ImGui::ColorConvertFloat4ToU32(accent);
    }

    ImU32 accent_alpha(float a) const {
        return ImGui::ColorConvertFloat4ToU32({accent.x, accent.y, accent.z, a});
    }
};

Theme& theme();

struct Fonts {
    ImFont* body = nullptr;
    ImFont* strong = nullptr;
    ImFont* title = nullptr;
};

Fonts& fonts();
// Falls back to Windows fonts.
// fallbacks: more fonts merged into each, for glyphs Barlow lacks (a language's script).
void load_fonts(ImGuiIO&, const std::filesystem::path& folder,
                const std::vector<std::filesystem::path>& fallbacks = {});
// The few words these widgets draw themselves go through this; CPS sets its language, plugins keep the English.
void set_translator(const char* (*translate)(const char* id, const char* english));
const char* localized(const char* id, const char* english);
void apply_style(float scale, const std::array<float, 4>& accent);
float scale();
void set_scale(float);

inline float px(float v) {
    return v * scale();
}

void push_font(ImFont*, float size);

inline void pop_font() {
    ImGui::PopFont();
}

bool begin_panel(const char* id, ImVec2 pos, ImVec2 size, bool scroll = false);
void end_panel();
// True when the index changes; wheel steps through entries instead of scrolling.
bool selector(const char* id, const char* label, int& index, int count, float width, bool wheel = false);
// Same selector, with a custom label colour for warnings; arrows retain their usual colours.
bool selector_colored(const char* id, const char* label, int& index, int count, float width, ImU32 label_color,
                      bool wheel = false);
void segment_strip(ImVec2 pos, float width, int count, int current, float height = 4);
// Returns the clicked segment or -1.
int segment_picker(const char* id, ImVec2 pos, float width, int count, int current);
bool search_box(const char* id, char* buffer, size_t size, float width);
void rule(float width, float thickness = 2);
bool wide_button(const char* label, float width, float height = 0, bool primary = false);
bool icon_button(const char* id, const char* icon, bool selected, float size, const char* tooltip);
// Bounding box centred on center; size is the height.
void arrow(ImDrawList*, ImVec2 center, float size, bool left, ImU32 color);
// Open on its left side so it joins whatever is there.
bool edge_tab(const char* id, ImVec2 size, bool point_left, const char* tooltip);
void keycap(const char* key, const char* label);
float keycap_width(const char* key, const char* label);
// Centres the visible ink, not the line box.
void centered_text(ImDrawList*, ImVec2 center, ImU32 color, const char* text);
// Returns the end x; a null draw list only measures.
float tracked_text(ImDrawList*, ImVec2 pos, ImU32 color, const char* text, float tracking);
// Edges fade over feather pixels; a wide feather makes a glow.
void ribbon(ImDrawList*, const ImVec2* points, const float* widths, int count, ImU32 color, float feather = 1);
// Fades to clear at radius.
void soft_dot(ImDrawList*, ImVec2 center, float radius, ImU32 color);
void pad_glyph(ImDrawList*, ImVec2 center, float size, uint32_t button, bool playstation);
// Returns the width used; a null draw list only measures. Alternatives uses "/" instead of "+".
float pad_chord(ImDrawList*, ImVec2 pos, float size, uint32_t mask, bool playstation, bool alternatives = false);
void pad_hint(uint32_t mask, const char* label, bool playstation, bool alternatives = false);
float pad_hint_width(uint32_t mask, const char* label, bool alternatives = false);
// Ctrl+click the displayed number for keyboard entry, clamped to min/max.
bool slider_row(const char* label, float* value, float min, float max, const char* format, float width);
bool color_row(const char* label, float* rgba, bool& expanded, float width);
// For preview captures: the next colour row opens its picker.
void debug_open_colour_picker();
bool toggle_row(const char* label, bool* value, float width);
// A row with a label and the picked item; a click opens the list. Returns true when index changes.
bool dropdown_row(const char* label, int& index, const std::vector<std::string>& items, float width);
void draw_cursor(ImDrawList*, ImVec2 pos, float size);
// A panel title styled after the Stellar Blade logo, with a small caption under its end.
void title(const char* word, const char* caption, float width);
std::string trim_to_width(const std::string& text, float width);
// Removes the last UTF-8 character, not just its last byte.
void pop_char(std::string& text);
} // namespace cps::ui
