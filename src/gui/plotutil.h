// Shared 2D plotting helpers (view transform, grid with nice ticks, pan/zoom interaction).
#pragma once
#include "imgui.h"
#include <string>

namespace ui {

struct PView {
    double cx = 0, cy = 0;    // world coordinates at the centre of the plot rectangle
    double sx = 40, sy = 40;  // pixels per world unit
    ImVec2 a, b;              // plot rectangle in screen space (set by beginPlot / setRect)

    ImVec2 mid() const { return ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); }
    ImVec2 toScreen(double x, double y) const { return ImVec2((float)(mid().x + (x - cx) * sx), (float)(mid().y - (y - cy) * sy)); }
    double wx(float px) const { return cx + (px - mid().x) / sx; }
    double wy(float py) const { return cy - (py - mid().y) / sy; }
    double xmin() const { return wx(a.x); }
    double xmax() const { return wx(b.x); }
    double ymin() const { return wy(b.y); }
    double ymax() const { return wy(a.y); }
    void fit(double x0, double x1, double y0, double y1);
};

double niceStep(double raw);
std::string tickLabel(double v, double step);

// Pan with left/middle drag, zoom with the wheel (about the cursor). Shift = x only, Ctrl = y only.
// Returns true while the view is being changed.
bool plotInteract(PView& v, bool hovered, bool lockAspect = false, bool panLeft = true);
bool plotKeyPanned();   // true if the last plotInteract() call moved the view with the keyboard
void drawGrid(ImDrawList* dl, const PView& v, bool labels = true, bool axes = true);
void drawArrow(ImDrawList* dl, ImVec2 from, ImVec2 to, ImU32 col, float thickness = 2.0f, float head = 9.0f);
void drawDashedLine(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float thickness = 1.0f, float dash = 6.0f);

}  // namespace ui
