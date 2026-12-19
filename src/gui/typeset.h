// Tiny TeX-subset typesetter drawn with ImDrawList (fractions, scripts, roots, vectors, brackets, Greek).
#pragma once
#include "imgui.h"
#include <string>

namespace tex {

struct Size { float w, asc, desc; float h() const { return asc + desc; } };

// Measure a formula for the given font size (pixels).
Size measure(const std::string& tex, float fontSize);
// Draw with the top-left corner at `pos`. Returns the size.
Size draw(ImDrawList* dl, const std::string& tex, ImVec2 pos, float fontSize, ImU32 col);
// Reserve space at the ImGui cursor and draw the formula (centred horizontally in the available width if `center`).
Size widget(const std::string& tex, float fontSize, ImU32 col, bool center = false);

}  // namespace tex
