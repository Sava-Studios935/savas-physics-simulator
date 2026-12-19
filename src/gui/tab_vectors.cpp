// Vector Lab tab: 2D vectors, sums, dot / cross products, projections with typeset working.
#include "app.h"
#include "lang.h"
#include "plotutil.h"
#include "labio.h"
#include "shell.h"
#include "typeset.h"
#include "undo.h"
#include "tutorial.h"
#include <algorithm>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ui {
namespace {

const double RAD = 180.0 / 3.14159265358979323846;

struct V {
    char name[8];
    double x, y;
    bool visible = true, inSum = true;
    ImU32 color;
};

struct Lab {
    std::vector<V> vs;
    PView view;
    bool viewInit = false;
    int p = 0, q = 1;
    double k = 2.0;
    bool snap = true, showSum = true, showPara = true, showProj = true, showComps = false, showAngle = true;
    double mass = 10.0;
    int dragging = -1;
    bool first = true;
    bool treatAsForces = false;
};
Lab L;

std::string n4(double v) {
    char b[48];
    if (std::fabs(v) < 5e-10) return "0";
    std::snprintf(b, sizeof b, "%.4g", v);
    std::string s = b;
    size_t e = s.find('e');
    if (e != std::string::npos) {
        std::string m = s.substr(0, e);
        int ex = std::atoi(s.c_str() + e + 1);
        return m + "\\cdot 10^{" + std::to_string(ex) + "}";
    }
    return s;
}
// number in parentheses if negative
std::string par(double v) {
    std::string s = n4(v);
    if (!s.empty() && s[0] == '-') return "(" + s + ")";
    return s;
}

void addVec(double x, double y) {
    static const ImU32 pal[] = {IM_COL32(47, 107, 230, 255), IM_COL32(220, 80, 60, 255), IM_COL32(30, 150, 85, 255), IM_COL32(150, 80, 200, 255), IM_COL32(232, 140, 20, 255), IM_COL32(0, 150, 160, 255)};
    if (L.vs.size() >= 6) return;
    V v;
    int i = (int)L.vs.size();
    std::snprintf(v.name, sizeof v.name, "%c", 'A' + i);
    v.x = x; v.y = y;
    v.color = pal[i % 6];
    L.vs.push_back(v);
}

double snapv(double v) { return L.snap ? std::round(v * 2) / 2 : v; }


struct P2 { double x, y; };

void arrowW(ImDrawList* dl, P2 a, P2 b, ImU32 c, float th = 3.0f, bool dashed = false) {
    ImVec2 sa = L.view.toScreen(a.x, a.y), sb = L.view.toScreen(b.x, b.y);
    if (dashed) { drawDashedLine(dl, sa, sb, c, th * 0.6f, 7); return; }
    drawArrow(dl, sa, sb, c, th, 11.0f * dpiScale);
}
void labelAt(ImDrawList* dl, P2 p, const std::string& t, ImU32 c, ImVec2 off = ImVec2(8, -18)) {
    ImVec2 s = L.view.toScreen(p.x, p.y);
    ImVec2 ts = ImGui::CalcTextSize(t.c_str());
    ImVec2 q(s.x + off.x, s.y + off.y);
    dl->AddRectFilled(ImVec2(q.x - 3, q.y - 1), ImVec2(q.x + ts.x + 3, q.y + ts.y + 1), IM_COL32(255, 255, 255, 215), 4);
    dl->AddText(q, c, t.c_str());
}

void drawCanvas(ImVec2 size) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##vcanvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
    bool hov = ImGui::IsItemHovered();
    L.view.a = p0;
    L.view.b = ImVec2(p0.x + size.x, p0.y + size.y);
    if (!L.viewInit) {
        L.viewInit = true;
        double h = 9, w = h * size.x / std::max(size.y, 1.0f);
        L.view.fit(-w, w, -h, h);
        double s = std::sqrt(L.view.sx * L.view.sy);
        L.view.sx = L.view.sy = s;
    }
    ImGuiIO& io = ImGui::GetIO();
    // handle dragging of vector tips
    if (hov && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        L.dragging = -1;
        for (size_t i = 0; i < L.vs.size(); i++) {
            if (!L.vs[i].visible) continue;
            ImVec2 tip = L.view.toScreen(L.vs[i].x, L.vs[i].y);
            float dx = tip.x - io.MousePos.x, dy = tip.y - io.MousePos.y;
            if (dx * dx + dy * dy < 14 * 14 * dpiScale * dpiScale) L.dragging = (int)i;
        }
    }
    if (L.dragging >= 0 && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        L.vs[L.dragging].x = snapv(L.view.wx(io.MousePos.x));
        L.vs[L.dragging].y = snapv(L.view.wy(io.MousePos.y));
    }
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) L.dragging = -1;
    {
        double s0 = L.view.sx;
        plotInteract(L.view, hov, true, L.dragging < 0);
        (void)s0;
        double s = std::sqrt(L.view.sx * L.view.sy);
        L.view.sx = L.view.sy = s;
    }
    dl->AddRectFilled(L.view.a, L.view.b, col::canvas, 8);
    drawGrid(dl, L.view);
    dl->PushClipRect(L.view.a, L.view.b, true);

    auto vec = [&](int i) { return P2{L.vs[i].x, L.vs[i].y}; };
    bool okp = L.p < (int)L.vs.size(), okq = L.q < (int)L.vs.size();

    // parallelogram of P and Q
    if (L.showPara && okp && okq) {
        P2 a = vec(L.p), b = vec(L.q);
        ImVec2 o = L.view.toScreen(0, 0), pa = L.view.toScreen(a.x, a.y), pb = L.view.toScreen(b.x, b.y), pab = L.view.toScreen(a.x + b.x, a.y + b.y);
        dl->AddQuadFilled(o, pa, pab, pb, IM_COL32(150, 110, 220, 28));
        drawDashedLine(dl, pa, pab, IM_COL32(120, 120, 140, 160), 1.4f, 6);
        drawDashedLine(dl, pb, pab, IM_COL32(120, 120, 140, 160), 1.4f, 6);
        arrowW(dl, {0, 0}, {a.x + b.x, a.y + b.y}, IM_COL32(35, 35, 45, 255), 3.4f);
        labelAt(dl, {a.x + b.x, a.y + b.y}, std::string(L.vs[L.p].name) + " + " + L.vs[L.q].name, IM_COL32(35, 35, 45, 255));
    }
    // projection of P onto Q
    if (L.showProj && okp && okq) {
        P2 a = vec(L.p), b = vec(L.q);
        double bb = b.x * b.x + b.y * b.y;
        if (bb > 1e-12) {
            double k = (a.x * b.x + a.y * b.y) / bb;
            P2 pr{b.x * k, b.y * k};
            ImU32 c = IM_COL32(232, 140, 20, 255);
            drawDashedLine(dl, L.view.toScreen(a.x, a.y), L.view.toScreen(pr.x, pr.y), IM_COL32(232, 140, 20, 150), 1.4f, 5);
            arrowW(dl, {0, 0}, pr, c, 4.5f);
            labelAt(dl, pr, std::string("proj") + L.vs[L.q].name + " " + L.vs[L.p].name, c, ImVec2(8, 6));
        }
    }
    // tip-to-tail polygon of the checked vectors
    if (L.showSum) {
        P2 cur{0, 0};
        int cnt = 0;
        for (size_t i = 0; i < L.vs.size(); i++)
            if (L.vs[i].visible && L.vs[i].inSum) cnt++;
        if (cnt >= 2) {
            for (size_t i = 0; i < L.vs.size(); i++) {
                if (!L.vs[i].visible || !L.vs[i].inSum) continue;
                P2 nx{cur.x + L.vs[i].x, cur.y + L.vs[i].y};
                if (cur.x != 0 || cur.y != 0) arrowW(dl, cur, nx, (L.vs[i].color & 0x00FFFFFF) | 0x90000000, 2.4f);
                cur = nx;
            }
            arrowW(dl, {0, 0}, cur, IM_COL32(20, 20, 30, 255), 4.0f);
            labelAt(dl, cur, "\xCE\xA3", IM_COL32(20, 20, 30, 255));
        }
    }
    // the vectors themselves
    for (size_t i = 0; i < L.vs.size(); i++) {
        V& v = L.vs[i];
        if (!v.visible) continue;
        arrowW(dl, {0, 0}, {v.x, v.y}, v.color, 3.4f);
        ImVec2 tip = L.view.toScreen(v.x, v.y);
        dl->AddCircle(tip, 8 * dpiScale, v.color, 0, 1.8f);
        char b[64];
        std::snprintf(b, sizeof b, "%s (%s, %s)", v.name, num(v.x, 4).c_str(), num(v.y, 4).c_str());
        labelAt(dl, {v.x, v.y}, b, v.color);
        if (L.showComps && (int)i == L.p) {
            drawDashedLine(dl, L.view.toScreen(0, 0), L.view.toScreen(v.x, 0), IM_COL32(120, 120, 140, 200), 1.6f, 6);
            drawDashedLine(dl, L.view.toScreen(v.x, 0), L.view.toScreen(v.x, v.y), IM_COL32(120, 120, 140, 200), 1.6f, 6);
            labelAt(dl, {v.x * 0.5, 0}, "x = " + num(v.x, 4), col::textDim, ImVec2(-10, 4));
            labelAt(dl, {v.x, v.y * 0.5}, "y = " + num(v.y, 4), col::textDim, ImVec2(6, -8));
        }
    }
    // angle arc between P and Q
    if (L.showAngle && okp && okq) {
        P2 a = vec(L.p), b = vec(L.q);
        double la = std::hypot(a.x, a.y), lb = std::hypot(b.x, b.y);
        if (la > 1e-9 && lb > 1e-9) {
            double a0 = std::atan2(a.y, a.x), a1 = std::atan2(b.y, b.x);
            double d = a1 - a0;
            while (d > 3.14159265358979) d -= 6.28318530717958;
            while (d < -3.14159265358979) d += 6.28318530717958;
            float r = std::min(60.0f * dpiScale, (float)(std::min(la, lb) * L.view.sx * 0.5));
            ImVec2 o = L.view.toScreen(0, 0);
            int n = 32;
            std::vector<ImVec2> pts;
            for (int i = 0; i <= n; i++) {
                double t = a0 + d * i / n;
                pts.push_back(ImVec2(o.x + r * (float)std::cos(t), o.y - r * (float)std::sin(t)));
            }
            dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(60, 60, 80, 220), 0, 1.8f);
            double mid = a0 + d * 0.5;
            char b[32];
            std::snprintf(b, sizeof b, "%.2f\xC2\xB0", std::fabs(d) * RAD);
            ImVec2 tp(o.x + (r + 16 * dpiScale) * (float)std::cos(mid), o.y - (r + 16 * dpiScale) * (float)std::sin(mid));
            dl->AddText(ImVec2(tp.x - 14, tp.y - 8), IM_COL32(60, 60, 80, 255), b);
        }
    }
    dl->PopClipRect();
    dl->AddRect(L.view.a, L.view.b, col::border, 8, 0, 1.5f);
}

