#include "app.h"
#include "tutorial.h"
#include "platform.h"
#include "shell.h"
#include "glass.h"
#include "imgui_internal.h"
#include <cmath>
#include <vector>
#include <cstdarg>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#endif
#include "font_symbols.inc"
#include "font_ui_regular.inc"
#include "font_ui_semibold.inc"
#include "font_cjk_regular.inc"
#include "font_cjk_bold.inc"
#include "lang.h"
#include "imgui_impl_opengl2.h"

namespace ui {

Fonts fonts;
float dpiScale = 1.0f;
static std::vector<std::pair<int, ImFont*>> g_texFonts;

// Instrument-panel palette: warm paper and ink, with a single restrained slate-teal accent, in place of the
// previous cool blue "glassmorphism" theme.
namespace col {
ImU32 text = rgb(42, 38, 32), textDim = rgb(134, 124, 108), accent = rgb(42, 98, 110), accentSoft = rgb(223, 231, 229),
      panel = rgb(252, 251, 247), bg = rgb(244, 242, 235), border = rgb(214, 207, 192), grid = rgb(231, 226, 212),
      gridMajor = rgb(205, 198, 180), canvas = rgb(251, 249, 242), good = rgb(37, 128, 90), bad = rgb(188, 62, 56),
      warn = rgb(179, 120, 24);
}

static const ImWchar* ranges() {
    static const ImWchar r[] = {0x0020, 0x024F, 0x0370, 0x04FF, 0x2000, 0x23FF, 0x2460, 0x27FF, 0x2900, 0x29FF, 0x2B00, 0x2BFF, 0};
    return r;
}

static float g_fontScale = 1.0f;
static bool g_cjkLoaded = false;
static bool wantCjk() { return lang::current() == lang::ZH; }

void loadFonts(float scale) {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    g_fontScale = scale;
    g_cjkLoaded = wantCjk();
    auto add = [&](const unsigned int* sz, const unsigned char* data, float px, bool bold) -> ImFont* {
        ImFontConfig cfg;
        const bool sharp = settings().sharpText;
        cfg.OversampleH = sharp ? 1 : settings().fontQuality;
        cfg.OversampleV = (!sharp && settings().fontQuality > 2) ? 2 : 1;
        cfg.PixelSnapH = sharp;
        if (sharp) px = std::floor(px * scale + 0.5f) / scale;   // whole-pixel glyph size: no fractional (blurry) rasterisation
        ImFont* f = io.Fonts->AddFontFromMemoryCompressedTTF(data, (int)*sz, px * scale, &cfg, ranges());
        ImFontConfig m;
        m.MergeMode = true;
        m.OversampleH = settings().sharpText ? 1 : 2;
        m.OversampleV = 1;
        m.PixelSnapH = settings().sharpText;
        io.Fonts->AddFontFromMemoryCompressedTTF(font_symbols_compressed_data, (int)font_symbols_compressed_size, px * scale, &m, ranges());
        if (g_cjkLoaded) {  // Chinese: a glyph subset of Noto Sans CJK SC (only the characters used in lang.txt)
            ImFontConfig c;
            c.MergeMode = true;
            c.OversampleH = 1;
            c.OversampleV = 1;
            c.PixelSnapH = false;
            static const ImWchar cr[] = {0x2E80, 0x9FFF, 0xFF00, 0xFFEF, 0};
            if (bold) io.Fonts->AddFontFromMemoryCompressedTTF(font_cjk_bold_compressed_data, (int)font_cjk_bold_compressed_size, px * scale, &c, cr);
            else io.Fonts->AddFontFromMemoryCompressedTTF(font_cjk_regular_compressed_data, (int)font_cjk_regular_compressed_size, px * scale, &c, cr);
        }
        return f;
    };
    fonts.regular = add(&font_ui_regular_compressed_size, font_ui_regular_compressed_data, 16.0f, false);
    fonts.bold = add(&font_ui_semibold_compressed_size, font_ui_semibold_compressed_data, 16.0f, true);
    fonts.small = add(&font_ui_regular_compressed_size, font_ui_regular_compressed_data, 13.5f, false);
    fonts.title = add(&font_ui_semibold_compressed_size, font_ui_semibold_compressed_data, 22.0f, true);
    fonts.big = add(&font_ui_semibold_compressed_size, font_ui_semibold_compressed_data, 34.0f, true);
    io.FontDefault = fonts.regular;
    // Pixel-exact fonts for the formula typesetter: one baked font per size so that glyphs are never rescaled (crisp text).
    {
        static const ImWchar tr[] = {0x0020, 0x007E, 0x00A0, 0x00FF, 0x0370, 0x03FF, 0x2010, 0x2027, 0x2070, 0x209F, 0x2100, 0x214F, 0x2190, 0x21FF, 0x2200, 0x22FF, 0x2300, 0x23FF, 0};
        g_texFonts.clear();
        std::vector<int> sizes;
        for (int s = 8; s <= 24; s++) sizes.push_back(s);
        for (int s = 26; s <= 40; s += 2) sizes.push_back(s);
        for (int s = 44; s <= 96; s += 4) sizes.push_back(s);
        for (int px : sizes) {
            ImFontConfig cfg;
            cfg.OversampleH = px < 20 ? 3 : (px < 40 ? 2 : 1);
            cfg.OversampleV = 1;
            cfg.PixelSnapH = true;
            ImFont* f = io.Fonts->AddFontFromMemoryCompressedTTF(font_ui_regular_compressed_data, (int)font_ui_regular_compressed_size, (float)px, &cfg, tr);
            ImFontConfig m;
            m.MergeMode = true;
            m.OversampleH = cfg.OversampleH;
            m.OversampleV = 1;
            m.PixelSnapH = true;
            io.Fonts->AddFontFromMemoryCompressedTTF(font_symbols_compressed_data, (int)font_symbols_compressed_size, (float)px, &m, tr);
            g_texFonts.push_back({px, f});
        }
    }
    io.Fonts->TexDesiredWidth = 4096;
    io.Fonts->Build();
}

// Call once per frame before ImGui::NewFrame(): rebuilds the font atlas when the language needs (or no longer needs) the CJK glyphs.
static bool g_rescale = false;
void requestRescale() { g_rescale = true; }
bool takeRescale() { bool r = g_rescale; g_rescale = false; return r; }
void syncFonts() {
    if (wantCjk() == g_cjkLoaded) return;
    ImGui_ImplOpenGL2_DestroyFontsTexture();
    loadFonts(g_fontScale);
}

ImFont* texFont(float px, float* bakedSize) {
    int best = 0;
    float bd = 1e9f;
    for (int i = 0; i < (int)g_texFonts.size(); i++) {
        float d = std::fabs(g_texFonts[i].first - px);
        if (d < bd) { bd = d; best = i; }
    }
    if (g_texFonts.empty()) { if (bakedSize) *bakedSize = px; return ImGui::GetFont(); }
    if (bakedSize) *bakedSize = (float)g_texFonts[best].first;
    return g_texFonts[best].second;
}

static ImVec4 C(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }
static ImVec4 CA(ImU32 c, float a) { ImVec4 v = C(c); v.w = a; return v; }

void setupTheme(float scale) {
    dpiScale = scale;
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();
    ImGui::StyleColorsLight(&s);
    s.WindowRounding = 0;
    s.ChildRounding = 6;
    s.FrameRounding = 4;
    s.PopupRounding = 4;
    s.GrabRounding = 3;
    s.ScrollbarRounding = 6;
    s.TabRounding = 4;
    s.FrameBorderSize = 1;
    s.ChildBorderSize = 1;
    s.WindowBorderSize = 0;
    s.PopupBorderSize = 1;
    s.WindowPadding = ImVec2(12, 10);
    s.FramePadding = ImVec2(9, 5);
    s.ItemSpacing = ImVec2(8, 7);
    s.ItemInnerSpacing = ImVec2(6, 5);
    s.ScrollbarSize = 13;
    s.GrabMinSize = 12;
    s.TabBarBorderSize = 0; s.TabBarOverlineSize = 3;
    s.SeparatorTextBorderSize = 1;
    s.ScaleAllSizes(scale);
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = C(col::text);
    c[ImGuiCol_TextDisabled] = C(col::textDim);
    c[ImGuiCol_WindowBg] = C(col::bg);
    c[ImGuiCol_ChildBg] = CA(col::panel, 0.66f);
    c[ImGuiCol_PopupBg] = C(col::panel);
    c[ImGuiCol_Border] = CA(col::border, 0.55f);
    c[ImGuiCol_FrameBg] = ImVec4(0.945f, 0.955f, 0.975f, 1);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.90f, 0.93f, 0.985f, 1);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.86f, 0.90f, 0.98f, 1);
    c[ImGuiCol_TitleBg] = C(col::bg);
    c[ImGuiCol_TitleBgActive] = C(col::bg);
    c[ImGuiCol_MenuBarBg] = C(col::panel);
    c[ImGuiCol_ScrollbarBg] = CA(col::bg, 0.0f);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(0.74f, 0.78f, 0.86f, 1);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.62f, 0.68f, 0.80f, 1);
    c[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.50f, 0.58f, 0.74f, 1);
    c[ImGuiCol_CheckMark] = C(col::accent);
    c[ImGuiCol_SliderGrab] = C(col::accent);
    c[ImGuiCol_SliderGrabActive] = ImVec4(0.12f, 0.36f, 0.82f, 1);
    c[ImGuiCol_Button] = ImVec4(1.0f, 1.0f, 1.0f, 0.62f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.88f, 0.94f, 1.0f, 0.92f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.74f, 0.84f, 0.99f, 0.95f);
    c[ImGuiCol_Header] = ImVec4(0.86f, 0.91f, 0.99f, 1);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.80f, 0.87f, 0.98f, 1);
    c[ImGuiCol_HeaderActive] = ImVec4(0.74f, 0.83f, 0.97f, 1);
    c[ImGuiCol_Separator] = C(col::border);
    c[ImGuiCol_Tab] = ImVec4(0.90f, 0.92f, 0.96f, 1);
    c[ImGuiCol_TabHovered] = ImVec4(0.80f, 0.87f, 0.98f, 1);
    c[ImGuiCol_TabSelected] = ImVec4(0.74f, 0.84f, 0.99f, 1);
    c[ImGuiCol_TabSelectedOverline] = C(col::accent);
    c[ImGuiCol_TabDimmed] = ImVec4(0.90f, 0.92f, 0.96f, 1);
    c[ImGuiCol_TabDimmedSelected] = ImVec4(0.80f, 0.87f, 0.98f, 1);
    c[ImGuiCol_TextSelectedBg] = CA(col::accent, 0.30f);
    c[ImGuiCol_PlotLines] = C(col::accent);
    c[ImGuiCol_TableHeaderBg] = ImVec4(0.93f, 0.95f, 0.98f, 1);
    c[ImGuiCol_TableBorderStrong] = C(col::border);
    c[ImGuiCol_TableBorderLight] = C(col::grid);
}

