// Optics sandbox: place light sources, mirrors, lenses, prisms, glass blocks, balls, screens and beam splitters anywhere,
// drag and rotate them, and watch exact (non-paraxial) ray tracing: Snell, total internal reflection, Fresnel, dispersion.
#include "labkit.h"
#include "../phys/raytrace.h"
#include "labio.h"
#include <cstdlib>
#include "shell.h"
#include "undo.h"
#include "app.h"
#include "tutorial.h"
#include <set>

namespace ui {
namespace {
using namespace lab;
using namespace phys::rt;

struct SB {
    std::vector<Source> srcs;
    std::vector<Element> els;
    int selKind = 0, sel = -1;       // selKind: 1 source, 2 element
    int drag = 0;                    // 1 move, 2 rotate
    Options opt;
    bool init = false, showTable = true, showGrid = true, showNormals = false;
    Result res;
    std::set<int> ms, me;            // all selected sources / elements (sel/selKind = the primary one: inspector + rotate handle)
    UndoStack undo;
    std::vector<Source> clipS; std::vector<Element> clipE;
    bool band = false; ImVec2 bandA{0, 0};
};
SB B;

const char* elemName[] = {"Flat mirror", "Curved mirror", "Thin lens", "Screen", "Beam splitter", "Glass prism / block", "Glass ball"};
const Icon srcIcon[] = {Icon::OptRay, Icon::OptBeam, Icon::OptFan, Icon::OptPoint};
const Icon elemIcon[] = {Icon::OptMirror, Icon::OptCurved, Icon::OptLens, Icon::OptScreen, Icon::OptSplitter, Icon::OptPrism, Icon::OptBall};
const Icon exIcon[] = {Icon::OptPrism, Icon::OptTelescope, Icon::OptPeriscope, Icon::OptTIR, Icon::OptBall, Icon::OptCurved, Icon::OptSplitter, Icon::OptCorner, Icon::OptScreen, Icon::OptConcave, Icon::OptFibre, Icon::OptMagnifier};
const char* srcName[] = {"Single ray", "Parallel beam", "Fan of rays", "Point source"};

V2 vp(double x, double y) { return V2{x, y}; }
double rad(double d) { return d * PI / 180.0; }

void clearSel() { B.selKind = 0; B.sel = -1; B.ms.clear(); B.me.clear(); }
void clearAll() { B.srcs.clear(); B.els.clear(); clearSel(); }
Source mkSource(SourceType t, double x, double y, double ang) {
    Source s; s.type = t; s.pos = vp(x, y); s.angle = ang;
    s.count = t == SourceType::Ray ? 1 : (t == SourceType::Point ? 24 : 5);
    s.width = 4; s.spread = rad(30);
    return s;
}
Element mkElem(Kind k, double x, double y, double ang = 0) {
    Element e; e.kind = k; e.pos = vp(x, y); e.angle = ang;
    switch (k) {
        case Kind::Mirror: e.size = 10; break;
        case Kind::CurvedMirror: e.size = 10; e.R = 16; e.angle = PI; break;
        case Kind::Lens: e.size = 12; e.f = 10; break;
        case Kind::Screen: e.size = 14; e.angle = PI / 2; break;
        case Kind::Splitter: e.size = 8; e.angle = PI / 4; break;
        case Kind::Polygon: e.size = 6; e.sides = 3; e.n = 1.52; break;
        case Kind::Ball: e.size = 4; e.n = 1.52; break;
    }
    return e;
}

void preset(int which) {
    clearAll();
    B.opt.dispersion = true;
    switch (which) {
        case 0: {   // prism and white light
            Source s = mkSource(SourceType::Ray, -22, -6, rad(18)); s.white = true; s.intensity = 1;
            B.srcs.push_back(s);
            Element p = mkElem(Kind::Polygon, 0, 0); p.size = 8; p.n = 1.6; B.els.push_back(p);
            Element scr = mkElem(Kind::Screen, 24, 0, PI / 2); scr.size = 30; B.els.push_back(scr);
            break;
        }
        case 1: {   // two-lens telescope (afocal)
            Source s = mkSource(SourceType::Beam, -30, 0, rad(2)); s.count = 5; s.width = 8; B.srcs.push_back(s);
            Element a = mkElem(Kind::Lens, -10, 0, 0); a.f = 20; a.size = 14; B.els.push_back(a);
            Element b = mkElem(Kind::Lens, 14, 0, 0); b.f = 4; b.size = 8; B.els.push_back(b);
            break;
        }
        case 2: {   // periscope
            Source s = mkSource(SourceType::Fan, -22, 12, 0); s.count = 5; s.spread = rad(10); B.srcs.push_back(s);
            B.els.push_back(mkElem(Kind::Mirror, 0, 12, rad(-45)));
            B.els.push_back(mkElem(Kind::Mirror, 0, -12, rad(135)));
            break;
        }
        case 3: {   // total internal reflection in a glass block
            Source s = mkSource(SourceType::Ray, -20, 3, rad(-25)); s.count = 1; B.srcs.push_back(s);
            Element b = mkElem(Kind::Polygon, 0, 0); b.sides = 4; b.size = 7; b.aspect = 2.0; b.n = 1.52; B.els.push_back(b);
            break;
        }
        case 4: {   // rainbow in a water drop
            Source s = mkSource(SourceType::Beam, -26, 0, 0); s.count = 21; s.width = 6; s.white = true; B.srcs.push_back(s);
            Element b = mkElem(Kind::Ball, 0, 0); b.size = 8; b.n = 1.333; b.dispersion = 3; B.els.push_back(b);
            break;
        }
        case 5: {   // concave mirror
            Source s = mkSource(SourceType::Beam, -30, 0, 0); s.count = 7; s.width = 8; B.srcs.push_back(s);
            Element m = mkElem(Kind::CurvedMirror, 20, 0, PI); m.R = 30; m.size = 18; B.els.push_back(m);
            break;
        }
        case 6: {   // beam splitter + two screens
            Source s = mkSource(SourceType::Ray, -22, 0, 0); s.count = 1; B.srcs.push_back(s);
            Element sp = mkElem(Kind::Splitter, 0, 0, rad(45)); B.els.push_back(sp);
            Element a = mkElem(Kind::Screen, 14, 0, PI / 2); a.size = 10; B.els.push_back(a);
            Element b = mkElem(Kind::Screen, 0, 14, 0); b.size = 10; B.els.push_back(b);
            break;
        }
        case 7: {   // corner reflector: returns the beam parallel to itself
            Source s = mkSource(SourceType::Beam, 1.5, 12, rad(-90)); s.count = 3; s.width = 2; B.srcs.push_back(s);
            B.els.push_back(mkElem(Kind::Mirror, 3.54, 3.54, rad(45)));
            B.els.push_back(mkElem(Kind::Mirror, -3.54, 3.54, rad(135)));
            break;
        }
        case 8: {   // real image on a screen (lens equation)
            Source s = mkSource(SourceType::Fan, -24, 0, 0); s.count = 9; s.spread = rad(25); B.srcs.push_back(s);
            Element l = mkElem(Kind::Lens, 0, 0, 0); l.f = 10; l.size = 20; B.els.push_back(l);
            Element scr = mkElem(Kind::Screen, 17.14, 0, PI / 2); scr.size = 12; B.els.push_back(scr);
            break;
        }
        case 9: {   // diverging lens: virtual focus
            Source s = mkSource(SourceType::Beam, -20, 0, 0); s.count = 7; s.width = 10; B.srcs.push_back(s);
            Element l = mkElem(Kind::Lens, 0, 0, 0); l.f = -12; l.size = 14; B.els.push_back(l);
            break;
        }
        case 10: {  // light pipe: total internal reflection guides the light
            Source s = mkSource(SourceType::Beam, -20, 0, rad(10)); s.count = 3; s.width = 1; B.srcs.push_back(s);
            Element b = mkElem(Kind::Polygon, 0, 0); b.sides = 4; b.size = 2; b.aspect = 10; b.n = 1.5; B.els.push_back(b);
            break;
        }
        case 11: {  // magnifying glass: a diverging fan viewed through a converging lens, object inside the focal length
            Source s = mkSource(SourceType::Fan, -6, 0, 0); s.count = 7; s.spread = rad(40); B.srcs.push_back(s);
            Element l = mkElem(Kind::Lens, 0, 0, 0); l.f = 10; l.size = 16; B.els.push_back(l);
            break;
        }
        default: break;
    }
}

// ----- geometry for hit tests and drawing
double segDist(V2 p, V2 a, V2 b) {
    double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
    double t = l2 > 0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l2, 0.0, 1.0) : 0;
    return std::hypot(p.x - (a.x + dx * t), p.y - (a.y + dy * t));
}
V2 axisOf(double a) { return V2{std::cos(a), std::sin(a)}; }
void segEnds(const Element& e, V2& a, V2& b) {
    V2 ax = axisOf(e.angle);
    V2 along = e.kind == Kind::Lens ? V2{-ax.y, ax.x} : ax;
    a = V2{e.pos.x - along.x * e.size / 2, e.pos.y - along.y * e.size / 2};
    b = V2{e.pos.x + along.x * e.size / 2, e.pos.y + along.y * e.size / 2};
}
bool inPoly(V2 p, const std::vector<V2>& c) {
    bool in = false;
    for (size_t i = 0, j = c.size() - 1; i < c.size(); j = i++)
        if (((c[i].y > p.y) != (c[j].y > p.y)) && (p.x < (c[j].x - c[i].x) * (p.y - c[i].y) / (c[j].y - c[i].y) + c[i].x)) in = !in;
    return in;
}
double elemDist(const Element& e, V2 p) {   // 0 when inside
    switch (e.kind) {
        case Kind::Mirror: case Kind::Screen: case Kind::Splitter: case Kind::Lens: { V2 a, b; segEnds(e, a, b); return segDist(p, a, b); }
        case Kind::CurvedMirror: {
            V2 ax = axisOf(e.angle);
            V2 c{e.pos.x + ax.x * e.R, e.pos.y + ax.y * e.R};
            double d = std::hypot(p.x - c.x, p.y - c.y);
            double ang = std::acos(std::clamp(((p.x - c.x) * (-ax.x) + (p.y - c.y) * (-ax.y)) / std::max(d, 1e-9), -1.0, 1.0));
            double half = std::asin(std::min(1.0, e.size / (2 * e.R)));
            if (ang > half + 0.05) return 1e9;
            return std::fabs(d - e.R);
        }
        case Kind::Polygon: {
            auto c = polygonCorners(e);
            if (inPoly(p, c)) return 0;
            double best = 1e9;
            for (size_t i = 0; i < c.size(); i++) best = std::min(best, segDist(p, c[i], c[(i + 1) % c.size()]));
            return best;
        }
        case Kind::Ball: return std::max(0.0, std::hypot(p.x - e.pos.x, p.y - e.pos.y) - e.size);
    }
    return 1e9;
}

ImU32 whiteish(double wl, bool white, int alpha) {
    ImU32 c = white ? IM_COL32(255, 255, 255, 255) : wavelengthColor(wl);
    return withAlpha(c, alpha);
}

void arcPts(const Element& e, std::vector<V2>& pts) {
    V2 ax = axisOf(e.angle);
    V2 c{e.pos.x + ax.x * e.R, e.pos.y + ax.y * e.R};
    double half = std::asin(std::min(1.0, e.size / (2 * e.R)));
    double base = std::atan2(-ax.y, -ax.x);   // from the centre to the vertex
    for (int i = 0; i <= 40; i++) {
        double a = base - half + 2 * half * i / 40;
        pts.push_back(V2{c.x + e.R * std::cos(a), c.y + e.R * std::sin(a)});
    }
}

std::string selName() {
    if (B.selKind == 1 && B.sel >= 0 && B.sel < (int)B.srcs.size()) return std::string(TR(srcName[(int)B.srcs[B.sel].type])) + " " + std::to_string(B.sel + 1);
    if (B.selKind == 2 && B.sel >= 0 && B.sel < (int)B.els.size()) return std::string(TR(elemName[(int)B.els[B.sel].kind])) + " " + std::to_string(B.sel + 1);
    return "";
}

// ----- undo model: everything that is edited (not the selection, not the view)
std::string modelText() {
    std::string o;
    o += labLine("opt", {(double)B.opt.fresnel, (double)B.opt.dispersion, (double)B.opt.maxDepth, B.opt.minIntensity, B.opt.range});
    for (auto& s : B.srcs) o += labLine("src", {(double)(int)s.type, s.pos.x, s.pos.y, s.angle, (double)s.count, s.width, s.spread, s.wavelength, (double)s.white, s.intensity});
    for (auto& e : B.els) o += labLine("el", {(double)(int)e.kind, e.pos.x, e.pos.y, e.angle, e.size, e.n, e.dispersion, e.f, e.R, (double)e.sides, e.aspect});
    return o;
}
bool parseModel(const LabText& t, std::vector<Source>& srcs, std::vector<Element>& els) {
    auto N = [](const std::vector<std::string>& l, size_t i) { return i < l.size() ? std::atof(l[i].c_str()) : 0.0; };
    for (auto l : t.all("src")) {
        if (l->size() < 11) return false;
        Source s; int ty = (int)N(*l, 1);
        if (ty < 0 || ty > 3) return false;
        s.type = (SourceType)ty; s.pos = vp(N(*l, 2), N(*l, 3)); s.angle = N(*l, 4); s.count = std::clamp((int)N(*l, 5), 1, 200);
        s.width = N(*l, 6); s.spread = N(*l, 7); s.wavelength = N(*l, 8); s.white = N(*l, 9) != 0; s.intensity = N(*l, 10);
        srcs.push_back(s);
    }
    for (auto l : t.all("el")) {
        if (l->size() < 12) return false;
        Element e; int k = (int)N(*l, 1);
        if (k < 0 || k > (int)Kind::Ball) return false;
        e.kind = (Kind)k; e.pos = vp(N(*l, 2), N(*l, 3)); e.angle = N(*l, 4); e.size = N(*l, 5); e.n = N(*l, 6); e.dispersion = N(*l, 7);
        e.f = N(*l, 8); e.R = N(*l, 9); e.sides = std::clamp((int)N(*l, 10), 3, 12); e.aspect = N(*l, 11);
        if (!(e.size > 0) || !(e.n > 0) || !(e.R > 0) || !(e.aspect > 0)) return false;
        els.push_back(e);
        if (els.size() > 500) return false;
    }
    return true;
}
void applyModel(const std::string& text) {
    LabText t(text);
    std::vector<Source> srcs; std::vector<Element> els;
    if (!parseModel(t, srcs, els)) return;
    B.srcs = srcs; B.els = els; clearSel(); B.drag = 0;
    B.opt.fresnel = t.num("opt", 1, 1) != 0; B.opt.dispersion = t.num("opt", 1, 2) != 0;
    B.opt.maxDepth = std::clamp((int)t.num("opt", 12, 3), 1, 64); B.opt.minIntensity = t.num("opt", 0.01, 4); B.opt.range = t.num("opt", 120, 5);
}
void doUndo() { std::string s; if (B.undo.undo(s)) applyModel(s); }
void doRedo() { std::string s; if (B.undo.redo(s)) applyModel(s); }

// ----- selection helpers
bool hasSel() { return !B.ms.empty() || !B.me.empty(); }
void deleteSelected() {
    for (auto it = B.ms.rbegin(); it != B.ms.rend(); ++it) if (*it >= 0 && *it < (int)B.srcs.size()) B.srcs.erase(B.srcs.begin() + *it);
    for (auto it = B.me.rbegin(); it != B.me.rend(); ++it) if (*it >= 0 && *it < (int)B.els.size()) B.els.erase(B.els.begin() + *it);
    clearSel();
}
void copySelected() {
    B.clipS.clear(); B.clipE.clear();
    for (int i : B.ms) if (i >= 0 && i < (int)B.srcs.size()) B.clipS.push_back(B.srcs[i]);
    for (int i : B.me) if (i >= 0 && i < (int)B.els.size()) B.clipE.push_back(B.els[i]);
}
void pasteClip() {
    if (B.clipS.empty() && B.clipE.empty()) return;
    clearSel();
    for (auto s : B.clipS) { s.pos.x += 3; s.pos.y -= 3; B.srcs.push_back(s); B.ms.insert((int)B.srcs.size() - 1); B.selKind = 1; B.sel = (int)B.srcs.size() - 1; }
    for (auto e : B.clipE) { e.pos.x += 3; e.pos.y -= 3; B.els.push_back(e); B.me.insert((int)B.els.size() - 1); B.selKind = 2; B.sel = (int)B.els.size() - 1; }
    for (auto& s : B.clipS) { s.pos.x += 3; s.pos.y -= 3; }   // the next paste lands further along
    for (auto& e : B.clipE) { e.pos.x += 3; e.pos.y -= 3; }
}
void selectAll() {
    clearSel();
    for (int i = 0; i < (int)B.srcs.size(); i++) B.ms.insert(i);
    for (int i = 0; i < (int)B.els.size(); i++) B.me.insert(i);
    if (!B.els.empty()) { B.selKind = 2; B.sel = 0; } else if (!B.srcs.empty()) { B.selKind = 1; B.sel = 0; }
}

}  // namespace

