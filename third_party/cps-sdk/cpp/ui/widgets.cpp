#include "widgets.hpp"
#include <cps_api.h>
#include <IconsFontAwesome6.h>
#include <imgui_internal.h>
#include <Windows.h>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <utility>
#include <vector>

namespace cps::ui {
namespace {
Theme current_theme;
Fonts loaded_fonts;
float ui_scale = 1;
const char* (*translator)(const char* id, const char* english) = nullptr;

ImFont* add_font(ImGuiIO& io, const std::filesystem::path& file, float size, bool icons,
                 const std::filesystem::path& icon_file, const std::vector<std::filesystem::path>& fallbacks) {
    std::error_code ec;
    if (!std::filesystem::exists(file, ec))
        return nullptr;
    ImFontConfig config;
    config.OversampleH = 2;
    auto font = io.Fonts->AddFontFromFileTTF(file.string().c_str(), size, &config);
    if (font && icons && std::filesystem::exists(icon_file, ec)) {
        ImFontConfig merge;
        merge.MergeMode = true;
        merge.GlyphMinAdvanceX = size * .95f;
        merge.GlyphOffset = {0, size * .05f};
        static const ImWchar ranges[] = {ICON_MIN_FA, ICON_MAX_16_FA, 0};
        io.Fonts->AddFontFromFileTTF(icon_file.string().c_str(), size * .82f, &merge, ranges);
    }
    // Glyphs load as text needs them, so a whole script costs nothing until it shows.
    for (auto& extra : fallbacks)
        if (font && std::filesystem::exists(extra, ec)) {
            ImFontConfig merge;
            merge.MergeMode = true;
            io.Fonts->AddFontFromFileTTF(extra.string().c_str(), size, &merge);
        }
    return font;
}
} // namespace

void arrow(ImDrawList* d, ImVec2 center, float size, bool left, ImU32 color) {
    float h = size * .5f, w = size * .45f;
    if (left)
        d->AddTriangleFilled({center.x - w, center.y}, {center.x + w, center.y - h}, {center.x + w, center.y + h},
                             color);
    else
        d->AddTriangleFilled({center.x + w, center.y}, {center.x - w, center.y - h}, {center.x - w, center.y + h},
                             color);
}

bool edge_tab(const char* id, ImVec2 size, bool point_left, const char* tooltip) {
    auto pos = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton(id, size);
    bool hovered = ImGui::IsItemHovered();
    auto d = ImGui::GetWindowDrawList();
    ImVec2 b{pos.x + size.x, pos.y + size.y};
    d->AddRectFilled(pos, b, hovered ? current_theme.row_hover : current_theme.panel);
    // No left border: that side joins the panel or the screen edge.
    auto edge = current_theme.panel_border;
    d->AddRectFilled({pos.x, pos.y}, {b.x, pos.y + 1}, edge);
    d->AddRectFilled({b.x - 1, pos.y}, b, edge);
    d->AddRectFilled({pos.x, b.y - 1}, b, edge);
    arrow(d, {pos.x + size.x * .5f, pos.y + size.y * .5f}, px(13), point_left,
          hovered ? current_theme.accent_u32() : current_theme.text);
    if (hovered && tooltip && *tooltip) {
        push_font(fonts().body, 20);
        ImGui::SetTooltip("%s", tooltip);
        pop_font();
    }
    return clicked;
}

Theme& theme() {
    return current_theme;
}

Fonts& fonts() {
    return loaded_fonts;
}

float scale() {
    return ui_scale;
}

void set_scale(float s) {
    ui_scale = s;
}

void set_translator(const char* (*translate)(const char* id, const char* english)) {
    translator = translate;
}

const char* localized(const char* id, const char* english) {
    return translator ? translator(id, english) : english;
}

void load_fonts(ImGuiIO& io, const std::filesystem::path& folder, const std::vector<std::filesystem::path>& fallbacks) {
    auto icons = folder / "fa-solid-900.ttf";
    loaded_fonts.body = add_font(io, folder / "BarlowCondensed-Medium.ttf", 26, true, icons, fallbacks);
    loaded_fonts.strong = add_font(io, folder / "BarlowCondensed-SemiBold.ttf", 26, true, icons, fallbacks);
    loaded_fonts.title = add_font(io, folder / "BarlowCondensed-Bold.ttf", 40, false, icons, fallbacks);
    wchar_t windows[MAX_PATH]{};
    GetWindowsDirectoryW(windows, MAX_PATH);
    auto system_fonts = std::filesystem::path(windows) / L"Fonts";
    if (!loaded_fonts.body) {
        loaded_fonts.body = add_font(io, system_fonts / L"bahnschrift.ttf", 26, true, icons, fallbacks);
        if (!loaded_fonts.body)
            loaded_fonts.body = io.Fonts->AddFontDefault();
    }
    if (!loaded_fonts.strong)
        loaded_fonts.strong = loaded_fonts.body;
    if (!loaded_fonts.title)
        loaded_fonts.title = loaded_fonts.strong;
    io.FontDefault = loaded_fonts.body;
}

void apply_style(float s, const std::array<float, 4>& accent) {
    ui_scale = s;
    current_theme.accent = {accent[0], accent[1], accent[2], 1};
    auto& style = ImGui::GetStyle();
    style = ImGuiStyle();
    ImGui::StyleColorsDark(&style);
    style.WindowRounding = 0;
    style.ChildRounding = 0;
    style.FrameRounding = px(2);
    style.GrabRounding = px(2);
    style.PopupRounding = px(3);
    style.ScrollbarRounding = px(2);
    style.WindowBorderSize = 0;
    style.FrameBorderSize = 0;
    style.WindowPadding = {px(18), px(16)};
    style.FramePadding = {px(10), px(6)};
    style.ItemSpacing = {px(10), px(8)};
    style.ItemInnerSpacing = {px(8), px(6)};
    style.ScrollbarSize = px(6);
    style.GrabMinSize = px(10);
    style.FontSizeBase = px(22);
    auto& c = style.Colors;
    auto a = current_theme.accent;
    c[ImGuiCol_WindowBg] = {0, 0, 0, 0};
    c[ImGuiCol_ChildBg] = {0, 0, 0, 0};
    c[ImGuiCol_PopupBg] = {.07f, .075f, .09f, .97f};
    c[ImGuiCol_Text] = {.93f, .94f, .95f, 1};
    c[ImGuiCol_TextDisabled] = {.59f, .61f, .66f, 1};
    c[ImGuiCol_FrameBg] = {.13f, .14f, .17f, .92f};
    c[ImGuiCol_FrameBgHovered] = {.18f, .19f, .23f, .95f};
    c[ImGuiCol_FrameBgActive] = {.2f, .22f, .27f, 1};
    c[ImGuiCol_Button] = {.13f, .14f, .17f, .92f};
    c[ImGuiCol_ButtonHovered] = {.2f, .21f, .26f, .96f};
    c[ImGuiCol_ButtonActive] = {a.x * .6f, a.y * .6f, a.z * .6f, 1};
    c[ImGuiCol_Header] = {a.x * .35f, a.y * .35f, a.z * .35f, .9f};
    c[ImGuiCol_HeaderHovered] = {.2f, .21f, .26f, .95f};
    c[ImGuiCol_HeaderActive] = {a.x * .5f, a.y * .5f, a.z * .5f, 1};
    c[ImGuiCol_CheckMark] = a;
    c[ImGuiCol_SliderGrab] = {.92f, .93f, .95f, 1};
    c[ImGuiCol_SliderGrabActive] = a;
    c[ImGuiCol_ScrollbarBg] = {0, 0, 0, 0};
    c[ImGuiCol_ScrollbarGrab] = {.92f, .93f, .95f, .85f};
    c[ImGuiCol_ScrollbarGrabHovered] = {1, 1, 1, 1};
    c[ImGuiCol_ScrollbarGrabActive] = a;
    c[ImGuiCol_Separator] = {.92f, .93f, .95f, .9f};
    c[ImGuiCol_NavCursor] = a;
    c[ImGuiCol_TextSelectedBg] = {a.x, a.y, a.z, .4f};
    c[ImGuiCol_Border] = {1, 1, 1, .08f};
    c[ImGuiCol_Tab] = {.13f, .14f, .17f, .9f};
    c[ImGuiCol_TabSelected] = {a.x * .45f, a.y * .45f, a.z * .45f, 1};
}

void push_font(ImFont* font, float size) {
    ImGui::PushFont(font, px(size));
}

bool begin_panel(const char* id, ImVec2 pos, ImVec2 size, bool scroll) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoFocusOnAppearing;
    if (!scroll)
        flags |= ImGuiWindowFlags_NoScrollWithMouse;
    bool open = ImGui::Begin(id, nullptr, flags);
    auto d = ImGui::GetWindowDrawList();
    d->AddRectFilled(pos, {pos.x + size.x, pos.y + size.y}, current_theme.panel);
    d->AddRect(pos, {pos.x + size.x, pos.y + size.y}, current_theme.panel_border);
    return open;
}