void resultLine(const std::string& label, const std::string& tx) {
    ImGui::PushFont(fonts.bold);
    ImGui::TextUnformatted(label.c_str());
    ImGui::PopFont();
    tex::widget(tx, 22.0f * dpiScale, col::text);
    ImGui::Spacing();
}

void operations() {
    if (L.p >= (int)L.vs.size() || L.q >= (int)L.vs.size()) return;
    const V& a = L.vs[L.p];
    const V& b = L.vs[L.q];
    std::string A = std::string("\\vec{") + a.name + "}", B = std::string("\\vec{") + b.name + "}";
    double la = std::hypot(a.x, a.y), lb = std::hypot(b.x, b.y);
    double dot = a.x * b.x + a.y * b.y;
    double cr = a.x * b.y - a.y * b.x;

    resultLine(lang::Tf("Magnitude and direction of {0}", {a.name}),
               "|" + A + "| = \\sqrt{" + par(a.x) + "^{2} + " + par(a.y) + "^{2}} = " + n4(la) + ",\\quad \\theta = \\arctan\\frac{" + n4(a.y) + "}{" + n4(a.x) + "} = " + n4(std::atan2(a.y, a.x) * RAD) + "^{\\circ}");
    resultLine(TR("Sum and difference"),
               A + " + " + B + " = (" + n4(a.x) + " + " + par(b.x) + ",\\; " + n4(a.y) + " + " + par(b.y) + ") = (" + n4(a.x + b.x) + ",\\; " + n4(a.y + b.y) + ")");
    tex::widget(A + " - " + B + " = (" + n4(a.x - b.x) + ",\\; " + n4(a.y - b.y) + ")", 22.0f * dpiScale, col::text);
    ImGui::Spacing();
    resultLine(lang::Tf("Scalar multiple (k = {0})", {n4(L.k)}), "k" + A + " = (" + n4(L.k * a.x) + ",\\; " + n4(L.k * a.y) + "),\\quad |k" + A + "| = " + n4(std::fabs(L.k) * la));
    resultLine(TR("Dot product"),
               A + "\\cdot" + B + " = A_x B_x + A_y B_y = " + n4(a.x) + "\\cdot" + par(b.x) + " + " + n4(a.y) + "\\cdot" + par(b.y) + " = " + n4(dot));
    if (la > 1e-12 && lb > 1e-12) {
        double c = std::clamp(dot / (la * lb), -1.0, 1.0);
        tex::widget("\\cos\\theta = \\frac{" + A + "\\cdot" + B + "}{|" + A + "||" + B + "|} = \\frac{" + n4(dot) + "}{" + n4(la) + "\\cdot" + n4(lb) + "} = " + n4(c) + "\\;\\Rightarrow\\;\\theta = " + n4(std::acos(c) * RAD) + "^{\\circ}", 22.0f * dpiScale, col::text);
        ImGui::Spacing();
        const char* rel = std::fabs(c) > 1 - 1e-9 ? (c > 0 ? TR("parallel, same direction") : TR("parallel, opposite direction")) : std::fabs(c) < 1e-9 ? TR("perpendicular (orthogonal)") : (c > 0 ? TR("acute angle") : TR("obtuse angle"));
        TextDim(TR("They are %s."), rel);
        ImGui::Spacing();
    }
    resultLine(TR("Cross product (z-component)"),
               A + "\\times" + B + " = A_x B_y - A_y B_x = " + n4(a.x) + "\\cdot" + par(b.y) + " - " + par(a.y) + "\\cdot" + par(b.x) + " = " + n4(cr));
    tex::widget("\\text{" + std::string(TR("area of the parallelogram")) + "} = |" + n4(cr) + "| = " + n4(std::fabs(cr)) + ",\\quad \\text{" + std::string(TR("triangle area")) + "} = " + n4(std::fabs(cr) / 2), 20.0f * dpiScale, col::text);
    ImGui::Spacing();
    if (lb > 1e-12) {
        double k = dot / (lb * lb);
        resultLine(lang::Tf("Projection of {0} onto {1}", {a.name, b.name}),
                   "\\mathrm{proj}_{" + B + "}" + A + " = \\frac{" + A + "\\cdot" + B + "}{|" + B + "|^{2}}" + B + " = " + n4(k) + "(" + n4(b.x) + ",\\; " + n4(b.y) + ") = (" + n4(k * b.x) + ",\\; " + n4(k * b.y) + ")");
        tex::widget("\\text{" + std::string(TR("scalar projection")) + "} = \\frac{" + A + "\\cdot" + B + "}{|" + B + "|} = " + n4(dot / lb) + ",\\quad \\text{" + std::string(TR("rejection")) + "} = (" + n4(a.x - k * b.x) + ",\\; " + n4(a.y - k * b.y) + ")", 20.0f * dpiScale, col::text);
        ImGui::Spacing();
    }
    if (la > 1e-12) resultLine(TR("Unit vector"), "\\hat{" + std::string(a.name) + "} = \\frac{" + A + "}{|" + A + "|} = (" + n4(a.x / la) + ",\\; " + n4(a.y / la) + ")");
}

