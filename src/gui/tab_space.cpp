// Space Lab: double-precision N-body gravity, black holes (Schwarzschild quantities), spacetime "rubber sheet" and Flamm paraboloid views.
#include "labkit.h"
#include "../phys/nbody.h"
#include "labio.h"
#include "shell.h"
#include "undo.h"
#include "app.h"
#include "tutorial.h"
#include <set>
#include <cstdlib>
#include <cstring>
#include <deque>

namespace ui {
namespace {
using namespace lab;
using namespace phys;

enum View { Top, Sheet, Flamm };

struct Trail { std::deque<ImVec2> pts; };   // world positions are kept as float pairs relative to nothing (metres, may be large)

struct State {
    Space sim, initial;
    std::vector<std::deque<std::pair<double, double>>> trails;
    int preset = 0;
    bool running = true, showTrails = true, showLabels = true, showRings = true, follow = false;
    int viewMode = Top;
    double timeScale = 86400.0 * 10;          // simulated seconds per real second
    double tilt = 55, spin = 20, depth = 0.45;
    int sel = -1;
    bool addMode = false, addOrbit = false;
    int addKind = 0;
    bool showVel = true, showForce = false, showOrbit = true;
    double orbitE = 0.0;
    bool dragging = false, moving = false;
    int orbitTarget = 0;
    double orbitDist = 1.0;      // in AU
    double dragX = 0, dragY = 0;
    double e0 = 0, l0 = 0;
    double limited = 1.0;
    PView view;
    bool fitReq = true;
    // black hole calculator
    double bhMass = 10;                        // solar masses
    double bhR = 10;                           // observer radius in r_s
    double flammT = 0;
    bool first = true;
    // multi-selection (sel stays the primary body for the inspector), undo and clipboard
    std::set<int> msel;
    UndoStack undo;
    std::string lastKey;                       // static part of the last committed state
    bool touched = false, dynEdit = false, undoReset = true;
    int baseCount = 0;
    std::vector<SBody> clip;
    bool band = false; ImVec2 bandA{0, 0};
};
State S_;

const char* presetKeys[] = {"Sun and Earth", "Sun, Earth and Moon", "Inner solar system", "Binary star", "Figure-eight three-body orbit", "Gravitational slingshot", "Black hole with a star", "Star orbiting a supermassive black hole (S2-like)", "Probes close to a black hole (relativistic scale)", "Whole solar system", "Planets around a black hole", "Jupiter and the Galilean moons", "Pluto and Charon (binary)", "Halley's comet (eccentric orbit)", "Empty space"};
const int NPRE = 14 + 1;

SBody mk(const char* name, double m, double radius, unsigned col, double x = 0, double y = 0, double vx = 0, double vy = 0) {
    SBody b; b.name = name; b.m = m; b.radius = radius; b.color = col; b.x = x; b.y = y; b.vx = vx; b.vy = vy; return b;
}
unsigned C(int r, int g, int b) { return IM_COL32(r, g, b, 255); }
double circV(double M, double a) { return std::sqrt(kG * M / a); }

void buildPreset(State& s, int k) {
    Space& sp = s.sim;
    sp.b.clear();
    sp.time = 0;
    sp.pseudoGR = false;
    sp.merge = true;
    s.sel = -1; s.msel.clear(); s.undoReset = true; s.baseCount = 0;
    double year = 3.15576e7;
    (void)year;
    switch (k) {
        case 0: {
            sp.b.push_back(mk("Sun", kSun, 6.957e8, C(255, 190, 40)));
            double ra = 1.4710e11, v = 30290;
            sp.b.push_back(mk("Earth", kEarth, 6.371e6, C(60, 130, 230), ra, 0, 0, v));
            s.timeScale = 86400.0 * 20;
            break;
        }
        case 1: {
            sp.b.push_back(mk("Sun", kSun, 6.957e8, C(255, 190, 40)));
            double a = kAU, v = circV(kSun, a);
            sp.b.push_back(mk("Earth", kEarth, 6.371e6, C(60, 130, 230), a, 0, 0, v));
            sp.b.push_back(mk("Moon", 7.342e22, 1.7374e6, C(170, 170, 175), a + 3.844e8, 0, 0, v + 1022));
            s.timeScale = 86400.0 * 1.0;
            break;
        }
        case 2: {
            sp.b.push_back(mk("Sun", kSun, 6.957e8, C(255, 190, 40)));
            struct { const char* n; double m, r, a; unsigned c; } pl[] = {{"Mercury", 3.3011e23, 2.44e6, 5.791e10, C(150, 150, 150)}, {"Venus", 4.8675e24, 6.05e6, 1.082e11, C(230, 180, 90)}, {"Earth", kEarth, 6.371e6, kAU, C(60, 130, 230)}, {"Mars", 6.4171e23, 3.39e6, 2.279e11, C(210, 90, 60)}};
            double ph = 0;
            for (auto& p : pl) { sp.b.push_back(mk(p.n, p.m, p.r, p.c, p.a * std::cos(ph), p.a * std::sin(ph), -circV(kSun, p.a) * std::sin(ph), circV(kSun, p.a) * std::cos(ph))); ph += 1.3; }
            s.timeScale = 86400.0 * 15;
            break;
        }
        case 3: {
            double M = kSun, a = 0.6 * kAU, v = std::sqrt(kG * 2 * M / (2 * a)) / 2 * 1.0;
            v = std::sqrt(kG * M / (4 * a));          // each star orbits the centre at radius a/2... separation a
            sp.b.push_back(mk("Star A", M, 7e8, C(255, 170, 60), -a / 2, 0, 0, -v));
            sp.b.push_back(mk("Star B", 0.8 * M, 6e8, C(120, 170, 255), a / 2 * 1.25, 0, 0, v * 1.25));
            // exact circular binary: v_i = m_j * sqrt(G / (a * (mi+mj)))
            double Mt = sp.b[0].m + sp.b[1].m, sep = a / 2 + a / 2 * 1.25;
            double w = std::sqrt(kG * Mt / (sep * sep * sep));
            double r1 = sep * sp.b[1].m / Mt, r2 = sep * sp.b[0].m / Mt;
            sp.b[0].x = -r1; sp.b[1].x = r2; sp.b[0].vy = -w * r1; sp.b[1].vy = w * r2;
            s.timeScale = 86400.0 * 4;
            break;
        }
        case 4: {
            double M = 2e30, R = 1e11, V = std::sqrt(kG * M / R);
            SBody a = mk("A", M, 5e9, C(255, 120, 90)), b = mk("B", M, 5e9, C(90, 200, 120)), c = mk("C", M, 5e9, C(90, 140, 255));
            a.x = -0.97000436 * R; a.y = 0.24308753 * R; b.x = -a.x; b.y = -a.y;
            c.vx = -0.93240737 * V; c.vy = -0.86473146 * V; a.vx = b.vx = -c.vx / 2; a.vy = b.vy = -c.vy / 2;
            sp.b = {a, b, c};
            s.timeScale = R / V / 3.0;
            break;
        }
        case 5: {
            sp.b.push_back(mk("Sun", kSun, 6.957e8, C(255, 190, 40)));
            double aJ = 7.785e11;
            sp.b.push_back(mk("Jupiter", 1.8982e27, 6.99e7, C(220, 160, 110), aJ, 0, 0, circV(kSun, aJ)));
            // probe approaches from the inside, passes ahead of Jupiter
            sp.b.push_back(mk("Probe", 1000, 10, C(80, 80, 80), 4e11, -5e11, 8000, 14000));
            s.timeScale = 86400.0 * 25;
            break;
        }
        case 6: {
            double M = 10 * kSun, rs = schwarzschild(M);
            SBody bh = mk("Black hole", M, rs, C(30, 30, 40)); bh.blackHole = true;
            sp.b.push_back(bh);
            double a = 5e9;
            sp.b.push_back(mk("Star", kSun, 6.957e8, C(255, 190, 40), a, 0, 0, circV(M + kSun, a)));
            sp.b.push_back(mk("Planet", 1e27, 3e7, C(110, 160, 230), -1.2e9, 0, 0, -circV(M, 1.2e9)));
            s.timeScale = 3000;
            break;
        }
        case 8: {
            double M = 10 * kSun, rs = schwarzschild(M);
            SBody bh = mk("Black hole", M, rs, C(30, 30, 40)); bh.blackHole = true;
            sp.b.push_back(bh);
            auto pw = [&](double r) { return std::sqrt(kG * M * r) / (r - rs); };   // circular speed with the pseudo-Newtonian force
            sp.b.push_back(mk("Probe A (6 r_s)", 1000, 3, C(60, 150, 90), 6 * rs, 0, 0, pw(6 * rs)));
            sp.b.push_back(mk("Probe B (2.2 r_s)", 1000, 3, C(220, 80, 60), 0, 2.2 * rs, -pw(2.2 * rs), 0));
            sp.pseudoGR = true;
            s.timeScale = 0.2;
            break;
        }
        case 7: {
            double M = 4.3e6 * kSun, a = 1.45e14, e = 0.88;
            SBody bh = mk("Sgr A*-like black hole", M, schwarzschild(M), C(30, 30, 40)); bh.blackHole = true;
            sp.b.push_back(bh);
            double ra = a * (1 + e);
            sp.b.push_back(mk("S2-like star", 14 * kSun, 7e9, C(150, 190, 255), ra, 0, 0, std::sqrt(kG * M * (1 - e) / (a * (1 + e)))));
            s.timeScale = 86400.0 * 60;
            break;
        }
        case 9: {
            sp.b.push_back(mk("Sun", kSun, 6.957e8, C(255, 190, 40)));
            struct { const char* n; double m, r, a; unsigned c; } pl[] = {
                {"Mercury", 3.3011e23, 2.44e6, 5.791e10, C(150, 150, 150)}, {"Venus", 4.8675e24, 6.05e6, 1.082e11, C(230, 180, 90)},
                {"Earth", kEarth, 6.371e6, kAU, C(60, 130, 230)}, {"Mars", 6.4171e23, 3.39e6, 2.279e11, C(210, 90, 60)},
                {"Jupiter", 1.8982e27, 6.99e7, 7.785e11, C(220, 160, 110)}, {"Saturn", 5.6834e26, 5.82e7, 1.4335e12, C(220, 200, 140)},
                {"Uranus", 8.681e25, 2.536e7, 2.8725e12, C(130, 210, 220)}, {"Neptune", 1.024e26, 2.462e7, 4.4951e12, C(70, 100, 220)}};
            double ph = 0.4;
            for (auto& p : pl) { sp.b.push_back(mk(p.n, p.m, p.r, p.c, p.a * std::cos(ph), p.a * std::sin(ph), -circV(kSun, p.a) * std::sin(ph), circV(kSun, p.a) * std::cos(ph))); ph += 0.85; }
            s.timeScale = 86400.0 * 180;
            break;
        }
        case 10: {
            double M = 10 * kSun, rs = schwarzschild(M);
            SBody bh = mk("Black hole", M, rs, C(30, 30, 40)); bh.blackHole = true;
            sp.b.push_back(bh);
            double ra[] = {1.0e8, 1.6e8, 2.5e8, 4.0e8};
            unsigned cc[] = {C(230, 120, 70), C(110, 170, 230), C(120, 200, 120), C(200, 160, 220)};
            for (int i = 0; i < 4; i++) {
                double ph = 1.5 * i;
                double v = std::sqrt(kG * M / ra[i]);
                sp.b.push_back(mk(fmt("Planet %d", i + 1).c_str(), kEarth, 6.371e6, cc[i], ra[i] * std::cos(ph), ra[i] * std::sin(ph), -v * std::sin(ph), v * std::cos(ph)));
            }
            sp.pseudoGR = true;
            s.timeScale = 40;
            break;
        }
        case 11: {   // Jupiter and the four Galilean moons on (nearly) circular orbits: Kepler's third law is visible
            double M = 1.8982e27;
            sp.b.push_back(mk("Jupiter", M, 6.9911e7, C(220, 160, 110)));
            struct { const char* n; double m, r, a; unsigned c; } mo[] = {{"Io", 8.93e22, 1.8216e6, 4.217e8, C(235, 205, 90)}, {"Europa", 4.80e22, 1.5608e6, 6.711e8, C(200, 190, 170)},
                                                                         {"Ganymede", 1.482e23, 2.6341e6, 1.0704e9, C(150, 140, 130)}, {"Callisto", 1.076e23, 2.4103e6, 1.8827e9, C(90, 85, 80)}};
            double ph = 0.3;
            for (auto& q : mo) { double v = circV(M + q.m, q.a); sp.b.push_back(mk(q.n, q.m, q.r, q.c, q.a * std::cos(ph), q.a * std::sin(ph), -v * std::sin(ph), v * std::cos(ph))); ph += 1.9; }
            s.timeScale = 86400.0 * 0.3;
            break;
        }
        case 12: {   // Pluto and Charon orbit a point outside Pluto
            double m1 = 1.303e22, m2 = 1.586e21, d = 1.9596e7, M = m1 + m2, v = circV(M, d);
            sp.b.push_back(mk("Pluto", m1, 1.1883e6, C(200, 170, 140), -d * m2 / M, 0, 0, -v * m2 / M));
            sp.b.push_back(mk("Charon", m2, 6.06e5, C(150, 150, 160), d * m1 / M, 0, 0, v * m1 / M));
            s.timeScale = 86400.0 * 0.8;
            break;
        }
        case 13: {   // Halley's comet: e = 0.967, perihelion 0.586 AU. It sweeps equal areas in equal times.
            sp.b.push_back(mk("Sun", kSun, 6.957e8, C(255, 190, 40)));
            double e = 0.96714, a = 17.834 * kAU, rp = a * (1 - e), vp = std::sqrt(kG * kSun * (1 + e) / rp);
            sp.b.push_back(mk("Halley", 2.2e14, 5500, C(90, 170, 220), rp, 0, 0, vp));
            sp.b.push_back(mk("Earth", kEarth, 6.371e6, C(60, 130, 230), kAU, 0, 0, circV(kSun, kAU)));
            s.timeScale = 86400.0 * 365 * 3;
            break;
        }
        default:
            s.timeScale = 3600;
            break;
    }
    s.initial = sp;
    s.trails.assign(sp.b.size(), {});
    s.e0 = sp.kinetic() + sp.potential();
    s.l0 = sp.angular();
    s.fitReq = true;
    s.limited = 1;
}

std::string fmtDist(double m) {
    double a = std::fabs(m);
    if (a >= 1.5e10) return fmt("%.3g AU", m / kAU);
    if (a >= 1e6) return fmt("%.4g km", m / 1000);
    return fmt("%.4g m", m);
}
std::string fmtTime(double sec) {
    double a = std::fabs(sec);
    if (a >= 3.15576e7 * 2) return fmt("%.3g ", sec / 3.15576e7) + TR("unit.years");
    if (a >= 86400 * 2) return fmt("%.3g ", sec / 86400) + TR("unit.days");
    if (a >= 7200) return fmt("%.3g ", sec / 3600) + TR("unit.hours");
    if (a >= 120) return fmt("%.3g ", sec / 60) + TR("unit.min");
    return fmt("%.3g ", sec) + TR("unit.s");
}

void fitView(State& s) {
    double xmin = 1e300, xmax = -1e300, ymin = 1e300, ymax = -1e300;
    for (auto& b : s.sim.b) { if (!b.alive) continue; xmin = std::min(xmin, b.x); xmax = std::max(xmax, b.x); ymin = std::min(ymin, b.y); ymax = std::max(ymax, b.y); }
    if (xmin > xmax) { xmin = ymin = -1e11; xmax = ymax = 1e11; }
    double ext = std::max({xmax - xmin, ymax - ymin, 1.0});
    s.view.cx = 0.5 * (xmin + xmax); s.view.cy = 0.5 * (ymin + ymax);
    double w = std::min(s.view.b.x - s.view.a.x, s.view.b.y - s.view.a.y);
    s.view.sx = s.view.sy = w / (ext * 1.5);
}

// potential-well depth used by the rubber-sheet picture (0 .. 1 per body, saturating)
double wellDepth(const State& s, double x, double y, double soft) {
    double z = 0;
    double mmax = 0;
    for (auto& b : s.sim.b) if (b.alive) mmax = std::max(mmax, b.m);
    for (auto& b : s.sim.b) {
        if (!b.alive) continue;
        double r = std::hypot(x - b.x, y - b.y);
        double w = std::cbrt(b.m / mmax);
        z += w * soft / (r + soft);
    }
    return z;
}

ImVec2 proj(const State& s, double X, double Y, double Z, ImVec2 mid, double scale) {
    double th = s.tilt * PI / 180, sp = s.spin * PI / 180;
    double x1 = X * std::cos(sp) - Y * std::sin(sp), y1 = X * std::sin(sp) + Y * std::cos(sp);
    double yy = y1 * std::sin(th) + Z * std::cos(th);
    (void)yy;
    return ImVec2((float)(mid.x + x1 * scale), (float)(mid.y - (y1 * std::sin(th) + Z * std::cos(th)) * scale));
}

void drawBodyDot(ImDrawList* dl, ImVec2 p, float r, unsigned col, bool bh, bool selected) {
    if (bh) {
        dl->AddCircleFilled(p, r * 1.9f, IM_COL32(255, 160, 40, 60), 32);
        dl->AddCircleFilled(p, r * 1.35f, IM_COL32(255, 200, 90, 130), 32);
        dl->AddCircleFilled(p, r, IM_COL32(8, 8, 14, 255), 32);
    } else {
        dl->AddCircleFilled(p, r * 1.0f, col, 24);
        dl->AddCircle(p, r, IM_COL32(0, 0, 0, 90), 24, 1.2f);
    }
    if (selected) dl->AddCircle(p, r + S(5), IM_COL32(255, 255, 255, 230), 32, 2.0f);
}

void topView(State& s, ImDrawList* dl) {
    PView& v = s.view;
    // star-field-ish grid
    drawGrid(dl, v, false, false);
    for (size_t i = 0; i < s.sim.b.size(); i++) {
        const SBody& b = s.sim.b[i];
        if (!b.alive) continue;
        if (s.showTrails && i < s.trails.size() && s.trails[i].size() > 1) {
            std::vector<ImVec2> pts;
            for (auto& q : s.trails[i]) pts.push_back(v.toScreen(q.first, q.second));
            ImU32 c = b.blackHole ? IM_COL32(255, 190, 90, 255) : b.color;
            for (size_t k = 1; k < pts.size(); k++) {
                int a = (int)(30 + 200.0 * k / pts.size());
                dl->AddLine(pts[k - 1], pts[k], withAlpha(c, a), 1.8f);
            }
        }
        ImVec2 p = v.toScreen(b.x, b.y);
        if (s.showRings && b.blackHole) {
            double rs = schwarzschild(b.m);
            struct { double k; ImU32 c; const char* n; } rings[] = {{1.0, IM_COL32(0, 0, 0, 255), "event horizon"}, {1.5, IM_COL32(255, 150, 30, 255), "photon sphere"}, {3.0, IM_COL32(60, 150, 90, 255), "ISCO"}};
            for (auto& r : rings) {
                float px = (float)(r.k * rs * v.sx);
                if (px > 2 && px < 4000) {
                    dl->AddCircle(p, px, r.c, 64, 1.5f);
                    if (px > S(12) && s.showLabels) dl->AddText(ImVec2(p.x + px * 0.707f + 3, p.y - px * 0.707f - 14), r.c, TR(r.n));
                }
            }
        }
        float rad = (float)(b.radius * v.sx);
        float draw = std::max(rad, S(3.5f) + S(1.5f) * (float)std::log10(std::max(b.m / 1e20, 1.0)) * 0.4f);
        if (b.blackHole) draw = std::max(rad, S(4.0f));
        drawBodyDot(dl, p, draw, b.color, b.blackHole, s.msel.count((int)i) > 0);
        if (s.showLabels) dl->AddText(ImVec2(p.x + draw + S(5), p.y - S(8)), IM_COL32(30, 35, 50, 255), TR(b.name.c_str()));
    }
    // osculating (Kepler) orbit of the selected body around the chosen target
    if (s.showOrbit && s.sel >= 0 && s.sel < (int)s.sim.b.size() && s.sim.b[s.sel].alive) {
        const SBody& b = s.sim.b[s.sel];
        int nt = -1, k = 0;
        for (size_t i = 0; i < s.sim.b.size(); i++) if (s.sim.b[i].alive && (int)i != s.sel) { if (k++ == s.orbitTarget) nt = (int)i; }
        if (nt >= 0) {
            const SBody& t = s.sim.b[nt];
            double rx = b.x - t.x, ry = b.y - t.y, vx = b.vx - t.vx, vy = b.vy - t.vy, mu = kG * (t.m + b.m);
            double r = std::hypot(rx, ry), v2 = vx * vx + vy * vy, rv = rx * vx + ry * vy;
            if (r > 0 && mu > 0) {
                double ex = ((v2 - mu / r) * rx - rv * vx) / mu, ey = ((v2 - mu / r) * ry - rv * vy) / mu, e = std::hypot(ex, ey), eps = v2 / 2 - mu / r;
                if (eps < 0 && e < 0.9999) {
                    double a = -mu / (2 * eps), pp = a * (1 - e * e), w = std::atan2(ey, ex);
                    std::vector<ImVec2> pts;
                    for (int i = 0; i <= 180; i++) { double th = 2 * PI * i / 180.0, rr = pp / (1 + e * std::cos(th)); pts.push_back(v.toScreen(t.x + rr * std::cos(th + w), t.y + rr * std::sin(th + w))); }
                    dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(120, 90, 200, 150), ImDrawFlags_Closed, 1.4f);
                }
            }
        }
    }
    // vectors: velocity (red) and net gravitational force (blue), scaled so the largest arrow is about 80 px
    if (s.showVel || s.showForce) {
        std::vector<double> fx(s.sim.b.size(), 0), fy(s.sim.b.size(), 0);
        double vmax = 0, fmax = 0;
        for (size_t i = 0; i < s.sim.b.size(); i++) {
            const SBody& a = s.sim.b[i];
            if (!a.alive) continue;
            vmax = std::max(vmax, std::hypot(a.vx, a.vy));
            for (size_t j = 0; j < s.sim.b.size(); j++) {
                const SBody& c = s.sim.b[j];
                if (j == i || !c.alive) continue;
                double dx = c.x - a.x, dy = c.y - a.y, r2 = dx * dx + dy * dy + 1e-9, r = std::sqrt(r2), F = kG * a.m * c.m / r2;
                fx[i] += F * dx / r; fy[i] += F * dy / r;
            }
            fmax = std::max(fmax, std::hypot(fx[i], fy[i]));
        }
        for (size_t i = 0; i < s.sim.b.size(); i++) {
            const SBody& a = s.sim.b[i];
            if (!a.alive) continue;
            ImVec2 p = v.toScreen(a.x, a.y);
            double sp = std::hypot(a.vx, a.vy), F = std::hypot(fx[i], fy[i]);
            if (s.showVel && sp > 0 && vmax > 0) {
                double L = std::max(10.0, 80.0 * sp / vmax) * dpiScale;
                ImVec2 q(p.x + (float)(a.vx / sp * L), p.y - (float)(a.vy / sp * L));
                drawArrow(dl, p, q, IM_COL32(215, 60, 45, 255), 2.2f, S(9));
                if (s.showLabels) dl->AddText(ImVec2(q.x + S(4), q.y - S(8)), IM_COL32(190, 40, 30, 255), fmt("v=%.3g m/s", sp).c_str());
            }
            if (s.showForce && F > 0 && fmax > 0) {
                double L = std::max(10.0, 80.0 * std::sqrt(F / fmax)) * dpiScale;   // square-root scale so small forces stay visible
                ImVec2 q(p.x + (float)(fx[i] / F * L), p.y - (float)(fy[i] / F * L));
                drawArrow(dl, p, q, IM_COL32(40, 110, 220, 255), 2.2f, S(9));
                if (s.showLabels) dl->AddText(ImVec2(q.x + S(4), q.y + S(2)), IM_COL32(30, 90, 190, 255), fmt("F=%.3g N", F).c_str());
            }
        }
    }
    // add-mode preview
    if (s.addMode && s.dragging && !s.addOrbit) {
        ImVec2 a = v.toScreen(s.dragX, s.dragY), m = ImGui::GetIO().MousePos;
        drawArrow(dl, a, m, IM_COL32(220, 70, 50, 255), 2.5f, S(10));
        double dx = v.wx(m.x) - s.dragX, dy = v.wy(m.y) - s.dragY;
        double speed = std::hypot(dx, dy) / s.timeScale;
        label(dl, ImVec2(m.x + S(10), m.y), fmt("v = %.4g m/s", speed), IM_COL32(190, 40, 30, 255), true);
    }
    // scale bar
    double bar = niceStep(140.0 * dpiScale / v.sx);
    ImVec2 b0(v.a.x + S(14), v.b.y - S(20)), b1(b0.x + (float)(bar * v.sx), b0.y);
    dl->AddLine(b0, b1, IM_COL32(20, 20, 30, 255), 3);
    label(dl, ImVec2(b0.x, b0.y - S(20)), fmtDist(bar), IM_COL32(20, 20, 30, 255), true);
}

void sheetView(State& s, ImDrawList* dl) {
    PView& v = s.view;
    ImVec2 mid = v.mid();
    // the sheet covers the visible region of the top view
    double half = 0.5 * std::min(v.b.x - v.a.x, v.b.y - v.a.y) / v.sx * 0.95;
    double cx = v.cx, cy = v.cy;
    double scale = v.sx;                                   // pixels per metre in the plane
    double soft = half * 0.08;
    double depthM = half * s.depth * 2.2;                  // depth in metres of the deepest funnel
    int N = 36;
    auto P = [&](double x, double y) {
        double z = -wellDepth(s, x, y, soft) * depthM;
        return proj(s, x - cx, y - cy, z, mid, scale);
    };
    for (int i = 0; i <= N; i++) {
        double u = -half + 2 * half * i / N;
        std::vector<ImVec2> l1, l2;
        for (int j = 0; j <= 4 * N; j++) {
            double w = -half + 2 * half * j / (4 * N);
            l1.push_back(P(cx + u, cy + w));
            l2.push_back(P(cx + w, cy + u));
        }
        ImU32 c = IM_COL32(60, 110, 200, 150);
        dl->AddPolyline(l1.data(), (int)l1.size(), c, 0, 1.2f);
        dl->AddPolyline(l2.data(), (int)l2.size(), c, 0, 1.2f);
    }
    for (size_t i = 0; i < s.sim.b.size(); i++) {
        const SBody& b = s.sim.b[i];
        if (!b.alive) continue;
        double z = -wellDepth(s, b.x, b.y, soft) * depthM;
        ImVec2 p = proj(s, b.x - cx, b.y - cy, z, mid, scale);
        float draw = S(5.0f) + S(1.5f) * (float)std::log10(std::max(b.m / 1e20, 1.0)) * 0.4f;
        drawBodyDot(dl, p, draw, b.color, b.blackHole, s.msel.count((int)i) > 0);
        if (s.showLabels) dl->AddText(ImVec2(p.x + draw + S(5), p.y - S(8)), IM_COL32(30, 35, 50, 255), TR(b.name.c_str()));
    }
    label(dl, ImVec2(v.a.x + S(12), v.a.y + S(10)), TR("Rubber-sheet picture: depth shows the gravitational potential. It is an analogy, not the exact geometry."), IM_COL32(90, 90, 105, 255));
}

void flammView(State& s, ImDrawList* dl) {
    PView& v = s.view;
    ImVec2 mid = v.mid();
    // Flamm's paraboloid of a Schwarzschild black hole: z = 2 sqrt(rs (r - rs)); units of rs
    double rMax = 14;
    double scale = 0.42 * std::min(v.b.x - v.a.x, v.b.y - v.a.y) / rMax;
    double spin = s.spin * PI / 180 + s.flammT * 0.15;
    State tmp = s; tmp.spin = spin * 180 / PI;
    auto z = [rMax](double r) { return -2 * std::sqrt(std::max(r - 1, 0.0)) * 1.0 + 2 * std::sqrt(rMax - 1); };
    auto P = [&](double r, double phi) { return proj(tmp, r * std::cos(phi), r * std::sin(phi), z(r) - 3.0, mid, scale); };
    // rings
    for (double r = 1; r <= rMax; r += (r < 4 ? 0.5 : 1.0)) {
        std::vector<ImVec2> ring;
        for (int i = 0; i <= 90; i++) ring.push_back(P(r, 2 * PI * i / 90));
        bool special = std::fabs(r - 1.0) < 1e-9 || std::fabs(r - 1.5) < 1e-9 || std::fabs(r - 3.0) < 1e-9;
        ImU32 c = std::fabs(r - 1.0) < 1e-9 ? IM_COL32(20, 20, 30, 255) : std::fabs(r - 1.5) < 1e-9 ? IM_COL32(255, 150, 30, 255) : std::fabs(r - 3.0) < 1e-9 ? IM_COL32(40, 150, 90, 255) : IM_COL32(60, 110, 200, 130);
        dl->AddPolyline(ring.data(), (int)ring.size(), c, ImDrawFlags_Closed, special ? 2.6f : 1.1f);
    }
    for (int k = 0; k < 24; k++) {
        std::vector<ImVec2> ln;
        for (int i = 0; i <= 60; i++) { double r = 1 + (rMax - 1) * i / 60.0; ln.push_back(P(r, 2 * PI * k / 24.0)); }
        dl->AddPolyline(ln.data(), (int)ln.size(), IM_COL32(60, 110, 200, 90), 0, 1.0f);
    }
    // observer
    double ro = std::clamp(s.bhR, 1.0, rMax);
    ImVec2 po = P(ro, 0.7);
    glowDot(dl, po, S(5), IM_COL32(230, 80, 40, 255));
    label(dl, ImVec2(po.x + S(10), po.y - S(8)), fmt("r = %.3g r_s", s.bhR), IM_COL32(190, 50, 30, 255), true);
    label(dl, ImVec2(v.a.x + S(12), v.a.y + S(10)), TR("Flamm's paraboloid: the curved SPACE (not spacetime) around a non-rotating black hole. Black ring = horizon, orange = photon sphere, green = last stable orbit."), IM_COL32(90, 90, 105, 255));
}

void bhPanel(State& s) {
    double M = s.bhMass * kSun;
    double rs = schwarzschild(M);
    slider("Black hole mass (solar masses)", &s.bhMass, 1e-5, 1e10, "%.4g", true);
    slider("Distance from the centre (units of r_s)", &s.bhR, 1.01, 100, "%.3g", true);
    if (ImGui::SmallButton(TR("Sun"))) s.bhMass = 1;
    ImGui::SameLine(); if (ImGui::SmallButton(TR("10 solar masses"))) s.bhMass = 10;
    ImGui::SameLine(); if (ImGui::SmallButton(TR("Sgr A*"))) s.bhMass = 4.3e6;
    ImGui::SameLine(); if (ImGui::SmallButton(TR("M87*"))) s.bhMass = 6.5e9;
    double r = s.bhR * rs;
    double dil = std::sqrt(1 - rs / r);
    row("Schwarzschild radius r_s", fmtDist(rs));
    row("Photon sphere (1.5 r_s)", fmtDist(1.5 * rs));
    row("Last stable orbit ISCO (3 r_s)", fmtDist(3 * rs));
    row("Mean density inside r_s", fmt("%.3g kg/m^3", M / (4.0 / 3.0 * PI * rs * rs * rs)));
    row("Hawking temperature", fmt("%.3g K", 1.054571817e-34 * kC * kC * kC / (8 * PI * kG * M * 1.380649e-23)));
    row("Time on a clock at r (far time = 1)", fmt("%.4f", dil));
    row("Escape speed at r", fmt("%.5g m/s = %.4f c", std::sqrt(2 * kG * M / r), std::sqrt(rs / r)));
    row("Orbital period at r (Newton)", fmtTime(2 * PI * std::sqrt(r * r * r / (kG * M))));
    double tidal = 2 * kG * M * 70.0 * 1.8 / (r * r * r);
    row("Tidal force on a 1.8 m, 70 kg person", fmt("%.3g N", tidal), tidal > 1e4 ? col::bad : col::text);
    row("Light bending at this distance", fmt("%.3g deg", 4 * kG * M / (kC * kC * r) * 180 / PI));
    note("The deflection is the weak-field value 4GM/(c^2 b); it is only accurate far from the photon sphere.");
}

}  // namespace

