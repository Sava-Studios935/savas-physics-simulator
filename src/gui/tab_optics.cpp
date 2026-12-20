// Optics Lab: mirrors, thin lenses, refraction (Snell, total internal reflection, Fresnel) and a dispersive prism, with animated light.
#include "labkit.h"
#include "labio.h"

namespace ui {
namespace {
using namespace lab;

enum Mode { PlaneM, Concave, Convex, Converging, Diverging, Refract, Prism, Sandbox, NMODES };
const char* modeKeys[NMODES] = {"Plane mirror", "Concave mirror", "Convex mirror", "Converging lens", "Diverging lens", "Refraction", "Prism", "Free sandbox"};

struct Pt { double x, y; };
struct Seg { Pt a, b; double slow; };           // slow = refractive index (light is slower in matter)
struct Ray { ImU32 col; std::vector<Seg> segs; std::vector<std::pair<Pt, Pt>> dashed; };

struct State {
    int mode = Sandbox;
    double d = 30, h = 6;            // object distance and height (cm)
    double f = 12;                   // focal length magnitude (cm)
    double n1 = 1.0, n2 = 1.5, th1 = 40;
    double apex = 60, nPrism = 1.52, disp = 0.0042, inc = 48;
    double speed = 1.0;
    double t = 0;
    bool animate = true, showAll = true, labels = true;
    PView view;
    bool init = false;
    int drag = 0;
};
State S_;

Pt operator+(Pt a, Pt b) { return {a.x + b.x, a.y + b.y}; }
Pt operator-(Pt a, Pt b) { return {a.x - b.x, a.y - b.y}; }
Pt operator*(Pt a, double k) { return {a.x * k, a.y * k}; }
double len(Pt a) { return std::hypot(a.x, a.y); }
Pt norm(Pt a) { double l = len(a); return l > 0 ? Pt{a.x / l, a.y / l} : Pt{1, 0}; }

ImVec2 P2(const PView& v, Pt p) { return v.toScreen(p.x, p.y); }

// refraction of unit direction d at a surface with unit normal n (pointing against d side is handled inside). Returns false on total internal reflection.
bool refractDir(Pt d, Pt n, double n1, double n2, Pt& out) {
    double c = -(d.x * n.x + d.y * n.y);
    if (c < 0) { n = n * -1; c = -c; }
    double r = n1 / n2, k = 1 - r * r * (1 - c * c);
    if (k < 0) return false;
    double t = r * c - std::sqrt(k);
    out = norm(d * r + n * t);
    return true;
}
Pt reflectDir(Pt d, Pt n) { double k = 2 * (d.x * n.x + d.y * n.y); return norm(d - n * k); }

// intersection of ray (p, d) with segment a-b; returns t>eps
bool hitSeg(Pt p, Pt d, Pt a, Pt b, double& t) {
    Pt e = b - a;
    double den = d.x * e.y - d.y * e.x;
    if (std::fabs(den) < 1e-12) return false;
    Pt q = a - p;
    t = (q.x * e.y - q.y * e.x) / den;
    double u = (q.x * d.y - q.y * d.x) / den;
    return t > 1e-9 && u >= 0 && u <= 1;
}

void drawRay(ImDrawList* dl, const PView& v, const Ray& r, float w, double tNow, bool pulses) {
    for (auto& s : r.segs) dl->AddLine(P2(v, s.a), P2(v, s.b), r.col, w);
    for (auto& s : r.dashed) {
        ImVec2 a = P2(v, s.first), b = P2(v, s.second);
        drawDashedLine(dl, a, b, withAlpha(r.col, 150), w * 0.8f, S(5));
    }
    if (!pulses || r.segs.empty()) return;
    double T = 0;
    for (auto& s : r.segs) T += len(s.b - s.a) * s.slow;
    if (T <= 0) return;
    double period = 60.0;   // length of the animated cycle in "optical cm"
    for (int k = 0; k < 3; k++) {
        double tau = std::fmod(tNow * 28.0 + k * period / 3.0, std::max(period, T + 1));
        if (tau > T) continue;
        for (auto& s : r.segs) {
            double l = len(s.b - s.a) * s.slow;
            if (tau <= l) { double u = tau / l; glowDot(dl, P2(v, s.a + (s.b - s.a) * u), S(3.2f), r.col); break; }
            tau -= l;
        }
    }
}

struct Img { double si, hi, m; bool inf, real; };
Img imageOf(double s, double f, bool mirror) {   // f signed (converging/concave > 0)
    Img im{0, 0, 0, false, true};
    double inv = (f == 0 ? 0 : 1.0 / f) - 1.0 / s;
    if (std::fabs(inv) < 1e-9) { im.inf = true; im.si = 1e18; return im; }
    im.si = 1.0 / inv;
    im.m = -im.si / s;
    im.real = im.si > 0;
    (void)mirror;
    return im;
}

void drawAxisAndGrid(ImDrawList* dl, const PView& v) {
    // faint 1 cm / 10 cm grid
    double step = 10;
    for (double x = std::ceil(v.xmin() / step) * step; x <= v.xmax(); x += step) dl->AddLine(ImVec2(v.toScreen(x, 0).x, v.a.y), ImVec2(v.toScreen(x, 0).x, v.b.y), IM_COL32(0, 0, 0, 14));
    for (double y = std::ceil(v.ymin() / step) * step; y <= v.ymax(); y += step) dl->AddLine(ImVec2(v.a.x, v.toScreen(0, y).y), ImVec2(v.b.x, v.toScreen(0, y).y), IM_COL32(0, 0, 0, 14));
    drawDashedLine(dl, ImVec2(v.a.x, v.toScreen(0, 0).y), ImVec2(v.b.x, v.toScreen(0, 0).y), IM_COL32(90, 90, 100, 200), 1.2f, S(8));
}

void arrow(ImDrawList* dl, const PView& v, Pt base, double hgt, ImU32 c, bool dashed) {
    ImVec2 a = P2(v, base), b = P2(v, {base.x, base.y + hgt});
    if (dashed) drawDashedLine(dl, a, b, c, 2.5f, S(5));
    else drawArrow(dl, a, b, c, 3.0f, S(10));
}

void lensMirror(State& s, ImDrawList* dl, double tNow) {
    PView& v = s.view;
    bool mirror = s.mode <= Convex;
    double fSigned = s.mode == PlaneM ? 0 : (s.mode == Concave || s.mode == Converging) ? s.f : -s.f;
    drawAxisAndGrid(dl, v);
    double H = 20;   // drawn half aperture (cm)
    // the optical element
    ImU32 glass = IM_COL32(120, 190, 235, 120), edge = IM_COL32(40, 100, 170, 255);
    if (mirror) {
        if (s.mode == PlaneM) {
            dl->AddLine(P2(v, {0, -H}), P2(v, {0, H}), edge, 4);
            for (double y = -H; y < H; y += 1.2) dl->AddLine(P2(v, {0, y}), P2(v, {1.0, y - 1.0}), IM_COL32(60, 80, 110, 160), 1.2f);
        } else {
            double R = 2 * std::fabs(fSigned), c = -2 * fSigned, sg = fSigned > 0 ? 1 : -1;
            double yy = std::min(H, R * 0.98);
            std::vector<ImVec2> arc;
            for (int i = -40; i <= 40; i++) { double y = yy * i / 40.0; arc.push_back(P2(v, {c + sg * std::sqrt(R * R - y * y), y})); }
            dl->AddPolyline(arc.data(), (int)arc.size(), edge, 0, 4);
            for (int i = -20; i <= 20; i++) { double y = yy * i / 20.0; double x = c + sg * std::sqrt(R * R - y * y); dl->AddLine(P2(v, {x, y}), P2(v, {x + 1.0, y - 1.0}), IM_COL32(60, 80, 110, 150), 1.2f); }
        }
    } else {
        double th = 0.8, hh = H;   // thickness of centre/edge (cm)
        bool conv = s.mode == Converging;
        // build outline: right edge goes up, left edge goes down (symmetric about x=0)
        std::vector<ImVec2> o;
        for (int i = -30; i <= 30; i++) { double y = hh * i / 30.0, q = (y / hh) * (y / hh); double w = conv ? th * (1 - q) + 0.05 : th * 0.15 + th * q; o.push_back(P2(v, {w, y})); }
        for (int i = 30; i >= -30; i--) { double y = hh * i / 30.0, q = (y / hh) * (y / hh); double w = conv ? th * (1 - q) + 0.05 : th * 0.15 + th * q; o.push_back(P2(v, {-w, y})); }
        dl->AddConvexPolyFilled(o.data(), (int)o.size(), glass);
        dl->AddPolyline(o.data(), (int)o.size(), edge, ImDrawFlags_Closed, 2.5f);
    }
    // focal points / centre of curvature
    if (s.mode != PlaneM) {
        for (int k : {-1, 1}) {
            double fx = mirror ? (k < 0 ? -fSigned : 0) : k * s.f;
            if (mirror && k > 0) continue;
            ImVec2 p = P2(v, {fx, 0});
            dl->AddCircleFilled(p, S(4), IM_COL32(220, 70, 60, 255));
            if (s.labels) label(dl, ImVec2(p.x - S(4), p.y + S(6)), mirror ? "F" : (k < 0 ? "F" : "F'"), IM_COL32(200, 50, 40, 255));
        }
        if (mirror) {
            ImVec2 p = P2(v, {-2 * fSigned, 0});
            dl->AddCircleFilled(p, S(3), IM_COL32(120, 120, 130, 255));
            if (s.labels) label(dl, ImVec2(p.x - S(4), p.y + S(6)), "C", IM_COL32(90, 90, 100, 255));
        } else {
            for (int k : {-1, 1}) {
                ImVec2 p = P2(v, {2.0 * k * s.f, 0});
                dl->AddCircleFilled(p, S(2.5f), IM_COL32(120, 120, 130, 255));
                if (s.labels) label(dl, ImVec2(p.x - S(6), p.y + S(6)), "2F", IM_COL32(90, 90, 100, 255));
            }
        }
    }
    // object and image
    Pt tip{-s.d, s.h};
    ImU32 objC = IM_COL32(30, 130, 70, 255), imgC = IM_COL32(210, 80, 40, 255);
    arrow(dl, v, {-s.d, 0}, s.h, objC, false);
    Img im = imageOf(s.d, fSigned, mirror);
    if (s.mode == PlaneM) { im.si = -s.d; im.m = 1; im.real = false; im.inf = false; }
    double xi = 0, hi = 0;
    if (!im.inf) { xi = s.mode == PlaneM ? s.d : (mirror ? -im.si : im.si); hi = im.m * s.h; }
    if (!im.inf && (!std::isfinite(xi) || !std::isfinite(hi) || std::fabs(xi) > 300 || std::fabs(hi) > 150)) im.inf = true;   // object (almost) at the focus: the image is so far away that it cannot be drawn

    // three principal rays from the arrow tip
    std::vector<Ray> rays;
    ImU32 cols[3] = {IM_COL32(230, 60, 50, 255), IM_COL32(40, 120, 220, 255), IM_COL32(40, 150, 70, 255)};
    double xEnd = mirror ? v.xmin() - 5 : v.xmax() + 5;
    auto extend = [&](Pt p, Pt d) { double k = (xEnd - p.x) / (std::fabs(d.x) < 1e-9 ? 1e-9 : d.x); if (k < 0) k = 0; if (k > 1e4) k = 1e4; return p + d * k; };
    double sg = fSigned >= 0 ? 1 : -1;
    for (int k = 0; k < 3; k++) {
        if (k != 1 && !s.showAll) continue;
        Ray r; r.col = cols[k];
        Pt hit, dir;
        if (s.mode == PlaneM) {
            hit = {0, k == 0 ? s.h : k == 1 ? 0.0 : s.h * 0.5};
            Pt in = norm(hit - tip);
            dir = {-in.x, in.y};
        } else if (k == 0) {                                   // parallel to the axis -> through the far focus
            hit = {0, s.h};
            Pt F{mirror ? -fSigned : fSigned, 0};
            dir = norm((F - hit) * sg);
        } else if (k == 1) {                                   // through the centre / vertex
            hit = {0, 0};
            Pt in = norm(hit - tip);
            dir = mirror ? Pt{-in.x, in.y} : in;
        } else {                                               // aimed at the near focus -> leaves parallel
            Pt F{-fSigned, 0};
            if (std::fabs(F.x - tip.x) < 0.05) continue;       // object in the focal plane: this ray never reaches the mirror
            double u = (0 - tip.x) / (F.x - tip.x);
            hit = {0, tip.y + (F.y - tip.y) * u};
            if (!std::isfinite(hit.y) || std::fabs(hit.y) > 80) continue;   // would miss any realistic mirror / lens
            dir = mirror ? Pt{-1, 0} : Pt{1, 0};
        }
        r.segs.push_back({tip, hit, 1});
        r.segs.push_back({hit, extend(hit, dir), 1});
        bool virt = s.mode == PlaneM || (!im.inf && !im.real);
        if (virt) r.dashed.push_back({hit, {xi, hi}});
        rays.push_back(r);
    }
    for (auto& r : rays) drawRay(dl, v, r, 2.0f, tNow, s.animate);
    // image
    if (!im.inf) {
        bool virt = s.mode == PlaneM || !im.real;
        arrow(dl, v, {xi, 0}, hi, imgC, virt);
        if (s.labels) label(dl, ImVec2(P2(v, {xi, hi}).x + S(6), P2(v, {xi, hi}).y - (hi >= 0 ? S(18) : -S(4))), virt ? TR("virtual image") : TR("real image"), imgC, true);
    }
    if (s.labels) label(dl, ImVec2(P2(v, tip).x + S(6), P2(v, tip).y - S(18)), TR("object"), objC, true);
    // interaction: drag the object
    ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsWindowHovered() || s.drag) {
        ImVec2 m = io.MousePos, tp = P2(v, tip);
        bool near = std::hypot(m.x - tp.x, m.y - tp.y) < S(16);
        if (near && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) s.drag = 1;
        if (near || s.drag) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        if (s.drag && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            s.d = std::clamp(-v.wx(m.x), 1.0, 150.0);
            s.h = std::clamp(v.wy(m.y), -18.0, 18.0);
            if (std::fabs(s.h) < 0.5) s.h = 0.5;
        } else s.drag = 0;
    }
}

void refraction(State& s, ImDrawList* dl, double tNow) {
    PView& v = s.view;
    Pt O{0, 0};
    // two media
    ImVec2 a = v.a, b = v.b, y0 = P2(v, O);
    auto tint = [](double n, int base) { int al = (int)std::clamp((n - 1.0) * 60.0 + 14, 10.0, 130.0); return IM_COL32(60, 140, 220, al + base); };
    dl->AddRectFilled(ImVec2(a.x, a.y), ImVec2(b.x, y0.y), tint(s.n1, 0));
    dl->AddRectFilled(ImVec2(a.x, y0.y), ImVec2(b.x, b.y), tint(s.n2, 0));
    dl->AddLine(ImVec2(a.x, y0.y), ImVec2(b.x, y0.y), IM_COL32(40, 70, 120, 255), 2.5f);
    drawDashedLine(dl, P2(v, {0, v.ymax()}), P2(v, {0, v.ymin()}), IM_COL32(60, 60, 70, 200), 1.3f, S(7));
    double t1 = s.th1 * PI / 180, L = 22;
    Pt src{-L * std::sin(t1), L * std::cos(t1)};
    double sint2 = s.n1 * std::sin(t1) / s.n2;
    bool tir = sint2 > 1;
    double t2 = tir ? 0 : std::asin(sint2);
    // Fresnel (unpolarised)
    double R = 1;
    if (!tir) {
        double c1 = std::cos(t1), c2 = std::cos(t2);
        double rs = (s.n1 * c1 - s.n2 * c2) / (s.n1 * c1 + s.n2 * c2), rp = (s.n1 * c2 - s.n2 * c1) / (s.n1 * c2 + s.n2 * c1);
        R = 0.5 * (rs * rs + rp * rp);
    }
    Ray inc; inc.col = IM_COL32(230, 70, 40, 255); inc.segs.push_back({src, O, s.n1});
    Ray refl; refl.col = IM_COL32(230, 70, 40, (int)(70 + 185 * R)); refl.segs.push_back({O, {L * std::sin(t1), L * std::cos(t1)}, s.n1});
    drawRay(dl, v, inc, 3.0f, tNow, s.animate);
    drawRay(dl, v, refl, 1.0f + 2.0f * (float)R, tNow + 0.0, s.animate);
    if (!tir) {
        Ray tr; tr.col = IM_COL32(230, 70, 40, (int)(255 * (1 - 0.6 * R)));
        tr.segs.push_back({O, {L * std::sin(t2), -L * std::cos(t2)}, s.n2});
        drawRay(dl, v, tr, 3.0f, tNow, s.animate);
        // angle arcs
        dl->PathArcTo(y0, S(40), (float)(-PI / 2 - t1), -(float)PI / 2, 24);
        dl->PathStroke(IM_COL32(40, 40, 50, 255), 0, 1.5f);
        dl->PathArcTo(y0, S(48), (float)(PI / 2 - t2), (float)(PI / 2), 24);
        dl->PathStroke(IM_COL32(40, 40, 50, 255), 0, 1.5f);
        if (s.labels) {
            label(dl, ImVec2(y0.x - S(52), y0.y - S(64)), "\xCE\xB8\xE2\x82\x81 = " + fmt("%.1f\xC2\xB0", s.th1), IM_COL32(30, 30, 40, 255), true);
            label(dl, ImVec2(y0.x + S(14), y0.y + S(54)), "\xCE\xB8\xE2\x82\x82 = " + fmt("%.1f\xC2\xB0", t2 * 180 / PI), IM_COL32(30, 30, 40, 255), true);
        }
    } else if (s.labels) {
        label(dl, ImVec2(y0.x + S(14), y0.y + S(24)), TR("TOTAL INTERNAL REFLECTION"), IM_COL32(190, 30, 30, 255), true);
    }
    if (s.labels) {
        label(dl, ImVec2(v.a.x + S(10), v.a.y + S(8)), "n\xE2\x82\x81 = " + fmt("%.3g", s.n1) + "   v = c/n\xE2\x82\x81 = " + fmt("%.4g", 299792458.0 / s.n1) + " m/s", IM_COL32(30, 30, 40, 255), true);
        label(dl, ImVec2(v.a.x + S(10), v.b.y - S(26)), "n\xE2\x82\x82 = " + fmt("%.3g", s.n2) + "   v = c/n\xE2\x82\x82 = " + fmt("%.4g", 299792458.0 / s.n2) + " m/s", IM_COL32(30, 30, 40, 255), true);
    }
}

void prism(State& s, ImDrawList* dl, double tNow) {
    PView& v = s.view;
    double A = s.apex * PI / 180, Ls = 16;
    Pt apex{0, Ls * std::cos(A / 2) * 0.5}, bl{-Ls * std::sin(A / 2), -Ls * std::cos(A / 2) * 0.5}, br{Ls * std::sin(A / 2), -Ls * std::cos(A / 2) * 0.5};
    ImVec2 tri[3] = {P2(v, apex), P2(v, br), P2(v, bl)};
    dl->AddConvexPolyFilled(tri, 3, IM_COL32(150, 200, 240, 110));
    dl->AddPolyline(tri, 3, IM_COL32(40, 100, 170, 255), ImDrawFlags_Closed, 2.5f);
    // incoming white ray towards the middle of the left face
    Pt M1 = (apex + bl) * 0.5;
    Pt faceDir = norm(apex - bl);
    Pt nOut{-faceDir.y, faceDir.x};                 // outward normal of the left face (points to the left/up)
    if (nOut.x > 0) nOut = nOut * -1;
    double ang = -A / 2 + s.inc * PI / 180;
    Pt d0{std::cos(ang), std::sin(ang)};
    Pt start = M1 - d0 * 22;
    Ray white; white.col = IM_COL32(60, 60, 70, 255); white.segs.push_back({start, M1, 1});
    drawRay(dl, v, white, 3.0f, tNow, s.animate);
    double devGreen = 0;
    bool anyTIR = false;
    for (int k = 0; k < 7; k++) {
        double nm = 700 - k * 50;   // red .. violet
        double um = nm / 1000.0, n = s.nPrism + s.disp * (1.0 / (um * um) - 1.0 / (0.589 * 0.589));
        Pt d1;
        if (!refractDir(d0, nOut, 1.0, n, d1)) continue;
        // second face (right face): from apex to br
        double t;
        Ray r; r.col = wavelengthColor(nm);
        Pt p2;
        if (!hitSeg(M1, d1, apex, br, t)) {   // leaves through the base instead
            if (!hitSeg(M1, d1, bl, br, t)) continue;
            p2 = M1 + d1 * t; r.segs.push_back({M1, p2, n});
            Pt nb{0, -1}, d2;
            if (refractDir(d1, nb, n, 1.0, d2)) r.segs.push_back({p2, p2 + d2 * 30, 1});
            else anyTIR = true;
            drawRay(dl, v, r, 1.8f, tNow, s.animate);
            continue;
        }
        p2 = M1 + d1 * t;
        r.segs.push_back({M1, p2, n});
        Pt fd = norm(br - apex), n2o{fd.y, -fd.x};
        if (n2o.x < 0) n2o = n2o * -1;
        Pt d2;
        if (refractDir(d1, n2o, n, 1.0, d2)) {
            r.segs.push_back({p2, p2 + d2 * 40, 1});
            if (k == 2) devGreen = std::acos(std::clamp(d0.x * d2.x + d0.y * d2.y, -1.0, 1.0)) * 180 / PI;
        } else {
            anyTIR = true;
            Pt rf = reflectDir(d1, n2o);
            r.segs.push_back({p2, p2 + rf * 8, n});
        }
        drawRay(dl, v, r, 1.8f, tNow + k * 0.07, s.animate);
    }
    if (s.labels) {
        label(dl, ImVec2(v.a.x + S(10), v.a.y + S(8)), TR("Deviation (green light)") + std::string(": ") + fmt("%.2f\xC2\xB0", devGreen), IM_COL32(30, 30, 40, 255), true);
        double nG = s.nPrism + s.disp * (1.0 / (0.55 * 0.55) - 1.0 / (0.589 * 0.589));
        double sd = nG * std::sin(A / 2);
        if (sd <= 1) label(dl, ImVec2(v.a.x + S(10), v.a.y + S(34)), TR("Minimum deviation") + std::string(": ") + fmt("%.2f\xC2\xB0", 2 * std::asin(sd) * 180 / PI - s.apex), IM_COL32(30, 30, 40, 255), true);
        if (anyTIR) label(dl, ImVec2(v.a.x + S(10), v.a.y + S(60)), TR("Some rays are totally reflected inside the prism"), IM_COL32(190, 30, 30, 255), true);
    }
}

}  // namespace