// undo model: the vectors and what they are applied to (not the view)
UndoStack g_undo; bool g_touched = false;
std::string modelText() {
    std::string o;
    for (auto& v : L.vs) o += "vec " + labEnc(v.name) + " " + labLine("", {v.x, v.y, (double)v.visible, (double)v.inSum, (double)(unsigned)v.color}).substr(1);
    o += labLine("vm", {(double)L.p, (double)L.q, L.k});
    return o;
}
void applyModel(const std::string& body) {
    LabText t(body);
    std::vector<V> vs;
    for (auto l : t.all("vec")) {
        if (l->size() < 7) return;
        V v;
        std::snprintf(v.name, sizeof v.name, "%s", labDec((*l)[1]).c_str());
        v.x = std::atof((*l)[2].c_str()); v.y = std::atof((*l)[3].c_str());
        v.visible = std::atoi((*l)[4].c_str()) != 0; v.inSum = std::atoi((*l)[5].c_str()) != 0; v.color = (ImU32)std::strtoul((*l)[6].c_str(), nullptr, 10);
        if (!std::isfinite(v.x) || !std::isfinite(v.y)) return;
        vs.push_back(v);
    }
    if (vs.empty() || vs.size() > 6) return;
    L.vs = vs;
    L.p = std::clamp((int)t.num("vm", 0, 1), 0, (int)vs.size() - 1); L.q = std::clamp((int)t.num("vm", 1, 2), 0, (int)vs.size() - 1);
    L.k = t.num("vm", 2, 3);
    L.dragging = -1;
}

}  // namespace

