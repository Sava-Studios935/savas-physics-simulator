// Quantum Laboratory: 1D Schroedinger wave packets (tunnelling, measurement), stationary states of any potential,
// the double-slit experiment with single particles, and hydrogen orbitals.
#include "labkit.h"
#include "../phys/quantum.h"
#include "../phys/quantum2d.h"
#include <random>
#include "labio.h"
#include "shell.h"
#include "undo.h"
#include "app.h"
#include "tutorial.h"
#include <cstring>
#include <sstream>
#include <cstdlib>

namespace ui {
namespace {
using namespace lab;
using namespace phys;

enum Mode { Packet, Stationary, Slit, Hydrogen, Sandbox2D };
enum Pot { PFree, PStep, PBarrier, PDouble, PWell, PHarm, PDWell, PBox, PDrawn, PCount };
const char* potKeys[PCount] = {"Free particle", "Potential step", "Barrier (tunnelling)", "Double barrier", "Finite well", "Harmonic oscillator", "Double well", "Box with hard walls", "Drawn by you"};

struct State {
    int mode = Packet;
    bool init = false;
    // --- shared 1D potential / wave packet
    Schrod1D q;
    int pot = PBarrier;
    double v0 = 2.0, width = 1.0, omega = 0.5;
    double x0 = -10, sigma = 2.0, k0 = 1.5;
    bool running = true;
    double speed = 1.0;
    bool draw = false;
    double brush = 0.8;
    double resolution = 0.8, lastMeasure = 0;
    bool measured = false;
    bool showRe = true, showIm = false;
    double peak0 = 0.2;
    std::mt19937 rng{20240607};
    // --- stationary states
    std::vector<double> E;
    std::vector<std::vector<double>> phi;
    double dxE = 0;
    bool eigDirty = true, eigOk = false;
    double amp[8] = {1, 0, 0, 0, 0, 0, 0, 0};
    double tS = 0;
    bool runS = true;
    double speedS = 1.0;
    // --- double slit
    int particle = 0;
    double v = 1.0e6, d = 100e-9, a = 20e-9, L = 1.0;
    bool which = false, runSlit = true;
    double rate = 20;
    std::vector<float> hits;
    long total = 0;
    // --- hydrogen
    int n = 2, l = 1, m = 0, nTo = 1;
    int texN = -1, texL = -1, texM = -1;
    GlTex tex;
    // --- 2D sandbox
    Schrod2D q2;
    bool q2init = false, run2 = true;
    int tool2 = 0;                 // 0 packet, 1 wall, 2 eraser, 3 line wall, 4 detector
    double brush2 = 1.2, wallV = 40.0, sigma2 = 2.5, kscale = 0.6, speed2 = 1.0, vmax2 = 1e-6;
    bool phase2 = false, absorb2 = true;
    bool dragging = false; double dx0 = 0, dy0 = 0;
    double det2 = 2.5;
    std::string log2;
    int clicks2 = 0, tries2 = 0;
    GlTex tex2;
};
State S_;

const double kMass[4] = {9.1093837e-31, 1.67492749e-27, 1.19726e-24, 6.6464731e-27};
const char* kPartNames[4] = {"Electron", "Neutron", "C60 molecule", "Helium atom"};

void buildPot(State& s) {
    Schrod1D& q = s.q;
    for (int i = 0; i < q.N; i++) {
        double x = q.x(i), V = 0;
        switch (s.pot) {
            case PFree: V = 0; break;
            case PStep: V = x > 0 ? s.v0 : 0; break;
            case PBarrier: V = std::fabs(x) < s.width / 2 ? s.v0 : 0; break;
            case PDouble: { double ax = std::fabs(x); V = (ax > 1.0 && ax < 1.0 + s.width) ? s.v0 : 0; break; }
            case PWell: V = std::fabs(x) < s.width / 2 ? -s.v0 : 0; break;
            case PHarm: V = std::min(0.5 * s.omega * s.omega * x * x, 150.0); break;
            case PDWell: { double u = x / std::max(s.width, 0.1); V = std::min(s.v0 * (u * u - 1) * (u * u - 1), 150.0); break; }
            case PBox: V = std::fabs(x) < s.width / 2 ? 0 : 200; break;
            default: V = q.V[i]; break;
        }
        q.V[i] = V;
    }
    s.eigDirty = true;
}

void launch(State& s) {
    s.q.setGaussian(s.x0, s.sigma, s.k0);
    s.peak0 = 1.0 / (s.sigma * std::sqrt(2 * PI));
    s.measured = false;
}

void computeEigen(State& s) {
    int Ne = s.q.N / 2;
    std::vector<double> V(Ne);
    for (int i = 0; i < Ne; i++) V[i] = 0.5 * (s.q.V[2 * i] + s.q.V[2 * i + 1]);
    s.dxE = 2 * s.q.dx;
    s.eigOk = eigenStates(V, s.dxE, 8, s.E, s.phi);
    s.eigDirty = false;
}

void ensureInit(State& s) {
    if (s.init) return;
    s.init = true;
    if (const char* e = std::getenv("FIZLAB_QMODE")) s.mode = std::clamp(std::atoi(e), 0, 4);
    if (s.mode == Stationary) { s.pot = PHarm; s.omega = 1.0; s.amp[1] = 1.0; }
    s.q.init(512, -20, 20);
    buildPot(s);
    launch(s);
}

void ensurePot(State& s) { (void)s; }

// -------------------------------------------------------------- 1D drawing helpers
struct Frame {
    ImVec2 a, b;      // plot rectangle
    double xmin, xmax, ylo, yhi;
    ImVec2 P(double x, double y) const { return ImVec2((float)(a.x + (x - xmin) / (xmax - xmin) * (b.x - a.x)), (float)(b.y - (y - ylo) / (yhi - ylo) * (b.y - a.y))); }
    double X(float px) const { return xmin + (px - a.x) / (b.x - a.x) * (xmax - xmin); }
    double Y(float py) const { return ylo + (b.y - py) / (b.y - a.y) * (yhi - ylo); }
};

void axisGrid(ImDrawList* dl, const Frame& f, bool energyLabel) {
    double sx = niceStep(80.0 * dpiScale / ((f.b.x - f.a.x) / (f.xmax - f.xmin)));
    for (double x = std::ceil(f.xmin / sx) * sx; x <= f.xmax; x += sx) {
        ImVec2 p = f.P(x, f.ylo), q = f.P(x, f.yhi);
        dl->AddLine(p, q, IM_COL32(205, 212, 230, 120), 1.0f);
        dl->AddText(ImVec2(p.x + 3, p.y - S(16)), IM_COL32(120, 125, 140, 255), tickLabel(x, sx).c_str());
    }
    double sy = niceStep(50.0 * dpiScale / ((f.b.y - f.a.y) / (f.yhi - f.ylo)));
    for (double y = std::ceil(f.ylo / sy) * sy; y <= f.yhi; y += sy) {
        ImVec2 p = f.P(f.xmin, y), q = f.P(f.xmax, y);
        dl->AddLine(p, q, IM_COL32(205, 212, 230, 120), 1.0f);
        if (energyLabel) dl->AddText(ImVec2(p.x + 4, p.y - S(15)), IM_COL32(120, 125, 140, 255), tickLabel(y, sy).c_str());
    }
    ImVec2 z0 = f.P(f.xmin, 0), z1 = f.P(f.xmax, 0);
    if (0 > f.ylo && 0 < f.yhi) dl->AddLine(z0, z1, IM_COL32(150, 155, 170, 200), 1.2f);
}

void drawPotential(ImDrawList* dl, const Frame& f, const Schrod1D& q) {
    std::vector<ImVec2> pts;
    for (int i = 0; i < q.N; i++) pts.push_back(f.P(q.x(i), std::min((double)q.V[i], f.yhi + 5)));
    // filled below the curve
    for (int i = 0; i + 1 < q.N; i++) {
        ImVec2 base0 = f.P(q.x(i), std::max(f.ylo, 0.0)), base1 = f.P(q.x(i + 1), std::max(f.ylo, 0.0));
        dl->AddQuadFilled(pts[i], pts[i + 1], base1, base0, IM_COL32(150, 160, 190, 70));
    }
    dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(90, 100, 135, 255), 0, 2.0f);
}

void fillProb(ImDrawList* dl, const Frame& f, const std::vector<double>& xs, const std::vector<double>& pr, double base, double scale, ImU32 fill, ImU32 line) {
    int n = (int)xs.size();
    std::vector<ImVec2> pts(n);
    for (int i = 0; i < n; i++) pts[i] = f.P(xs[i], base + pr[i] * scale);
    for (int i = 0; i + 1 < n; i++) dl->AddQuadFilled(pts[i], pts[i + 1], f.P(xs[i + 1], base), f.P(xs[i], base), fill);
    dl->AddPolyline(pts.data(), n, line, 0, 1.8f);
}

// -------------------------------------------------------------- mode 1: wave packet
void packetCanvas(State& s, PView& v, bool hov) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    Schrod1D& q = s.q;
    double vmax = 3;
    for (int i = 0; i < q.N; i++) if (q.V[i] < 100) vmax = std::max(vmax, q.V[i]);
    double vmin = 0;
    for (int i = 0; i < q.N; i++) vmin = std::min(vmin, q.V[i]);
    double Em = q.meanE();
    Frame f{ImVec2(v.a.x + S(10), v.a.y + S(10)), ImVec2(v.b.x - S(10), v.b.y - S(10)), q.xmin, q.xmax, std::max(vmin - 0.6, -12.0), std::min(std::max(vmax * 1.25, Em * 1.4 + 1), 14.0)};
    dl->PushClipRect(v.a, v.b, true);
    axisGrid(dl, f, true);
    drawPotential(dl, f, q);
    // mean energy line
    ImVec2 e0 = f.P(f.xmin, Em), e1 = f.P(f.xmax, Em);
    dl->AddLine(e0, e1, IM_COL32(230, 120, 40, 200), 1.4f);
    label(dl, ImVec2(e1.x - S(110), e0.y - S(20)), TR("mean energy"), IM_COL32(210, 100, 30, 255), true);
    // probability density and wave
    std::vector<double> xs(q.N), pr(q.N), re(q.N), im(q.N);
    double base = f.ylo + 0.17 * (f.yhi - f.ylo);
    double scale = 0.40 * (f.yhi - f.ylo) / std::max(s.peak0, 0.02);
    for (int i = 0; i < q.N; i++) { xs[i] = q.x(i); pr[i] = std::norm(q.psi[i]); re[i] = q.psi[i].real(); im[i] = q.psi[i].imag(); }
    fillProb(dl, f, xs, pr, base, scale, IM_COL32(60, 130, 235, 90), IM_COL32(40, 100, 210, 255));
    double ws = 0.45 * (f.yhi - f.ylo) / std::max(std::sqrt(s.peak0), 0.05) * 0.5;
    if (s.showRe || s.showIm) {
        std::vector<ImVec2> pa(q.N), pb(q.N);
        for (int i = 0; i < q.N; i++) { pa[i] = f.P(xs[i], base + re[i] * ws); pb[i] = f.P(xs[i], base + im[i] * ws); }
        if (s.showRe) dl->AddPolyline(pa.data(), q.N, IM_COL32(30, 150, 90, 200), 0, 1.2f);
        if (s.showIm) dl->AddPolyline(pb.data(), q.N, IM_COL32(220, 70, 60, 200), 0, 1.2f);
    }
    if (s.measured) {
        ImVec2 p = f.P(s.lastMeasure, base);
        glowDot(dl, p, S(5), IM_COL32(230, 60, 40, 255));
    }
    // brush
    if (s.draw && hov) {
        ImVec2 m = ImGui::GetIO().MousePos;
        float r = (float)(s.brush / (f.xmax - f.xmin) * (f.b.x - f.a.x));
        dl->AddCircle(m, r, IM_COL32(230, 90, 50, 220), 24, 2.0f);
    }
    // legend
    label(dl, ImVec2(f.a.x + S(6), f.a.y + S(4)), TR("Blue: probability density psi^2.  Green: Re(psi).  Grey: potential V(x)."), IM_COL32(90, 90, 105, 255));
    dl->PopClipRect();
    // painting
    if (s.draw && hov && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        ImVec2 m = ImGui::GetIO().MousePos;
        double wx = f.X(m.x), wy = std::clamp(f.Y(m.y), -12.0, 12.0);
        for (int i = 0; i < q.N; i++) if (std::fabs(q.x(i) - wx) <= s.brush) q.V[i] = std::fabs(wy) < 0.05 ? 0 : wy;
        s.pot = PDrawn; s.eigDirty = true;
    }
}