bool DragD(const char* label, double* v, float speed, double mn, double mx, const char* fmt) {
    ImGui::SetNextItemWidth(-FLT_MIN);
    return ImGui::DragScalar(label, ImGuiDataType_Double, v, speed, &mn, &mx, fmt, ImGuiSliderFlags_AlwaysClamp);
}

bool InputD(const char* label, double* v, const char* fmt) {
    ImGui::SetNextItemWidth(-FLT_MIN);
    return ImGui::InputDouble(label, v, 0, 0, fmt, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
}

void SectionTitle(const char* text) {
    {   // lets the guided tour point at this heading
        ImVec2 a = ImGui::GetCursorScreenPos(), wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        tutorialMark(text, a, ImVec2(a.x + ImGui::GetContentRegionAvail().x, a.y + ImGui::GetTextLineHeight() + 4), wp, ImVec2(wp.x + ws.x, wp.y + ws.y));
    }
    // a small ink tick instead of tinting the whole label: one quiet accent mark, not a wash of colour per heading
    ImVec2 p = ImGui::GetCursorScreenPos();
    float th = ImGui::GetTextLineHeight();
    float tick = 3.0f * dpiScale;
    ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + th * 0.12f), ImVec2(p.x + tick, p.y + th * 0.88f), col::accent);
    ImGui::Indent(tick + 7.0f * dpiScale);
    ImGui::PushFont(fonts.bold);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::Unindent(tick + 7.0f * dpiScale);
    ImGui::Separator();
}