void opticsGoSandbox();
std::string opticsStateSnapshot();
void opticsStateRestore(const LabText& t);
std::string opticsSnapshot() {
    if (!B.init) { B.init = true; preset(0); B.undo.reset(modelText()); }
    std::string o;
    o += opticsStateSnapshot();
    o += labLine("ofl", {(double)B.showTable, (double)B.showGrid, (double)B.showNormals});
    o += labLine("opt", {(double)B.opt.fresnel, (double)B.opt.dispersion, (double)B.opt.maxDepth, B.opt.minIntensity, B.opt.range});
    for (auto& s : B.srcs) o += labLine("src", {(double)(int)s.type, s.pos.x, s.pos.y, s.angle, (double)s.count, s.width, s.spread, s.wavelength, (double)s.white, s.intensity});
    for (auto& e : B.els) o += labLine("el", {(double)(int)e.kind, e.pos.x, e.pos.y, e.angle, e.size, e.n, e.dispersion, e.f, e.R, (double)e.sides, e.aspect});
    return o;
}
bool opticsRestore(const std::string& body) {
    LabText t(body);
    if (!t.get("opt")) return false;
    std::vector<Source> srcs; std::vector<Element> els;
    if (!parseModel(t, srcs, els)) return false;
    B.init = true;
    B.srcs = srcs; B.els = els; clearSel(); B.drag = 0;
    B.opt.fresnel = t.num("opt", 1, 1) != 0; B.opt.dispersion = t.num("opt", 1, 2) != 0;
    B.opt.maxDepth = std::clamp((int)t.num("opt", 12, 3), 1, 64); B.opt.minIntensity = t.num("opt", 0.01, 4); B.opt.range = t.num("opt", 120, 5);
    B.showTable = t.num("ofl", 1, 1) != 0; B.showGrid = t.num("ofl", 1, 2) != 0; B.showNormals = t.num("ofl", 0, 3) != 0;
    opticsStateRestore(t);
    B.undo.reset(modelText());
    return true;
}