void packetPanel(State& s) {
    note("Wave packet in the Schroedinger equation (units hbar = m = 1, split-step Fourier method). Pick a potential, set the packet and press Launch.");
    ImGui::TextUnformatted(TR("Potential"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##pot", TR(potKeys[s.pot]))) {
        for (int i = 0; i < PCount; i++) {
            if (i == PDrawn) continue;
            if (ImGui::Selectable(TR(potKeys[i]), i == s.pot)) { s.pot = i; if (i == PHarm) s.omega = 0.5; buildPot(s); launch(s); }
        }
        ImGui::EndCombo();
    }
    bool ch = false;
    if (s.pot == PStep || s.pot == PBarrier || s.pot == PDouble || s.pot == PWell || s.pot == PDWell) ch |= slider("Height / depth V0", &s.v0, 0.1, 10, "%.2f");
    if (s.pot == PBarrier || s.pot == PDouble || s.pot == PWell || s.pot == PDWell || s.pot == PBox) ch |= slider("Width", &s.width, 0.2, 10, "%.2f");
    if (s.pot == PHarm) ch |= slider("Oscillator frequency omega", &s.omega, 0.1, 3, "%.2f");
    if (ch) buildPot(s);
    ImGui::Checkbox(TR("Draw the potential with the mouse"), &s.draw);
    if (s.draw) { slider("Brush radius", &s.brush, 0.2, 3, "%.2f"); note("Drag on the plot. Draw near the bottom line to flatten the potential again."); }
    ImGui::Spacing();
    SectionTitle(TR("Wave packet"));
    slider("Start position", &s.x0, -17, 17, "%.1f");
    slider("Width sigma (position spread)", &s.sigma, 0.5, 5, "%.2f");
    slider("Momentum k (speed = k)", &s.k0, -4, 4, "%.2f");
    TextDim("%s %.3g   (%s %.3g)", TR("Kinetic energy k^2/2 ="), 0.5 * s.k0 * s.k0, TR("spread in k:"), 0.5 / s.sigma);
    if (ImGui::Button(TR("Launch"))) launch(s);
    ImGui::SameLine();
    if (PillButton(s.running ? Icon::Pause : Icon::Play, s.running ? TR("Pause") : TR("Run"), s.running)) s.running = !s.running;
    slider("Speed of the animation", &s.speed, 0.1, 5, "%.2f");
    ImGui::Checkbox(TR("Show Re(psi)"), &s.showRe); ImGui::SameLine(); ImGui::Checkbox(TR("Show Im(psi)"), &s.showIm);
    ImGui::Spacing();
    SectionTitle(TR("Measurement"));
    slider("Position resolution of the detector", &s.resolution, 0.1, 3, "%.2f");
    if (ImGui::Button(TR("Measure position"))) { s.lastMeasure = s.q.measure(s.rng, s.resolution); s.measured = true; }
    HelpMarker(TR("The detector finds the particle at a random place chosen with probability psi^2. Afterwards psi is concentrated there. A sharper position means a larger momentum spread."));
    if (s.measured) TextDim("%s %.3f", TR("Found at x ="), s.lastMeasure);
    ImGui::Spacing();
    SectionTitle(TR("Readout"));
    Schrod1D& q = s.q;
    row("Total probability", fmt("%.4f", q.norm()));
    row("Mean position <x>", fmt("%.3f", q.meanX()));
    row("Mean momentum <p>", fmt("%.3f", q.meanP()));
    row("Spread Delta x", fmt("%.3f", q.sigmaX()));
    row("Spread Delta p", fmt("%.3f", q.sigmaP()));
    row("Delta x * Delta p", fmt("%.3f  (>= 0.5)", q.sigmaX() * q.sigmaP()));
    row("Mean energy", fmt("%.3f", q.meanE()));
    double L = q.probIn(q.xmin, -std::max(s.width * 0.5, 0.0)), R = q.probIn(std::max(s.width * 0.5, 0.0), q.xmax);
    if (s.pot == PBarrier || s.pot == PStep || s.pot == PDouble) {
        row("Probability left of the barrier", fmt("%.1f %%", 100 * L));
        row("Probability right of the barrier", fmt("%.1f %%", 100 * R), col::good);
    }
    note("Probability that leaves through the edges is absorbed, so the total can drop slowly.");
}

// -------------------------------------------------------------- mode 2: stationary states
void stationaryCanvas(State& s, PView& v, bool hov) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (s.eigDirty) computeEigen(s);
    Schrod1D& q = s.q;
    int Ne = q.N / 2;
    float split = v.a.y + (v.b.y - v.a.y) * 0.64f;
    double vmax = 3, vmin = 0;
    for (int i = 0; i < q.N; i++) { if (q.V[i] < 100) vmax = std::max(vmax, q.V[i]); vmin = std::min(vmin, q.V[i]); }
    double top = vmax;
    if (s.eigOk) for (double e : s.E) if (e < 30) top = std::max(top, e);
    Frame f{ImVec2(v.a.x + S(10), v.a.y + S(10)), ImVec2(v.b.x - S(10), split - S(8)), -10.0, 10.0, std::max(vmin - 0.6, -12.0), std::min(top * 1.15 + 0.5, 16.0)};
    dl->PushClipRect(v.a, v.b, true);
    axisGrid(dl, f, true);
    drawPotential(dl, f, q);
    std::vector<double> xs(Ne);
    for (int i = 0; i < Ne; i++) xs[i] = q.xmin + (i + 0.5) * s.dxE;
    double norm2 = 0;
    for (int k = 0; k < 8; k++) norm2 += s.amp[k] * s.amp[k];
    if (s.eigOk) {
        double gap = (f.yhi - f.ylo) / 14;
        for (int k = 0; k < (int)s.E.size(); k++) {
            double e = s.E[k];
            if (e > f.yhi || e < f.ylo) continue;
            bool on = s.amp[k] != 0;
            ImU32 c = on ? IM_COL32(220, 80, 50, 255) : IM_COL32(140, 145, 165, 255);
            ImVec2 p0 = f.P(f.xmin, e), p1 = f.P(f.xmax, e);
            dl->AddLine(p0, p1, withAlpha(c, on ? 160 : 90), on ? 1.6f : 1.0f);
            std::vector<ImVec2> pts(Ne);
            for (int i = 0; i < Ne; i++) pts[i] = f.P(xs[i], e + s.phi[k][i] * 0.9 * gap * 1.0 / std::max(0.3, *std::max_element(s.phi[k].begin(), s.phi[k].end())) * 0.5);
            dl->AddPolyline(pts.data(), Ne, withAlpha(c, on ? 255 : 150), 0, on ? 2.0f : 1.3f);
            dl->AddText(ImVec2(p1.x - S(70), p1.y - S(16)), c, fmt("n=%d  E=%.3f", k + 1, e).c_str());
        }
    } else label(dl, ImVec2(f.a.x + 10, f.a.y + 30), TR("The eigenvalue solver did not converge for this potential."), col::bad);
    // superposition
    Frame g{ImVec2(v.a.x + S(10), split + S(6)), ImVec2(v.b.x - S(10), v.b.y - S(10)), -10.0, 10.0, -1.0, 1.0};
    dl->AddRectFilled(g.a, g.b, IM_COL32(255, 255, 255, 120), 6);
    if (s.eigOk && norm2 > 0) {
        std::vector<double> pr(Ne), re(Ne);
        double pmax = 1e-9;
        double Em = 0;
        for (int k = 0; k < 8 && k < (int)s.E.size(); k++) Em += s.amp[k] * s.amp[k] * s.E[k];
        Em /= norm2;
        for (int i = 0; i < Ne; i++) {
            cplx psi(0, 0);
            for (int k = 0; k < 8 && k < (int)s.E.size(); k++) psi += s.amp[k] * s.phi[k][i] * std::polar(1.0, -s.E[k] * s.tS);
            psi /= std::sqrt(norm2);
            pr[i] = std::norm(psi); re[i] = psi.real(); pmax = std::max(pmax, pr[i]);
        }
        static double pm = 0.3;
        pm = std::max(pm * 0.995, pmax);
        g.ylo = -0.1; g.yhi = 1.1;
        fillProb(dl, g, xs, pr, 0.0, 1.0 / pm, IM_COL32(60, 130, 235, 100), IM_COL32(40, 100, 210, 255));
        if (s.showRe) { std::vector<ImVec2> pts(Ne); for (int i = 0; i < Ne; i++) pts[i] = g.P(xs[i], 0.5 + 0.5 * re[i] / std::sqrt(pm)); dl->AddPolyline(pts.data(), Ne, IM_COL32(30, 150, 90, 200), 0, 1.2f); }
        label(dl, ImVec2(g.a.x + S(6), g.a.y + S(4)), TR("Superposition of the chosen states: Psi(x,t)^2 (blue) and Re Psi (green)"), IM_COL32(90, 90, 105, 255));
        label(dl, ImVec2(g.a.x + S(6), g.a.y + S(22)), fmt("<E> = %.3f", Em), IM_COL32(190, 90, 30, 255));
    } else label(dl, ImVec2(g.a.x + S(6), g.a.y + S(4)), TR("Choose at least one state with a non-zero amplitude."), col::textDim);
    dl->PopClipRect();
    if (s.draw && hov) {
        ImVec2 m = ImGui::GetIO().MousePos;
        if (m.y < split && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            double wx = f.X(m.x), wy = std::clamp(f.Y(m.y), -12.0, 12.0);
            for (int i = 0; i < q.N; i++) if (std::fabs(q.x(i) - wx) <= s.brush) q.V[i] = std::fabs(wy) < 0.05 ? 0 : wy;
            s.pot = PDrawn; s.eigDirty = true;
        }
    }
}