bool PillButton(const char* label, bool active, ImVec2 size) {
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, (active ? 1.6f : 1.1f) * dpiScale);
    if (active) {
        // selected = pale accent tint + solid accent border, text stays ink: a colour flip to white-on-dark
        // reads as a different (disabled-looking) control, not as "this one is picked".
        ImGui::PushStyleColor(ImGuiCol_Button, col::accentSoft);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, col::accentSoft);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, col::accentSoft);
        ImGui::PushStyleColor(ImGuiCol_Border, col::accent);
        ImGui::PushStyleColor(ImGuiCol_Text, col::text);
    } else {
        ImGui::PushStyleColor(ImGuiCol_Border, col::border);
    }
    bool r = ImGui::Button(label, size);
    ImGui::PopStyleColor(active ? 5 : 1);
    ImGui::PopStyleVar();
    { ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize(); tutorialMark(label, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), wp, ImVec2(wp.x + ws.x, wp.y + ws.y), true); }
    return r;
}

bool PillButton(Icon ic, const char* label, bool active, ImVec2 size) {
    float s = dpiScale;
    ImFont* f = fonts.regular;
    ImVec2 tsz = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, label);
    float iw = f->FontSize * 1.15f;
    float padX = ImGui::GetStyle().FramePadding.x, padY = ImGui::GetStyle().FramePadding.y;
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float w = size.x > 0 ? size.x : (size.x < 0 ? avail.x : (padX * 2 + iw + 6 * s + tsz.x));
    float h = size.y > 0 ? size.y : f->FontSize + padY * 2;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    bool clicked = ImGui::InvisibleButton("##pb", ImVec2(w, h));
    ImGui::PopID();
    bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float ht = animTo(ImGui::GetItemID(), hov ? 1.0f : 0.0f);
    ImVec2 a = p, b(p.x + w, p.y + h);
    if (active) {
        // selected = pale accent tint, solid accent border, ink text and icon: stays legible, reads as
        // "chosen" without the text flipping to white (which looked like a different, greyed-out control).
        dl->AddRectFilled(a, b, col::accentSoft, 4 * s);
        dl->AddRect(a, b, col::accent, 4 * s, 0, 1.6f * s);
    } else {
        drawGlass(dl, a, b, 4 * s, 0, ht, ImGui::IsItemActive() ? 1.0f : 0.0f, 1.0f, false);
    }
    ImU32 fg = active ? col::accent : col::text;
    float cw = iw + 6 * s + tsz.x;
    float cx = a.x + (w - cw) * 0.5f;
    drawIcon(dl, ic, ImVec2(cx + iw * 0.5f, a.y + h * 0.5f), iw, fg);
    dl->AddText(f, f->FontSize, ImVec2(cx + iw + 6 * s, a.y + (h - tsz.y) * 0.5f), fg, label);
    { ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize(); tutorialMark(label, a, b, wp, ImVec2(wp.x + ws.x, wp.y + ws.y), true); }
    return clicked;
}