// ---------------------------------------------------------------- save / load (complete state, including the running simulation)
static std::string encName(const std::string& n) {
    std::string o;
    char b[8];
    for (unsigned char c : n) { if (c <= 32 || c == '%' || c >= 127) { std::snprintf(b, sizeof b, "%%%02X", c); o += b; } else o += (char)c; }
    return o.empty() ? "%20" : o;
}
static std::string decName(const std::string& t) {
    std::string o;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '%' && i + 2 < t.size() + 0 && std::isxdigit((unsigned char)t[i + 1]) && std::isxdigit((unsigned char)t[i + 2])) { o += (char)std::strtol(t.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
        else o += t[i];
    }
    return o;
}
static std::string bodyLine(const char* key, const SBody& b) {
    char buf[512];
    std::snprintf(buf, sizeof buf, "%s %s %.17g %.17g %.17g %.17g %.17g %.17g %d %u %d\n", key, encName(b.name).c_str(), b.m, b.x, b.y, b.vx, b.vy, b.radius, (int)b.blackHole, b.color, (int)b.alive);
    return buf;
}
static bool parseBody(const std::vector<std::string>& l, SBody& b) {
    if (l.size() < 11) return false;
    b.name = decName(l[1]);
    b.m = std::atof(l[2].c_str()); b.x = std::atof(l[3].c_str()); b.y = std::atof(l[4].c_str());
    b.vx = std::atof(l[5].c_str()); b.vy = std::atof(l[6].c_str()); b.radius = std::atof(l[7].c_str());
    b.blackHole = std::atoi(l[8].c_str()) != 0; b.color = (unsigned)std::strtoul(l[9].c_str(), nullptr, 10); b.alive = std::atoi(l[10].c_str()) != 0;
    return b.m > 0 && b.radius > 0 && std::isfinite(b.x) && std::isfinite(b.y) && std::isfinite(b.vx) && std::isfinite(b.vy);
}
std::string spaceSnapshot() {
    State& s = S_;
    if (s.first) { s.first = false; buildPreset(s, s.preset); }
    std::string o;
    o += labLine("sim", {s.sim.time, (double)s.sim.merge, (double)s.sim.pseudoGR, s.sim.softening, s.initial.time});
    o += labLine("flags", {(double)s.running, (double)s.showTrails, (double)s.showLabels, (double)s.showRings, (double)s.follow, (double)s.showVel, (double)s.showForce, (double)s.showOrbit, (double)s.addOrbit});
    o += labLine("ui", {(double)s.preset, (double)s.viewMode, s.timeScale, s.tilt, s.spin, s.depth, (double)s.sel, (double)s.orbitTarget, s.orbitDist, s.orbitE, s.bhMass, s.bhR, s.e0, s.l0});
    o += labLine("view", {s.view.cx, s.view.cy, s.view.sx, s.view.sy});
    for (auto& b : s.sim.b) o += bodyLine("body", b);
    for (auto& b : s.initial.b) o += bodyLine("start", b);
    for (size_t i = 0; i < s.trails.size() && i < s.sim.b.size(); i++) {
        std::vector<double> t;
        for (auto& q : s.trails[i]) { t.push_back(q.first); t.push_back(q.second); }
        if (!t.empty()) o += "trail " + std::to_string(i) + " " + b64Encode(t.data(), t.size() * sizeof(double)) + "\n";
    }
    return o;
}
bool spaceRestore(const std::string& body) {
    LabText t(body);
    if (!t.get("sim") || !t.get("ui")) return false;
    std::vector<SBody> bodies, start;
    for (auto l : t.all("body")) { SBody b; if (!parseBody(*l, b)) return false; bodies.push_back(b); }
    for (auto l : t.all("start")) { SBody b; if (!parseBody(*l, b)) return false; start.push_back(b); }
    if (bodies.size() > 2000 || start.size() > 2000) return false;
    std::vector<std::deque<std::pair<double, double>>> trails(bodies.size());
    for (auto l : t.all("trail")) {
        if (l->size() < 3) return false;
        size_t i = (size_t)std::atoi((*l)[1].c_str());
        std::vector<uint8_t> raw;
        if (i >= trails.size() || !b64Decode((*l)[2], raw) || raw.size() % (2 * sizeof(double))) return false;
        std::vector<double> d(raw.size() / sizeof(double));
        if (!d.empty()) std::memcpy(d.data(), raw.data(), raw.size());
        for (size_t k = 0; k + 1 < d.size(); k += 2) trails[i].push_back({d[k], d[k + 1]});
    }
    State& s = S_;
    s.first = false;
    s.sim.b = bodies; s.initial = s.sim; s.initial.b = start;
    s.sim.time = t.num("sim", 0, 1); s.sim.merge = t.num("sim", 1, 2) != 0; s.sim.pseudoGR = t.num("sim", 0, 3) != 0; s.sim.softening = t.num("sim", 0, 4);
    s.initial.time = t.num("sim", 0, 5); s.initial.merge = s.sim.merge; s.initial.pseudoGR = s.sim.pseudoGR;
    s.trails = trails;
    s.running = t.num("flags", 1, 1) != 0; s.showTrails = t.num("flags", 1, 2) != 0; s.showLabels = t.num("flags", 1, 3) != 0; s.showRings = t.num("flags", 1, 4) != 0;
    s.follow = t.num("flags", 0, 5) != 0; s.showVel = t.num("flags", 1, 6) != 0; s.showForce = t.num("flags", 0, 7) != 0; s.showOrbit = t.num("flags", 1, 8) != 0; s.addOrbit = t.num("flags", 0, 9) != 0;
    s.preset = std::clamp((int)t.num("ui", 0, 1), 0, NPRE - 1); s.viewMode = std::clamp((int)t.num("ui", 0, 2), 0, 2);
    s.timeScale = std::clamp(t.num("ui", 864000, 3), 1.0, 3.2e9); s.tilt = t.num("ui", 55, 4); s.spin = t.num("ui", 20, 5); s.depth = t.num("ui", 0.45, 6);
    s.sel = (int)t.num("ui", -1, 7); if (s.sel >= (int)s.sim.b.size()) s.sel = -1;
    s.orbitTarget = std::max(0, (int)t.num("ui", 0, 8)); s.orbitDist = t.num("ui", 1, 9); s.orbitE = std::clamp(t.num("ui", 0, 10), 0.0, 0.95);
    s.bhMass = std::clamp(t.num("ui", 10, 11), 1e-5, 1e10); s.bhR = std::clamp(t.num("ui", 10, 12), 1.01, 100.0); s.e0 = t.num("ui", 0, 13); s.l0 = t.num("ui", 0, 14);
    s.view.cx = t.num("view", 0, 1); s.view.cy = t.num("view", 0, 2); s.view.sx = t.num("view", 1e-9, 3); s.view.sy = t.num("view", 1e-9, 4);
    if (!(s.view.sx > 0) || !(s.view.sy > 0)) s.fitReq = true; else s.fitReq = false;
    s.addMode = false; s.dragging = false; s.moving = false;
    s.msel.clear(); if (s.sel >= 0) s.msel.insert(s.sel);
    s.undoReset = true;
    return true;
}