void stationaryPanel(State& s) {
    note("The stationary states (energy eigenstates) of the potential, computed numerically. A single state does not change in time; a mixture of states moves.");
    ImGui::TextUnformatted(TR("Potential"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##pot", TR(potKeys[s.pot]))) {
        for (int i = 0; i < PCount; i++) {
            if (i == PDrawn || i == PFree || i == PStep || i == PBarrier || i == PDouble) continue;
            if (ImGui::Selectable(TR(potKeys[i]), i == s.pot)) { s.pot = i; s.omega = 1.0; if (i == PBox) s.width = 8; if (i == PWell) { s.width = 6; s.v0 = 4; } buildPot(s); }
        }
        ImGui::EndCombo();
    }
    bool ch = false;
    if (s.pot == PWell || s.pot == PDWell) ch |= slider("Height / depth V0", &s.v0, 0.1, 10, "%.2f");
    if (s.pot == PWell || s.pot == PDWell || s.pot == PBox) ch |= slider("Width", &s.width, 0.2, 14, "%.2f");
    if (s.pot == PHarm) ch |= slider("Oscillator frequency omega", &s.omega, 0.1, 3, "%.2f");
    if (ch) buildPot(s);
    ImGui::Checkbox(TR("Draw the potential with the mouse"), &s.draw);
    if (s.draw) slider("Brush radius", &s.brush, 0.2, 3, "%.2f");
    ImGui::Spacing();
    SectionTitle(TR("Mixture of states"));
    for (int k = 0; k < 8; k++) {
        ImGui::PushID(k);
        std::string lab = fmt("n = %d", k + 1) + (s.eigOk && k < (int)s.E.size() ? fmt("   E = %.3f", s.E[k]) : std::string());
        ImGui::TextUnformatted(lab.c_str());
        ImGui::SetNextItemWidth(-FLT_MIN);
        { double z0 = 0.0, z1 = 1.0; ImGui::SliderScalar("##a", ImGuiDataType_Double, &s.amp[k], &z0, &z1, "%.2f"); }
        ImGui::PopID();
    }
    if (ImGui::SmallButton(TR("Ground state"))) { for (double& a : s.amp) a = 0; s.amp[0] = 1; }
    ImGui::SameLine(); if (ImGui::SmallButton(TR("1 + 2"))) { for (double& a : s.amp) a = 0; s.amp[0] = s.amp[1] = 1; }
    ImGui::SameLine(); if (ImGui::SmallButton(TR("1 + 3"))) { for (double& a : s.amp) a = 0; s.amp[0] = s.amp[2] = 1; }
    ImGui::SameLine(); if (ImGui::SmallButton(TR("All equal"))) { for (double& a : s.amp) a = 1; }
    ImGui::Spacing();
    if (PillButton(s.runS ? Icon::Pause : Icon::Play, s.runS ? TR("Pause") : TR("Run"), s.runS)) s.runS = !s.runS;
    ImGui::SameLine(); if (ImGui::Button(TR("t = 0"))) s.tS = 0;
    slider("Speed of the animation", &s.speedS, 0.05, 5, "%.2f");
    ImGui::Checkbox(TR("Show Re(psi)"), &s.showRe);
    TextDim("t = %.2f", s.tS);
    note("Two states with energies E1 and E2 make the density slosh back and forth with the beat frequency (E2 - E1) / hbar.");
}

// -------------------------------------------------------------- mode 3: double slit
std::string fmtLen(double m) {
    double a = std::fabs(m);
    if (a >= 1) return fmt("%.3g m", m);
    if (a >= 1e-3) return fmt("%.3g mm", m * 1e3);
    if (a >= 1e-6) return fmt("%.3g um", m * 1e6);
    if (a >= 1e-9) return fmt("%.3g nm", m * 1e9);
    return fmt("%.3g pm", m * 1e12);
}

double slitLambda(const State& s) { return kPlanck / (kMass[s.particle] * s.v); }
double slitWindow(const State& s) { return 2.2 * slitLambda(s) * s.L / s.a; }

void slitFire(State& s, int count) {
    double lam = slitLambda(s), W = slitWindow(s);
    std::uniform_real_distribution<double> U(0, 1);
    for (int k = 0; k < count; k++) {
        for (int tries = 0; tries < 2000; tries++) {
            double y = (2 * U(s.rng) - 1) * W;
            if (U(s.rng) < doubleSlit(y, s.d, s.a, lam, s.L, s.which)) { s.hits.push_back((float)y); s.total++; break; }
        }
    }
    if (s.hits.size() > 60000) s.hits.erase(s.hits.begin(), s.hits.begin() + 10000);
}

void slitCanvas(State& s, PView& v) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(v.a, v.b, true);
    double lam = slitLambda(s), W = slitWindow(s);
    float w = v.b.x - v.a.x, h = v.b.y - v.a.y;
    // set-up sketch on the left
    float sx = v.a.x + S(40), by = v.a.y + h * 0.5f;
    ImVec2 src(v.a.x + S(24), by);
    glowDot(dl, src, S(6), IM_COL32(60, 130, 235, 255));
    float wallX = v.a.x + w * 0.12f;
    dl->AddRectFilled(ImVec2(wallX, v.a.y + S(30)), ImVec2(wallX + S(8), by - S(14)), IM_COL32(70, 75, 95, 255));
    dl->AddRectFilled(ImVec2(wallX, by - S(8)), ImVec2(wallX + S(8), by + S(8)), IM_COL32(70, 75, 95, 255));
    dl->AddRectFilled(ImVec2(wallX, by + S(14)), ImVec2(wallX + S(8), v.b.y - S(30)), IM_COL32(70, 75, 95, 255));
    float scrX = v.a.x + w * 0.34f;
    dl->AddRectFilled(ImVec2(scrX, v.a.y + S(30)), ImVec2(scrX + S(5), v.b.y - S(30)), IM_COL32(40, 45, 60, 255));
    // wave rays
    for (int k = -3; k <= 3; k++) {
        ImVec2 ss(wallX + S(8), by + (k < 0 ? S(11) : S(-11)) * (k == 0 ? 0 : 1));
        (void)ss;
    }
    label(dl, ImVec2(wallX - S(10), v.b.y - S(26)), TR("double slit"), IM_COL32(70, 75, 95, 255));
    label(dl, ImVec2(scrX - S(20), v.b.y - S(26)), TR("screen"), IM_COL32(70, 75, 95, 255));
    if (s.which) label(dl, ImVec2(wallX - S(10), v.a.y + S(8)), TR("Which-slit detector ON"), col::bad, true);
    // screen picture to the right: histogram (vertical = position on the screen)
    float px0 = v.a.x + w * 0.42f, px1 = v.b.x - S(20);
    float py0 = v.a.y + S(24), py1 = v.b.y - S(24);
    int B = 160;
    std::vector<int> bins(B, 0);
    int mx = 1;
    for (float y : s.hits) { int b = (int)((y / W * 0.5 + 0.5) * B); if (b >= 0 && b < B) mx = std::max(mx, ++bins[b]); }
    // hit dots strip (a "photographic plate")
    float plateW = S(60);
    dl->AddRectFilled(ImVec2(px0, py0), ImVec2(px0 + plateW, py1), IM_COL32(20, 22, 32, 255), 4);
    size_t start = s.hits.size() > 6000 ? s.hits.size() - 6000 : 0;
    for (size_t i = start; i < s.hits.size(); i++) {
        float yy = py1 - (float)((s.hits[i] / W * 0.5 + 0.5) * (py1 - py0));
        float xx = px0 + plateW * (0.1f + 0.8f * (float)((i * 2654435761u) % 1000) / 1000.0f);
        dl->AddRectFilled(ImVec2(xx - 0.8f, yy - 0.8f), ImVec2(xx + 0.8f, yy + 0.8f), IM_COL32(120, 220, 255, 190));
    }
    // histogram bars
    float hx0 = px0 + plateW + S(16);
    float maxBar = px1 - hx0;
    for (int b = 0; b < B; b++) {
        float y1 = py1 - (py1 - py0) * (b + 1) / B, y0 = py1 - (py1 - py0) * b / B;
        dl->AddRectFilled(ImVec2(hx0, y1), ImVec2(hx0 + maxBar * bins[b] / mx * 0.92f, y0), IM_COL32(60, 130, 235, 170));
    }
    // theory
    std::vector<ImVec2> th;
    double tot = 0;
    std::vector<double> I(B);
    for (int b = 0; b < B; b++) { double y = ((b + 0.5) / B * 2 - 1) * W; I[b] = doubleSlit(y, s.d, s.a, lam, s.L, s.which); tot += I[b]; }
    double expectMax = 0;
    for (int b = 0; b < B; b++) expectMax = std::max(expectMax, (double)s.total * I[b] / std::max(tot, 1e-12));
    for (int b = 0; b < B; b++) {
        double y = ((b + 0.5) / B * 2 - 1) * W;
        float yy = py1 - (float)((y / W * 0.5 + 0.5) * (py1 - py0));
        double cnt = (double)s.total * I[b] / std::max(tot, 1e-12);
        float xx = hx0 + maxBar * (float)(cnt / mx) * 0.92f;
        th.push_back(ImVec2(xx, yy));
    }
    dl->AddPolyline(th.data(), (int)th.size(), IM_COL32(230, 70, 50, 255), 0, 2.0f);
    // ruler
    double step = niceStep(W * 0.5);
    for (double y = -std::floor(W / step) * step; y <= W; y += step) {
        float yy = py1 - (float)((y / W * 0.5 + 0.5) * (py1 - py0));
        dl->AddLine(ImVec2(px1 - S(6), yy), ImVec2(px1, yy), IM_COL32(120, 125, 140, 255), 1.0f);
        label(dl, ImVec2(px1 - S(70), yy - S(8)), fmtLen(y), IM_COL32(100, 105, 120, 255), true);
    }
    label(dl, ImVec2(hx0, v.a.y + S(4)), TR("Blue bars: where the particles landed.  Red: probability from the wave formula."), IM_COL32(90, 90, 105, 255));
    label(dl, ImVec2(px0, v.b.y - S(20)), fmt("%s: %ld", TR("Particles"), s.total), IM_COL32(40, 50, 80, 255), true);
    dl->PopClipRect();
}