void end_panel() {
    ImGui::End();
}

void segment_strip(ImVec2 pos, float width, int count, int current, float height) {
    if (count <= 0)
        return;
    auto d = ImGui::GetWindowDrawList();
    float gap = px(5), h = px(height);
    float w = (width - gap * (count - 1)) / count;
    for (int i = 0; i < count; ++i) {
        ImVec2 a{pos.x + i * (w + gap), pos.y}, b{a.x + w, a.y + h};
        d->AddRectFilled(a, b, i == current ? current_theme.accent_u32() : current_theme.track);
    }
}

int segment_picker(const char* id, ImVec2 pos, float width, int count, int current) {
    if (count <= 0)
        return -1;
    float gap = px(5), h = px(5), w = (width - gap * (count - 1)) / count;
    int clicked = -1;
    auto d = ImGui::GetWindowDrawList();
    ImGui::PushID(id);
    for (int i = 0; i < count; ++i) {
        ImVec2 a{pos.x + i * (w + gap), pos.y}, b{a.x + w, a.y + h};
        ImGui::SetCursorScreenPos({a.x, a.y - px(6)});
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("segment", {std::max(w, 1.f), h + px(12)}))
            clicked = i;
        bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        d->AddRectFilled(a, b,
                         i == current ? current_theme.accent_u32()
                         : hovered    ? IM_COL32(200, 204, 214, 220)
                                      : current_theme.track);
    }
    ImGui::PopID();
    return clicked;
}

bool selector(const char* id, const char* label, int& index, int count, float width, bool wheel) {
    return selector_colored(id, label, index, count, width, current_theme.text, wheel);
}

bool selector_colored(const char* id, const char* label, int& index, int count, float width, ImU32 label_color,
                      bool wheel) {
    ImGui::PushID(id);
    bool changed = false;
    auto pos = ImGui::GetCursorScreenPos();
    float h = px(44), arrow_w = px(44);
    auto d = ImGui::GetWindowDrawList();
    if (wheel && count > 1 && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(pos, {pos.x + width, pos.y + h})) {
        // Owning the wheel key stops the list scrolling (checked at the next NewFrame).
        ImGui::SetKeyOwner(ImGuiKey_MouseWheelY, ImGui::GetID("wheel"));
        float notches = ImGui::GetIO().MouseWheel;
        if (notches != 0) {
            index = (index + (notches < 0 ? 1 : count - 1)) % count;
            changed = true;
        }
    }
    // Arrows are mouse-only; navigation uses left/right on the label.
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    ImGui::InvisibleButton("left", {arrow_w, h});
    bool lh = ImGui::IsItemHovered();
    if (ImGui::IsItemClicked() && count > 0) {
        index = (index - 1 + count) % count;
        changed = true;
    }
    ImGui::PopItemFlag();
    ImGui::SameLine(0, 0);
    if (ImGui::InvisibleButton("label", {width - 2 * arrow_w, h}, ImGuiButtonFlags_EnableNav) && count > 0) {
        index = (index + 1) % count;
        changed = true;
    }
    bool focused = ImGui::IsItemFocused() && count > 0;
    if (focused && (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft))) {
        index = (index - 1 + count) % count;
        changed = true;
    }
    if (focused && (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight))) {
        index = (index + 1) % count;
        changed = true;
    }
    ImGui::SameLine(0, 0);
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    ImGui::InvisibleButton("right", {arrow_w, h});
    bool rh = ImGui::IsItemHovered();
    if (ImGui::IsItemClicked() && count > 0) {
        index = (index + 1) % count;
        changed = true;
    }
    ImGui::PopItemFlag();
    arrow(d, {pos.x + arrow_w * .5f, pos.y + h * .48f}, px(20), true,
          lh ? current_theme.accent_u32() : current_theme.text);
    arrow(d, {pos.x + width - arrow_w * .5f, pos.y + h * .48f}, px(20), false,
          rh ? current_theme.accent_u32() : current_theme.text);
    push_font(fonts().strong, 27);
    auto shown = trim_to_width(label, width - 2 * arrow_w - px(12));
    auto size = ImGui::CalcTextSize(shown.c_str());
    d->AddText({pos.x + (width - size.x) * .5f, pos.y + (h - size.y) * .5f - px(3)}, label_color, shown.c_str());
    pop_font();
    segment_strip({pos.x + arrow_w + px(4), pos.y + h - px(2)}, width - 2 * arrow_w - px(8), count, index);
    ImGui::SetCursorScreenPos({pos.x, pos.y + h + px(10)});
    ImGui::Dummy({width, 0});
    ImGui::PopID();
    return changed;
}

bool search_box(const char* id, char* buffer, size_t size, float width) {
    ImGui::PushID(id);
    bool changed = false;
    auto pos = ImGui::GetCursorScreenPos();
    float h = px(46), clear_w = px(96);
    auto d = ImGui::GetWindowDrawList();
    d->AddRectFilled(pos, {pos.x + width, pos.y + h}, IM_COL32(28, 30, 36, 200));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {px(14), (h - px(26)) * .5f});
    push_font(fonts().body, 25);
    ImGui::SetNextItemWidth(width - clear_w);
    changed = ImGui::InputTextWithHint("##search", localized("widgets.search", "Search..."), buffer, size);
    pop_font();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    ImGui::SameLine(0, 0);
    ImGui::SetCursorScreenPos({pos.x + width - clear_w, pos.y});
    if (ImGui::InvisibleButton("clear", {clear_w, h}) && buffer[0]) {
        buffer[0] = 0;
        changed = true;
    }
    bool hovered = ImGui::IsItemHovered();
    push_font(fonts().strong, 26);
    auto t = ImGui::CalcTextSize(localized("widgets.clear", "Clear"));
    d->AddText({pos.x + width - clear_w + (clear_w - t.x) * .5f, pos.y + (h - t.y) * .5f - px(2)},
               hovered ? current_theme.accent_u32() : current_theme.text, localized("widgets.clear", "Clear"));
    pop_font();
    ImGui::SetCursorScreenPos({pos.x, pos.y + h + px(10)});
    ImGui::Dummy({width, 0});
    ImGui::PopID();
    return changed;
}

void rule(float width, float thickness) {
    auto pos = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddRectFilled(pos, {pos.x + width, pos.y + px(thickness)}, current_theme.rule);
    ImGui::Dummy({width, px(thickness) + px(6)});
}