bool opticsIsSandbox();
bool opticsEdit(EditCmd c, bool run) {
    if (!opticsIsSandbox()) return false;
    switch (c) {
        case EditCmd::Undo: if (run) doUndo(); return B.undo.canUndo();
        case EditCmd::Redo: if (run) doRedo(); return B.undo.canRedo();
        case EditCmd::Cut: if (run) { copySelected(); deleteSelected(); } return hasSel();
        case EditCmd::Copy: if (run) copySelected(); return hasSel();
        case EditCmd::Paste: if (run) pasteClip(); return !B.clipS.empty() || !B.clipE.empty();
        case EditCmd::Delete: if (run) deleteSelected(); return hasSel();
        case EditCmd::SelectAll: if (run) selectAll(); return !B.srcs.empty() || !B.els.empty();
    }
    return false;
}

void opticsSandboxPanel() {
    if (!B.init) { B.init = true; preset((std::getenv("FIZLAB_LABPRESET") ? std::atoi(std::getenv("FIZLAB_LABPRESET")) : 0)); }
    note("Free-form optics: add anything, drag it, rotate it (round handle), change its properties. Rays are traced exactly with Snell's law, not the paraxial approximation.");
    ImGui::Spacing();
    SectionTitle(TR("Add light"));
    {
        float sp = ImGui::GetStyle().ItemSpacing.x, w = (ImGui::GetContentRegionAvail().x - sp) * 0.5f;
        for (int i = 0; i < 4; i++) {
            ImGui::PushID(3000 + i);
            if (PillButton(srcIcon[i], TR(srcName[i]), false, ImVec2(w, 0))) { B.srcs.push_back(mkSource((SourceType)i, -15, 0, 0)); clearSel(); B.selKind = 1; B.sel = (int)B.srcs.size() - 1; B.ms.insert(B.sel); }
            ImGui::PopID();
            if (i % 2 == 0) ImGui::SameLine();
        }
    }
    ImGui::Spacing();
    SectionTitle(TR("Add object"));
    {
        float sp = ImGui::GetStyle().ItemSpacing.x, w = (ImGui::GetContentRegionAvail().x - sp) * 0.5f;
        for (int i = 0; i < 7; i++) {
            ImGui::PushID(3100 + i);
            if (PillButton(elemIcon[i], TR(elemName[i]), false, ImVec2(w, 0))) { B.els.push_back(mkElem((Kind)i, 0, 0)); clearSel(); B.selKind = 2; B.sel = (int)B.els.size() - 1; B.me.insert(B.sel); }
            ImGui::PopID();
            if (i % 2 == 0 && i < 6) ImGui::SameLine();
        }
    }
    ImGui::Spacing();
    SectionTitle(TR("Examples"));
    const char* pn[] = {"Prism + white light", "Telescope (2 lenses)", "Periscope", "Total internal reflection", "Rainbow in a drop", "Concave mirror", "Beam splitter", "Corner reflector", "Real image on a screen", "Diverging lens", "Light pipe (fibre)", "Magnifying glass"};
    for (int i = 0; i < 12; i++) { ImGui::PushID(1000 + i); if (ListButton(exIcon[i], TR(pn[i]))) preset(i); ImGui::PopID(); ImGui::Spacing(); }
    if (ListButton(Icon::Trash, TR("Clear all"))) clearAll();
    ImGui::Spacing();
    note("Shift+click or drag a box to select several objects. Ctrl+C / V / X, Ctrl+Z / Y, Del, Ctrl+A (also in the Edit menu).");
    ImGui::Spacing();
    // inspector
    SectionTitle(TR("Selected"));
    if (B.selKind == 1 && B.sel >= 0 && B.sel < (int)B.srcs.size()) {
        Source& s = B.srcs[B.sel];
        ImGui::TextUnformatted(selName().c_str());
        slider("x (cm)", &s.pos.x, -80, 80, "%.1f"); slider("y (cm)", &s.pos.y, -50, 50, "%.1f");
        double a = s.angle * 180 / PI; if (slider("Direction (degrees)", &a, -180, 180, "%.1f")) s.angle = rad(a);
        if (s.type != SourceType::Ray) { ImGui::TextUnformatted(TR("Number of rays")); ImGui::SetNextItemWidth(-FLT_MIN); ImGui::SliderInt("##cnt", &s.count, 1, s.type == SourceType::Point ? 90 : 41); }
        if (s.type == SourceType::Beam) slider("Beam width (cm)", &s.width, 0.5, 30, "%.1f");
        if (s.type == SourceType::Fan) { double sp = s.spread * 180 / PI; if (slider("Opening angle (degrees)", &sp, 1, 120, "%.0f")) s.spread = rad(sp); }
        ImGui::Checkbox(TR("White light (7 colours)"), &s.white);
        if (!s.white) {
            slider("Wavelength (nm)", &s.wavelength, 380, 780, "%.0f");
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + S(60), p.y + S(12)), wavelengthColor(s.wavelength), 3);
            ImGui::Dummy(ImVec2(S(60), S(14)));
        }
        slider("Brightness", &s.intensity, 0.1, 2.0, "%.2f");
        if (ImGui::Button(TR("Delete"))) deleteSelected();
    } else if (B.selKind == 2 && B.sel >= 0 && B.sel < (int)B.els.size()) {
        Element& e = B.els[B.sel];
        ImGui::TextUnformatted(selName().c_str());
        slider("x (cm)", &e.pos.x, -80, 80, "%.1f"); slider("y (cm)", &e.pos.y, -50, 50, "%.1f");
        double a = e.angle * 180 / PI; if (slider("Rotation (degrees)", &a, -180, 180, "%.1f")) e.angle = rad(a);
        switch (e.kind) {
            case Kind::Mirror: case Kind::Screen: case Kind::Splitter: slider("Length (cm)", &e.size, 2, 60, "%.1f"); break;
            case Kind::Lens: slider("Aperture (cm)", &e.size, 2, 40, "%.1f"); slider("Focal length (cm); negative = diverging", &e.f, -40, 40, "%.1f"); break;
            case Kind::CurvedMirror: slider("Aperture (cm)", &e.size, 2, 40, "%.1f"); slider("Radius of curvature R (cm); focus = R/2", &e.R, 4, 80, "%.1f");
                if (ImGui::SmallButton(TR("Flip (concave <-> convex)"))) e.angle += PI; break;
            case Kind::Polygon:
                slider("Size (cm)", &e.size, 1, 25, "%.1f");
                ImGui::TextUnformatted(TR("Sides")); ImGui::SetNextItemWidth(-FLT_MIN); ImGui::SliderInt("##sides", &e.sides, 3, 8);
                if (e.sides == 4) slider("Width / height", &e.aspect, 0.3, 4, "%.2f");
                break;
            case Kind::Ball: slider("Radius (cm)", &e.size, 1, 20, "%.1f"); break;
        }
        if (e.kind == Kind::Polygon || e.kind == Kind::Ball) {
            slider("Refractive index n", &e.n, 1.0, 3.0, "%.3f");
            struct { const char* k; double n; } med[] = {{"Water", 1.333}, {"Glass", 1.52}, {"Diamond", 2.417}, {"Plastic", 1.49}};
            for (int i = 0; i < 4; i++) { if (i) ImGui::SameLine(); ImGui::PushID(i); if (ImGui::SmallButton(TR(med[i].k))) e.n = med[i].n; ImGui::PopID(); }
            slider("Dispersion strength", &e.dispersion, 0, 5, "%.2f");
        }
        if (ImGui::Button(TR("Delete"))) deleteSelected();
        ImGui::SameLine();
        if (ImGui::Button(TR("Duplicate"))) { Element c = B.els[B.sel]; c.pos.x += 3; c.pos.y -= 3; B.els.push_back(c); B.sel = (int)B.els.size() - 1; B.ms.clear(); B.me.clear(); B.me.insert(B.sel); }
        if (B.ms.size() + B.me.size() > 1) note("Several objects are selected: drag moves all of them, Delete removes all.");
    } else note("Click an object or light source on the canvas to edit it.");
    ImGui::Spacing();
    SectionTitle(TR("Physics"));
    ImGui::Checkbox(TR("Partial reflection (Fresnel)"), &B.opt.fresnel);
    ImGui::Checkbox(TR("Colour dispersion"), &B.opt.dispersion);
    ImGui::Checkbox(TR("Show grid"), &B.showGrid);
    ImGui::Checkbox(TR("Show surface normals"), &B.showNormals);
    ImGui::TextUnformatted(TR("Maximum surfaces per ray"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderInt("##depth", &B.opt.maxDepth, 2, 30);
    ImGui::Spacing();
    SectionTitle(TR("Path of the middle ray of light 1"));
    if (B.res.probe.empty()) note("The middle ray of the first light does not hit anything.");
    else {
        ImGui::Checkbox(TR("Show table"), &B.showTable);
        if (B.showTable) {
            int k = 0;
            for (auto& it : B.res.probe) {
                if (k++ > 14) { ImGui::TextDisabled("..."); break; }
                std::string what = it.what;
                if (what == "refraction") ImGui::TextWrapped("%d. %s: %.1f\xC2\xB0 -> %.1f\xC2\xB0  (n %.3f -> %.3f)", k, TR("refraction"), it.thetaI * 180 / PI, it.thetaT * 180 / PI, it.n1, it.n2);
                else if (what == "total internal reflection") ImGui::TextWrapped("%d. %s (%.1f\xC2\xB0 > %.1f\xC2\xB0)", k, TR("total internal reflection"), it.thetaI * 180 / PI, std::asin(std::min(1.0, it.n2 / it.n1)) * 180 / PI);
                else if (what == "reflection") ImGui::TextWrapped("%d. %s: %.1f\xC2\xB0 = %.1f\xC2\xB0", k, TR("reflection"), it.thetaI * 180 / PI, it.thetaT * 180 / PI);
                else if (what == "lens") ImGui::TextWrapped("%d. %s", k, TR("thin lens"));
                else if (what == "split") ImGui::TextWrapped("%d. %s", k, TR("beam splitter"));
                else ImGui::TextWrapped("%d. %s", k, TR("absorbed by a screen"));
            }
        }
    }
    for (size_t i = 0; i < B.els.size(); i++)
        if (B.els[i].kind == Kind::Screen && B.res.screenTotal.size() > i && B.res.screenTotal[i] > 0)
            row(TR("Light on screen"), fmt("%.2f", B.res.screenTotal[i]));
    if (B.res.truncated) note("Too many rays: the picture was cut off. Reduce the number of rays or surfaces.");
}

void opticsSandboxCanvas(PView& v, bool hov) {
    if (!B.init) { B.init = true; preset(0); }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGuiIO& io = ImGui::GetIO();
    static bool viewInit = false;
    if (!viewInit) { viewInit = true; v.cx = 0; v.cy = 0; v.sx = v.sy = std::max(6.0f, (v.b.x - v.a.x) / 100.0f); }
    plotInteract(v, hov, true, false);
    dl->AddRectFilled(v.a, v.b, IM_COL32(14, 17, 27, 255));
    dl->PushClipRect(v.a, v.b, true);
    if (B.showGrid) {
        double step = niceStep(60.0 / v.sx);
        for (double x = std::ceil(v.xmin() / step) * step; x <= v.xmax(); x += step) dl->AddLine(v.toScreen(x, v.ymin()), v.toScreen(x, v.ymax()), IM_COL32(255, 255, 255, std::fabs(x) < 1e-9 ? 40 : 14));
        for (double y = std::ceil(v.ymin() / step) * step; y <= v.ymax(); y += step) dl->AddLine(v.toScreen(v.xmin(), y), v.toScreen(v.xmax(), y), IM_COL32(255, 255, 255, std::fabs(y) < 1e-9 ? 40 : 14));
    }
    // trace
    B.res = trace(B.srcs, B.els, B.opt);
    auto P = [&](V2 p) { return v.toScreen(p.x, p.y); };
    // glass first (under the rays)
    for (auto& e : B.els) {
        if (e.kind == Kind::Polygon) {
            auto c = polygonCorners(e);
            std::vector<ImVec2> pts; for (auto& q : c) pts.push_back(P(q));
            dl->AddConvexPolyFilled(pts.data(), (int)pts.size(), IM_COL32(110, 160, 255, 38));
            dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(150, 200, 255, 210), ImDrawFlags_Closed, 1.8f);
        } else if (e.kind == Kind::Ball) {
            dl->AddCircleFilled(P(e.pos), (float)(e.size * v.sx), IM_COL32(110, 160, 255, 38), 72);
            dl->AddCircle(P(e.pos), (float)(e.size * v.sx), IM_COL32(150, 200, 255, 210), 72, 1.8f);
        }
    }
    // rays
    for (auto& s : B.res.segments) {
        int a = (int)std::clamp(40.0 + 215.0 * std::sqrt(std::max(0.0, s.intensity)), 25.0, 255.0);
        bool white = false;
        dl->AddLine(P(s.a), P(s.b), whiteish(s.wavelength, white, a), 1.7f);
    }
    // other objects
    for (size_t i = 0; i < B.els.size(); i++) {
        const Element& e = B.els[i];
        bool sel = B.me.count((int)i) > 0;
        ImU32 hl = sel ? IM_COL32(255, 220, 80, 255) : 0;
        switch (e.kind) {
            case Kind::Mirror: { V2 a, b; segEnds(e, a, b); dl->AddLine(P(a), P(b), IM_COL32(210, 216, 230, 255), 4.0f);
                V2 nrm{-std::sin(e.angle), std::cos(e.angle)};
                int n = std::max(4, (int)(e.size * v.sx / 9));
                for (int k = 0; k <= n; k++) { double t = (double)k / n - 0.5; V2 q{e.pos.x + std::cos(e.angle) * e.size * t, e.pos.y + std::sin(e.angle) * e.size * t}; dl->AddLine(P(q), v.toScreen(q.x - nrm.x * 0.7, q.y - nrm.y * 0.7), IM_COL32(120, 128, 145, 200), 1.2f); }
                if (sel) dl->AddLine(P(a), P(b), hl, 1.5f); break; }
            case Kind::CurvedMirror: { std::vector<V2> q; arcPts(e, q); std::vector<ImVec2> pts; for (auto& p : q) pts.push_back(P(p));
                dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(210, 216, 230, 255), 0, 4.0f);
                if (sel) dl->AddPolyline(pts.data(), (int)pts.size(), hl, 0, 1.5f);
                V2 ax = axisOf(e.angle); glowDot(dl, v.toScreen(e.pos.x + ax.x * e.R / 2, e.pos.y + ax.y * e.R / 2), 3.0f, IM_COL32(255, 200, 80, 255));   // focus
                break; }
            case Kind::Lens: { V2 a, b; segEnds(e, a, b);
                ImU32 c = IM_COL32(120, 220, 255, 255);
                dl->AddLine(P(a), P(b), c, 3.0f);
                V2 ax = axisOf(e.angle);
                float hd = 8.0f; double sgn = e.f >= 0 ? 1 : -1;
                for (int end = 0; end < 2; end++) {
                    V2 t = end ? b : a; double dir = end ? 1 : -1;   // outward along the lens line
                    ImVec2 tp = P(t);
                    V2 u{-ax.y, ax.x};
                    ImVec2 uo = ImVec2((float)(u.x * dir), (float)(-u.y * dir));   // screen direction of outward
                    ImVec2 ao = ImVec2((float)ax.x, (float)(-ax.y));
                    float s = (float)sgn;
                    ImVec2 tip = ImVec2(tp.x + uo.x * hd * (s > 0 ? 1 : -1) * 0.0f, tp.y + uo.y * hd * 0.0f);
                    (void)tip;
                    // arrow heads: converging = pointing outward, diverging = pointing inward
                    ImVec2 base = ImVec2(tp.x - uo.x * hd * s, tp.y - uo.y * hd * s);
                    dl->AddLine(tp, ImVec2(base.x + ao.x * hd * 0.7f, base.y + ao.y * hd * 0.7f), c, 2.2f);
                    dl->AddLine(tp, ImVec2(base.x - ao.x * hd * 0.7f, base.y - ao.y * hd * 0.7f), c, 2.2f);
                }
                glowDot(dl, v.toScreen(e.pos.x + ax.x * e.f, e.pos.y + ax.y * e.f), 2.6f, IM_COL32(255, 200, 80, 255));
                glowDot(dl, v.toScreen(e.pos.x - ax.x * e.f, e.pos.y - ax.y * e.f), 2.6f, IM_COL32(255, 200, 80, 255));
                if (sel) dl->AddLine(P(a), P(b), hl, 1.5f); break; }
            case Kind::Splitter: { V2 a, b; segEnds(e, a, b); drawDashedLine(dl, P(a), P(b), IM_COL32(120, 190, 255, 255), 3.0f, 7.0f); if (sel) dl->AddLine(P(a), P(b), hl, 1.5f); break; }
            case Kind::Screen: { V2 a, b; segEnds(e, a, b);
                dl->AddLine(P(a), P(b), IM_COL32(235, 235, 240, 255), 5.0f);
                if (i < B.res.screenBins.size() && !B.res.screenBins[i].empty() && B.res.screenTotal[i] > 0) {
                    double mx = 1e-12; for (double q : B.res.screenBins[i]) mx = std::max(mx, q);
                    V2 nrm{-std::sin(e.angle), std::cos(e.angle)};
                    for (int k = 0; k < 48; k++) {
                        double t = (k + 0.5) / 48 - 0.5;
                        V2 q{e.pos.x + std::cos(e.angle) * e.size * t, e.pos.y + std::sin(e.angle) * e.size * t};
                        double hgt = B.res.screenBins[i][k] / mx * 3.0;
                        if (hgt <= 0) continue;
                        dl->AddLine(P(q), v.toScreen(q.x + nrm.x * hgt, q.y + nrm.y * hgt), IM_COL32(255, 220, 120, 230), std::max(2.0f, (float)(e.size * v.sx / 48.0)));
                    }
                }
                if (sel) dl->AddLine(P(a), P(b), hl, 1.5f); break; }
            case Kind::Polygon: if (sel) { auto c = polygonCorners(e); std::vector<ImVec2> pts; for (auto& q : c) pts.push_back(P(q)); dl->AddPolyline(pts.data(), (int)pts.size(), hl, ImDrawFlags_Closed, 2.5f); } break;
            case Kind::Ball: if (sel) dl->AddCircle(P(e.pos), (float)(e.size * v.sx), hl, 72, 2.5f); break;
        }
    }
    // normals at the probe interactions
    if (B.showNormals) for (auto& it : B.res.probe) if (it.element >= 0) dl->AddCircle(P(it.p), 4, IM_COL32(255, 255, 255, 180), 12, 1.2f);
    // sources
    for (size_t i = 0; i < B.srcs.size(); i++) {
        const Source& s = B.srcs[i];
        bool sel = B.ms.count((int)i) > 0;
        ImU32 c = s.white ? IM_COL32(255, 255, 255, 255) : wavelengthColor(s.wavelength);
        ImVec2 p = P(s.pos);
        if (s.type == SourceType::Beam) { V2 n{-std::sin(s.angle), std::cos(s.angle)}; dl->AddLine(v.toScreen(s.pos.x - n.x * s.width / 2, s.pos.y - n.y * s.width / 2), v.toScreen(s.pos.x + n.x * s.width / 2, s.pos.y + n.y * s.width / 2), withAlpha(c, 200), 4.0f); }
        glowDot(dl, p, 6.0f, c);
        if (s.type != SourceType::Point) drawArrow(dl, p, ImVec2(p.x + (float)std::cos(s.angle) * 26, p.y - (float)std::sin(s.angle) * 26), IM_COL32(255, 255, 255, 190), 1.6f, 7);
        if (sel) dl->AddCircle(p, 14, IM_COL32(255, 220, 80, 255), 24, 2.0f);
    }
    // handles of the selection
    ImVec2 handleRot(0, 0), handleMove(0, 0);
    bool haveSel = false;
    V2 selPos{}; double selAng = 0;
    if (B.selKind == 1 && B.sel >= 0 && B.sel < (int)B.srcs.size()) { selPos = B.srcs[B.sel].pos; selAng = B.srcs[B.sel].angle; haveSel = true; }
    if (B.selKind == 2 && B.sel >= 0 && B.sel < (int)B.els.size()) { selPos = B.els[B.sel].pos; selAng = B.els[B.sel].angle; haveSel = true; }
    if (haveSel) {
        handleMove = P(selPos);
        float rr = S(70);
        handleRot = ImVec2(handleMove.x + (float)std::cos(selAng) * rr, handleMove.y - (float)std::sin(selAng) * rr);
        dl->AddLine(handleMove, handleRot, IM_COL32(255, 220, 80, 120), 1.2f);
        dl->AddCircleFilled(handleRot, 7, IM_COL32(255, 220, 80, 255));
        dl->AddCircle(handleRot, 7, IM_COL32(40, 40, 40, 255), 16, 1.5f);
        dl->AddCircle(handleMove, 5, IM_COL32(255, 220, 80, 255), 16, 2.0f);
    }
    dl->PopClipRect();
    // interaction
    V2 m{v.wx(io.MousePos.x), v.wy(io.MousePos.y)};
    auto dist2 = [](ImVec2 a, ImVec2 b) { return std::hypot(a.x - b.x, a.y - b.y); };
    bool multi = io.KeyShift || io.KeyCtrl;
    if (hov && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        B.drag = 0; B.band = false;
        if (haveSel && !multi && dist2(io.MousePos, handleRot) < S(11)) B.drag = 2;
        else {
            int bk = 0, bi = -1; double bd = 1e9;
            for (size_t i = 0; i < B.srcs.size(); i++) { double d = std::hypot(m.x - B.srcs[i].pos.x, m.y - B.srcs[i].pos.y) * v.sx; if (d < S(14) && d < bd) { bd = d; bk = 1; bi = (int)i; } }
            if (bi < 0) for (int i = (int)B.els.size() - 1; i >= 0; i--) { double d = elemDist(B.els[i], m) * v.sx; if (d < S(9)) { bk = 2; bi = i; break; } }
            if (bi < 0) {
                if (!multi) clearSel();
                B.band = true; B.bandA = io.MousePos;
            } else {
                std::set<int>& setH = bk == 1 ? B.ms : B.me;
                if (multi) {
                    if (setH.count(bi)) {   // toggle off
                        setH.erase(bi);
                        if (B.selKind == bk && B.sel == bi) {   // pick another primary
                            B.selKind = 0; B.sel = -1;
                            if (!B.me.empty()) { B.selKind = 2; B.sel = *B.me.begin(); } else if (!B.ms.empty()) { B.selKind = 1; B.sel = *B.ms.begin(); }
                        }
                    } else { setH.insert(bi); B.selKind = bk; B.sel = bi; B.drag = 1; }
                } else {
                    if (!setH.count(bi)) { clearSel(); setH.insert(bi); }   // clicking a member of the group keeps the group (so it can be dragged)
                    B.selKind = bk; B.sel = bi; B.drag = 1;
                }
            }
        }
    }
    // the click above may have changed the selection: refresh what the drag / delete code below relies on
    haveSel = false;
    if (B.selKind == 1 && B.sel >= 0 && B.sel < (int)B.srcs.size()) { selPos = B.srcs[B.sel].pos; haveSel = true; }
    if (B.selKind == 2 && B.sel >= 0 && B.sel < (int)B.els.size()) { selPos = B.els[B.sel].pos; haveSel = true; }
    if (haveSel) handleMove = P(selPos);
    else if (B.drag == 2) B.drag = 0;
    if (B.drag && ImGui::IsMouseDown(ImGuiMouseButton_Left) && (haveSel || B.drag == 1)) {
        if (B.drag == 1) {
            double dx = io.MouseDelta.x / v.sx, dy = -io.MouseDelta.y / v.sy;
            for (int i : B.ms) if (i >= 0 && i < (int)B.srcs.size()) { B.srcs[i].pos.x += dx; B.srcs[i].pos.y += dy; }
            for (int i : B.me) if (i >= 0 && i < (int)B.els.size()) { B.els[i].pos.x += dx; B.els[i].pos.y += dy; }
        } else if (haveSel) {
            double a = std::atan2(-(io.MousePos.y - handleMove.y), io.MousePos.x - handleMove.x);
            if (io.KeyShift) a = std::round(a / rad(15)) * rad(15);
            if (B.selKind == 1) B.srcs[B.sel].angle = a; else B.els[B.sel].angle = a;
        }
    }
    if (B.band) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            ImVec2 a(std::min(B.bandA.x, io.MousePos.x), std::min(B.bandA.y, io.MousePos.y)), b(std::max(B.bandA.x, io.MousePos.x), std::max(B.bandA.y, io.MousePos.y));
            ImGui::GetWindowDrawList()->AddRectFilled(a, b, IM_COL32(255, 220, 80, 30));
            ImGui::GetWindowDrawList()->AddRect(a, b, IM_COL32(255, 220, 80, 200));
        } else {
            ImVec2 a(std::min(B.bandA.x, io.MousePos.x), std::min(B.bandA.y, io.MousePos.y)), b(std::max(B.bandA.x, io.MousePos.x), std::max(B.bandA.y, io.MousePos.y));
            if (b.x - a.x > S(4) || b.y - a.y > S(4)) {
                auto inside = [&](V2 p) { ImVec2 q = P(p); return q.x >= a.x && q.x <= b.x && q.y >= a.y && q.y <= b.y; };
                for (int i = 0; i < (int)B.srcs.size(); i++) if (inside(B.srcs[i].pos)) { B.ms.insert(i); B.selKind = 1; B.sel = i; }
                for (int i = 0; i < (int)B.els.size(); i++) if (inside(B.els[i].pos)) { B.me.insert(i); B.selKind = 2; B.sel = i; }
            }
            B.band = false;
        }
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) B.drag = 0;
    // keyboard
    if (hov && !io.WantTextInput && !tutorialActive()) {
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z) && !io.KeyShift) doUndo();
        else if ((io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y)) || (io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z))) doRedo();
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C)) copySelected();
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_X)) { copySelected(); deleteSelected(); }
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V)) pasteClip();
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_A)) selectAll();
        else if (!io.KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace)) && hasSel()) deleteSelected();
        else if (ImGui::IsKeyPressed(ImGuiKey_Escape)) clearSel();
    }
    // right-click (a click, not a pan drag): context menu with the same commands as the shortcuts
    {
        static ImVec2 rcDown{0, 0};
        static V2 rcWorld{0, 0};
        if (hov && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) rcDown = io.MousePos;
        if (hov && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && dist2(io.MousePos, rcDown) < S(4) && !tutorialActive()) {
            int bk = 0, bi = -1; double bd = 1e9;
            for (size_t i = 0; i < B.srcs.size(); i++) { double d = std::hypot(m.x - B.srcs[i].pos.x, m.y - B.srcs[i].pos.y) * v.sx; if (d < S(14) && d < bd) { bd = d; bk = 1; bi = (int)i; } }
            if (bi < 0) for (int i = (int)B.els.size() - 1; i >= 0; i--) { double d = elemDist(B.els[i], m) * v.sx; if (d < S(9)) { bk = 2; bi = i; break; } }
            if (bi >= 0) {
                std::set<int>& setH = bk == 1 ? B.ms : B.me;
                if (!setH.count(bi)) { clearSel(); setH.insert(bi); }
                B.selKind = bk; B.sel = bi;
            } else clearSel();
            rcWorld = m;
            ImGui::OpenPopup("##optctx");
        }
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, S(12));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(8), S(8)));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, S(8));
        if (ImGui::BeginPopup("##optctx")) {
            if (ImGui::BeginMenu(TR("Add light"))) {
                for (int i = 0; i < 4; i++) if (ImGui::MenuItem(TR(srcName[i]))) { B.srcs.push_back(mkSource((SourceType)i, rcWorld.x, rcWorld.y, 0)); clearSel(); B.selKind = 1; B.sel = (int)B.srcs.size() - 1; B.ms.insert(B.sel); }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu(TR("Add object"))) {
                for (int i = 0; i < 7; i++) if (ImGui::MenuItem(TR(elemName[i]))) { B.els.push_back(mkElem((Kind)i, rcWorld.x, rcWorld.y)); clearSel(); B.selKind = 2; B.sel = (int)B.els.size() - 1; B.me.insert(B.sel); }
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(TR("Undo"), "Ctrl+Z", false, B.undo.canUndo())) doUndo();
            if (ImGui::MenuItem(TR("Redo"), "Ctrl+Y", false, B.undo.canRedo())) doRedo();
            ImGui::Separator();
            if (ImGui::MenuItem(TR("Cut"), "Ctrl+X", false, hasSel())) { copySelected(); deleteSelected(); }
            if (ImGui::MenuItem(TR("Copy"), "Ctrl+C", false, hasSel())) copySelected();
            if (ImGui::MenuItem(TR("Paste"), "Ctrl+V", false, !B.clipS.empty() || !B.clipE.empty())) pasteClip();
            if (ImGui::MenuItem(TR("Delete"), "Del", false, hasSel())) deleteSelected();
            ImGui::Separator();
            if (ImGui::MenuItem(TR("Select all"), "Ctrl+A", false, !B.srcs.empty() || !B.els.empty())) selectAll();
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar(3);
    }
    // one undo step per finished gesture
    if (!io.MouseDown[0] && !ImGui::IsAnyItemActive()) B.undo.commit(modelText());
    label(dl, ImVec2(v.a.x + S(10), v.b.y - S(26)), TR("Drag objects to move them, the round handle rotates (Shift = 15 degree steps). Wheel = zoom, right/middle drag = pan."), IM_COL32(150, 156, 172, 255));
}

}  // namespace ui