void slitPanel(State& s) {
    note("Particles are fired one by one. Each lands at a single point, but the pattern that builds up shows interference - unless you find out which slit it took.");
    ImGui::TextUnformatted(TR("Particle"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##pa", TR(kPartNames[s.particle]))) {
        for (int i = 0; i < 4; i++) if (ImGui::Selectable(TR(kPartNames[i]), i == s.particle)) { s.particle = i; s.hits.clear(); s.total = 0; if (i == 0) s.v = 1e6; else if (i == 1) s.v = 1000; else if (i == 2) s.v = 200; else s.v = 1500; }
        ImGui::EndCombo();
    }
    bool ch = false;
    ch |= slider("Speed (m/s)", &s.v, 1e2, 1e7, "%.3g", true);
    double dn = s.d * 1e9, an = s.a * 1e9;
    if (slider("Slit separation d (nm)", &dn, 10, 5000, "%.3g", true)) { s.d = dn * 1e-9; ch = true; }
    if (slider("Slit width a (nm)", &an, 2, 2000, "%.3g", true)) { s.a = an * 1e-9; ch = true; }
    s.a = std::min(s.a, s.d * 0.9);
    ch |= slider("Distance to the screen L (m)", &s.L, 0.01, 10, "%.3g", true);
    ch |= ImGui::Checkbox(TR("Detect which slit each particle used"), &s.which);
    if (ch) { s.hits.clear(); s.total = 0; }
    double lam = slitLambda(s);
    ImGui::Spacing();
    row("de Broglie wavelength", fmtLen(lam));
    row("Fringe spacing lambda L / d", fmtLen(lam * s.L / s.d));
    row("Width of the central envelope", fmtLen(2 * lam * s.L / s.a));
    if (lam * s.L / s.d < 1e-10) { ImGui::PushStyleColor(ImGuiCol_Text, col::warn); ImGui::TextWrapped("%s", TR("The fringes are far smaller than anything a real detector could resolve.")); ImGui::PopStyleColor(); }
    ImGui::Spacing();
    if (PillButton(s.runSlit ? Icon::Pause : Icon::Play, s.runSlit ? TR("Pause") : TR("Run"), s.runSlit)) s.runSlit = !s.runSlit;
    ImGui::SameLine(); if (ImGui::Button(TR("Fire one"))) slitFire(s, 1);
    ImGui::SameLine(); if (ImGui::Button(TR("Clear screen"))) { s.hits.clear(); s.total = 0; }
    slider("Particles per frame", &s.rate, 1, 200, "%.0f", true);
    note("Model: far-field (Fraunhofer) pattern, I = sinc^2(pi a y / (lambda L)) * cos^2(pi d y / (lambda L)). With a which-slit detector the cos^2 factor disappears (the two possibilities no longer interfere). The slit geometry is not simulated wave by wave.");
}

// -------------------------------------------------------------- mode 4: hydrogen
unsigned heat(double t) {
    t = std::clamp(t, 0.0, 1.0);
    double r, g, b;
    if (t < 0.25) { double u = t / 0.25; r = 0.02 + 0.10 * u; g = 0.02 + 0.05 * u; b = 0.10 + 0.55 * u; }
    else if (t < 0.5) { double u = (t - 0.25) / 0.25; r = 0.12 + 0.55 * u; g = 0.07 + 0.05 * u; b = 0.65 - 0.15 * u; }
    else if (t < 0.75) { double u = (t - 0.5) / 0.25; r = 0.67 + 0.33 * u; g = 0.12 + 0.50 * u; b = 0.50 - 0.40 * u; }
    else { double u = (t - 0.75) / 0.25; r = 1.0; g = 0.62 + 0.38 * u; b = 0.10 + 0.80 * u; }
    return IM_COL32((int)(255 * r), (int)(255 * g), (int)(255 * b), 255);
}
const char* lname = "spdfg";
double hExtent(int n) { return 2.2 * n * n + 4; }

void hydrogenCanvas(State& s, PView& v) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    s.l = std::min(s.l, s.n - 1); s.m = std::min(s.m, s.l);
    double ext = hExtent(s.n);
    if (s.texN != s.n || s.texL != s.l || s.texM != s.m) {
        const int N = 192;
        std::vector<double> d(N * N);
        double mx = 1e-30;
        for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
            double x = ((i + 0.5) / N * 2 - 1) * ext, z = (1 - (j + 0.5) / N * 2) * ext;
            double val = hydrogenDensity(s.n, s.l, s.m, x, z);
            d[j * N + i] = val; mx = std::max(mx, val);
        }
        std::vector<uint32_t> px(N * N);
        for (int k = 0; k < N * N; k++) px[k] = heat(std::pow(d[k] / mx, 0.45));
        s.tex.upload(N, N, px.data());
        s.texN = s.n; s.texL = s.l; s.texM = s.m;
    }
    dl->PushClipRect(v.a, v.b, true);
    float side = std::min(v.b.x - v.a.x - S(240), v.b.y - v.a.y - S(30));
    ImVec2 c(v.a.x + S(15) + side * 0.5f, (v.a.y + v.b.y) * 0.5f);
    ImVec2 p0(c.x - side / 2, c.y - side / 2), p1(c.x + side / 2, c.y + side / 2);
    dl->AddImage(s.tex.tex(), p0, p1);
    dl->AddRect(p0, p1, IM_COL32(60, 65, 85, 255), 0, 0, 1.5f);
    // axes + scale bar
    dl->AddLine(ImVec2(c.x, p0.y), ImVec2(c.x, p1.y), IM_COL32(255, 255, 255, 60), 1.0f);
    dl->AddLine(ImVec2(p0.x, c.y), ImVec2(p1.x, c.y), IM_COL32(255, 255, 255, 60), 1.0f);
    dl->AddText(ImVec2(c.x + 4, p0.y + 3), IM_COL32(255, 255, 255, 200), "z");
    dl->AddText(ImVec2(p1.x - 14, c.y + 3), IM_COL32(255, 255, 255, 200), "x");
    double bar = niceStep(ext * 0.5);
    float bl = (float)(bar / ext * side * 0.5);
    ImVec2 b0(p0.x + S(14), p1.y - S(16));
    dl->AddLine(b0, ImVec2(b0.x + bl, b0.y), IM_COL32(255, 255, 255, 240), 3.0f);
    dl->AddText(ImVec2(b0.x, b0.y - S(18)), IM_COL32(255, 255, 255, 240), fmt("%.3g a0 = %.3g nm", bar, bar * 0.0529177).c_str());
    // radial distribution
    float rw = S(190), rh = S(110);
    ImVec2 q0(v.b.x - rw - S(16), v.a.y + S(16)), q1(v.b.x - S(16), v.a.y + S(16) + rh);
    dl->AddRectFilled(q0, q1, IM_COL32(255, 255, 255, 215), 6);
    std::vector<ImVec2> pts;
    double pm = 1e-30;
    int K = 160;
    for (int i = 0; i <= K; i++) { double r = ext * i / K; double R = hydrogenRadial(s.n, s.l, r); pm = std::max(pm, r * r * R * R); }
    for (int i = 0; i <= K; i++) { double r = ext * i / K; double R = hydrogenRadial(s.n, s.l, r); pts.push_back(ImVec2(q0.x + S(8) + (rw - S(16)) * (float)i / K, q1.y - S(18) - (rh - S(34)) * (float)(r * r * R * R / pm))); }
    dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(40, 100, 210, 255), 0, 2.0f);
    dl->AddText(ImVec2(q0.x + S(8), q0.y + S(3)), IM_COL32(60, 65, 85, 255), TR("Radial probability r^2 R(r)^2"));
    dl->AddText(ImVec2(q0.x + S(8), q1.y - S(16)), IM_COL32(110, 115, 130, 255), fmt("0 ... %.3g a0", ext).c_str());
    dl->PopClipRect();
}

