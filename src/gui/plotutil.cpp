#include "plotutil.h"
#include "app.h"
#include "tutorial.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ui {

void PView::fit(double x0, double x1, double y0, double y1) {
    float w = std::max(10.0f, b.x - a.x), h = std::max(10.0f, b.y - a.y);
    if (x1 - x0 < 1e-12) { x0 -= 1; x1 += 1; }
    if (y1 - y0 < 1e-12) { y0 -= 1; y1 += 1; }
    cx = 0.5 * (x0 + x1);
    cy = 0.5 * (y0 + y1);
    sx = w / (x1 - x0);
    sy = h / (y1 - y0);
}

double niceStep(double raw) {
    if (!(raw > 0) || !std::isfinite(raw)) return 1;
    double e = std::pow(10.0, std::floor(std::log10(raw)));
    double f = raw / e;
    double n = f < 1.5 ? 1 : f < 3.5 ? 2 : f < 7.5 ? 5 : 10;
    return n * e;
}

std::string tickLabel(double v, double step) {
    if (std::fabs(v) < step * 1e-6) return "0";
    char b[48];
    double a = std::fabs(v);
    if (a >= 1e6 || a < 1e-4) {
        std::snprintf(b, sizeof b, "%.3g", v);
        return b;
    }
    int dec = 0;
    if (step < 1) dec = (int)std::ceil(-std::log10(step) - 1e-9);
    if (dec > 8) dec = 8;
    std::snprintf(b, sizeof b, "%.*f", dec, v);
    return b;
}

static bool g_keyPanned = false;
bool plotKeyPanned() { return g_keyPanned; }

bool plotInteract(PView& v, bool hovered, bool lockAspect, bool panLeft) {
    ImGuiIO& io = ImGui::GetIO();
    bool changed = false;
    g_keyPanned = false;
    tutorialMarkCanvas(v.a, v.b);
    if (hovered && !tutorialActive() && !io.WantTextInput && !io.KeyCtrl && !io.KeyAlt && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        // keyboard camera (same keys as the Physics Sandbox): WASD / arrows pan, Q E or - + zoom, Shift = faster
        double dt = std::min(io.DeltaTime, 0.05f);
        double step = 520.0 * dt * (io.KeyShift ? 3.0 : 1.0);   // pixels per frame
        double dx = 0, dy = 0;
        if (ImGui::IsKeyDown(ImGuiKey_A) || ImGui::IsKeyDown(ImGuiKey_LeftArrow)) dx -= step;
        if (ImGui::IsKeyDown(ImGuiKey_D) || ImGui::IsKeyDown(ImGuiKey_RightArrow)) dx += step;
        if (ImGui::IsKeyDown(ImGuiKey_W) || ImGui::IsKeyDown(ImGuiKey_UpArrow)) dy += step;
        if (ImGui::IsKeyDown(ImGuiKey_S) || ImGui::IsKeyDown(ImGuiKey_DownArrow)) dy -= step;
        if (dx != 0 || dy != 0) { v.cx += dx / v.sx; v.cy += dy / v.sy; changed = g_keyPanned = true; }
        double z = 1.0;
        if (ImGui::IsKeyDown(ImGuiKey_E) || ImGui::IsKeyDown(ImGuiKey_Equal) || ImGui::IsKeyDown(ImGuiKey_KeypadAdd)) z *= std::pow(2.2, dt);
        if (ImGui::IsKeyDown(ImGuiKey_Q) || ImGui::IsKeyDown(ImGuiKey_Minus) || ImGui::IsKeyDown(ImGuiKey_KeypadSubtract)) z /= std::pow(2.2, dt);
        if (z != 1.0) { v.sx *= z; v.sy *= z; changed = true; }
    }
    if (hovered) {
        if (io.MouseWheel != 0) {
            double f = std::pow(1.15, io.MouseWheel);
            double mx = v.wx(io.MousePos.x), my = v.wy(io.MousePos.y);
            bool zx = !io.KeyCtrl || lockAspect, zy = !io.KeyShift || lockAspect;
            if (zx) v.sx *= f;
            if (zy) v.sy *= f;
            if (lockAspect) { double s = std::sqrt(v.sx * v.sy); v.sx = v.sy = s; }
            if (zx) v.cx = mx - (io.MousePos.x - v.mid().x) / v.sx;
            if (zy) v.cy = my + (io.MousePos.y - v.mid().y) / v.sy;
            changed = true;
        }
        if ((panLeft && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 2)) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 2) || ImGui::IsMouseDragging(ImGuiMouseButton_Right, 2)) {
            v.cx -= io.MouseDelta.x / v.sx;
            v.cy += io.MouseDelta.y / v.sy;
            changed = true;
        }
    }
    return changed;
}