// ---------------------------------------------------------------- undo / selection helpers
// A model text holds every body (static fields + position / velocity). Position and velocity are only restored when the
// step being undone was a deliberate move (flag um = 1); otherwise a running simulation would be rewound.
static std::string modelText(const State& s, bool dyn) {
    std::string o = labLine("um", {dyn ? 1.0 : 0.0});
    for (auto& b : s.sim.b) o += bodyLine("body", b);
    return o;
}
static std::string staticKey(const State& s) {
    std::string o;
    for (auto b : s.sim.b) { b.x = b.y = b.vx = b.vy = 0; o += bodyLine("b", b); }
    return o;
}
static void clearSel(State& s) { s.sel = -1; s.msel.clear(); }
static void setPrimary(State& s) {
    if (s.sel >= 0 && s.msel.count(s.sel)) return;
    s.sel = s.msel.empty() ? -1 : *s.msel.begin();
}
static void applyModel(State& s, const std::string& text, bool dyn) {
    LabText t(text);
    std::vector<SBody> snap;
    for (auto l : t.all("body")) { SBody b; if (!parseBody(*l, b)) return; snap.push_back(b); }
    for (size_t i = 0; i < snap.size() && i >= s.sim.b.size(); i++) { s.sim.b.push_back(snap[i]); }
    for (size_t i = 0; i < s.sim.b.size(); i++) {
        if (i < snap.size()) {
            SBody& d = s.sim.b[i];
            double x = d.x, y = d.y, vx = d.vx, vy = d.vy;
            d = snap[i];
            if (!dyn) { d.x = x; d.y = y; d.vx = vx; d.vy = vy; }
            else if (i < s.trails.size()) s.trails[i].clear();
        } else s.sim.b[i].alive = false;
        if ((int)i >= s.baseCount && i < s.initial.b.size()) s.initial.b[i].alive = s.sim.b[i].alive;
    }
    s.trails.resize(s.sim.b.size());
    clearSel(s);
    s.lastKey = staticKey(s);
}
static void doUndo(State& s) {
    bool dyn = LabText(s.undo.cur).num("um", 0, 1) != 0;   // flag of the step being left
    std::string out;
    if (s.undo.undo(out)) { applyModel(s, out, dyn); s.touched = false; }
}
static void doRedo(State& s) {
    std::string out;
    if (s.undo.redo(out)) { applyModel(s, out, LabText(out).num("um", 0, 1) != 0); s.touched = false; }
}
static bool anyAlive(const State& s) { for (auto& b : s.sim.b) if (b.alive) return true; return false; }
static bool hasSel(const State& s) { for (int i : s.msel) if (i >= 0 && i < (int)s.sim.b.size() && s.sim.b[i].alive) return true; return false; }
static void deleteSel(State& s) {
    for (int i : s.msel) if (i >= 0 && i < (int)s.sim.b.size()) s.sim.b[i].alive = false;
    clearSel(s); s.touched = true;
}
static void copySel(State& s) {
    s.clip.clear();
    for (int i : s.msel) if (i >= 0 && i < (int)s.sim.b.size() && s.sim.b[i].alive) s.clip.push_back(s.sim.b[i]);
}
static void pasteClip(State& s) {
    if (s.clip.empty()) return;
    clearSel(s);
    double dx = S(26) / std::max(s.view.sx, 1e-30), dy = -S(26) / std::max(s.view.sy, 1e-30);
    for (auto& b : s.clip) {
        SBody c = b; c.x += dx; c.y += dy; c.alive = true;
        s.sim.b.push_back(c); s.initial.b.push_back(c);
        s.msel.insert((int)s.sim.b.size() - 1);
    }
    for (auto& b : s.clip) { b.x += dx; b.y += dy; }   // the next paste lands further along
    s.trails.resize(s.sim.b.size());
    setPrimary(s); s.touched = true;
}
static void selectAll(State& s) {
    clearSel(s);
    for (int i = 0; i < (int)s.sim.b.size(); i++) if (s.sim.b[i].alive) s.msel.insert(i);
    setPrimary(s);
}