void hydrogenPanel(State& s) {
    note("Probability density of the hydrogen electron in the x-z plane (real orbitals, like the chemistry pictures). Brighter = the electron is more likely to be found there.");
    SectionTitle(TR("Orbital"));
    ImGui::TextUnformatted(TR("Principal quantum number n"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderInt("##n", &s.n, 1, 5);
    s.l = std::min(s.l, s.n - 1);
    ImGui::TextUnformatted(TR("Angular momentum l (0 = s, 1 = p, 2 = d ...)"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderInt("##l", &s.l, 0, s.n - 1);
    s.m = std::min(s.m, s.l);
    ImGui::TextUnformatted(TR("Orientation m"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderInt("##m", &s.m, 0, s.l);
    ImGui::Spacing();
    SectionTitle(TR("Properties"));
    TextDim("%s: %d%c   (m = %d)", TR("Orbital"), s.n, lname[std::min(s.l, 4)], s.m);
    row("Energy", fmt("%.4f eV", hydrogenEnergyEV(s.n)));
    row("Radial nodes (n - l - 1)", fmt("%d", s.n - s.l - 1));
    row("Angular nodes (l)", fmt("%d", s.l));
    double rmean = 0.5 * (3.0 * s.n * s.n - s.l * (s.l + 1.0));
    row("Mean distance <r>", fmt("%.3g a0 = %.3g nm", rmean, rmean * 0.0529177));
    row("Degeneracy of level n (without spin)", fmt("%d", s.n * s.n));
    note("a0 = 0.0529 nm is the Bohr radius. Energies are those of the Bohr/Schroedinger model; fine structure and spin are ignored.");
    ImGui::Spacing();
    SectionTitle(TR("Photon from a transition"));
    ImGui::TextUnformatted(TR("Jump from level n to level"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    s.nTo = std::min(s.nTo, 5);
    ImGui::SliderInt("##nt", &s.nTo, 1, 5);
    if (s.nTo == s.n) ImGui::TextDisabled("%s", TR("Choose a different level."));
    else {
        double e1 = hydrogenEnergyEV(s.n), e2 = hydrogenEnergyEV(s.nTo);
        double dE = std::fabs(e1 - e2);
        double lam = 1239.84198 / dE;   // nm
        bool emit = s.n > s.nTo;
        row("Process", TR(emit ? "photon emitted" : "photon absorbed"));
        row("Photon energy", fmt("%.4f eV", dE));
        row("Wavelength", fmt("%.1f nm", lam));
        int low = std::min(s.n, s.nTo);
        const char* series = low == 1 ? "Lyman series (ultraviolet)" : low == 2 ? "Balmer series" : low == 3 ? "Paschen series (infrared)" : "Brackett / Pfund series (infrared)";
        row("Series", TR(series));
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool vis = lam >= 380 && lam <= 780;
        ImU32 cc = vis ? wavelengthColor(lam) : IM_COL32(150, 150, 160, 255);
        ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + S(60), p.y + S(18)), cc, 4);
        ImGui::Dummy(ImVec2(S(60), S(20)));
        ImGui::SameLine(); ImGui::TextDisabled("%s", vis ? TR("visible light") : TR("not visible"));
    }
}

// -------------------------------------------------------------- mode 5: 2D sandbox
void q2Preset(State& s, int which) {
    Schrod2D& q = s.q2;
    q.clearWave(); q.clearPotential();
    const double V = s.wallV;
    switch (which) {
        case 0:  // double slit
            q.paintSegment(-6, -30, -6, -5.5, 0.9, V); q.paintSegment(-6, -2.5, -6, 2.5, 0.9, V); q.paintSegment(-6, 5.5, -6, 30, 0.9, V);
            q.addPacket(-20, 0, 3.5, 2.6, 0);
            break;
        case 1:  // single slit
            q.paintSegment(-6, -30, -6, -2.5, 0.9, V); q.paintSegment(-6, 2.5, -6, 30, 0.9, V);
            q.addPacket(-20, 0, 3.5, 2.6, 0);
            break;
        case 2:  // closed box
            q.paintSegment(-12, -12, 12, -12, 0.9, V); q.paintSegment(12, -12, 12, 12, 0.9, V);
            q.paintSegment(12, 12, -12, 12, 0.9, V); q.paintSegment(-12, 12, -12, -12, 0.9, V);
            q.addPacket(-4, 3, 2.0, 1.6, 0.9);
            break;
        case 3:  // tunnelling barrier
            q.paintSegment(0, -30, 0, 30, 0.8, 1.2);
            q.addPacket(-14, 0, 3.0, 1.5, 0);
            break;
        case 4:  // converging "lens": a well in the middle slows the wave and bends it
            q.paintDisk(0, 0, 9, -1.2);
            q.addPacket(-20, 0, 3.0, 2.0, 0);
            break;
        case 5:  // circular billiard
            for (int i = 0; i < 90; i++) { double a = 2 * 3.14159265 * i / 90, b = 2 * 3.14159265 * (i + 1) / 90; q.paintSegment(13 * std::cos(a), 13 * std::sin(a), 13 * std::cos(b), 13 * std::sin(b), 0.9, V); }
            q.addPacket(-5, 2, 1.8, 1.8, 0.6);
            break;
        case 6:  // harmonic trap: the packet oscillates without spreading much
            for (int iy = 0; iy < q.N; iy++) for (int ix = 0; ix < q.N; ix++) { double x = q.coord(ix), y = q.coord(iy); q.V[(size_t)iy * q.N + ix] = std::min(0.02 * (x * x + y * y), 30.0); }
            q.addPacket(-9, 0, 2.0, 0, 0.6);
            break;
        case 7:  // periodic lattice of scatterers (Bragg reflection and bands)
            for (double x = -2; x <= 26; x += 6) for (double y = -27; y <= 27; y += 6) q.paintDisk(x, y, 1.3, 2.0);
            q.addPacket(-20, 0, 4.0, 1.5, 0);
            break;
        case 8:  // potential step: partial reflection even when E > V
            for (int iy = 0; iy < q.N; iy++) for (int ix = 0; ix < q.N; ix++) if (q.coord(ix) > 0) q.V[(size_t)iy * q.N + ix] = 1.0;
            q.addPacket(-16, 0, 4.0, 1.5, 0);
            break;
        case 9: {  // stadium billiard (chaotic)
            q.paintSegment(-8, 8, 8, 8, 0.9, V); q.paintSegment(-8, -8, 8, -8, 0.9, V);
            for (int i = 0; i < 40; i++) {
                double a = 3.14159265 * (-0.5 + i / 40.0), b = 3.14159265 * (-0.5 + (i + 1) / 40.0);
                q.paintSegment(8 + 8 * std::cos(a), 8 * std::sin(a), 8 + 8 * std::cos(b), 8 * std::sin(b), 0.9, V);
                q.paintSegment(-8 - 8 * std::cos(a), 8 * std::sin(a), -8 - 8 * std::cos(b), 8 * std::sin(b), 0.9, V);
            }
            q.addPacket(-3, 2, 1.8, 1.7, 0.5);
            break;
        }
        case 10:  // two packets collide head-on
            q.addPacket(-15, 0, 2.5, 1.5, 0); q.addPacket(15, 0, 2.5, -1.5, 0);
            break;
        default: break;
    }
    s.vmax2 = 1e-6; s.log2.clear(); s.clicks2 = s.tries2 = 0;
}

void sandboxPanel(State& s) {
    if (!s.q2init) { s.q2.init(128, 64); s.q2init = true; q2Preset(s, (std::getenv("FIZLAB_LABPRESET") ? std::atoi(std::getenv("FIZLAB_LABPRESET")) : 0)); }
    Schrod2D& q = s.q2;
    ImGui::TextWrapped("%s", TR("2D Schroedinger equation on a 128 x 128 grid (units hbar = m = 1). Draw walls, add wave packets, measure."));
    ImGui::Spacing();
    SectionTitle(TR("Tool"));
    const char* tools[] = {"Add packet (drag = momentum)", "Draw wall", "Erase", "Straight wall (drag)", "Detector (click = measure)"};
    for (int i = 0; i < 5; i++) if (ImGui::RadioButton(TR(tools[i]), s.tool2 == i)) s.tool2 = i;
    ImGui::Spacing();
    if (s.tool2 == 0) {
        slider("Packet width sigma", &s.sigma2, 1.0, 8.0, "%.1f");
        slider("Momentum per unit of drag", &s.kscale, 0.1, 1.5, "%.2f");
    } else if (s.tool2 == 4) slider("Detector radius", &s.det2, 0.8, 8.0, "%.1f");
    else {
        slider("Brush radius", &s.brush2, 0.5, 5.0, "%.1f");
        slider("Wall height V (hbar^2/mL^2); negative = well", &s.wallV, -5.0, 80.0, "%.1f");
    }
    ImGui::Spacing();
    SectionTitle(TR("Scenes"));
    const char* pre[] = {"Double slit", "Single slit", "Closed box", "Tunnelling barrier", "Lens (potential well)", "Circular billiard", "Harmonic trap", "Lattice of scatterers", "Potential step", "Stadium billiard", "Head-on collision"};
    for (int i = 0; i < 11; i++) { ImGui::PushID(2000 + i); if (ImGui::SmallButton(TR(pre[i]))) q2Preset(s, i); ImGui::PopID(); if (i % 2 == 0 && i < 10) ImGui::SameLine(); }
    ImGui::Spacing();
    if (ImGui::Button(TR("Clear wave"))) { q.clearWave(); s.vmax2 = 1e-6; }
    ImGui::SameLine();
    if (ImGui::Button(TR("Clear walls"))) q.clearPotential();
    ImGui::SameLine();
    if (ImGui::Button(s.run2 ? TR("Pause") : TR("Run"))) s.run2 = !s.run2;
    slider("Simulation speed", &s.speed2, 0.25, 4.0, "%.2f");
    if (ImGui::Checkbox(TR("Absorbing edges"), &s.absorb2)) q.absorbing = s.absorb2;
    ImGui::Checkbox(TR("Colour = phase"), &s.phase2);
    ImGui::Spacing();
    SectionTitle(TR("Readouts"));
    double n = q.norm();
    row("Total probability", fmt("%.4f", n));
    row("Energy <E>", fmt("%.3f", q.meanE()));
    row("Probability left / right of x = 0", fmt("%.2f / %.2f", q.probInRect(-q.L / 2, -q.L / 2, 0, q.L / 2), q.probInRect(0, -q.L / 2, q.L / 2, q.L / 2)));
    row("Time", fmt("%.1f", q.time));
    if (s.tries2) row("Detector clicks", fmt("%d / %d", s.clicks2, s.tries2));
    if (!s.log2.empty()) { ImGui::PushStyleColor(ImGuiCol_Text, col::textDim); ImGui::TextWrapped("%s", s.log2.c_str()); ImGui::PopStyleColor(); }
}

// undo model of the 2D sandbox: the potential (walls, wells). The running wave is not part of it.
static UndoStack g_q2undo;
static bool g_q2touched = false;
static std::string q2Model(State& s) { std::vector<float> V(s.q2.V.begin(), s.q2.V.end()); return "V " + rleEncodeF(V) + "\n"; }
static void q2Apply(State& s, const std::string& text) {
    LabText t(text);
    std::vector<float> V;
    if (!rleDecodeF(t.str("V"), V, s.q2.V.size())) return;
    for (size_t i = 0; i < V.size(); i++) s.q2.V[i] = V[i];
}

void sandboxCanvas(State& s, PView& v, bool hov) {
    Schrod2D& q = s.q2;
    if (!s.q2init) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGuiIO& io = ImGui::GetIO();
    if (!g_q2undo.started) g_q2undo.reset(q2Model(s));
    if (io.MouseClicked[0]) g_q2touched = true;
    if (g_q2touched && !io.MouseDown[0] && !ImGui::IsAnyItemActive()) { g_q2undo.commit(q2Model(s)); g_q2touched = false; }
    if (hov && !io.WantTextInput && !tutorialActive() && io.KeyCtrl) {
        std::string t;
        if (ImGui::IsKeyPressed(ImGuiKey_Z) && !io.KeyShift) { if (g_q2undo.undo(t)) q2Apply(s, t); g_q2touched = false; }
        else if (ImGui::IsKeyPressed(ImGuiKey_Y) || (io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z))) { if (g_q2undo.redo(t)) q2Apply(s, t); g_q2touched = false; }
    }
    // advance
    if (s.run2) {
        int steps = std::max(1, (int)std::lround(s.speed2 * 2));
        for (int i = 0; i < steps; i++) q.step(0.05);
    }
    // square view
    float side = std::min(v.b.x - v.a.x, v.b.y - v.a.y) - S(16);
    ImVec2 c((v.a.x + v.b.x) * 0.5f, (v.a.y + v.b.y) * 0.5f);
    ImVec2 p0(c.x - side / 2, c.y - side / 2), p1(c.x + side / 2, c.y + side / 2);
    auto toWorld = [&](ImVec2 m, double& x, double& y) { x = ((m.x - p0.x) / side - 0.5) * q.L; y = (0.5 - (m.y - p0.y) / side) * q.L; };
    auto toScreen = [&](double x, double y) { return ImVec2(p0.x + (float)((x / q.L + 0.5) * side), p0.y + (float)((0.5 - y / q.L) * side)); };
    // texture
    const int N = q.N;
    double mx = 1e-12;
    for (auto& z : q.psi) mx = std::max(mx, std::norm(z));
    s.vmax2 = std::max(mx, s.vmax2 * 0.995);
    std::vector<uint32_t> px((size_t)N * N);
    for (int iy = 0; iy < N; iy++)
        for (int ix = 0; ix < N; ix++) {
            size_t i = (size_t)iy * N + ix;
            double pr = std::sqrt(std::norm(q.psi[i]) / s.vmax2);
            unsigned col;
            if (s.phase2) {
                double ph = std::arg(q.psi[i]) / 6.28318530718 + 0.5;
                double r = 0.5 + 0.5 * std::cos(6.28318530718 * (ph + 0.0)), g = 0.5 + 0.5 * std::cos(6.28318530718 * (ph + 0.333)), b = 0.5 + 0.5 * std::cos(6.28318530718 * (ph + 0.667));
                double a = std::clamp(pr, 0.0, 1.0);
                col = IM_COL32((int)(255 * r * a), (int)(255 * g * a), (int)(255 * b * a), 255);
            } else col = heat(pr);
            double V = q.V[i];
            if (V > 0.05) { double t = std::min(1.0, V / 8.0); int cr = (int)((col & 255) * (1 - t) + 214 * t), cg = (int)(((col >> 8) & 255) * (1 - t) + 220 * t), cb = (int)(((col >> 16) & 255) * (1 - t) + 232 * t); col = IM_COL32(cr, cg, cb, 255); }
            else if (V < -0.05) { double t = std::min(0.45, -V / 6.0); int cr = (int)((col & 255) * (1 - t) + 80 * t), cg = (int)(((col >> 8) & 255) * (1 - t) + 220 * t), cb = (int)(((col >> 16) & 255) * (1 - t) + 120 * t); col = IM_COL32(cr, cg, cb, 255); }
            px[(size_t)(N - 1 - iy) * N + ix] = col;
        }
    s.tex2.upload(N, N, px.data());
    dl->AddImage(s.tex2.tex(), p0, p1);
    dl->AddRect(p0, p1, IM_COL32(60, 66, 80, 255), 0, 0, 1.5f);
    // interaction
    bool inside = io.MousePos.x >= p0.x && io.MousePos.x <= p1.x && io.MousePos.y >= p0.y && io.MousePos.y <= p1.y;
    double mxw = 0, myw = 0;
    toWorld(io.MousePos, mxw, myw);
    float pxPerUnit = side / (float)q.L;
    if (hov && inside) {
        if (s.tool2 == 1 || s.tool2 == 2) {
            dl->AddCircle(io.MousePos, (float)s.brush2 * pxPerUnit, IM_COL32(255, 255, 255, 220), 32, 1.5f);
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                ImVec2 d = io.MouseDelta;
                double ox, oy; toWorld(ImVec2(io.MousePos.x - d.x, io.MousePos.y - d.y), ox, oy);
                q.paintSegment(ox, oy, mxw, myw, s.brush2, s.tool2 == 1 ? s.wallV : 0.0);
            }
        } else if (s.tool2 == 4) {
            dl->AddCircle(io.MousePos, (float)s.det2 * pxPerUnit, IM_COL32(255, 255, 255, 230), 32, 2.0f);
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                static std::mt19937 rng(424242);
                bool hit = q.measureDisk(rng, mxw, myw, s.det2);
                s.tries2++; if (hit) s.clicks2++;
                s.log2 = hit ? fmt(TR("Click at (%.1f, %.1f): the particle was found here."), mxw, myw) : fmt(TR("No click at (%.1f, %.1f): the particle is not here, the wave function was reshaped."), mxw, myw);
            }
        } else {
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) { s.dragging = true; s.dx0 = mxw; s.dy0 = myw; }
        }
    }
    if (s.dragging) {
        ImVec2 a = toScreen(s.dx0, s.dy0);
        if (s.tool2 == 0) {
            dl->AddCircle(a, (float)(2 * s.sigma2) * pxPerUnit, IM_COL32(255, 255, 255, 160), 32, 1.5f);
            dl->AddLine(a, io.MousePos, IM_COL32(255, 255, 255, 255), 2.5f);
            dl->AddCircleFilled(io.MousePos, 4, IM_COL32(255, 255, 255, 255));
        } else if (s.tool2 == 3) dl->AddLine(a, io.MousePos, IM_COL32(255, 255, 255, 255), (float)(2 * s.brush2) * pxPerUnit);
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            s.dragging = false;
            if (s.tool2 == 0) {
                double kx = (mxw - s.dx0) * s.kscale, ky = (myw - s.dy0) * s.kscale;
                kx = std::clamp(kx, -4.5, 4.5); ky = std::clamp(ky, -4.5, 4.5);
                q.addPacket(s.dx0, s.dy0, s.sigma2, kx, ky, 1.0);
            } else if (s.tool2 == 3) q.paintSegment(s.dx0, s.dy0, mxw, myw, s.brush2, s.wallV);
        }
    }
    label(dl, ImVec2(p0.x + 8, p0.y + 6), fmt("%s: %.2f", TR("Total probability"), q.norm()), IM_COL32(255, 255, 255, 235));
}

}  // namespace