bool wide_button(const char* label, float width, float height, bool primary) {
    if (height <= 0)
        height = px(52);
    auto pos = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton(label, {width, height});
    bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    auto d = ImGui::GetWindowDrawList();
    ImU32 bg = held      ? current_theme.accent_alpha(.55f)
               : hovered ? IM_COL32(52, 56, 68, 230)
               : primary ? current_theme.accent_alpha(.32f)
                         : IM_COL32(30, 32, 39, 215);
    d->AddRectFilled(pos, {pos.x + width, pos.y + height}, bg);
    if (hovered)
        d->AddRect(pos, {pos.x + width, pos.y + height}, current_theme.accent_u32(), 0, 0, px(1.5f));
    push_font(fonts().strong, 26);
    auto text = ImGui::FindRenderedTextEnd(label);
    auto size = ImGui::CalcTextSize(label, text);
    d->AddText({pos.x + (width - size.x) * .5f, pos.y + (height - size.y) * .5f - px(2)}, current_theme.text, label,
               text);
    pop_font();
    return clicked;
}

bool icon_button(const char* id, const char* icon, bool selected, float size, const char* tooltip) {
    auto pos = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton(id, {size, size});
    bool hovered = ImGui::IsItemHovered();
    auto d = ImGui::GetWindowDrawList();
    if (hovered)
        d->AddRectFilled(pos, {pos.x + size, pos.y + size}, IM_COL32(255, 255, 255, 18));
    push_font(fonts().body, size * .5f / scale());
    auto t = ImGui::CalcTextSize(icon);
    d->AddText({pos.x + (size - t.x) * .5f, pos.y + (size - t.y) * .5f},
               selected  ? current_theme.accent_u32()
               : hovered ? IM_COL32(255, 255, 255, 255)
                         : current_theme.text,
               icon);
    pop_font();
    if (hovered && tooltip && *tooltip) {
        push_font(fonts().body, 20);
        ImGui::SetTooltip("%s", tooltip);
        pop_font();
    }
    return clicked;
}

void centered_text(ImDrawList* d, ImVec2 c, ImU32 color, const char* text) {
    ImFont* font = ImGui::GetFont();
    ImFontBaked* baked = ImGui::GetFontBaked();
    float size = ImGui::GetFontSize();
    float k = size / baked->Size, x = 0, x0 = FLT_MAX, y0 = FLT_MAX, x1 = -FLT_MAX, y1 = -FLT_MAX;
    // Glyph boxes round out to whole texels; trim to the first covered texel.
    auto ink = [&](const ImFontGlyph* g) {
        // Read the texture after FindGlyph: baking a new glyph can grow the atlas into a new texture.
        ImVec4 b{g->X0, g->Y0, g->X1, g->Y1};
        ImTextureData* tex = font->OwnerAtlas->TexData;
        if (!tex || !tex->Pixels)
            return b;
        int u = static_cast<int>(std::lround(g->U0 * tex->Width)),
            v = static_cast<int>(std::lround(g->V0 * tex->Height));
        int w = static_cast<int>(std::lround((g->U1 - g->U0) * tex->Width)),
            h = static_cast<int>(std::lround((g->V1 - g->V0) * tex->Height));
        if (w <= 0 || h <= 0)
            return b;
        auto alpha = [&](int px_, int py) {
            auto p = static_cast<const unsigned char*>(tex->GetPixelsAt(u + px_, v + py));
            return (tex->Format == ImTextureFormat_RGBA32 ? p[3] : p[0]) / 255.f;
        };
        auto empty = [&](int n, int m, auto at) {
            for (int i = 0; i < n; ++i) {
                float a = 0;
                for (int j = 0; j < m; ++j)
                    a = std::max(a, at(i, j));
                if (a > 0)
                    return i + 1 - a;
            }
            return 0.f;
        };
        float sx = (b.z - b.x) / w, sy = (b.w - b.y) / h;
        return ImVec4{b.x + sx * empty(w, h, [&](int i, int j) { return alpha(i, j); }),
                      b.y + sy * empty(h, w, [&](int i, int j) { return alpha(j, i); }),
                      b.z - sx * empty(w, h, [&](int i, int j) { return alpha(w - 1 - i, j); }),
                      b.w - sy * empty(h, w, [&](int i, int j) { return alpha(j, h - 1 - i); })};
    };
    for (const char* p = text; *p;) {
        unsigned int cp = 0;
        p += ImTextCharFromUtf8(&cp, p, nullptr);
        auto g = baked->FindGlyph(static_cast<ImWchar>(cp));
        if (g->Visible) {
            auto b = ink(g);
            x0 = std::min(x0, x + b.x * k);
            y0 = std::min(y0, b.y * k);
            x1 = std::max(x1, x + b.z * k);
            y1 = std::max(y1, b.w * k);
        }
        x += g->AdvanceX * k;
    }
    if (x0 > x1)
        return;
    // AddText truncates to whole pixels: round y and shift the quads by the x remainder.
    float left = c.x - (x0 + x1) * .5f, shift = left - std::floor(left);
    int first = d->VtxBuffer.Size;
    d->AddText(font, size, {std::floor(left), std::floor(c.y - (y0 + y1) * .5f + .5f)}, color, text);
    for (int i = first; i < d->VtxBuffer.Size; ++i)
        d->VtxBuffer[i].pos.x += shift;
}

float tracked_text(ImDrawList* d, ImVec2 pos, ImU32 color, const char* text, float tracking) {
    ImFont* font = ImGui::GetFont();
    float size = ImGui::GetFontSize(), x = pos.x;
    for (const char* p = text; *p;) {
        unsigned int cp = 0;
        const char* next = p + ImTextCharFromUtf8(&cp, p, nullptr);
        // Same sub-pixel placement as centered_text, so the gaps stay even.
        if (d) {
            float left = std::floor(x);
            int first = d->VtxBuffer.Size;
            d->AddText(font, size, {left, std::floor(pos.y + .5f)}, color, p, next);
            for (int i = first; i < d->VtxBuffer.Size; ++i)
                d->VtxBuffer[i].pos.x += x - left;
        }
        x += font->CalcTextSizeA(size, FLT_MAX, 0, p, next).x + (*next ? tracking : 0);
        p = next;
    }
    return x;
}

void ribbon(ImDrawList* d, const ImVec2* p, const float* w, int n, ImU32 color, float feather) {
    if (n < 2)
        return;
    d->PrimReserve((n - 1) * 18, n * 4);
    ImVec2 uv = d->_Data->TexUvWhitePixel;
    auto base = d->_VtxCurrentIdx;
    float alpha = static_cast<float>(color >> IM_COL32_A_SHIFT & 0xFF);
    for (int i = 0; i < n; ++i) {
        const ImVec2& a = p[i > 0 ? i - 1 : 0];
        const ImVec2& b = p[i < n - 1 ? i + 1 : n - 1];
        float tx = b.x - a.x, ty = b.y - a.y, len = std::max(1e-4f, std::sqrt(tx * tx + ty * ty)), nx = -ty / len,
              ny = tx / len;
        // Narrower than the feather, the stroke fades instead of thinning further.
        float half = std::max(0.f, (w[i] - feather) * .5f), outer = half + feather;
        ImU32 core = (color & ~IM_COL32_A_MASK) | static_cast<ImU32>(alpha * std::clamp(w[i] / feather, 0.f, 1.f))
                                                      << IM_COL32_A_SHIFT,
              clear = color & ~IM_COL32_A_MASK;
        d->PrimWriteVtx({p[i].x + nx * outer, p[i].y + ny * outer}, uv, clear);
        d->PrimWriteVtx({p[i].x + nx * half, p[i].y + ny * half}, uv, core);
        d->PrimWriteVtx({p[i].x - nx * half, p[i].y - ny * half}, uv, core);
        d->PrimWriteVtx({p[i].x - nx * outer, p[i].y - ny * outer}, uv, clear);
    }
    for (int i = 0; i < n - 1; ++i)
        for (int band = 0; band < 3; ++band) {
            ImDrawIdx v0 = static_cast<ImDrawIdx>(base + i * 4 + band), v1 = static_cast<ImDrawIdx>(v0 + 4);
            d->PrimWriteIdx(v0);
            d->PrimWriteIdx(v0 + 1);
            d->PrimWriteIdx(v1 + 1);
            d->PrimWriteIdx(v0);
            d->PrimWriteIdx(v1 + 1);
            d->PrimWriteIdx(v1);
        }
}