bool ListButton(Icon ic, const char* label, ImVec2 size) {
    float s = dpiScale;
    ImFont* f = fonts.regular;
    float is = f->FontSize * 1.3f;
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float w = size.x > 0 ? size.x : avail.x;
    float h = size.y > 0 ? size.y : is + 14 * s;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    bool clicked = ImGui::InvisibleButton("##lb", ImVec2(w, h));
    ImGui::PopID();
    bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float ht = animTo(ImGui::GetItemID(), hov ? 1.0f : 0.0f);
    ImVec2 a = p, b(p.x + w, p.y + h);
    drawGlass(dl, a, b, 5 * s, col::accent, ht, ImGui::IsItemActive() ? 1.0f : 0.0f, 1.0f, false);
    ImVec2 chipC(a.x + 9 * s + is * 0.5f, a.y + h * 0.5f);
    dl->AddRectFilled(ImVec2(chipC.x - is * 0.5f, chipC.y - is * 0.5f), ImVec2(chipC.x + is * 0.5f, chipC.y + is * 0.5f), col::accentSoft, 3 * s);
    drawIcon(dl, ic, chipC, is * 0.68f, col::accent);
    dl->AddText(f, f->FontSize, ImVec2(a.x + 9 * s + is + 10 * s, a.y + (h - f->FontSize) * 0.5f), col::text, label);
    { ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize(); tutorialMark(label, a, b, wp, ImVec2(wp.x + ws.x, wp.y + ws.y), true); }
    return clicked;
}

void HelpMarker(const char* text) {
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.0f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

void TextDim(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
    ImGui::TextV(fmt, a);
    ImGui::PopStyleColor();
    va_end(a);
}

bool BeginCard(const char* id, ImVec2 size, bool border) {
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10.0f * dpiScale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * dpiScale, 12 * dpiScale));
    ImGuiChildFlags fl = ImGuiChildFlags_AlwaysUseWindowPadding;
    if (border) fl |= ImGuiChildFlags_Borders;
    if (size.y == 0) fl |= ImGuiChildFlags_AutoResizeY;
    bool r = ImGui::BeginChild(id, size, fl);
    return r;
}
void EndCard() {
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
}

std::string num(double v, int sig) {
    if (!std::isfinite(v)) return std::isnan(v) ? "nan" : (v > 0 ? "inf" : "-inf");
    if (std::fabs(v) < 1e-12) return "0";
    char b[64];
    double a = std::fabs(v);
    if (a >= 1e6 || a < 1e-3) std::snprintf(b, sizeof b, "%.*g", sig, v);
    else {
        std::snprintf(b, sizeof b, "%.*g", sig, v);
    }
    return b;
}

bool CopyButton(const char* label, const std::string& text) {
    if (ImGui::SmallButton(label)) {
        ImGui::SetClipboardText(text.c_str());
        return true;
    }
    return false;
}

}  // namespace ui
