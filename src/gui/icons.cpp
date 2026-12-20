#include "icons.h"
#include <cmath>
#include <initializer_list>
#include <algorithm>

namespace ui {

static const float PI = 3.14159265f;

void drawIcon(ImDrawList* dl, Icon ic, ImVec2 c, float size, ImU32 col) {
    const float u = size / 24.0f;                // design grid 24x24
    const float th = std::max(1.5f, 1.8f * u);   // stroke thickness
    auto P = [&](float x, float y) { return ImVec2(c.x + (x - 12) * u, c.y + (y - 12) * u); };
    auto line = [&](float x1, float y1, float x2, float y2) { dl->AddLine(P(x1, y1), P(x2, y2), col, th); };
    auto circ = [&](float x, float y, float r) { dl->AddCircle(P(x, y), r * u, col, 32, th); };
    auto disc = [&](float x, float y, float r) { dl->AddCircleFilled(P(x, y), r * u, col, 24); };
    auto poly = [&](std::initializer_list<ImVec2> pts, bool closed = false) {
        ImVec2 tmp[32];
        int n = 0;
        for (auto& p : pts) tmp[n++] = P(p.x, p.y);
        dl->AddPolyline(tmp, n, col, closed ? ImDrawFlags_Closed : 0, th);
    };
    auto tri = [&](float x1, float y1, float x2, float y2, float x3, float y3) { dl->AddTriangleFilled(P(x1, y1), P(x2, y2), P(x3, y3), col); };
    switch (ic) {
        case Icon::Home:
            poly({{3, 11}, {12, 3}, {21, 11}});
            poly({{5.5f, 10}, {5.5f, 20}, {18.5f, 20}, {18.5f, 10}});
            poly({{10, 20}, {10, 14}, {14, 14}, {14, 20}});
            break;
        case Icon::Sandbox:  // ball on a ramp
            poly({{3, 20}, {21, 20}, {3, 8}}, true);
            disc(15.5f, 8.5f, 2.6f);
            line(18.5f, 6, 21.5f, 3.5f);
            break;
        case Icon::Formulas:  // f(x)
            poly({{9, 4}, {7, 4}, {6, 6}, {5.5f, 20}});
            line(3.5f, 10, 10, 10);
            line(13, 11, 20, 20);
            line(20, 11, 13, 20);
            break;
        case Icon::Solver:  // sigma
            poly({{19, 5}, {5, 5}, {12, 12}, {5, 19}, {19, 19}});
            break;
        case Icon::Grapher:
            line(4, 3, 4, 20);
            line(4, 20, 21, 20);
            poly({{6, 16}, {9, 9}, {12, 14}, {15, 6}, {19, 11}});
            break;
        case Icon::Vectors:
            line(4, 20, 18, 6);
            tri(21, 3, 12.5f, 6.5f, 17.5f, 11.5f);
            line(4, 20, 14, 20);
            break;
        case Icon::Optics:  // lens + rays
            dl->PathClear();
            for (int i = 0; i <= 16; i++) { float a = -1.0f + 2.0f * i / 16; dl->PathLineTo(P(12 + 3.4f * std::cos(a * 1.1f) * (1 - 0.0f), 12 + 8.5f * a)); }
            dl->PathStroke(col, 0, th);
            line(2, 8, 10, 8);
            line(2, 16, 10, 16);
            line(14, 9.5f, 22, 13);
            line(14, 14.5f, 22, 12);
            break;
        case Icon::Space:  // planet with ring
            disc(12, 12, 5);
            dl->AddEllipse(P(12, 12), ImVec2(10.5f * u, 3.6f * u), col, -0.45f, 40, th);
            break;
        case Icon::Nuclear:
            disc(12, 12, 2);
            for (int k = 0; k < 3; k++) dl->AddEllipse(P(12, 12), ImVec2(9.5f * u, 3.8f * u), col, k * PI / 3, 40, th * 0.85f);
            break;
        case Icon::Quantum: {  // wave packet
            dl->PathClear();
            for (int i = 0; i <= 28; i++) { float x = -1.0f + 2.0f * i / 28; float y = std::exp(-x * x * 3.0f) * std::cos(x * 11.0f); dl->PathLineTo(P(12 + x * 9.5f, 12 - y * 7.5f)); }
            dl->PathStroke(col, 0, th);
            line(2.5f, 20, 21.5f, 20);
            break;
        }
        case Icon::Acoustics:  // speaker + waves
            poly({{3, 9}, {7, 9}, {12, 5}, {12, 19}, {7, 15}, {3, 15}}, true);
            dl->PathClear();
            dl->PathArcTo(P(12, 12), 5 * u, -0.9f, 0.9f, 12);
            dl->PathStroke(col, 0, th);
            dl->PathArcTo(P(12, 12), 9 * u, -0.9f, 0.9f, 12);
            dl->PathStroke(col, 0, th);
            break;
        case Icon::Gear: {
            dl->AddCircle(P(12, 12), 3.2f * u, col, 20, th);
            for (int k = 0; k < 8; k++) {
                float a = k * PI / 4;
                dl->AddLine(P(12 + 6.6f * std::cos(a), 12 + 6.6f * std::sin(a)), P(12 + 9.2f * std::cos(a), 12 + 9.2f * std::sin(a)), col, th * 1.6f);
            }
            dl->AddCircle(P(12, 12), 6.6f * u, col, 28, th);
            break;
        }
        case Icon::Minimize: line(5, 12, 19, 12); break;
        case Icon::Close: line(6, 6, 18, 18); line(18, 6, 6, 18); break;
        case Icon::Plus: line(12, 4, 12, 20); line(4, 12, 20, 12); break;
        case Icon::Folder:
            poly({{3, 7}, {3, 19}, {21, 19}, {21, 9}, {11, 9}, {9, 6}, {3, 6}}, true);
            break;
        case Icon::Clock:
            circ(12, 12, 9);
            poly({{12, 6}, {12, 12}, {16, 14}});
            break;
        case Icon::Save:
            poly({{4, 4}, {17, 4}, {20, 7}, {20, 20}, {4, 20}}, true);
            poly({{8, 4}, {8, 9}, {15, 9}, {15, 4}});
            poly({{8, 20}, {8, 14}, {16, 14}, {16, 20}});
            break;
        case Icon::Book:
            poly({{12, 6}, {5, 4}, {3, 5}, {3, 19}, {5, 18}, {12, 20}, {19, 18}, {21, 19}, {21, 5}, {19, 4}, {12, 6}, {12, 20}});
            break;
        case Icon::Info:
            circ(12, 12, 9);
            disc(12, 7.8f, 1.2f);
            line(12, 11, 12, 17);
            break;
        case Icon::Undo:
            poly({{9, 6}, {4, 11}, {9, 16}});
            poly({{4, 11}, {14, 11}, {20, 14}, {20, 19}});
            break;
        case Icon::Redo:
            poly({{15, 6}, {20, 11}, {15, 16}});
            poly({{20, 11}, {10, 11}, {4, 14}, {4, 19}});
            break;
        case Icon::Play: tri(7, 4, 7, 20, 20, 12); break;
        case Icon::Pause:
            dl->AddRectFilled(P(6, 4), P(10, 20), col, 1);
            dl->AddRectFilled(P(14, 4), P(18, 20), col, 1);
            break;
        case Icon::Step: tri(5, 4, 5, 20, 15, 12); dl->AddRectFilled(P(17, 4), P(20, 20), col, 1); break;
        case Icon::Reset:
            dl->PathClear();
            dl->PathArcTo(P(12, 12), 8 * u, -2.2f, 3.6f, 24);
            dl->PathStroke(col, 0, th);
            tri(2.5f, 6, 9.5f, 5, 6, 11.5f);
            break;
        case Icon::Ramp: poly({{3, 20}, {21, 20}, {21, 7}}, true); circ(8, 14, 2.2f); break;
        case Icon::Lever:  // see-saw beam tilted on a triangular fulcrum, weight on the high end
            tri(12, 13, 7, 21, 17, 21);
            line(3.5f, 16.5f, 20.5f, 9.5f);
            disc(4.5f, 17, 2.4f);
            break;
        case Icon::Collision: {  // two bodies meeting, impact burst where they touch
            circ(6.7f, 12.5f, 4.2f);
            circ(17.8f, 12.5f, 4.2f);
            float bx = 12.25f, by = 12.5f;
            for (int k = 0; k < 4; k++) {
                float a = k * PI / 2 + PI / 4;
                line(bx + 0.8f * std::cos(a), by + 0.8f * std::sin(a), bx + 2.3f * std::cos(a), by + 2.3f * std::sin(a));
            }
            break;
        }
        case Icon::Pendulum:
            line(12, 3, 17, 15);
            disc(18, 17.5f, 3);
            line(6, 3, 18, 3);
            break;
        case Icon::Circuit:
            poly({{4, 8}, {4, 18}, {20, 18}, {20, 8}});
            poly({{4, 8}, {8, 8}, {9, 5}, {11, 11}, {13, 5}, {15, 11}, {16, 8}, {20, 8}});
            break;
        case Icon::Blank:
            poly({{6, 3}, {14, 3}, {19, 8}, {19, 21}, {6, 21}}, true);
            poly({{14, 3}, {14, 8}, {19, 8}});
            break;
        case Icon::Fit:   // four corner brackets: fit-to-view
            poly({{3, 9}, {3, 3}, {9, 3}});
            poly({{15, 3}, {21, 3}, {21, 9}});
            poly({{21, 15}, {21, 21}, {15, 21}});
            poly({{9, 21}, {3, 21}, {3, 15}});
            break;
        case Icon::OptRay: line(3, 18, 14, 9); tri(14, 9, 9.5f, 9.5f, 13.2f, 13.6f); line(14, 9, 21, 9); break;
        case Icon::OptBeam: for (int k = 0; k < 3; k++) line(3, 7 + 5 * k, 19, 7 + 5 * k); tri(21.5f, 12, 17, 9, 17, 15); break;
        case Icon::OptFan: disc(4, 12, 1.8f); line(4, 12, 21, 4); line(4, 12, 21, 12); line(4, 12, 21, 20); break;
        case Icon::OptPoint: disc(12, 12, 2.2f); for (int k = 0; k < 8; k++) { float a = k * PI / 4; line(12 + 5 * std::cos(a), 12 + 5 * std::sin(a), 12 + 9 * std::cos(a), 12 + 9 * std::sin(a)); } break;
        case Icon::OptMirror: line(6, 20, 18, 4); line(18, 4, 21, 4); for (int k = 0; k < 4; k++) line(7.5f + 3 * k - 0.0f, 17.5f - 4 * k + 0.0f, 5 + 3 * k, 19 - 4 * k + 2.5f); break;
        case Icon::OptCurved: dl->PathClear(); for (int i = 0; i <= 14; i++) { float a = -1.0f + 2.0f * i / 14; dl->PathLineTo(P(11 + 7 * (1 - a * a), 12 + 9 * a)); } dl->PathStroke(col, 0, th); line(2, 8, 11, 8); line(2, 16, 11, 16); tri(11, 8, 8, 6.2f, 8, 9.8f); tri(11, 16, 8, 14.2f, 8, 17.8f); break;   // concave: the hollow faces the light
        case Icon::OptConvexM: dl->PathClear(); for (int i = 0; i <= 14; i++) { float a = -1.0f + 2.0f * i / 14; dl->PathLineTo(P(18 - 7 * (1 - a * a), 12 + 9 * a)); } dl->PathStroke(col, 0, th); line(2, 8, 12.3f, 8); line(2, 16, 12.3f, 16); tri(12.3f, 8, 9.3f, 6.2f, 9.3f, 9.8f); tri(12.3f, 16, 9.3f, 14.2f, 9.3f, 17.8f); break;   // convex: the bulge faces the light (mirror image of the concave icon)
        case Icon::OptConcave: poly({{5, 4}, {9.5f, 4}, {8, 8}}); dl->PathClear(); dl->PathLineTo(P(6.5f, 4)); dl->PathBezierQuadraticCurveTo(P(11, 12), P(6.5f, 20), 20); dl->PathStroke(col, 0, th); dl->PathClear(); dl->PathLineTo(P(17.5f, 4)); dl->PathBezierQuadraticCurveTo(P(13, 12), P(17.5f, 20), 20); dl->PathStroke(col, 0, th); line(6.5f, 4, 17.5f, 4); line(6.5f, 20, 17.5f, 20); break;
        case Icon::OptLens: dl->PathClear(); dl->PathLineTo(P(12, 3)); dl->PathBezierQuadraticCurveTo(P(20, 12), P(12, 21), 20); dl->PathBezierQuadraticCurveTo(P(4, 12), P(12, 3), 20); dl->PathStroke(col, ImDrawFlags_Closed, th); break;
        case Icon::OptScreen: line(17, 3, 17, 21); for (int k = 0; k < 5; k++) line(17, 5 + 4 * k, 20.5f, 3 + 4 * k); line(3, 12, 15, 12); tri(15, 12, 11.5f, 9.8f, 11.5f, 14.2f); break;
        case Icon::OptSplitter: line(5, 19, 19, 5); line(2, 12, 12, 12); line(12, 12, 21, 12); line(12, 12, 12, 21); break;
        case Icon::OptPrism: poly({{12, 4}, {21, 19}, {3, 19}}, true); line(1, 15, 8.5f, 12.5f); line(14.5f, 12, 22, 8); line(15.5f, 13.5f, 22, 13); line(16.5f, 15, 22, 18); break;
        case Icon::OptBall: circ(12, 12, 8); line(2, 9, 6, 10); line(2.5f, 14, 7, 13); break;
        case Icon::OptTelescope: dl->PathClear(); dl->PathLineTo(P(7, 5)); dl->PathBezierQuadraticCurveTo(P(12, 12), P(7, 19), 14); dl->PathBezierQuadraticCurveTo(P(2, 12), P(7, 5), 14); dl->PathStroke(col, ImDrawFlags_Closed, th); dl->PathClear(); dl->PathLineTo(P(16, 9)); dl->PathBezierQuadraticCurveTo(P(19, 12), P(16, 15), 12); dl->PathBezierQuadraticCurveTo(P(13, 12), P(16, 9), 12); dl->PathStroke(col, ImDrawFlags_Closed, th); line(1, 12, 4.5f, 12); line(10, 12, 13, 12); line(19, 12, 23, 12); break;
        case Icon::OptPeriscope: poly({{3, 5}, {3, 19}}); line(3, 5, 11, 5); line(13, 19, 21, 19); line(5, 5, 5, 5); line(8, 3, 14, 9); line(10, 21, 16, 15); line(12, 7, 12, 17); line(3, 5, 12, 5); break;
        case Icon::OptTIR: poly({{3, 6}, {21, 6}, {21, 19}, {3, 19}}, true); poly({{3, 10}, {10, 19}, {17, 10}}); tri(17, 10, 14, 10.2f, 16.3f, 12.4f); break;
        case Icon::OptCorner: poly({{4, 4}, {4, 20}, {20, 20}}); line(4, 4, 4, 4); line(1.5f, 15, 12, 15); line(12, 15, 12, 5.5f); tri(12, 5.5f, 10, 9, 14, 9); break;
        case Icon::OptFibre: dl->PathClear(); dl->PathLineTo(P(2, 16)); dl->PathBezierCubicCurveTo(P(9, 16), P(8, 6), P(15, 6), 20); dl->PathLineTo(P(22, 6)); dl->PathStroke(col, 0, th); dl->PathClear(); dl->PathLineTo(P(2, 20)); dl->PathBezierCubicCurveTo(P(12, 20), P(11, 10), P(22, 10), 20); dl->PathStroke(col, 0, th); break;
        case Icon::OptMagnifier: circ(10, 10, 6.5f); line(14.8f, 14.8f, 21, 21); line(7, 8, 9.5f, 5.8f); break;
        case Icon::Trash:
            poly({{5, 7}, {19, 7}});
            poly({{9, 7}, {9, 4}, {15, 4}, {15, 7}});
            poly({{7, 7}, {8, 20}, {16, 20}, {17, 7}});
            break;
        case Icon::Copy:
            poly({{9, 9}, {20, 9}, {20, 20}, {9, 20}}, true);
            poly({{15, 9}, {15, 4}, {4, 4}, {4, 15}, {9, 15}});
            break;
        case Icon::Check: poly({{4, 12}, {10, 18}, {20, 6}}); break;
        case Icon::Explosion:
            poly({{12, 1.5f}, {14.2f, 8}, {20.5f, 5}, {16.5f, 10.5f}, {22.5f, 13}, {15.5f, 14.5f}, {18, 21}, {12, 16.5f}, {6, 21}, {8.5f, 14.5f}, {1.5f, 13}, {7.5f, 10.5f}, {3.5f, 5}, {9.8f, 8}}, true);
            break;
        case Icon::Help:
            circ(12, 12, 9);
            poly({{9, 9.5f}, {10, 7.5f}, {12.5f, 7}, {14.5f, 8.5f}, {14.5f, 10.5f}, {12, 12.5f}, {12, 14}});
            disc(12, 17, 1.1f);
            break;
        case Icon::Magnet: {  // horseshoe magnet, pole caps striped N/S
            dl->PathClear();
            dl->PathArcTo(P(12, 13), 7.3f * u, 0, PI, 20);
            dl->PathStroke(col, 0, th);
            dl->PathClear();
            dl->PathArcTo(P(12, 13), 4.0f * u, 0, PI, 20);
            dl->PathStroke(col, 0, th);
            line(4.7f, 13, 4.7f, 5.5f);
            line(19.3f, 13, 19.3f, 5.5f);
            line(8, 13, 8, 5.5f);
            line(16, 13, 16, 5.5f);
            poly({{4.7f, 5.5f}, {8, 5.5f}, {8, 9.2f}, {4.7f, 9.2f}}, true);
            poly({{16, 5.5f}, {19.3f, 5.5f}, {19.3f, 9.2f}, {16, 9.2f}}, true);
            line(4.7f, 9.2f, 8, 9.2f);
            line(16, 9.2f, 19.3f, 9.2f);
            break;
        }
    }
}

void drawTile(ImDrawList* dl, Icon ic, ImVec2 c, float size, ImU32 bg, ImU32 fg) {
    dl->AddRectFilled(ImVec2(c.x - size / 2, c.y - size / 2), ImVec2(c.x + size / 2, c.y + size / 2), bg, size * 0.14f);
    drawIcon(dl, ic, c, size * 0.56f, fg);
}

bool IconButton(const char* id, Icon ic, float size, ImU32 fg, ImU32 hoverBg, const char* tooltip, bool active) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton(id, ImVec2(size, size));
    bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (hov || active) dl->AddRectFilled(p, ImVec2(p.x + size, p.y + size), active && !hov ? (hoverBg & 0x00FFFFFF) | 0x80000000 : hoverBg, size * 0.25f);
    drawIcon(dl, ic, ImVec2(p.x + size / 2, p.y + size / 2), size * 0.58f, fg);
    if (tooltip && hov) ImGui::SetTooltip("%s", tooltip);
    return clicked;
}

}  // namespace ui