void soft_dot(ImDrawList* d, ImVec2 c, float radius, ImU32 color) {
    constexpr int n = 16;
    d->PrimReserve(n * 3, n + 1);
    ImVec2 uv = d->_Data->TexUvWhitePixel;
    auto base = d->_VtxCurrentIdx;
    d->PrimWriteVtx(c, uv, color);
    for (int i = 0; i < n; ++i) {
        float a = i * 6.2831853f / n;
        d->PrimWriteVtx({c.x + std::cos(a) * radius, c.y + std::sin(a) * radius}, uv, color & ~IM_COL32_A_MASK);
    }
    for (int i = 0; i < n; ++i) {
        d->PrimWriteIdx(static_cast<ImDrawIdx>(base));
        d->PrimWriteIdx(static_cast<ImDrawIdx>(base + 1 + i));
        d->PrimWriteIdx(static_cast<ImDrawIdx>(base + 1 + (i + 1) % n));
    }
}

float keycap_width(const char* key, const char* label) {
    push_font(fonts().strong, 15);
    float box = std::max(px(17), ImGui::CalcTextSize(key).x + px(6));
    pop_font();
    push_font(fonts().strong, 22);
    float width = box + px(6) + ImGui::CalcTextSize(label).x;
    pop_font();
    return width;
}

void keycap(const char* key, const char* label) {
    auto d = ImGui::GetWindowDrawList();
    auto pos = ImGui::GetCursorScreenPos();
    push_font(fonts().strong, 15);
    auto k = ImGui::CalcTextSize(key);
    float box = std::max(px(17), k.x + px(6));
    float y = pos.y + px(6);
    d->AddRectFilled({pos.x, y}, {pos.x + box, y + px(17)}, IM_COL32(236, 238, 242, 235), px(2));
    centered_text(d, {pos.x + box * .5f, y + px(17) * .5f}, IM_COL32(20, 22, 28, 255), key);
    pop_font();
    push_font(fonts().strong, 22);
    d->AddText({pos.x + box + px(6), pos.y + px(2)}, current_theme.text, label);
    pop_font();
    ImGui::Dummy({keycap_width(key, label), px(28)});
}

