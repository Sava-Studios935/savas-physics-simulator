// Small helpers shared by the lab tabs (optics, acoustics, space, nuclear).
#pragma once
#include "app.h"
#include "lang.h"
#include "plotutil.h"
#include "tutorial.h"
#include "typeset.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace ui {
namespace lab {

constexpr double PI = 3.14159265358979323846;
inline float S(float v) { return v * dpiScale; }
inline ImVec2 operator_plus(ImVec2 a, ImVec2 b) { return ImVec2(a.x + b.x, a.y + b.y); }

inline std::string fmt(const char* f, ...) {
    char b[256];
    va_list a;
    va_start(a, f);
    std::vsnprintf(b, sizeof b, f, a);
    va_end(a);
    return b;
}
// Slider with a translated label above it. Returns true when changed.
inline bool slider(const char* labelKey, double* v, double mn, double mx, const char* f = "%.2f", bool log = false) {
    ImGui::TextUnformatted(TR(labelKey));
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::PushID(labelKey);
    bool r = ImGui::SliderScalar("##s", ImGuiDataType_Double, v, &mn, &mx, f, log ? ImGuiSliderFlags_Logarithmic : 0);
    ImGui::PopID();
    return r;
}
// Two panes: controls on the left, canvas on the right. Returns false if the canvas is not visible.
inline void beginLeft(float frac = 0.30f, float mn = 330, float mx = 440) {
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float w = std::clamp(avail.x * frac, S(mn), S(mx));
    ImGui::BeginChild("##left", ImVec2(w, avail.y), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
}
inline void endLeft() { ImGui::EndChild(); ImGui::SameLine(); }
// Canvas: fills the rest. Fills v.a / v.b. Returns hovered state; remember to call endCanvas().
inline bool beginCanvas(PView& v, ImU32 bg) {
    ImVec2 avail = ImGui::GetContentRegionAvail();
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::BeginChild("##canvas", avail, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    ImVec2 a = ImGui::GetCursorScreenPos();
    v.a = a;
    v.b = ImVec2(a.x + avail.x, a.y + avail.y);
    tutorialMarkCanvas(v.a, v.b);
    ImGui::InvisibleButton("##cv", avail, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
    ImGui::GetWindowDrawList()->AddRectFilled(v.a, v.b, bg);
    return ImGui::IsItemHovered();
}
inline void endCanvas() { ImGui::EndChild(); }

inline ImU32 withAlpha(ImU32 c, int a) { return (c & 0x00FFFFFF) | ((ImU32)std::clamp(a, 0, 255) << 24); }
// glowing dot
inline void glowDot(ImDrawList* dl, ImVec2 p, float r, ImU32 c) {
    for (int i = 3; i >= 1; i--) dl->AddCircleFilled(p, r * (0.6f + 0.7f * i), withAlpha(c, 28 + (3 - i) * 8), 20);
    dl->AddCircleFilled(p, r, c, 16);
    dl->AddCircleFilled(p, r * 0.45f, IM_COL32(255, 255, 255, 230), 12);
}
inline ImU32 wavelengthColor(double nm) {   // approximate visible spectrum
    double r = 0, g = 0, b = 0;
    if (nm >= 380 && nm < 440) { r = -(nm - 440) / 60; b = 1; }
    else if (nm < 490) { g = (nm - 440) / 50; b = 1; }
    else if (nm < 510) { g = 1; b = -(nm - 510) / 20; }
    else if (nm < 580) { r = (nm - 510) / 70; g = 1; }
    else if (nm < 645) { r = 1; g = -(nm - 645) / 65; }
    else if (nm <= 780) r = 1;
    return IM_COL32((int)(255 * std::pow(r, 0.8)), (int)(255 * std::pow(g, 0.8)), (int)(255 * std::pow(b, 0.8)), 255);
}
inline void label(ImDrawList* dl, ImVec2 p, const std::string& s, ImU32 c, bool bg = false) {
    if (bg) {
        ImVec2 sz = ImGui::CalcTextSize(s.c_str());
        dl->AddRectFilled(ImVec2(p.x - 3, p.y - 1), ImVec2(p.x + sz.x + 3, p.y + sz.y + 1), IM_COL32(255, 255, 255, 190), 3);
    }
    dl->AddText(p, c, s.c_str());
}
// A small read-out row: "name  value"
inline void row(const char* nameKey, const std::string& value, ImU32 c = 0) {
    ImGui::TextUnformatted(TR(nameKey));
    ImGui::SameLine(ImGui::GetContentRegionAvail().x * 0.52f);
    if (c) ImGui::PushStyleColor(ImGuiCol_Text, c);
    ImGui::TextUnformatted(value.c_str());
    if (c) ImGui::PopStyleColor();
}
inline void note(const char* key) {
    ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
    ImGui::TextWrapped("%s", TR(key));
    ImGui::PopStyleColor();
}
// Guide entry: bold heading with a dimmer explanation underneath (used for "what does what" lists).
inline void guideItem(const char* head, const char* body) {
    ImGui::PushFont(fonts.bold); ImGui::TextWrapped("%s", TR(head)); ImGui::PopFont();
    ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
    ImGui::TextWrapped("%s", TR(body));
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, S(3)));
}
inline void formula(const char* tex, float px = 20) { tex::widget(tex, px * dpiScale, col::text, false); }

}  // namespace lab

// Sandbox modes of the labs (implemented in tab_optics_sb.cpp etc.)
void opticsSandboxPanel();
void opticsSandboxCanvas(PView& v, bool hov);
void acousticsSandboxPanel();
void acousticsSandboxCanvas(PView& v, bool hov);
void nuclearSandboxPanel();
void nuclearSandboxCanvas(PView& v, bool hov);
}  // namespace ui

// ---- tiny OpenGL texture (used for smooth wave-field images)
#include <GLFW/glfw3.h>
#include <cstdint>
namespace ui { namespace lab {
struct GlTex {
    unsigned id = 0;
    int w = 0, h = 0;
    bool nearest = false;     // crisp cells instead of smooth interpolation
    void upload(int W, int H, const uint32_t* rgba) {
        if (!id) { glGenTextures(1, &id); glBindTexture(GL_TEXTURE_2D, id); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, nearest ? GL_NEAREST : GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F); }
        glBindTexture(GL_TEXTURE_2D, id);
        if (W != w || H != h) { glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba); w = W; h = H; }
        else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    ImTextureID tex() const { return (ImTextureID)(intptr_t)id; }
};
}}