bool vectorsEdit(EditCmd c, bool run) {
    if (L.first) return false;
    std::string t;
    if (c == EditCmd::Undo) { if (run && g_undo.undo(t)) applyModel(t); return g_undo.canUndo(); }
    if (c == EditCmd::Redo) { if (run && g_undo.redo(t)) applyModel(t); return g_undo.canRedo(); }
    return false;
}

std::string vectorsSnapshot() {
    if (L.first) { L.first = false; addVec(4, 3); addVec(-2, 5); addVec(1, -4); }
    std::string o;
    for (auto& v : L.vs) o += "vec " + labEnc(v.name) + " " + labLine("", {v.x, v.y, (double)v.visible, (double)v.inSum, (double)(unsigned)v.color}).substr(1);
    o += labLine("vopt", {(double)L.p, (double)L.q, L.k, (double)L.snap, (double)L.showSum, (double)L.showPara, (double)L.showProj, (double)L.showComps, (double)L.showAngle, L.mass, (double)L.treatAsForces});
    o += labLine("view", {L.view.cx, L.view.cy, L.view.sx, L.view.sy, (double)L.viewInit});
    return o;
}
bool vectorsRestore(const std::string& body) {
    LabText t(body);
    std::vector<V> vs;
    for (auto l : t.all("vec")) {
        if (l->size() < 7) return false;
        V v;
        std::snprintf(v.name, sizeof v.name, "%s", labDec((*l)[1]).c_str());
        v.x = std::atof((*l)[2].c_str()); v.y = std::atof((*l)[3].c_str());
        v.visible = std::atoi((*l)[4].c_str()) != 0; v.inSum = std::atoi((*l)[5].c_str()) != 0; v.color = (ImU32)std::strtoul((*l)[6].c_str(), nullptr, 10);
        if (!std::isfinite(v.x) || !std::isfinite(v.y)) return false;
        vs.push_back(v);
        if (vs.size() > 6) return false;
    }
    if (vs.empty() || !t.get("vopt")) return false;
    L.first = false;
    L.vs = vs;
    L.p = std::clamp((int)t.num("vopt", 0, 1), 0, (int)vs.size() - 1); L.q = std::clamp((int)t.num("vopt", 1, 2), 0, (int)vs.size() - 1);
    L.k = t.num("vopt", 2, 3); L.snap = t.num("vopt", 1, 4) != 0; L.showSum = t.num("vopt", 1, 5) != 0; L.showPara = t.num("vopt", 1, 6) != 0; L.showProj = t.num("vopt", 1, 7) != 0;
    L.showComps = t.num("vopt", 0, 8) != 0; L.showAngle = t.num("vopt", 1, 9) != 0; L.mass = t.num("vopt", 10, 10); L.treatAsForces = t.num("vopt", 0, 11) != 0;
    double sx = t.num("view", 0, 3), sy = t.num("view", 0, 4);
    if (sx > 0 && sy > 0) { L.view.cx = t.num("view", 0, 1); L.view.cy = t.num("view", 0, 2); L.view.sx = sx; L.view.sy = sy; L.viewInit = t.num("view", 1, 5) != 0; } else L.viewInit = false;
    L.dragging = -1;
    g_undo.started = false;
    return true;
}

