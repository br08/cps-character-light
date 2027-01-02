#pragma once
// Points this DLL's ImGui and widgets at the menu's; call it at the top of every draw callback.
#include "widgets.hpp"
#include <cps_api.h>
#include <imgui.h>
#include <cstring>

namespace cps::ui {
// False when CPS was built with another Dear ImGui; draw nothing then.
inline bool adopt(const cps_ui* ui) {
    if (!ui || !ui->imgui_version || std::strcmp(ui->imgui_version, IMGUI_VERSION) != 0)
        return false;
    void *alloc = nullptr, *free = nullptr, *user = nullptr;
    ui->imgui_allocators(&alloc, &free, &user);
    ImGui::SetAllocatorFunctions(reinterpret_cast<ImGuiMemAllocFunc>(alloc), reinterpret_cast<ImGuiMemFreeFunc>(free),
                                 user);
    ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ui->imgui_context()));
    auto color = [&](uint32_t which) {
        return ui->theme_color(which);
    };
    auto& t = theme();
    t.accent = ImGui::ColorConvertU32ToFloat4(color(CPS_COLOR_ACCENT));
    t.panel = color(CPS_COLOR_PANEL);
    t.panel_border = color(CPS_COLOR_PANEL_BORDER);
    t.row = color(CPS_COLOR_ROW);
    t.row_hover = color(CPS_COLOR_ROW_HOVER);
    t.text = color(CPS_COLOR_TEXT);
    t.dim = color(CPS_COLOR_DIM);
    t.rule = color(CPS_COLOR_RULE);
    t.track = color(CPS_COLOR_TRACK);
    t.error = color(CPS_COLOR_ERROR);
    t.warning = color(CPS_COLOR_WARNING);
    auto& f = fonts();
    f.body = static_cast<ImFont*>(ui->imgui_font(CPS_FONT_BODY));
    f.strong = static_cast<ImFont*>(ui->imgui_font(CPS_FONT_STRONG));
    f.title = static_cast<ImFont*>(ui->imgui_font(CPS_FONT_TITLE));
    set_scale(ui->scale());
    return true;
}
} // namespace cps::ui