static std::string rngText(const std::mt19937& g) { std::ostringstream o; o << g; return o.str(); }
static bool rngLoad(std::mt19937& g, const std::string& t) { std::istringstream i(t); std::mt19937 tmp; i >> tmp; if (!i) return false; g = tmp; return true; }

bool quantumEdit(EditCmd c, bool run) {
    State& s = S_;
    if (s.mode != Sandbox2D || !s.q2init) return false;
    std::string t;
    if (c == EditCmd::Undo) { if (run && g_q2undo.undo(t)) q2Apply(s, t); return g_q2undo.canUndo(); }
    if (c == EditCmd::Redo) { if (run && g_q2undo.redo(t)) q2Apply(s, t); return g_q2undo.canRedo(); }
    return false;
}

std::string quantumSnapshot() {
    State& s = S_;
    ensureInit(s);
    if (!s.q2init) { s.q2.init(128, 64); s.q2init = true; q2Preset(s, 0); }
    Schrod2D& q = s.q2;
    std::string o;
    // --- everything of the 1D lab (wave packet, stationary states, double slit, hydrogen)
    o += labLine("qmode", {(double)s.mode, (double)s.pot, s.v0, s.width, s.omega, s.x0, s.sigma, s.k0, (double)s.running, s.speed, (double)s.draw, s.brush, s.resolution, s.lastMeasure, (double)s.measured,
                           (double)s.showRe, (double)s.showIm, s.peak0, s.tS, (double)s.runS, s.speedS, (double)s.particle, s.v, s.d, s.a, s.L, (double)s.which, (double)s.runSlit, s.rate, (double)s.total,
                           (double)s.n, (double)s.l, (double)s.m, (double)s.nTo});
    o += labLine("qamp", {s.amp[0], s.amp[1], s.amp[2], s.amp[3], s.amp[4], s.amp[5], s.amp[6], s.amp[7]});
    o += labLine("q1grid", {(double)s.q.N, s.q.xmin, s.q.xmax, (double)s.q.absorbing, s.q.time});
    {
        std::vector<float> V1(s.q.V.begin(), s.q.V.end());
        std::vector<float> p1(s.q.psi.size() * 2);
        for (size_t i = 0; i < s.q.psi.size(); i++) { p1[2 * i] = (float)s.q.psi[i].real(); p1[2 * i + 1] = (float)s.q.psi[i].imag(); }
        o += "q1V " + rleEncodeF(V1) + "\n";
        o += "q1psi " + b64Encode(p1.data(), p1.size() * sizeof(float)) + "\n";
    }
    o += "hits " + b64Encode(s.hits.data(), s.hits.size() * sizeof(float)) + "\n";
    o += "qrng " + b64Encode(rngText(s.rng).data(), rngText(s.rng).size()) + "\n";
    // --- 2D sandbox
    std::vector<float> V(q.V.begin(), q.V.end());
    std::vector<float> psi(q.psi.size() * 2);
    for (size_t i = 0; i < q.psi.size(); i++) { psi[2 * i] = (float)q.psi[i].real(); psi[2 * i + 1] = (float)q.psi[i].imag(); }
    o += labLine("grid", {(double)q.N, q.L});
    o += labLine("opt", {(double)q.absorbing, s.wallV, s.sigma2, s.kscale, s.speed2, q.time, (double)s.run2, (double)s.tool2, s.brush2, (double)s.phase2, s.det2, (double)s.clicks2, (double)s.tries2});
    o += "V " + rleEncodeF(V) + "\n";
    o += "psi " + b64Encode(psi.data(), psi.size() * sizeof(float)) + "\n";
    return o;
}
bool quantumRestore(const std::string& body) {
    LabText t(body);
    if (!t.get("grid") || (int)t.num("grid", 0, 1) != 128 || t.num("grid", 0, 2) != 64.0) return false;
    size_t n = (size_t)128 * 128;
    std::vector<float> V;
    std::vector<uint8_t> raw;
    if (!rleDecodeF(t.str("V"), V, n) || !b64Decode(t.str("psi", "-"), raw) || raw.size() != n * 2 * sizeof(float)) return false;
    std::vector<float> psi(n * 2);
    std::memcpy(psi.data(), raw.data(), raw.size());
    for (float x : V) if (!std::isfinite(x)) return false;
    for (float x : psi) if (!std::isfinite(x)) return false;
    State& s = S_;
    ensureInit(s);
    // 1D part (optional: files from the first release only had the 2D sandbox)
    bool have1d = t.get("q1grid") != nullptr;
    std::vector<float> V1, p1;
    if (have1d) {
        size_t n1 = 512;
        std::vector<uint8_t> r1;
        if ((int)t.num("q1grid", 0, 1) != 512 || !rleDecodeF(t.str("q1V"), V1, n1) || !b64Decode(t.str("q1psi", "-"), r1) || r1.size() != n1 * 2 * sizeof(float)) return false;
        p1.resize(n1 * 2);
        std::memcpy(p1.data(), r1.data(), r1.size());
        for (float x : V1) if (!std::isfinite(x)) return false;
        for (float x : p1) if (!std::isfinite(x)) return false;
    }
    s.q2.init(128, 64); s.q2init = true;
    for (size_t i = 0; i < n; i++) { s.q2.V[i] = V[i]; s.q2.psi[i] = cplx(psi[2 * i], psi[2 * i + 1]); }
    g_q2undo.started = false;
    s.q2.absorbing = t.num("opt", 1, 1) != 0;
    s.absorb2 = s.q2.absorbing;
    s.wallV = std::clamp(t.num("opt", 40, 2), 1.0, 500.0); s.sigma2 = std::clamp(t.num("opt", 2.5, 3), 0.5, 10.0);
    s.kscale = std::clamp(t.num("opt", 0.6, 4), 0.0, 3.0); s.speed2 = std::clamp(t.num("opt", 1.0, 5), 0.0, 5.0);
    s.q2.time = t.num("opt", 0, 6); s.run2 = t.num("opt", 1, 7) != 0; s.tool2 = std::clamp((int)t.num("opt", 0, 8), 0, 4); s.brush2 = std::clamp(t.num("opt", 1.2, 9), 0.2, 10.0);
    s.phase2 = t.num("opt", 0, 10) != 0; s.det2 = std::clamp(t.num("opt", 2.5, 11), 0.5, 10.0); s.clicks2 = (int)t.num("opt", 0, 12); s.tries2 = (int)t.num("opt", 0, 13);
    s.vmax2 = 1e-6; s.log2.clear(); s.dragging = false;
    s.mode = Sandbox2D;
    if (have1d) {
        auto q = [&](size_t i, double d) { return t.num("qmode", d, i); };
        s.mode = std::clamp((int)q(1, Sandbox2D), 0, 4);
        s.pot = (int)q(2, PBarrier); s.v0 = q(3, 2); s.width = q(4, 1); s.omega = q(5, 0.5); s.x0 = q(6, -10); s.sigma = std::max(q(7, 2), 0.2); s.k0 = q(8, 1.5);
        s.running = q(9, 1) != 0; s.speed = std::clamp(q(10, 1), 0.0, 10.0); s.draw = q(11, 0) != 0; s.brush = std::clamp(q(12, 0.8), 0.1, 10.0); s.resolution = std::clamp(q(13, 0.8), 0.05, 20.0);
        s.lastMeasure = q(14, 0); s.measured = q(15, 0) != 0; s.showRe = q(16, 1) != 0; s.showIm = q(17, 0) != 0; s.peak0 = q(18, 0.2); s.tS = q(19, 0); s.runS = q(20, 1) != 0; s.speedS = q(21, 1);
        s.particle = std::clamp((int)q(22, 0), 0, 3); s.v = q(23, 1e6); s.d = q(24, 100e-9); s.a = q(25, 20e-9); s.L = q(26, 1); s.which = q(27, 0) != 0; s.runSlit = q(28, 1) != 0; s.rate = q(29, 20);
        s.total = (long)q(30, 0); s.n = std::clamp((int)q(31, 2), 1, 8); s.l = std::clamp((int)q(32, 1), 0, 7); s.m = (int)q(33, 0); s.nTo = std::clamp((int)q(34, 1), 1, 8);
        for (int i = 0; i < 8; i++) s.amp[i] = t.num("qamp", i == 0 ? 1.0 : 0.0, 1 + i);
        s.q.init(512, t.num("q1grid", -20, 2), t.num("q1grid", 20, 3));
        for (size_t i = 0; i < 512; i++) { s.q.V[i] = V1[i]; s.q.psi[i] = cplx(p1[2 * i], p1[2 * i + 1]); }
        s.q.absorbing = t.num("q1grid", 1, 4) != 0; s.q.time = t.num("q1grid", 0, 5);
        std::vector<uint8_t> rh;
        if (b64Decode(t.str("hits", "-"), rh) && rh.size() % sizeof(float) == 0 && rh.size() / sizeof(float) <= 100000) { s.hits.resize(rh.size() / sizeof(float)); if (!rh.empty()) std::memcpy(s.hits.data(), rh.data(), rh.size()); }
        std::vector<uint8_t> rr; std::string rt;
        if (b64Decode(t.str("qrng", "-"), rr)) { rt.assign(rr.begin(), rr.end()); rngLoad(s.rng, rt); }
        s.eigDirty = true; s.texN = s.texL = s.texM = -1;
    }
    return true;
}