void pad_glyph(ImDrawList* d, ImVec2 c, float size, uint32_t button, bool ps) {
    // Series X|S: coloured letters, hybrid D-pad. DualSense: grey symbols, four separate arrow pads.
    float r = size * .5f, stroke = std::max(1.5f, size * .065f);
    ImU32 base = IM_COL32(26, 28, 33, 240), edge = IM_COL32(220, 224, 232, 150), ink = IM_COL32(236, 238, 242, 255),
          grey = IM_COL32(204, 208, 216, 255);
    auto label = [&](const char* text, float height, ImVec2 at) {
        push_font(fonts().strong, size * height / scale());
        centered_text(d, at, ink, text);
        pop_font();
    };
    // AddLine shifts both ends half a pixel, which would pull thick symbols off centre.
    auto line = [&](ImVec2 a, ImVec2 b, ImU32 col) {
        d->PathLineTo(a);
        d->PathLineTo(b);
        d->PathStroke(col, 0, stroke);
    };
    // Filled, not stroked: thick line ends aren't antialiased and snap to pixel centres.
    auto bars = [&](float half, float gap) {
        for (int i = -1; i <= 1; ++i)
            d->AddRectFilled({c.x - half, c.y + i * gap - stroke * .5f}, {c.x + half, c.y + i * gap + stroke * .5f},
                             ink, .5f);
    };
    auto disc = [&] {
        d->AddCircleFilled(c, r, base);
        d->AddCircle(c, r - .5f, edge, 0, 1.f);
    };
    // Corner radii: top-left, top-right, bottom-right, bottom-left.
    auto box = [&](float hw, float hh, float tl, float tr, float br, float bl) {
        ImVec2 a{c.x - hw, c.y - hh}, b{c.x + hw, c.y + hh};
        for (int pass = 0; pass < 2; ++pass) {
            d->PathArcToFast({a.x + tl, a.y + tl}, tl, 6, 9);
            d->PathArcToFast({b.x - tr, a.y + tr}, tr, 9, 12);
            d->PathArcToFast({b.x - br, b.y - br}, br, 0, 3);
            d->PathArcToFast({a.x + bl, b.y - bl}, bl, 3, 6);
            if (pass == 0)
                d->PathFillConvex(base);
            else
                d->PathStroke(edge, ImDrawFlags_Closed, 1.f);
        }
    };
    switch (button) {
    case CPS_PAD_A:
    case CPS_PAD_B:
    case CPS_PAD_X:
    case CPS_PAD_Y: {
        disc();
        int i = button == CPS_PAD_A ? 0 : button == CPS_PAD_B ? 1 : button == CPS_PAD_X ? 2 : 3;
        if (!ps) {
            const char* letters[] = {"A", "B", "X", "Y"};
            const ImU32 colors[] = {IM_COL32(110, 200, 60, 255), IM_COL32(235, 64, 52, 255),
                                    IM_COL32(52, 140, 235, 255), IM_COL32(242, 206, 36, 255)};
            push_font(fonts().strong, size * .74f / scale());
            int first = d->VtxBuffer.Size;
            centered_text(d, c, colors[i], letters[i]);
            pop_font();
            // The controller's letters are wider than Barlow Condensed.
            for (int v = first; v < d->VtxBuffer.Size; ++v)
                d->VtxBuffer[v].pos.x = c.x + (d->VtxBuffer[v].pos.x - c.x) * 1.2f;
        } else {
            // The triangle sits on its centroid, as on the DualSense cap.
            if (i == 0) {
                float s = r * .44f;
                line({c.x - s, c.y - s}, {c.x + s, c.y + s}, grey);
                line({c.x - s, c.y + s}, {c.x + s, c.y - s}, grey);
            } else if (i == 1)
                d->AddCircle(c, r * .5f, grey, 0, stroke);
            else if (i == 2) {
                float s = r * .43f;
                d->AddRect({c.x - s, c.y - s}, {c.x + s, c.y + s}, grey, 0, 0, stroke);
            } else {
                float s = r * .55f, h = s * 1.732f, y = c.y + r * .03f;
                d->AddTriangle({c.x, y - h * 2 / 3}, {c.x - s, y + h / 3}, {c.x + s, y + h / 3}, grey, stroke);
            }
        }
        break;
    }
    case CPS_PAD_LB:
    case CPS_PAD_RB: {
        bool left = button == CPS_PAD_LB;
        // Xbox bumpers wrap over the outer shoulder; DualSense L1/R1 are symmetric bars.
        if (ps)
            box(r * 1.22f, r * .62f, r * .55f, r * .55f, r * .16f, r * .16f);
        else
            box(r * 1.2f, r * .66f, left ? r * .6f : r * .28f, left ? r * .28f : r * .6f, r * .2f, r * .2f);
        label(left ? (ps ? "L1" : "LB") : (ps ? "R1" : "RB"), .46f, c);
        break;
    }
    case CPS_PAD_LT:
    case CPS_PAD_RT: {
        bool left = button == CPS_PAD_LT;
        if (ps) {
            box(r * .95f, r * .98f, r * .85f, r * .85f, r * .18f, r * .18f);
            label(left ? "L2" : "R2", .46f, {c.x, c.y + r * .07f});
        } else {
            // The label sits on the trigger shape's centroid.
            box(r * .95f, r * .95f, r * .22f, r * .22f, left ? r * .95f : r * .22f, left ? r * .22f : r * .95f);
            label(left ? "LT" : "RT", .46f, {c.x + (left ? -r : r) * .04f, c.y - r * .04f});
        }
        break;
    }
    case CPS_PAD_BACK:
    case CPS_PAD_START:
        if (ps) {
            // Capsules lean with the touchpad edges.
            float lean = button == CPS_PAD_BACK ? -.24f : .24f, w = r * .58f, l = r * .42f;
            ImVec2 u{std::sin(lean), -std::cos(lean)};
            float a = std::atan2(u.y, u.x);
            for (int pass = 0; pass < 2; ++pass) {
                d->PathArcTo({c.x + u.x * l, c.y + u.y * l}, w, a - IM_PI * .5f, a + IM_PI * .5f);
                d->PathArcTo({c.x - u.x * l, c.y - u.y * l}, w, a + IM_PI * .5f, a + IM_PI * 1.5f);
                if (pass == 0)
                    d->PathFillConvex(base);
                else
                    d->PathStroke(edge, ImDrawFlags_Closed, 1.f);
            }
            if (button == CPS_PAD_BACK) {
                float R = r * .6f;
                ImVec2 o{c.x, c.y + R * .615f};
                for (float deg : {-90.f, -132.f, -48.f}) {
                    float t = deg * IM_PI / 180;
                    ImVec2 v{std::cos(t), std::sin(t)};
                    line({o.x + v.x * R * .42f, o.y + v.y * R * .42f}, {o.x + v.x * R, o.y + v.y * R}, ink);
                }
            } else
                bars(r * .3f, r * .26f);
        } else {
            disc();
            if (button == CPS_PAD_BACK) {
                float w = r * .37f, h = r * .29f, ox = r * .21f, oy = r * .19f, gap = stroke * 1.5f;
                ImVec2 f0{c.x + ox - w, c.y + oy - h}, f1{c.x + ox + w, c.y + oy + h}, b0{c.x - ox - w, c.y - oy - h},
                    b1{c.x - ox + w, c.y - oy + h};
                d->PathLineTo({b1.x, f0.y - gap});
                d->PathLineTo({b1.x, b0.y});
                d->PathLineTo(b0);
                d->PathLineTo({b0.x, b1.y});
                d->PathLineTo({f0.x - gap, b1.y});
                d->PathStroke(ink, 0, stroke);
                d->PathRect(f0, f1);
                d->PathStroke(ink, ImDrawFlags_Closed, stroke);
            } else
                bars(r * .46f, r * .3f);
        }
        break;
    case CPS_PAD_LS:
    case CPS_PAD_RS:
        disc();
        d->AddCircle(c, r * .66f, edge, 0, 1.f);
        label(button == CPS_PAD_LS ? (ps ? "L3" : "LS") : (ps ? "R3" : "RS"), ps ? .42f : .44f, c);
        break;
    default: {
        ImU32 fill = IM_COL32(150, 156, 168, 255), hi = theme().accent_u32();
        auto lit = [&](uint32_t arm) {
            return (button & arm) ? hi : fill;
        };
        if (ps) {
            // A dark rim keeps the pads readable.
            float e = std::max(1.f, size * .035f), a = r * .36f, l = r - e, g = r * .06f, tip = r * .07f, k = r * .12f;
            const std::pair<uint32_t, ImVec2> arms[] = {
                {CPS_PAD_UP, {0, -1}}, {CPS_PAD_DOWN, {0, 1}}, {CPS_PAD_LEFT, {-1, 0}}, {CPS_PAD_RIGHT, {1, 0}}};
            for (auto [arm, v] : arms) {
                ImVec2 n{-v.y, v.x};
                float t = std::atan2(v.y, v.x);
                auto at = [&](float along, float side) {
                    return ImVec2{c.x + v.x * along + n.x * side, c.y + v.y * along + n.y * side};
                };
                // Growing by grow keeps the rim even around the 45 degree taper.
                auto pad = [&](float grow, ImU32 col) {
                    float half = a + grow, reach = l + grow, taper = g - grow * 1.414f, corner = k + grow;
                    d->PathLineTo(at(taper + half, -half));
                    d->PathArcTo(at(reach - corner, corner - half), corner, t - IM_PI * .5f, t);
                    d->PathArcTo(at(reach - corner, half - corner), corner, t, t + IM_PI * .5f);
                    d->PathLineTo(at(taper + half, half));
                    d->PathArcTo(at(g + tip * 1.414f, 0), tip + grow, t + IM_PI * .75f, t + IM_PI * 1.25f);
                    d->PathFillConvex(col);
                };
                pad(e, base);
                pad(0, lit(arm));
                // The printed arrows only resolve at larger sizes.
                if (r >= 20) {
                    float m = l - r * .3f;
                    d->AddTriangleFilled(at(m + r * .08f, 0), at(m - r * .06f, r * .11f), at(m - r * .06f, -r * .11f),
                                         base);
                }
            }
        } else {
            disc();
            float a = r * .33f, l = r * .84f, k = r * .1f;
            d->AddRectFilled({c.x - a, c.y - l}, {c.x + a, c.y + l}, fill, k);
            d->AddRectFilled({c.x - l, c.y - a}, {c.x + l, c.y + a}, fill, k);
            if (button & CPS_PAD_UP)
                d->AddRectFilled({c.x - a, c.y - l}, {c.x + a, c.y - a}, hi, k, ImDrawFlags_RoundCornersTop);
            if (button & CPS_PAD_DOWN)
                d->AddRectFilled({c.x - a, c.y + a}, {c.x + a, c.y + l}, hi, k, ImDrawFlags_RoundCornersBottom);
            if (button & CPS_PAD_LEFT)
                d->AddRectFilled({c.x - l, c.y - a}, {c.x - a, c.y + a}, hi, k, ImDrawFlags_RoundCornersLeft);
            if (button & CPS_PAD_RIGHT)
                d->AddRectFilled({c.x + a, c.y - a}, {c.x + l, c.y + a}, hi, k, ImDrawFlags_RoundCornersRight);
        }
    }
    }
}

float pad_chord(ImDrawList* d, ImVec2 pos, float size, uint32_t mask, bool ps, bool alternatives) {
    float x = pos.x;
    bool first = true;
    const char* joiner = alternatives ? "/" : "+";
    constexpr uint32_t dpad = CPS_PAD_UP | CPS_PAD_DOWN | CPS_PAD_LEFT | CPS_PAD_RIGHT;
    bool whole_dpad = (mask & dpad) == dpad;
    for (uint32_t bit = 1; bit <= CPS_PAD_RIGHT; bit <<= 1) {
        if (!(mask & bit) || (whole_dpad && (bit & dpad) && bit != CPS_PAD_UP))
            continue;
        if (!first) {
            push_font(fonts().strong, size * .6f / scale());
            if (d) {
                d->AddText({x, pos.y + size * .12f}, theme().text, joiner);
            }
            x += ImGui::CalcTextSize(joiner).x + px(3);
            pop_font();
        }
        bool wide = bit == CPS_PAD_LB || bit == CPS_PAD_RB || bit == CPS_PAD_LT || bit == CPS_PAD_RT;
        float w = wide ? size * 1.25f : size;
        if (d) {
            pad_glyph(d, {x + w * .5f, pos.y + size * .5f}, size, whole_dpad && bit == CPS_PAD_UP ? 0 : bit, ps);
        }
        x += w + px(3);
        first = false;
    }
    return x - pos.x;
}

