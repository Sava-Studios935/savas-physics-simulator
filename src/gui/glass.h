// Instrument-panel look: a quiet paper/grid backdrop and flat hairline-bordered cards, in the same visual
// language as the graph-paper lab canvases, instead of the glossy animated "glass" look this used to be.
#pragma once
#include "imgui.h"

namespace ui {
// Smoothly moves a stored value (per widget id) towards `target` (frame-rate independent). Returns the current value.
float animTo(ImGuiID id, float target, float speed = 14.0f);
// Flat paper tone with a faint dot grid; draw once per frame behind everything.
void drawBackdrop(ImDrawList* dl, ImVec2 a, ImVec2 b);
// Flat hairline-bordered card. tint = accent colour (0 = neutral), hover/press in 0..1.
void drawGlass(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, ImU32 tint = 0, float hover = 0, float press = 0, float opacity = 1.0f, bool shadow = true);
// Soft drop shadow
void drawSoftShadow(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, float spread, int alpha);
ImU32 mixColor(ImU32 a, ImU32 b, float t);
}  // namespace ui