void drawGrid(ImDrawList* dl, const PView& v, bool labels, bool axes) {
    dl->PushClipRect(v.a, v.b, true);
    double x0 = v.xmin(), x1 = v.xmax(), y0 = v.ymin(), y1 = v.ymax();
    float em = ImGui::GetFontSize();
    double stepX = niceStep(90.0 * dpiScale / v.sx), stepY = niceStep(60.0 * dpiScale / v.sy);
    for (int pass = 0; pass < 2; pass++) {
        // pass 0: minor, pass 1: major
        double sX = pass ? stepX : stepX / 5, sY = pass ? stepY : stepY / 5;
        if (sX * v.sx < 6) sX = stepX;
        ImU32 c = pass ? col::gridMajor : col::grid;
        for (double x = std::ceil(x0 / sX) * sX; x <= x1; x += sX) {
            if (!pass && std::fabs(std::fmod(std::fabs(x) / stepX + 1e-9, 1.0)) < 1e-6) continue;
            float px = v.toScreen(x, 0).x;
            dl->AddLine(ImVec2(px, v.a.y), ImVec2(px, v.b.y), c, 1);
        }
        for (double y = std::ceil(y0 / sY) * sY; y <= y1; y += sY) {
            if (!pass && std::fabs(std::fmod(std::fabs(y) / stepY + 1e-9, 1.0)) < 1e-6) continue;
            float py = v.toScreen(0, y).y;
            dl->AddLine(ImVec2(v.a.x, py), ImVec2(v.b.x, py), c, 1);
        }
    }
    ImVec2 o = v.toScreen(0, 0);
    ImU32 axc = IM_COL32(90, 100, 120, 255);
    if (axes) {
        if (o.y >= v.a.y && o.y <= v.b.y) dl->AddLine(ImVec2(v.a.x, o.y), ImVec2(v.b.x, o.y), axc, 1.6f);
        if (o.x >= v.a.x && o.x <= v.b.x) dl->AddLine(ImVec2(o.x, v.a.y), ImVec2(o.x, v.b.y), axc, 1.6f);
    }
    if (labels) {
        ImFont* f = fonts.small ? fonts.small : ImGui::GetFont();
        float fs = f->FontSize;
        float ly = std::clamp(o.y + 3, v.a.y + 2, v.b.y - fs - 2);
        float lx = std::clamp(o.x + 4, v.a.x + 2, v.b.x - 40.0f);
        for (double x = std::ceil(x0 / stepX) * stepX; x <= x1; x += stepX) {
            if (std::fabs(x) < stepX * 1e-6) continue;
            std::string s = tickLabel(x, stepX);
            float px = v.toScreen(x, 0).x;
            dl->AddText(f, fs, ImVec2(px + 3, ly), IM_COL32(100, 110, 130, 255), s.c_str());
        }
        for (double y = std::ceil(y0 / stepY) * stepY; y <= y1; y += stepY) {
            if (std::fabs(y) < stepY * 1e-6) continue;
            std::string s = tickLabel(y, stepY);
            float py = v.toScreen(0, y).y;
            dl->AddText(f, fs, ImVec2(lx, py - fs - 1), IM_COL32(100, 110, 130, 255), s.c_str());
        }
        (void)em;
    }
    dl->PopClipRect();
}

void drawArrow(ImDrawList* dl, ImVec2 from, ImVec2 to, ImU32 col, float th, float head) {
    float dx = to.x - from.x, dy = to.y - from.y;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1.0f) return;
    float ux = dx / len, uy = dy / len;
    head = std::min(head, len * 0.7f);
    ImVec2 base(to.x - ux * head, to.y - uy * head);
    dl->AddLine(from, base, col, th);
    ImVec2 l(base.x - uy * head * 0.45f, base.y + ux * head * 0.45f), r(base.x + uy * head * 0.45f, base.y - ux * head * 0.45f);
    dl->AddTriangleFilled(to, l, r, col);
}

void drawDashedLine(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float th, float dash) {
    float dx = b.x - a.x, dy = b.y - a.y;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1) return;
    int n = (int)(len / dash);
    for (int i = 0; i < n; i += 2) {
        float t0 = i * dash / len, t1 = std::min(1.0f, (i + 1) * dash / len);
        dl->AddLine(ImVec2(a.x + dx * t0, a.y + dy * t0), ImVec2(a.x + dx * t1, a.y + dy * t1), col, th);
    }
}

}  // namespace ui