float pad_hint_width(uint32_t mask, const char* label, bool alternatives) {
    float chord = pad_chord(nullptr, {}, px(26), mask, false, alternatives);
    push_font(fonts().strong, 22);
    float width = chord + px(4) + ImGui::CalcTextSize(label).x;
    pop_font();
    return width;
}

void pad_hint(uint32_t mask, const char* label, bool ps, bool alternatives) {
    auto d = ImGui::GetWindowDrawList();
    auto pos = ImGui::GetCursorScreenPos();
    float size = px(26);
    float w = pad_chord(d, {pos.x, pos.y + px(1)}, size, mask, ps, alternatives);
    push_font(fonts().strong, 22);
    d->AddText({pos.x + w + px(4), pos.y + px(2)}, theme().text, label);
    pop_font();
    ImGui::Dummy({pad_hint_width(mask, label, alternatives), px(28)});
}

namespace {
// A Ctrl+click on a slider's track opens its value for typing on the next frame.
ImGuiID value_to_edit = 0;
} // namespace

bool slider_row(const char* label, float* value, float min, float max, const char* format, float width) {
    ImGui::PushID(label);
    auto pos = ImGui::GetCursorScreenPos();
    auto d = ImGui::GetWindowDrawList();
    push_font(fonts().strong, 25);
    char text[48];
    std::snprintf(text, sizeof(text), format, *value);
    auto ts = ImGui::CalcTextSize(text);
    float label_w = ImGui::CalcTextSize(label).x;
    // In narrow panels the slider drops below the label.
    float slider_w = width * .42f;
    float value_width = std::max(ts.x + px(12), px(90));
    bool stacked = px(12) + label_w + px(16) + value_width + px(28) + slider_w > width;
    float h = stacked ? px(70) : px(50),
          text_y = stacked ? pos.y + px(4) : pos.y + (h - ImGui::GetFontSize()) * .5f - px(2);
    if (stacked)
        slider_w = width - px(26);
    float slider_x = stacked ? pos.x + px(12) : pos.x + width - slider_w - px(14);
    float value_right = stacked ? pos.x + width - px(14) : slider_x - px(14);
    ImRect value_box{{value_right - value_width, text_y - px(2)}, {value_right, text_y + ImGui::GetFontSize() + px(2)}};
    auto shown = trim_to_width(label, value_box.Min.x - px(16) - pos.x - px(12));
    d->AddText({pos.x + px(12), text_y}, current_theme.text, shown.c_str());
    bool changed = false;
    auto& context = *ImGui::GetCurrentContext();
    ImGuiID value_id = ImGui::GetID("##value");
    bool editing = ImGui::TempInputIsActive(value_id);
    if (ImGui::ItemAdd(value_box, value_id, &value_box, ImGuiItemFlags_Inputable)) {
        bool hovered = ImGui::ItemHoverable(value_box, value_id, context.LastItemData.ItemFlags);
        bool clicked = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left, ImGuiInputFlags_None, value_id);
        if (!editing && ((clicked && ImGui::GetIO().KeyCtrl) || value_to_edit == value_id)) {
            ImGui::SetKeyOwner(ImGuiKey_MouseLeft, value_id);
            editing = true;
            value_to_edit = 0;
        }
        if (!editing && context.NavActivateId == value_id &&
            (context.NavActivateFlags & ImGuiActivateFlags_PreferInput))
            editing = true;
        if (editing) {
            float before = *value;
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {px(6), px(2)});
            changed =
                ImGui::TempInputScalar(value_box, value_id, "##value", ImGuiDataType_Float, value, format, &min, &max);
            ImGui::PopStyleVar();
            if (!std::isfinite(*value)) {
                *value = before;
                changed = false;
            }
        } else if (hovered) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
            ImGui::SetItemTooltip("Ctrl+click to enter a value.");
        }
    }
    if (!editing)
        d->AddText({value_right - ts.x, text_y}, current_theme.text, text);
    pop_font();
    float slider_y = stacked ? pos.y + px(36) : pos.y, slider_h = h - (slider_y - pos.y);
    ImGui::SetCursorScreenPos({slider_x, slider_y});
    ImGui::InvisibleButton("slider", {slider_w, slider_h});
    if (ImGui::IsItemActivated() && ImGui::GetIO().KeyCtrl)
        value_to_edit = value_id;
    if (ImGui::IsItemHovered() && !ImGui::IsItemActive())
        ImGui::SetItemTooltip("Ctrl+click to enter a value.");
    if (ImGui::IsItemActive() && max > min && value_to_edit != value_id && !ImGui::GetIO().KeyCtrl) {
        float t = std::clamp((ImGui::GetIO().MousePos.x - slider_x) / slider_w, 0.f, 1.f);
        float v = min + t * (max - min);
        if (v != *value) {
            *value = v;
            changed = true;
        }
    }
    if (ImGui::IsItemHovered() && ImGui::GetIO().MouseWheel != 0 && max > min) {
        *value = std::clamp(*value + ImGui::GetIO().MouseWheel * (max - min) / 100.f, min, max);
        changed = true;
    }
    if (ImGui::IsItemFocused() && max > min) {
        float step = (max - min) / (ImGui::GetIO().KeyShift ? 200.f : 50.f);
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft)) {
            *value = std::clamp(*value - step, min, max);
            changed = true;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight)) {
            *value = std::clamp(*value + step, min, max);
            changed = true;
        }
    }
    float t = max > min ? std::clamp((*value - min) / (max - min), 0.f, 1.f) : 0;
    float cy = slider_y + slider_h * .5f;
    d->AddRectFilled({slider_x, cy - px(1.5f)}, {slider_x + slider_w, cy + px(1.5f)}, IM_COL32(236, 238, 242, 230));
    d->AddRectFilled({slider_x + slider_w * t - px(4), cy - px(9)}, {slider_x + slider_w * t + px(4), cy + px(9)},
                     ImGui::IsItemActive() ? current_theme.accent_u32() : IM_COL32(236, 238, 242, 255));
    ImGui::SetCursorScreenPos({pos.x, pos.y + h});
    ImGui::Dummy({width, px(2)});
    ImGui::PopID();
    return changed;
}