void tabQuantum() {
    State& s = S_;
    ImGuiIO& io = ImGui::GetIO();
    ensureInit(s);
    if (s.mode == Packet && s.running) {
        int steps = std::max(1, (int)std::lround(s.speed * 3));
        for (int i = 0; i < steps; i++) s.q.step(0.02);
    }
    if (s.mode == Stationary && s.runS) s.tS += std::min((double)io.DeltaTime, 0.05) * s.speedS * 2.0;
    if (s.mode == Slit && s.runSlit) slitFire(s, (int)std::lround(s.rate * std::min(io.DeltaTime * 60.0, 3.0)));

    beginLeft(0.31f, 350, 470);
    SectionTitle(TR("Quantum Laboratory"));
    const char* modes[] = {"Wave packet", "Stationary states", "Double slit", "Hydrogen atom", "2D Sandbox"};
    for (int i = 0; i < 5; i++) {
        if (PillButton(TR(modes[i]), s.mode == i)) {
            s.mode = i; s.draw = false;
            if (i == Stationary && s.pot != PBox && s.pot != PHarm && s.pot != PDWell && s.pot != PWell && s.pot != PDrawn) { s.pot = PHarm; s.omega = 1.0; buildPot(s); }
            if (i == Packet && s.pot == PHarm && s.omega == 1.0) { s.omega = 0.5; buildPot(s); }
        }
        if (i % 2 == 0) ImGui::SameLine();
    }
    ImGui::Spacing();
    switch (s.mode) {
        case Packet: packetPanel(s); break;
        case Stationary: stationaryPanel(s); break;
        case Slit: slitPanel(s); break;
        case Sandbox2D: sandboxPanel(s); break;
        default: hydrogenPanel(s); break;
    }
    ImGui::Spacing();
    note("Honest note: this is a teaching model. The 1D parts solve the Schroedinger equation numerically in natural units; the double slit uses the far-field formula; hydrogen is the non-relativistic solution.");
    endLeft();

    PView v;
    bool hov = beginCanvas(v, IM_COL32(246, 248, 255, 255));
    switch (s.mode) {
        case Packet: packetCanvas(s, v, hov); break;
        case Stationary: stationaryCanvas(s, v, hov); break;
        case Slit: slitCanvas(s, v); break;
        case Sandbox2D: sandboxCanvas(s, v, hov); break;
        default: hydrogenCanvas(s, v); break;
    }
    endCanvas();
}

}  // namespace ui
