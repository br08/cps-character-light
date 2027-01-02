#pragma once
#include <imgui.h>
#include <cmath>

namespace cps::ui {
// Compact Dear ImGui layout with the same bounded keyboard entry as slider_row.
inline bool slider_float(const char* label, float* value, float minimum, float maximum, const char* format = "%.2f",
                         ImGuiSliderFlags flags = 0) {
    float previous = *value;
    bool changed = ImGui::SliderFloat(label, value, minimum, maximum, format,
                                      (flags & ~ImGuiSliderFlags_NoInput) | ImGuiSliderFlags_AlwaysClamp);
    if (!std::isfinite(*value)) {
        *value = previous;
        changed = false;
    }
    if (ImGui::IsItemHovered())
        ImGui::SetItemTooltip("Ctrl+click to enter a value.");
    return changed;
}
} // namespace cps::ui