namespace {
// Shared: only one picker is open at a time.
float picker_original[3];
std::vector<std::array<float, 3>> recent_colours;
bool open_next_picker = false;

bool colour_picker(const char* label, float* rgba, ImVec2 anchor) {
    bool changed = false;
    // SetNextWindowPos would otherwise apply to whatever window begins next.
    if (!ImGui::IsPopupOpen("picker"))
        return false;
    float w = px(360);
    ImGui::SetNextWindowPos({std::max(px(10), anchor.x - w), anchor.y}, ImGuiCond_Appearing);
    if (!ImGui::BeginPopup("picker", ImGuiWindowFlags_NoMove))
        return false;
    push_font(fonts().strong, 24);
    ImGui::TextUnformatted(label);
    pop_font();
    float c[4] = {rgba[0], rgba[1], rgba[2], 1},
          ref[4] = {picker_original[0], picker_original[1], picker_original[2], 1};
    // Emissive colours go above 1; those show float fields and are not clamped.
    bool hdr = c[0] > 1 || c[1] > 1 || c[2] > 1;
    ImGuiColorEditFlags flags = ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_PickerHueBar |
                                ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_DisplayHSV |
                                ImGuiColorEditFlags_DisplayHex |
                                (hdr ? ImGuiColorEditFlags_HDR | ImGuiColorEditFlags_Float : 0);
    push_font(fonts().body, 20);
    ImGui::SetNextItemWidth(w - px(24));
    if (ImGui::ColorPicker4("##colour", c, flags, ref)) {
        for (int i = 0; i < 3; ++i)
            rgba[i] = c[i];
        changed = true;
    }
    if (!recent_colours.empty()) {
        ImGui::TextDisabled("%s", localized("widgets.recent", "Recent"));
        for (size_t i = 0; i < recent_colours.size(); ++i) {
            auto& r = recent_colours[i];
            ImGui::PushID(static_cast<int>(i));
            if (i)
                ImGui::SameLine(0, px(6));
            if (ImGui::ColorButton("##recent", {r[0], r[1], r[2], 1}, ImGuiColorEditFlags_NoAlpha, {px(30), px(30)})) {
                for (int k = 0; k < 3; ++k)
                    rgba[k] = r[k];
                changed = true;
            }
            ImGui::PopID();
        }
    }
    float half = (w - px(30)) * .5f;
    if (ImGui::Button(localized("widgets.reset", "Reset"), {half, 0})) {
        for (int k = 0; k < 3; ++k)
            rgba[k] = picker_original[k];
        changed = true;
    }
    ImGui::SameLine(0, px(6));
    if (ImGui::Button(localized("widgets.done", "Done"), {half, 0})) {
        std::array<float, 3> v{rgba[0], rgba[1], rgba[2]};
        std::erase(recent_colours, v);
        recent_colours.insert(recent_colours.begin(), v);
        if (recent_colours.size() > 8)
            recent_colours.pop_back();
        ImGui::CloseCurrentPopup();
    }
    pop_font();
    ImGui::EndPopup();
    return changed;
}
} // namespace

void debug_open_colour_picker() {
    open_next_picker = true;
}

bool color_row(const char* label, float* rgba, bool& expanded, float width) {
    ImGui::PushID(label);
    auto pos = ImGui::GetCursorScreenPos();
    float h = px(50);
    auto d = ImGui::GetWindowDrawList();
    ImGui::SetNextItemAllowOverlap();
    if (ImGui::InvisibleButton("row", {width, h}))
        expanded = !expanded;
    bool hovered = ImGui::IsItemHovered();
    if (!expanded && hovered)
        d->AddRectFilled(pos, {pos.x + width, pos.y + h}, IM_COL32(255, 255, 255, 12));
    ImVec2 sw{pos.x + width - px(140), pos.y + px(10)};
    push_font(fonts().strong, 25);
    auto shown = trim_to_width(label, sw.x - px(56) - pos.x - px(12));
    d->AddText({pos.x + px(12), pos.y + (h - ImGui::GetFontSize()) * .5f - px(2)}, current_theme.text, shown.c_str());
    pop_font();
    // The row itself still expands R/G/B sliders.
    ImGui::SetCursorScreenPos({sw.x - px(48), pos.y + px(7)});
    bool open_picker =
        icon_button("open_picker", ICON_FA_PALETTE, false, px(36), localized("widgets.colour_picker", "Colour picker"));
    ImGui::SetCursorScreenPos(sw);
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    if (ImGui::InvisibleButton("swatch", {px(126), h - px(20)}))
        open_picker = true;
    ImGui::PopItemFlag();
    d->AddRectFilled(sw, {sw.x + px(126), sw.y + h - px(20)},
                     ImGui::ColorConvertFloat4ToU32({std::clamp(rgba[0], 0.f, 1.f), std::clamp(rgba[1], 0.f, 1.f),
                                                     std::clamp(rgba[2], 0.f, 1.f), 1}));
    d->AddRect(sw, {sw.x + px(126), sw.y + h - px(20)}, IM_COL32(255, 255, 255, ImGui::IsItemHovered() ? 140 : 50));
    if (std::exchange(open_next_picker, false))
        open_picker = true;
    if (open_picker) {
        for (int i = 0; i < 3; ++i)
            picker_original[i] = rgba[i];
        ImGui::OpenPopup("picker");
    }
    bool changed = colour_picker(label, rgba, {sw.x + px(126), sw.y + h});
    ImGui::SetCursorScreenPos({pos.x, pos.y + h});
    // An item must follow a cursor move, or a last colour row trips ImGui's boundary check.
    if (!expanded)
        ImGui::Dummy({width, 0});
    if (expanded) {
        const char* names[] = {"R", "G", "B"};
        for (int i = 0; i < 3; ++i) {
            float v = rgba[i];
            if (slider_row(names[i], &v, 0, 1, "%.2f", width)) {
                rgba[i] = v;
                changed = true;
            }
        }
        // Outline the expanded block once its real height is known.
        d->AddRect(pos, {pos.x + width, ImGui::GetCursorScreenPos().y + px(4)}, current_theme.accent_u32(), 0, 0,
                   px(2));
        ImGui::Dummy({width, px(8)});
    }
    ImGui::PopID();
    return changed;
}

bool toggle_row(const char* label, bool* value, float width) {
    ImGui::PushID(label);
    auto pos = ImGui::GetCursorScreenPos();
    float h = px(46);
    bool clicked = ImGui::InvisibleButton("toggle", {width, h});
    if (clicked)
        *value = !*value;
    bool hovered = ImGui::IsItemHovered();
    auto d = ImGui::GetWindowDrawList();
    if (hovered)
        d->AddRectFilled(pos, {pos.x + width, pos.y + h}, IM_COL32(255, 255, 255, 12));
    float sw = px(46), sh = px(24);
    ImVec2 a{pos.x + width - sw - px(14), pos.y + (h - sh) * .5f};
    push_font(fonts().strong, 24);
    auto shown = trim_to_width(label, a.x - px(12) - pos.x - px(12));
    d->AddText({pos.x + px(12), pos.y + (h - ImGui::GetFontSize()) * .5f - px(2)}, current_theme.text, shown.c_str());
    pop_font();
    if (hovered && shown != label) {
        push_font(fonts().body, 20);
        ImGui::SetTooltip("%s", label);
        pop_font();
    }
    d->AddRectFilled(a, {a.x + sw, a.y + sh}, *value ? current_theme.accent_u32() : IM_COL32(70, 74, 84, 255),
                     sh * .5f);
    float knob = *value ? a.x + sw - sh * .5f : a.x + sh * .5f;
    d->AddCircleFilled({knob, a.y + sh * .5f}, sh * .5f - px(3), IM_COL32(240, 242, 246, 255));
    ImGui::PopID();
    return clicked;
}

