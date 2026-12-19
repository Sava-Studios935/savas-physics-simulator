#include "glass.h"
#include "app.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace ui {

float animTo(ImGuiID id, float target, float speed) {
    static std::unordered_map<ImGuiID, float> st;
    auto it = st.find(id);
    if (it == st.end()) it = st.emplace(id, target).first;
    float dt = std::min(ImGui::GetIO().DeltaTime, 0.05f);
    float k = 1.0f - std::exp(-speed * dt);
    it->second += (target - it->second) * k;
    if (std::fabs(it->second - target) < 0.002f) it->second = target;
    return it->second;
}

ImU32 mixColor(ImU32 a, ImU32 b, float t) {
    auto ch = [&](int sh) { return (int)(((a >> sh) & 255) * (1 - t) + ((b >> sh) & 255) * t + 0.5f); };
    return IM_COL32(ch(IM_COL32_R_SHIFT), ch(IM_COL32_G_SHIFT), ch(IM_COL32_B_SHIFT), ch(IM_COL32_A_SHIFT));
}

// Quiet paper tone with a faint engineering dot-grid, matching the lab canvases. No motion, no colour blobs:
// the backdrop should read as a work surface, not a decoration.
void drawBackdrop(ImDrawList* dl, ImVec2 a, ImVec2 b) {
    dl->AddRectFilled(a, b, IM_COL32(246, 244, 238, 255));
    float s = dpiScale;
    float step = 26 * s;
    dl->PushClipRect(a, b, true);
    int x0 = (int)(a.x / step), x1 = (int)(b.x / step) + 1;
    int y0 = (int)(a.y / step), y1 = (int)(b.y / step) + 1;
    for (int yi = y0; yi <= y1; yi++)
        for (int xi = x0; xi <= x1; xi++)
            dl->AddCircleFilled(ImVec2(xi * step, yi * step), 1.1f * s, IM_COL32(170, 165, 150, 90), 6);
    dl->PopClipRect();
}

void drawSoftShadow(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, float spread, int alpha) {
    const int N = 4;
    for (int i = N; i >= 1; i--) {
        float e = spread * i / N * 0.4f;
        dl->AddRectFilled(ImVec2(a.x - e * 0.3f, a.y - e * 0.1f + spread * 0.2f), ImVec2(b.x + e * 0.3f, b.y + e * 0.6f + spread * 0.2f), IM_COL32(40, 36, 30, std::max(1, alpha / (2 * (N + 2)))), rounding + e);
    }
}

// Flat instrument card: a single quiet fill, a crisp hairline border that reads ink-grey at rest and
// picks up the part/tool's own colour on hover or when active/selected. No gloss, no moving highlight.
void drawGlass(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, ImU32 tint, float hover, float press, float opacity, bool shadow) {
    float s = dpiScale;
    if (shadow) drawSoftShadow(dl, a, b, rounding, (6 + 4 * hover) * s, (int)((34 + 20 * hover) * opacity));
    ImU32 fill = IM_COL32(252, 251, 247, (int)(255 * opacity));
    if (tint) fill = mixColor(fill, (tint & 0x00FFFFFF) | 0xFF000000, 0.05f + 0.07f * hover);
    if (press > 0.01f) fill = mixColor(fill, IM_COL32(0, 0, 0, 255), 0.06f * press);
    dl->AddRectFilled(a, b, fill, rounding);
    ImU32 ink = IM_COL32(60, 56, 48, (int)(130 * opacity));
    ImU32 bord = tint ? mixColor(ink, (tint & 0x00FFFFFF) | 0xFF000000, 0.35f + 0.5f * hover) : ink;
    dl->AddRect(a, b, bord, rounding, 0, (1.1f + 0.4f * hover) * s);
}

}  // namespace ui