bool spaceEdit(EditCmd c, bool run) {
    State& s = S_;
    switch (c) {
        case EditCmd::Undo: if (run) doUndo(s); return s.undo.canUndo();
        case EditCmd::Redo: if (run) doRedo(s); return s.undo.canRedo();
        case EditCmd::Cut: if (run) { copySel(s); deleteSel(s); } return hasSel(s);
        case EditCmd::Copy: if (run) copySel(s); return hasSel(s);
        case EditCmd::Paste: if (run) pasteClip(s); return !s.clip.empty();
        case EditCmd::Delete: if (run) deleteSel(s); return hasSel(s);
        case EditCmd::SelectAll: if (run) selectAll(s); return anyAlive(s);
    }
    return false;
}

void tabSpace() {
    State& s = S_;
    ImGuiIO& io = ImGui::GetIO();
    if (s.first) {
        s.first = false;
        if (const char* e = std::getenv("FIZLAB_SPACE")) { int a = 0, b = 0; std::sscanf(e, "%d,%d", &a, &b); s.preset = std::clamp(a, 0, NPRE - 1); s.viewMode = std::clamp(b, 0, 2); }
        buildPreset(s, s.preset);
    }
    if (s.undoReset) { s.undoReset = false; s.undo.reset(modelText(s, true)); s.lastKey = staticKey(s); s.touched = false; if (s.baseCount == 0) s.baseCount = (int)s.sim.b.size(); }
    else if (s.running && !s.touched && !s.moving && !io.MouseDown[0] && !ImGui::IsAnyItemActive()) { s.undo.cur = modelText(s, false); s.lastKey = staticKey(s); }   // keeps the "before" state fresh while the simulation runs
    // advance the simulation
    if (s.running && s.viewMode != Flamm && !s.moving) {
        double want = std::min((double)io.DeltaTime, 0.1) * s.timeScale, done = 0;
        const int chunks = 8;
        for (int c = 0; c < chunks; c++) {
            done += s.sim.step(want / chunks, 6000);
            for (size_t i = 0; i < s.sim.b.size(); i++) {
                if (i >= s.trails.size()) s.trails.resize(s.sim.b.size());
                if (!s.sim.b[i].alive) continue;
                auto& t = s.trails[i];
                double px = 1.0 / std::max(s.view.sx, 1e-30) * 1.5;
                if (t.empty() || std::hypot(t.back().first - s.sim.b[i].x, t.back().second - s.sim.b[i].y) > px) t.push_back({s.sim.b[i].x, s.sim.b[i].y});
                while (t.size() > 900) t.pop_front();
            }
        }
        s.limited = want > 0 ? done / want : 1;
    }
    s.flammT += io.DeltaTime;
    beginLeft(0.30f, 360, 460);
    SectionTitle(TR("Space Lab"));
    note("Real double-precision gravity (leapfrog with adaptive time step). Distances in metres, masses in kilograms.");
    ImGui::TextUnformatted(TR("Scenario"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##pre", TR(presetKeys[s.preset]))) {
        for (int i = 0; i < NPRE; i++)
            if (ImGui::Selectable(TR(presetKeys[i]), i == s.preset)) { s.preset = i; buildPreset(s, i); }
        ImGui::EndCombo();
    }
    ImGui::Spacing();
    if (PillButton(s.running ? Icon::Pause : Icon::Play, s.running ? TR("Pause") : TR("Run"), s.running)) s.running = !s.running;
    ImGui::SameLine();
    if (ImGui::Button(TR("Reset"))) { s.sim = s.initial; s.trails.assign(s.sim.b.size(), {}); s.sim.time = 0; }
    ImGui::SameLine();
    if (ImGui::Button(TR("Fit view"))) s.fitReq = true;
    slider("Simulated time per real second (s)", &s.timeScale, 1, 3.2e9, "%.4g", true);
    TextDim("%s %s", TR("1 second of real time ="), fmtTime(s.timeScale).c_str());
    TextDim("%s: %s", TR("Simulated time"), fmtTime(s.sim.time).c_str());
    if (s.limited < 0.98 && s.running) { ImGui::PushStyleColor(ImGuiCol_Text, col::warn); ImGui::TextWrapped("%s %.0f %%", TR("The computer cannot keep up: running at"), 100 * s.limited); ImGui::PopStyleColor(); }
    ImGui::Spacing();
    SectionTitle(TR("View"));
    const char* vm[] = {"Top view", "Spacetime sheet", "Black hole space (Flamm)"};
    for (int i = 0; i < 3; i++) { if (PillButton(TR(vm[i]), s.viewMode == i)) s.viewMode = i; if (i < 2) ImGui::SameLine(); }
    ImGui::Checkbox(TR("Trails"), &s.showTrails); ImGui::SameLine();
    ImGui::Checkbox(TR("Labels"), &s.showLabels); ImGui::SameLine();
    ImGui::Checkbox(TR("Follow selected"), &s.follow);
    ImGui::Checkbox(TR("Velocity vectors"), &s.showVel); ImGui::SameLine();
    ImGui::Checkbox(TR("Gravity force vectors"), &s.showForce);
    ImGui::Checkbox(TR("Kepler orbit of the selected body"), &s.showOrbit);
    if (s.showVel || s.showForce) note("Arrows start at the body. Velocity arrows are scaled to the fastest body; force arrows use a square-root scale so that weak forces remain visible. Labels give the real values.");
    if (s.viewMode != Top) { slider("Tilt of the camera (deg)", &s.tilt, 5, 85, "%.0f"); slider("Rotation (deg)", &s.spin, -180, 180, "%.0f"); }
    if (s.viewMode == Sheet) slider("Depth of the wells", &s.depth, 0.1, 1.5, "%.2f");
    ImGui::Checkbox(TR("Show horizon, photon sphere and ISCO"), &s.showRings);
    ImGui::Checkbox(TR("Bodies merge when they touch"), &s.sim.merge);
    ImGui::Checkbox(TR("Strong gravity near black holes (Paczynski-Wiita)"), &s.sim.pseudoGR);
    HelpMarker(TR("Newton's law makes a black hole a point you can orbit arbitrarily close. This pseudo-Newtonian force a = GM/(r - r_s)^2 mimics general relativity: it gives the correct ISCO (3 r_s) and an infinite pull at the horizon. It is an approximation, not a full relativistic simulation."));
    ImGui::Spacing();
    SectionTitle(TR("Bodies"));
    for (size_t i = 0; i < s.sim.b.size(); i++) {
        if (!s.sim.b[i].alive) continue;
        ImGui::PushID((int)i);
        if (ImGui::Selectable(TR(s.sim.b[i].name.c_str()), s.msel.count((int)i) > 0)) {
            if (io.KeyShift || io.KeyCtrl) { if (!s.msel.erase((int)i)) s.msel.insert((int)i); s.sel = (int)i; setPrimary(s); }
            else { s.msel.clear(); s.msel.insert((int)i); s.sel = (int)i; }
        }
        ImGui::SameLine(ImGui::GetContentRegionAvail().x * 0.55f);
        ImGui::TextDisabled("%s", fmt("%.3g kg", s.sim.b[i].m).c_str());
        ImGui::PopID();
    }
    {
        note("Shift+click or drag a box to select several bodies. Ctrl+C / V / X, Ctrl+Z / Y, Del, Ctrl+A (also in the Edit menu).");
    }
    if (ImGui::Button(TR("Use current state as start"))) { s.initial = s.sim; s.initial.time = 0; }
    if (s.sel >= 0 && s.sel < (int)s.sim.b.size() && s.sim.b[s.sel].alive) {
        SBody& b = s.sim.b[s.sel];
        ImGui::Spacing();
        SectionTitle(TR("Edit the selected body"));
        {
            char nb[64]; std::snprintf(nb, sizeof nb, "%s", b.name.c_str());
            ImGui::TextUnformatted(TR("Name"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::InputText("##nm", nb, sizeof nb)) b.name = nb;
        }
        ImGui::TextUnformatted(TR("Mass (kg)"));
        if (InputD("##m", &b.m, "%.5g")) { b.m = std::max(b.m, 1.0); if (b.blackHole) b.radius = schwarzschild(b.m); }
        TextDim("= %.5g %s", b.m / kSun, TR("solar masses"));
        if (ImGui::SmallButton(TR("x 0.5"))) { b.m *= 0.5; if (b.blackHole) b.radius = schwarzschild(b.m); }
        ImGui::SameLine(); if (ImGui::SmallButton(TR("x 2"))) { b.m *= 2; if (b.blackHole) b.radius = schwarzschild(b.m); }
        ImGui::SameLine(); if (ImGui::SmallButton(TR("x 10"))) { b.m *= 10; if (b.blackHole) b.radius = schwarzschild(b.m); }
        ImGui::TextUnformatted(TR("Radius (m)"));
        if (!b.blackHole) { if (InputD("##rad", &b.radius, "%.5g")) b.radius = std::max(b.radius, 0.1); }
        else TextDim("%s = %s", TR("Schwarzschild radius r_s"), fmtDist(b.radius).c_str());
        ImGui::TextUnformatted(TR("Position x, y (m)"));
        InputD("##px", &b.x, "%.6g"); InputD("##py", &b.y, "%.6g");
        ImGui::TextUnformatted(TR("Velocity vx, vy (m/s)"));
        InputD("##vx", &b.vx, "%.6g"); InputD("##vy", &b.vy, "%.6g");
        if (ImGui::SmallButton(TR("Stop (v = 0)"))) { b.vx = b.vy = 0; }
        {
            ImVec4 c4 = ImGui::ColorConvertU32ToFloat4(b.color);
            float cf[3] = {c4.x, c4.y, c4.z};
            ImGui::SameLine();
            if (ImGui::ColorEdit3("##col", cf, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) b.color = IM_COL32((int)(cf[0] * 255 + .5f), (int)(cf[1] * 255 + .5f), (int)(cf[2] * 255 + .5f), 255);
        }
        double sp = std::hypot(b.vx, b.vy);
        row("Position (distance from origin)", fmtDist(std::hypot(b.x, b.y)));
        row("Speed", fmt("%.5g m/s", sp));
        row("Speed / speed of light", fmt("%.3g", sp / kC));
        if (sp > 0.5 * kC) note("Above half the speed of light the Newtonian N-body model is badly wrong.");
        // circular orbit helper
        ImGui::Spacing();
        ImGui::TextUnformatted(TR("Put it on a circular orbit around:"));
        int nt = 0; std::vector<int> idx;
        for (size_t i = 0; i < s.sim.b.size(); i++) if (s.sim.b[i].alive && (int)i != s.sel) idx.push_back((int)i);
        if (!idx.empty()) {
            if (s.orbitTarget >= (int)idx.size()) s.orbitTarget = 0;
            nt = idx[s.orbitTarget];
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::BeginCombo("##ot", TR(s.sim.b[nt].name.c_str()))) {
                for (size_t k = 0; k < idx.size(); k++) if (ImGui::Selectable(TR(s.sim.b[idx[k]].name.c_str()), (int)k == s.orbitTarget)) s.orbitTarget = (int)k;
                ImGui::EndCombo();
            }
            ImGui::TextUnformatted(TR("Semi-major axis (AU)"));
            InputD("##od", &s.orbitDist, "%.6g");
            slider("Eccentricity", &s.orbitE, 0.0, 0.95, "%.3f");
            if (ImGui::Button(TR("Place on orbit"))) {
                SBody& t = s.sim.b[nt];
                double a = std::max(s.orbitDist, 1e-12) * kAU, e = std::clamp(s.orbitE, 0.0, 0.95);
                double d = a * (1 - e);   // the body starts at the closest point
                double ang = std::atan2(b.y - t.y, b.x - t.x);
                if (b.x == t.x && b.y == t.y) ang = 0;
                double v = std::sqrt(kG * (t.m + b.m) * (1 + e) / d);
                b.x = t.x + d * std::cos(ang); b.y = t.y + d * std::sin(ang);
                b.vx = t.vx - v * std::sin(ang); b.vy = t.vy + v * std::cos(ang);
                s.trails[s.sel].clear();
            }
            {   // orbital elements relative to the chosen body
                const SBody& t = s.sim.b[nt];
                double rx = b.x - t.x, ry = b.y - t.y, vx = b.vx - t.vx, vy = b.vy - t.vy, mu = kG * (t.m + b.m);
                double r = std::hypot(rx, ry), v2 = vx * vx + vy * vy, rv = rx * vx + ry * vy;
                if (r > 0 && mu > 0) {
                    double ex = ((v2 - mu / r) * rx - rv * vx) / mu, ey = ((v2 - mu / r) * ry - rv * vy) / mu, e = std::hypot(ex, ey), eps = v2 / 2 - mu / r;
                    ImGui::Spacing();
                    SectionTitle(TR("Orbital elements (Kepler)"));
                    row("Distance now", fmtDist(r));
                    row("Eccentricity", fmt("%.4f", e));
                    if (eps < 0) {
                        double a = -mu / (2 * eps), T = 2 * PI * std::sqrt(a * a * a / mu);
                        row("Semi-major axis", fmtDist(a));
                        row("Closest point (periapsis)", fmtDist(a * (1 - e)));
                        row("Farthest point (apoapsis)", fmtDist(a * (1 + e)));
                        row("Orbital period", fmtTime(T));
                        row("T^2 / a^3 (Kepler III)", fmt("%.4g s^2/m^3", T * T / (a * a * a)));
                    } else row("Orbit", TR("open (hyperbola or parabola): the body escapes"));
                }
            }
        }
        ImGui::Spacing();
        if (!b.blackHole && ImGui::Button(TR("Turn into a black hole"))) { b.blackHole = true; b.radius = schwarzschild(b.m); b.color = IM_COL32(30, 30, 40, 255); }
        else if (b.blackHole && ImGui::Button(TR("Turn into an ordinary body"))) { b.blackHole = false; b.radius = std::cbrt(b.m / 1000.0 * 3 / (4 * PI)) ; b.color = IM_COL32(150, 150, 160, 255); }
        ImGui::SameLine();
        if (ImGui::Button(TR("Remove"))) deleteSel(s);
    }
    ImGui::Spacing();
    ImGui::Checkbox(TR("Add a body with the mouse (drag = launch speed)"), &s.addMode);
    if (s.addMode) {
        ImGui::Checkbox(TR("Place on a circular orbit around the selected body (just click)"), &s.addOrbit);
        const char* kinds[] = {"Earth-mass planet", "Jupiter", "Sun-like star", "10-solar-mass black hole", "Moon", "Satellite (1000 kg)"};
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##kind", TR(kinds[s.addKind]))) { for (int i = 0; i < 6; i++) if (ImGui::Selectable(TR(kinds[i]), i == s.addKind)) s.addKind = i; ImGui::EndCombo(); }
        if (!s.addOrbit) note("Click where the body should appear and drag: the drag length is the distance it travels in one second of the simulation.");
    }
    ImGui::Spacing();
    SectionTitle(TR("Conservation checks"));
    {
        double E = s.sim.kinetic() + s.sim.potential(), px, py;
        s.sim.momentum(px, py);
        double L = s.sim.angular();
        row("Kinetic energy", fmt("%.5g J", s.sim.kinetic()));
        row("Potential energy", fmt("%.5g J", s.sim.potential()));
        if (s.sim.pseudoGR) row("Total energy", TR("(not conserved in this model)"));
        else row("Energy change since start", fmt("%.2e %%", s.e0 != 0 ? 100 * (E - s.e0) / std::fabs(s.e0) : 0.0));
        row("Total momentum", fmt("%.4g kg m/s", std::hypot(px, py)));
        row("Angular momentum", fmt("%.5g", L));
        (void)s.l0;
    }
    ImGui::Spacing();
    if (ImGui::CollapsingHeader(TR("Black hole calculator"))) bhPanel(s);
    endLeft();

    PView& v = s.view;
    bool hov = beginCanvas(v, IM_COL32(246, 248, 255, 255));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (s.fitReq) { s.fitReq = false; fitView(s); }
    if (s.follow && s.sel >= 0 && s.sel < (int)s.sim.b.size() && s.sim.b[s.sel].alive) { v.cx = s.sim.b[s.sel].x; v.cy = s.sim.b[s.sel].y; }
    plotInteract(v, hov, true, false);
    if (plotKeyPanned()) s.follow = false;
    // mouse: select or add
    ImVec2 m = io.MousePos;
    bool multi = io.KeyShift || io.KeyCtrl;
    if (hov && s.viewMode == Top) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (s.addMode) { s.dragging = true; s.dragX = v.wx(m.x); s.dragY = v.wy(m.y); }
            else {
                int best = -1; float bd = S(14);
                for (size_t i = 0; i < s.sim.b.size(); i++) {
                    if (!s.sim.b[i].alive) continue;
                    ImVec2 p = v.toScreen(s.sim.b[i].x, s.sim.b[i].y);
                    float d = std::hypot(p.x - m.x, p.y - m.y);
                    if (d < bd) { bd = d; best = (int)i; }
                }
                s.moving = false; s.band = false;
                if (best < 0) {
                    if (!multi) clearSel(s);
                    s.band = true; s.bandA = m;
                } else if (multi) {
                    if (s.msel.erase(best)) { if (s.sel == best) { s.sel = -1; setPrimary(s); } }
                    else { s.msel.insert(best); s.sel = best; s.moving = true; }
                } else {
                    if (!s.msel.count(best)) { s.msel.clear(); s.msel.insert(best); }   // a member of the group keeps the group so it can be dragged
                    s.sel = best; s.moving = true;
                }
            }
        }
    }
    if (s.moving) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && hasSel(s)) {
            if (std::hypot(io.MouseDelta.x, io.MouseDelta.y) > 0) {
                double dx = v.wx(m.x) - v.wx(m.x - io.MouseDelta.x), dy = v.wy(m.y) - v.wy(m.y - io.MouseDelta.y);
                for (int i : s.msel) if (i >= 0 && i < (int)s.sim.b.size() && s.sim.b[i].alive) {
                    s.sim.b[i].x += dx; s.sim.b[i].y += dy;
                    if (i < (int)s.trails.size()) s.trails[i].clear();
                }
                s.dynEdit = true;
            }
        } else s.moving = false;
    }
    if (s.band) {
        ImVec2 a(std::min(s.bandA.x, m.x), std::min(s.bandA.y, m.y)), b(std::max(s.bandA.x, m.x), std::max(s.bandA.y, m.y));
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            ImGui::GetWindowDrawList()->AddRectFilled(a, b, IM_COL32(60, 110, 220, 30));
            ImGui::GetWindowDrawList()->AddRect(a, b, IM_COL32(60, 110, 220, 200));
        } else {
            if (b.x - a.x > S(4) || b.y - a.y > S(4))
                for (size_t i = 0; i < s.sim.b.size(); i++) {
                    if (!s.sim.b[i].alive) continue;
                    ImVec2 p = v.toScreen(s.sim.b[i].x, s.sim.b[i].y);
                    if (p.x >= a.x && p.x <= b.x && p.y >= a.y && p.y <= b.y) { s.msel.insert((int)i); s.sel = (int)i; }
                }
            s.band = false;
        }
    }
    if (hov && !io.WantTextInput && !tutorialActive()) {
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z) && !io.KeyShift) doUndo(s);
        else if ((io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y)) || (io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z))) doRedo(s);
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C)) copySel(s);
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_X)) { copySel(s); deleteSel(s); }
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V)) pasteClip(s);
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_A)) selectAll(s);
        else if (!io.KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace)) && hasSel(s)) deleteSel(s);
        else if (ImGui::IsKeyPressed(ImGuiKey_Escape)) clearSel(s);
    }
    if (s.dragging && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        s.dragging = false;
        double vx = (v.wx(m.x) - s.dragX) / s.timeScale, vy = (v.wy(m.y) - s.dragY) / s.timeScale;
        const SBody* host = (s.addOrbit && s.sel >= 0 && s.sel < (int)s.sim.b.size() && s.sim.b[s.sel].alive) ? &s.sim.b[s.sel] : nullptr;
        struct { const char* n; double m, r; unsigned c; } K[] = {{"Planet", kEarth, 6.371e6, C(60, 130, 230)}, {"Jupiter", 1.8982e27, 6.99e7, C(220, 160, 110)}, {"Star", kSun, 6.957e8, C(255, 190, 40)}, {"Black hole", 10 * kSun, 0, C(30, 30, 40)}, {"Moon", 7.342e22, 1.7374e6, C(170, 170, 175)}, {"Satellite", 1000, 5, C(90, 90, 90)}};
        SBody b = mk(K[s.addKind].n, K[s.addKind].m, K[s.addKind].r, K[s.addKind].c, s.dragX, s.dragY, vx, vy);
        if (s.addKind == 3) { b.blackHole = true; b.radius = schwarzschild(b.m); }
        if (host) {   // circular Kepler orbit around the selected body, counter-clockwise
            double dx = s.dragX - host->x, dy = s.dragY - host->y, d = std::hypot(dx, dy);
            if (d > 0) { double vc = std::sqrt(kG * (host->m + b.m) / d); b.vx = host->vx - vc * dy / d; b.vy = host->vy + vc * dx / d; }
        }
        s.sim.b.push_back(b);
        s.initial.b.push_back(b);
        s.trails.resize(s.sim.b.size());
        if (!host) { s.sel = (int)s.sim.b.size() - 1; s.msel.clear(); s.msel.insert(s.sel); }
        s.touched = true;
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) s.dragging = false;
    dl->PushClipRect(v.a, v.b, true);
    if (s.viewMode == Top) topView(s, dl);
    else if (s.viewMode == Sheet) sheetView(s, dl);
    else flammView(s, dl);
    dl->PopClipRect();
    endCanvas();
    // one undo step per finished gesture (while running, only deliberate edits count - not merges caused by the physics)
    if (io.MouseClicked[0]) s.touched = true;
    if (!io.MouseDown[0] && !ImGui::IsAnyItemActive() && !s.moving && (s.touched || !s.running)) {
        bool dyn = !s.running || s.dynEdit;
        std::string full = modelText(s, dyn), key = staticKey(s);
        if (key != s.lastKey || (dyn && full != s.undo.cur)) { s.undo.commit(full); s.lastKey = key; }
        s.touched = false; s.dynEdit = false;
    }
}

}  // namespace ui