void opticsGoSandbox() { S_.mode = Sandbox; }
bool opticsIsSandbox() { return S_.mode == Sandbox; }
std::string opticsStateSnapshot() {
    State& s = S_;
    std::string o;
    o += labLine("omode", {(double)s.mode, s.d, s.h, s.f, s.n1, s.n2, s.th1, s.apex, s.nPrism, s.disp, s.inc, s.speed, s.t, (double)s.animate, (double)s.showAll, (double)s.labels});
    o += labLine("oview", {s.view.cx, s.view.cy, s.view.sx, s.view.sy});
    return o;
}
void opticsStateRestore(const LabText& t) {
    State& s = S_;
    s.mode = t.get("omode") ? std::clamp((int)t.num("omode", Sandbox, 1), 0, (int)NMODES - 1) : (int)Sandbox;
    s.d = t.num("omode", 30, 2); s.h = t.num("omode", 6, 3); s.f = t.num("omode", 12, 4); s.n1 = t.num("omode", 1, 5); s.n2 = t.num("omode", 1.5, 6); s.th1 = t.num("omode", 40, 7);
    s.apex = t.num("omode", 60, 8); s.nPrism = t.num("omode", 1.52, 9); s.disp = t.num("omode", 0.0042, 10); s.inc = t.num("omode", 48, 11);
    s.speed = t.num("omode", 1, 12); s.t = t.num("omode", 0, 13); s.animate = t.num("omode", 1, 14) != 0; s.showAll = t.num("omode", 1, 15) != 0; s.labels = t.num("omode", 1, 16) != 0;
    double sx = t.num("oview", 0, 3), sy = t.num("oview", 0, 4);
    if (sx > 0 && sy > 0) { s.view.cx = t.num("oview", 0, 1); s.view.cy = t.num("oview", 0, 2); s.view.sx = sx; s.view.sy = sy; s.init = true; }
}