void tabVectors() {
    if (L.first) {
        L.first = false;
        addVec(4, 3);
        addVec(-2, 5);
        addVec(1, -4);
    }
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float leftW = std::clamp(avail.x * 0.30f, 360.0f * dpiScale, 470.0f * dpiScale);
    ImGui::BeginChild("##vleft", ImVec2(leftW, avail.y), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    SectionTitle(TR("Vectors"));
    ImGui::TextUnformatted(TR("Drag the circle at the end of a vector on the canvas, or type numbers:"));
    if (ImGui::BeginTable("##vt", 7, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("show", ImGuiTableColumnFlags_WidthFixed, 24 * dpiScale);
        ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthFixed, 26 * dpiScale);
        ImGui::TableSetupColumn("x", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("y", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("mag", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("ang", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("sum", ImGuiTableColumnFlags_WidthFixed, 26 * dpiScale);
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        std::string angHd = std::string(TR("angle")) + " \xC2\xB0";
        const char* hd[] = {"", "", "x", "y", TR("length"), angHd.c_str(), "\xCE\xA3"};
        for (auto h : hd) { ImGui::TableNextColumn(); ImGui::TextDisabled("%s", h); }
        int del = -1;
        for (size_t i = 0; i < L.vs.size(); i++) {
            V& v = L.vs[i];
            ImGui::PushID((int)i);
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Checkbox("##v", &v.visible);
            ImGui::TableNextColumn();
            ImGui::PushStyleColor(ImGuiCol_Text, v.color);
            ImGui::PushFont(fonts.bold);
            if (ImGui::Selectable(v.name, false, 0, ImVec2(0, 0))) del = -2 - (int)i;  // select-for-P marker
            ImGui::PopFont();
            ImGui::PopStyleColor();
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::DragScalar("##x", ImGuiDataType_Double, &v.x, 0.05f, nullptr, nullptr, "%.3g");
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::DragScalar("##y", ImGuiDataType_Double, &v.y, 0.05f, nullptr, nullptr, "%.3g");
            double mag = std::hypot(v.x, v.y), ang = std::atan2(v.y, v.x) * RAD;
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            double m2 = mag;
            if (ImGui::DragScalar("##m", ImGuiDataType_Double, &m2, 0.05f, nullptr, nullptr, "%.4g")) {
                double a = std::atan2(v.y, v.x);
                if (mag < 1e-12) a = 0;
                v.x = m2 * std::cos(a); v.y = m2 * std::sin(a);
            }
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-FLT_MIN);
            double a2 = ang;
            if (ImGui::DragScalar("##a", ImGuiDataType_Double, &a2, 0.5f, nullptr, nullptr, "%.4g")) {
                v.x = mag * std::cos(a2 / RAD); v.y = mag * std::sin(a2 / RAD);
            }
            ImGui::TableNextColumn();
            ImGui::Checkbox("##s", &v.inSum);
            ImGui::PopID();
            if (del <= -2) { L.p = -2 - del; del = -1; }
        }
        ImGui::EndTable();
    }
    if (L.vs.size() < 6 && ImGui::Button(TR("+ Add vector"))) addVec(1, 1);
    if (L.vs.size() > 1) {
        ImGui::SameLine();
        if (ImGui::Button(TR("Remove last"))) { L.vs.pop_back(); L.p = std::min(L.p, (int)L.vs.size() - 1); L.q = std::min(L.q, (int)L.vs.size() - 1); }
    }
    ImGui::Checkbox(TR("Snap dragging to 0.5"), &L.snap);

    ImGui::Spacing();
    SectionTitle(TR("Sum of the checked vectors (\xCE\xA3)"));
    double sx = 0, sy = 0;
    for (auto& v : L.vs) if (v.inSum) { sx += v.x; sy += v.y; }
    ImGui::Text("\xCE\xA3 = (%s, %s)", num(sx, 5).c_str(), num(sy, 5).c_str());
    ImGui::Text("|\xCE\xA3| = %s     direction = %s\xC2\xB0", num(std::hypot(sx, sy), 5).c_str(), num(std::atan2(sy, sx) * RAD, 5).c_str());
    if (std::hypot(sx, sy) < 1e-9) {
        ImGui::PushStyleColor(ImGuiCol_Text, col::good);
        ImGui::TextUnformatted(TR("The sum is zero: these vectors are in equilibrium."));
        ImGui::PopStyleColor();
    } else TextDim(TR("Equilibrant (the vector that balances them): (%s, %s)"), num(-sx, 4).c_str(), num(-sy, 4).c_str());
    ImGui::Checkbox(TR("Treat them as forces (newtons)"), &L.treatAsForces);
    if (L.treatAsForces) {
        ImGui::SetNextItemWidth(160 * dpiScale);
        ImGui::DragScalar("mass (kg)", ImGuiDataType_Double, &L.mass, 0.1f, nullptr, nullptr, "%.3g");
        if (L.mass < 1e-9) L.mass = 1e-9;
        ImGui::Text("a = \xCE\xA3" "F / m = (%s, %s) m/s\xC2\xB2,   |a| = %s m/s\xC2\xB2", num(sx / L.mass, 4).c_str(), num(sy / L.mass, 4).c_str(), num(std::hypot(sx, sy) / L.mass, 4).c_str());
    }
    ImGui::Spacing();
    SectionTitle(TR("Show on canvas"));
    ImGui::Checkbox(TR("Tip-to-tail polygon \xCE\xA3"), &L.showSum);
    ImGui::Checkbox(TR("Parallelogram of P + Q"), &L.showPara);
    ImGui::Checkbox(TR("Projection of P onto Q"), &L.showProj);
    ImGui::Checkbox(TR("Angle between P and Q"), &L.showAngle);
    ImGui::Checkbox(TR("Components of P"), &L.showComps);
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("##vmain", ImVec2(0, avail.y), false);
    float opsH = std::min(avail.y * 0.46f, 430.0f * dpiScale);
    drawCanvas(ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y - opsH - 10));
    BeginCard("##ops", ImVec2(0, opsH), true);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(TR("Operate on"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(70 * dpiScale);
    auto vecCombo = [&](const char* id, int* idx) {
        ImGui::SetNextItemWidth(70 * dpiScale);
        if (ImGui::BeginCombo(id, *idx < (int)L.vs.size() ? L.vs[*idx].name : "?")) {
            for (size_t i = 0; i < L.vs.size(); i++)
                if (ImGui::Selectable(L.vs[i].name, (int)i == *idx)) *idx = (int)i;
            ImGui::EndCombo();
        }
    };
    vecCombo("##p", &L.p);
    ImGui::SameLine();
    ImGui::TextUnformatted(TR("and"));
    ImGui::SameLine();
    vecCombo("##q", &L.q);
    ImGui::SameLine();
    ImGui::TextUnformatted(TR("   scalar k ="));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(90 * dpiScale);
    ImGui::DragScalar("##k", ImGuiDataType_Double, &L.k, 0.05f, nullptr, nullptr, "%.3g");
    ImGui::Separator();
    ImGui::BeginChild("##opsscroll", ImVec2(0, 0), false);
    operations();
    ImGui::EndChild();
    EndCard();
    ImGui::EndChild();
    // undo / redo (one step per finished gesture)
    {
        ImGuiIO& io = ImGui::GetIO();
        if (!g_undo.started) g_undo.reset(modelText());
        if (io.MouseClicked[0]) g_touched = true;
        if (g_touched && !io.MouseDown[0] && !ImGui::IsAnyItemActive()) { g_undo.commit(modelText()); g_touched = false; }
        if (!io.WantTextInput && !tutorialActive() && io.KeyCtrl && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
            if (ImGui::IsKeyPressed(ImGuiKey_Z) && !io.KeyShift) { vectorsEdit(EditCmd::Undo, true); g_touched = false; }
            else if (ImGui::IsKeyPressed(ImGuiKey_Y) || (io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z))) { vectorsEdit(EditCmd::Redo, true); g_touched = false; }
        }
    }
}

}  // namespace ui