bool dropdown_row(const char* label, int& index, const std::vector<std::string>& items, float width) {
    ImGui::PushID(label);
    auto pos = ImGui::GetCursorScreenPos();
    float h = px(46), box_w = std::min(width * .5f, px(300));
    ImVec2 box{pos.x + width - box_w - px(14), pos.y + px(6)};
    auto d = ImGui::GetWindowDrawList();
    push_font(fonts().strong, 24);
    auto shown = trim_to_width(label, box.x - px(24) - pos.x);
    d->AddText({pos.x + px(12), pos.y + (h - ImGui::GetFontSize()) * .5f - px(2)}, current_theme.text, shown.c_str());
    pop_font();
    bool changed = false;
    ImGui::SetCursorScreenPos(box);
    ImGui::SetNextItemWidth(box_w);
    push_font(fonts().body, 22);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, current_theme.row);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, current_theme.row_hover);
    const char* preview = index >= 0 && index < static_cast<int>(items.size()) ? items[index].c_str() : "";
    if (ImGui::BeginCombo("##dropdown", preview, ImGuiComboFlags_HeightLarge)) {
        for (int i = 0; i < static_cast<int>(items.size()); ++i) {
            bool selected = i == index;
            if (ImGui::Selectable(items[i].c_str(), selected) && !selected) {
                index = i;
                changed = true;
            }
            if (selected)
                ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    ImGui::PopStyleColor(2);
    pop_font();
    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy({width, h});
    ImGui::PopID();
    return changed;
}

void draw_cursor(ImDrawList* d, ImVec2 p, float s) {
    const ImVec2 shape[] = {{0, 0}, {0, 1.1f}, {.3f, .82f}, {.52f, 1.3f}, {.68f, 1.22f}, {.48f, .76f}, {.85f, .76f}};
    ImVec2 pts[7];
    for (int i = 0; i < 7; ++i)
        pts[i] = {p.x + shape[i].x * s, p.y + shape[i].y * s};
    d->AddConcavePolyFilled(pts, 7, IM_COL32(255, 255, 255, 255));
    d->AddPolyline(pts, 7, IM_COL32(10, 10, 14, 255), ImDrawFlags_Closed, std::max(1.f, s * .07f));
}

std::string trim_to_width(const std::string& text, float width) {
    if (ImGui::CalcTextSize(text.c_str()).x <= width)
        return text;
    std::string out = text;
    while (!out.empty() && ImGui::CalcTextSize((out + "...").c_str()).x > width)
        pop_char(out);
    return out + "...";
}

void pop_char(std::string& text) {
    while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80)
        text.pop_back();
    if (!text.empty())
        text.pop_back();
}

void title(const char* word, const char* caption, float width) {
    auto d = ImGui::GetWindowDrawList();
    auto pos = ImGui::GetCursorScreenPos();
    float h = px(116);
    // Modelled on the Stellar Blade logo.
    constexpr float pi = 3.14159265f, slant = .2f, stretch = 1.12f, word_size = 56;
    auto a = theme().accent;
    ImU32 ink = theme().text;
    // From the accent so the bloom follows the user's colour.
    auto bloom = [&](float alpha) {
        return ImGui::ColorConvertFloat4ToU32(
            {a.x + (1 - a.x) * .4f, a.y + (1 - a.y) * .4f, a.z + (1 - a.z) * .4f, alpha});
    };
    push_font(fonts().title, word_size);
    auto b = ImGui::GetFontBaked();
    auto g = b->FindGlyph('H');
    float fs = ImGui::GetFontSize() / b->Size / scale();
    float word_w = ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize(), FLT_MAX, 0, word).x / scale() * stretch,
          cap = (g->Y1 - g->Y0) * fs;
    pop_font();
    // Unscaled units from the composition's top left; shrinks to fit narrow panels.
    float wx = 120, wy = 91, top = wy - cap - 8, bottom = 108, total = wx + word_w + 14,
          k = std::min(1.f, width / px(total)), u = scale() * k;
    float ox = pos.x + (width - px(total) * k) * .5f,
          oy = pos.y + (h - px(8) - px(bottom - top) * k) * .5f - px(top) * k;
    auto at = [&](float x, float y) {
        return ImVec2{ox + x * u, oy + y * u};
    };
    auto warp = [&](int first, auto f) {
        for (int i = first; i < d->VtxBuffer.Size; ++i)
            d->VtxBuffer[i].pos = f(d->VtxBuffer[i].pos);
    };
    // Copies on three rings make the bloom; bold adds a shifted copy.
    auto glowing = [&](ImFont* f, float size, ImVec2 base, const char* t, float track, float r, float alpha,
                       bool bold) {
        push_font(f, size * k);
        auto fb = ImGui::GetFontBaked();
        ImVec2 p{base.x, base.y - fb->Ascent * ImGui::GetFontSize() / fb->Size};
        for (int ring = 1; ring <= 3; ++ring)
            for (int i = 0; i < 12; ++i) {
                float an = (i + ring * .5f) * pi / 6;
                tracked_text(d, {p.x + std::cos(an) * r * ring * u, p.y + std::sin(an) * r * ring * u},
                             bloom(alpha / ring), t, track * u);
            }
        if (bold)
            tracked_text(d, {p.x + .8f * u, p.y}, ink, t, track * u);
        tracked_text(d, p, ink, t, track * u);
        pop_font();
    };
    push_font(fonts().strong, 14 * k);
    float caption_w = tracked_text(nullptr, {0, 0}, 0, caption, 4.5f * u) / u;
    pop_font();
    // Swash: two quarter ellipses round the left and bottom, then a run tapering into the caption.
    ImVec2 tail{wx - 30, top + 3};
    constexpr float e = .55f;
    ImVec2 left{3, 79}, low{70, 101.5f}, under{wx + word_w - caption_w - 7, 101};
    ImVec2 c[10] = {tail, {tail.x - e * (tail.x - left.x), tail.y}, {left.x, left.y - e * (left.y - tail.y)},
                    left, {left.x, left.y + e * (low.y - left.y)},  {low.x - e * (low.x - left.x), low.y},
                    low,  {low.x + (under.x - low.x) / 3, low.y},   {under.x - (under.x - low.x) / 3, under.y},
                    under};
    constexpr int n = 72;
    ImVec2 pts[n];
    float core[n], halo[n];
    for (int i = 0; i < n; ++i) {
        float s = i / (n - 1.f), q = std::min(s * 3, 2.9999f), t = q - std::floor(q), m = 1 - t;
        const ImVec2* p = c + static_cast<int>(q) * 3;
        pts[i] = at(m * m * m * p[0].x + 3 * m * m * t * p[1].x + 3 * m * t * t * p[2].x + t * t * t * p[3].x,
                    m * m * m * p[0].y + 3 * m * m * t * p[1].y + 3 * m * t * t * p[2].y + t * t * t * p[3].y);
        core[i] = 2.2f * u * std::pow(1 - s, .7f) * std::min(1.f, s * 6);
        halo[i] = core[i] + 5 * u * std::min({1.f, s * 8, (1 - s) * 4});
    }
    ribbon(d, pts, halo, n, bloom(.32f), 5 * u);
    ribbon(d, pts, core, n, ink);
    // A fixed seed keeps the dust still between frames.
    unsigned seed = 0x9e3779b9u;
    auto rnd = [&] {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) * (1.f / 16777216);
    };
    for (int i = 0; i < 56; ++i) {
        float t = rnd(), y = wy - cap * (.04f + .92f * rnd()), x = wx + (wy - y) * slant - 3 - std::pow(t, 1.5f) * 84;
        float r = (.45f + .55f * rnd()) * (1.9f - 1.3f * t), alpha = std::pow(1 - t, 1.2f) * (.35f + .65f * rnd());
        soft_dot(d, at(x, y), r * 3.2f * u, bloom(alpha * .45f));
        d->AddCircleFilled(at(x, y), r * u, ImGui::ColorConvertFloat4ToU32({1, 1, 1, alpha}), 8);
    }
    int first = d->VtxBuffer.Size;
    ImVec2 base = at(wx, wy);
    glowing(fonts().title, word_size, base, word, 0, 1.7f, .06f, true);
    warp(first, [&](ImVec2 p) { return ImVec2{base.x + (p.x - base.x) * stretch + (base.y - p.y) * slant, p.y}; });
    glowing(fonts().strong, 14, at(wx + word_w - caption_w, 106), caption, 4.5f, 1, .08f, false);
    ImGui::Dummy({width, h});
}
} // namespace cps::ui