void tabOptics() {
    State& s = S_;
    s.t += ImGui::GetIO().DeltaTime * s.speed * (s.animate ? 1.0 : 0.0);
    beginLeft(0.28f, 340, 430);
    SectionTitle(TR("Optics Lab"));
    note("Light rays are drawn as animated pulses; in glass or water they move slower (v = c/n).");
    ImGui::Spacing();
    for (int i = 0; i < NMODES; i++) {
        static const Icon mi[] = {Icon::OptMirror, Icon::OptCurved, Icon::OptConvexM, Icon::OptLens, Icon::OptConcave, Icon::OptTIR, Icon::OptPrism, Icon::OptPoint};
        if (PillButton(i < 8 ? mi[i] : Icon::Optics, TR(modeKeys[i]), s.mode == i)) { s.mode = i; s.init = false; }
        if (i % 2 == 0 && i != NMODES - 1) ImGui::SameLine();
    }
    ImGui::Spacing();
    if (s.mode == Sandbox) { opticsSandboxPanel(); endLeft(); PView& vs = s.view; bool hv = beginCanvas(vs, IM_COL32(14, 17, 27, 255)); opticsSandboxCanvas(vs, hv); endCanvas(); return; }
    SectionTitle(TR("Settings"));
    bool mirror = s.mode <= Convex, lens = s.mode == Converging || s.mode == Diverging;
    if (mirror || lens) {
        slider("Object distance s (cm)", &s.d, 1, 150, "%.1f");
        slider("Object height h (cm)", &s.h, -18, 18, "%.1f");
        if (s.mode != PlaneM) slider("Focal length (cm, positive number)", &s.f, 2, 60, "%.1f");
    } else if (s.mode == Refract) {
        slider("Refractive index n1 (upper)", &s.n1, 1.0, 2.6, "%.3f");
        slider("Refractive index n2 (lower)", &s.n2, 1.0, 2.6, "%.3f");
        slider("Angle of incidence (degrees)", &s.th1, 0, 89, "%.1f");
        ImGui::TextDisabled("%s", TR("Quick media:"));
        struct { const char* k; double n; } med[] = {{"Air", 1.0003}, {"Water", 1.333}, {"Glass", 1.52}, {"Diamond", 2.417}};
        for (int i = 0; i < 4; i++) {
            if (i) ImGui::SameLine();
            ImGui::PushID(i);
            if (ImGui::SmallButton(TR(med[i].k))) { if (ImGui::GetIO().KeyShift) s.n1 = med[i].n; else s.n2 = med[i].n; }
            ImGui::PopID();
        }
        note("Click = lower medium, Shift+click = upper medium.");
    } else {
        slider("Apex angle (degrees)", &s.apex, 20, 90, "%.1f");
        slider("Refractive index (yellow light)", &s.nPrism, 1.2, 2.0, "%.3f");
        slider("Dispersion B (um^2)", &s.disp, 0.0, 0.05, "%.4f");
        slider("Angle of incidence (degrees)", &s.inc, 5, 85, "%.1f");
    }
    ImGui::Spacing();
    ImGui::Checkbox(TR("Animate light"), &s.animate);
    ImGui::SameLine();
    ImGui::Checkbox(TR("Labels"), &s.labels);
    if (mirror || lens) ImGui::Checkbox(TR("Show all three rays"), &s.showAll);
    if (s.animate) slider("Animation speed", &s.speed, 0.1, 4, "%.2f", true);
    ImGui::Spacing();
    SectionTitle(TR("Results"));
    if (mirror || lens) {
        double fS = s.mode == PlaneM ? 0 : (s.mode == Concave || s.mode == Converging) ? s.f : -s.f;
        Img im = imageOf(s.d, fS, mirror);
        if (s.mode == PlaneM) { im.si = -s.d; im.m = 1; im.real = false; im.inf = false; }
        if (s.mode != PlaneM) formula("\\frac{1}{s}+\\frac{1}{s'}=\\frac{1}{f}", 20);
        formula("m=-\\frac{s'}{s}=\\frac{h'}{h}", 20);
        if (s.mode != PlaneM) row("Focal length f", fmt("%+.2f cm", fS));
        row("Object distance s", fmt("%.2f cm", s.d));
        if (im.inf) { row("Image distance s'", TR("at infinity")); ImGui::TextWrapped("%s", TR("The object is at the focal point: the outgoing rays are parallel and no image forms.")); }
        else {
            row("Image distance s'", fmt("%+.2f cm", im.si));
            row("Magnification m", fmt("%+.3f", im.m));
            row("Image height h'", fmt("%+.2f cm", im.m * s.h));
            std::string d = std::string(im.real && s.mode != PlaneM ? TR("real") : TR("virtual")) + ", " + (im.m < 0 ? TR("inverted") : TR("upright")) + ", " + (std::fabs(im.m) > 1.0001 ? TR("magnified") : std::fabs(im.m) < 0.9999 ? TR("reduced") : TR("same size"));
            row("Image", d, col::accent);
        }
        if (s.mode != PlaneM) row("Optical power", fmt("%+.2f D", 100.0 / fS));
        if (s.mode == Concave || s.mode == Convex) row("Radius of curvature R = 2f", fmt("%.2f cm", 2 * s.f));
        note("Sign convention: f > 0 for concave mirrors and converging lenses. Rays are drawn in the paraxial approximation (thin lens, small angles).");
    } else if (s.mode == Refract) {
        formula("n_1\\sin\\theta_1=n_2\\sin\\theta_2", 20);
        double t1 = s.th1 * PI / 180, st2 = s.n1 * std::sin(t1) / s.n2;
        if (st2 > 1) row("Refraction angle", TR("none (total reflection)"), col::bad);
        else row("Refraction angle", fmt("%.2f\xC2\xB0", std::asin(st2) * 180 / PI));
        if (s.n1 > s.n2) row("Critical angle", fmt("%.2f\xC2\xB0", std::asin(s.n2 / s.n1) * 180 / PI));
        else row("Critical angle", TR("none (light enters a denser medium)"));
        row("Speed in medium 1", fmt("%.5g m/s", 299792458.0 / s.n1));
        row("Speed in medium 2", fmt("%.5g m/s", 299792458.0 / s.n2));
        double t2 = std::asin(std::min(1.0, st2));
        double R = 1;
        if (st2 <= 1) {
            double c1 = std::cos(t1), c2 = std::cos(t2);
            double rs = (s.n1 * c1 - s.n2 * c2) / (s.n1 * c1 + s.n2 * c2), rp = (s.n1 * c2 - s.n2 * c1) / (s.n1 * c2 + s.n2 * c1);
            R = 0.5 * (rs * rs + rp * rp);
        }
        row("Reflected (Fresnel)", fmt("%.2f %%", 100 * R));
        row("Transmitted", fmt("%.2f %%", 100 * (1 - R)));
        note("The thin reflected ray is the part of the light that bounces off the surface; its brightness follows the Fresnel equations for unpolarised light.");
    } else {
        formula("n=\\frac{\\sin\\frac{A+\\delta_{min}}{2}}{\\sin\\frac{A}{2}}", 22);
        note("Blue light is slowed more than red (dispersion, Cauchy model n = n0 + B/lambda^2), so white light fans out into a spectrum.");
    }
    endLeft();
    PView& v = s.view;
    bool hov = beginCanvas(v, IM_COL32(252, 253, 255, 255));
    if (!s.init) {
        s.init = true;
        v.cx = (s.mode == Refract || s.mode == Prism) ? 0 : 5;
        v.cy = 0;
        float w = v.b.x - v.a.x;
        v.sx = v.sy = (s.mode == Refract || s.mode == Prism) ? std::max(6.0f, w / 70.0f) : std::max(4.0f, w / 130.0f);
    }
    plotInteract(v, hov, true, false);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(v.a, v.b, true);
    if (s.mode <= Diverging) lensMirror(s, dl, s.t);
    else if (s.mode == Refract) refraction(s, dl, s.t);
    else prism(s, dl, s.t);
    dl->PopClipRect();
    if (s.mode <= Diverging)
        label(dl, ImVec2(v.a.x + S(10), v.b.y - S(26)), TR("Drag the object tip with the mouse. Wheel = zoom, right/middle drag = pan."), IM_COL32(110, 110, 125, 255));
    endCanvas();
}

}  // namespace ui
