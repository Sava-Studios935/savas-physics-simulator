// Acoustics Lab: wave interference, Doppler effect and sonic boom, standing waves (string / pipes), beats and decibels.
#include "labkit.h"
#include "labio.h"
#include "platform.h"

namespace ui {
namespace {
using namespace lab;

enum Mode { Waves, Doppler, Standing, Beats, SandboxA, NM };
const char* modeKeys[NM] = {"Wave interference", "Doppler and sonic boom", "Standing waves", "Beats and decibels", "Free sandbox"};

struct State {
    int mode = SandboxA;
    double tempC = 20;
    // waves
    double f1 = 440, f2 = 440, slow = 250;
    double s1x = -3, s1y = 0, s2x = 3, s2y = 0;
    bool intensity = false, haveProbe = false;
    double px = 0, py = 5;
    int drag = 0;
    PView view;
    bool init = false;
    GlTex tex;
    std::vector<uint32_t> pix;
    // doppler
    double f0 = 440, vs = 150;
    // standing
    int kind = 0, nh = 3;
    double L = 0.65, tension = 68.3, mu = 0.00098;
    // beats / dB
    double bf1 = 440, bf2 = 444, win = 0.5, amp2 = 1.0;
    double power = 1, dist = 10, nsrc = 1;
    double t = 0;
    bool animate = true;
};
State S_;
double soundSpeed(double tC) { return 331.3 * std::sqrt(1 + tC / 273.15); }

ImU32 pressureColor(double p, int alpha = 235) {
    p = std::clamp(p, -1.0, 1.0);
    double a = std::fabs(p);
    int r, g, b;
    if (p >= 0) { r = 255; g = (int)(255 - 175 * a); b = (int)(255 - 195 * a); }
    else { r = (int)(255 - 205 * a); g = (int)(255 - 135 * a); b = 255; }
    return IM_COL32(r, g, b, alpha);
}

void wavesCanvas(State& s, ImDrawList* dl) {
    PView& v = s.view;
    double c = soundSpeed(s.tempC), l1 = c / s.f1, l2 = c / s.f2;
    double tsim = s.t / s.slow;
    int W = 300, H = std::max(60, (int)(W * (v.b.y - v.a.y) / std::max(1.0f, v.b.x - v.a.x)));
    s.pix.resize((size_t)W * H);
    double w1 = 2 * PI * s.f1, w2 = 2 * PI * s.f2;
    double k1 = 2 * PI / l1, k2 = 2 * PI / l2;
    bool sameF = std::fabs(s.f1 - s.f2) < 1e-6;
    double eps = std::min(l1, l2) * 0.35;
    for (int j = 0; j < H; j++) {
        double y = v.wy(v.a.y + (j + 0.5f) * (v.b.y - v.a.y) / H);
        for (int i = 0; i < W; i++) {
            double x = v.wx(v.a.x + (i + 0.5f) * (v.b.x - v.a.x) / W);
            double r1 = std::hypot(x - s.s1x, y - s.s1y), r2 = std::hypot(x - s.s2x, y - s.s2y);
            double a1 = std::sqrt(l1 / (r1 + eps)), a2 = std::sqrt(l2 / (r2 + eps));
            ImU32 col;
            if (s.intensity && sameF) {
                double dphi = k1 * (r1 - r2);
                double I = (a1 * a1 + a2 * a2 + 2 * a1 * a2 * std::cos(dphi)) / 4.0;   // time-averaged, relative
                double q = std::clamp(std::sqrt(I) * 1.1, 0.0, 1.0);
                col = IM_COL32((int)(250 - 220 * q), (int)(250 - 160 * q), (int)(255 - 110 * q * q), 245);
                if (q > 0.55) col = IM_COL32((int)(255 * q), (int)(170 + 60 * (q - 0.55)), (int)(40), 245);
            } else {
                double p = a1 * std::sin(k1 * r1 - w1 * tsim) + a2 * std::sin(k2 * r2 - w2 * tsim);
                col = pressureColor(p * 0.55);
            }
            s.pix[(size_t)j * W + i] = col;
        }
    }
    s.tex.upload(W, H, s.pix.data());
    dl->AddImage(s.tex.tex(), v.a, v.b);
    // sources
    ImVec2 p1 = v.toScreen(s.s1x, s.s1y), p2 = v.toScreen(s.s2x, s.s2y);
    for (int k = 0; k < 2; k++) {
        ImVec2 p = k ? p2 : p1;
        dl->AddCircleFilled(p, S(8), IM_COL32(30, 40, 60, 255));
        dl->AddCircleFilled(p, S(4), IM_COL32(255, 255, 255, 255));
        label(dl, ImVec2(p.x + S(10), p.y - S(8)), k ? "S2" : "S1", IM_COL32(20, 30, 50, 255), true);
    }
    if (s.haveProbe) {
        ImVec2 q = v.toScreen(s.px, s.py);
        dl->AddCircle(q, S(7), IM_COL32(20, 20, 20, 255), 16, 2);
        dl->AddLine(q, p1, IM_COL32(20, 20, 20, 120), 1);
        dl->AddLine(q, p2, IM_COL32(20, 20, 20, 120), 1);
    }
    // interaction
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 m = io.MousePos;
    bool in = m.x > v.a.x && m.x < v.b.x && m.y > v.a.y && m.y < v.b.y && ImGui::IsWindowHovered();
    if (in && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        if (std::hypot(m.x - p1.x, m.y - p1.y) < S(14)) s.drag = 1;
        else if (std::hypot(m.x - p2.x, m.y - p2.y) < S(14)) s.drag = 2;
        else { s.haveProbe = true; s.px = v.wx(m.x); s.py = v.wy(m.y); s.drag = 3; }
    }
    if (s.drag && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        double wx = v.wx(m.x), wy = v.wy(m.y);
        if (s.drag == 1) { s.s1x = wx; s.s1y = wy; }
        else if (s.drag == 2) { s.s2x = wx; s.s2y = wy; }
        else { s.px = wx; s.py = wy; }
    } else s.drag = 0;
    // scale bar
    double bar = niceStep(120.0 * dpiScale / v.sx);
    ImVec2 b0(v.a.x + S(14), v.b.y - S(22)), b1(b0.x + (float)(bar * v.sx), b0.y);
    dl->AddLine(b0, b1, IM_COL32(20, 20, 30, 255), 3);
    label(dl, ImVec2(b0.x, b0.y - S(20)), fmt("%g m", bar), IM_COL32(20, 20, 30, 255), true);
}

void dopplerCanvas(State& s, ImDrawList* dl) {
    PView& v = s.view;
    double c = soundSpeed(s.tempC), beta = s.vs / c;
    // units: wavelength of the resting source = 1, period = 1, c = 1. One period lasts 0.6 s of real time.
    double tau = s.t / 0.6;
    double xmin = -13, xmax = 13, cyc = (xmax - xmin) / std::max(beta, 0.05);
    double tc = std::fmod(tau, cyc + 4);
    double tcs = std::min(tc, cyc);
    double xs = xmin + beta * tcs;
    // fronts
    int kmax = (int)std::floor(tcs);
    for (int k = 0; k <= kmax && k < 60; k++) {
        double te = tcs - (tcs - std::floor(tcs)) - k;   // emission instants are at integer times
        te = std::floor(tcs) - k;
        if (te < 0) break;
        double r = tcs - te, xe = xmin + beta * te;
        ImVec2 c0 = v.toScreen(xe, 0);
        double a = std::clamp(1.0 - r / 22.0, 0.15, 1.0);
        dl->AddCircle(c0, (float)(r * v.sx), IM_COL32(40, 100, 200, (int)(230 * a)), 96, 2.0f);
        dl->AddCircleFilled(c0, S(2), IM_COL32(40, 100, 200, (int)(120 * a)));
    }
    ImVec2 sp = v.toScreen(xs, 0);
    if (beta > 1.0) {   // Mach cone
        double th = std::asin(1.0 / beta);
        double L = 40;
        ImVec2 a(sp.x - (float)(L * std::cos(th) * v.sx), sp.y - (float)(L * std::sin(th) * v.sx));
        ImVec2 b(sp.x - (float)(L * std::cos(th) * v.sx), sp.y + (float)(L * std::sin(th) * v.sx));
        dl->AddTriangleFilled(sp, a, b, IM_COL32(255, 160, 40, 40));
        dl->AddLine(sp, a, IM_COL32(230, 110, 10, 255), 3);
        dl->AddLine(sp, b, IM_COL32(230, 110, 10, 255), 3);
        label(dl, ImVec2(v.a.x + S(12), v.a.y + S(10)), TR("SUPERSONIC: shock wave (sonic boom)") + std::string("  \xCE\xB8 = ") + fmt("%.1f\xC2\xB0", th * 180 / PI), IM_COL32(190, 80, 0, 255), true);
    } else if (beta > 0.97) {
        label(dl, ImVec2(v.a.x + S(12), v.a.y + S(10)), TR("Sound barrier: the wavefronts pile up in front of the source"), IM_COL32(190, 80, 0, 255), true);
    }
    // the moving source (a little jet)
    dl->AddTriangleFilled(ImVec2(sp.x + S(14), sp.y), ImVec2(sp.x - S(10), sp.y - S(7)), ImVec2(sp.x - S(10), sp.y + S(7)), IM_COL32(60, 70, 90, 255));
    // observers
    double fA = beta < 1 ? s.f0 / (1 - beta) : 0, fB = s.f0 / (1 + beta);
    struct { double x; const char* k; double f; } obs[2] = {{10.5, "Observer ahead", fA}, {-10.5, "Observer behind", fB}};
    for (auto& o : obs) {
        ImVec2 p = v.toScreen(o.x, -4.2);
        dl->AddCircleFilled(p, S(8), IM_COL32(40, 150, 80, 255));
        dl->AddCircleFilled(ImVec2(p.x, p.y - S(11)), S(5), IM_COL32(40, 150, 80, 255));
        std::string t = std::string(TR(o.k)) + ": " + (o.f > 0 ? fmt("%.1f Hz", o.f) : std::string(TR("no steady tone (shock)")));
        ImVec2 sz = ImGui::CalcTextSize(t.c_str());
        label(dl, ImVec2(p.x - sz.x * 0.5f, p.y + S(12)), t, IM_COL32(20, 90, 50, 255), true);
    }
    drawDashedLine(dl, v.toScreen(xmin, 0), v.toScreen(xmax, 0), IM_COL32(0, 0, 0, 40), 1, S(6));
    label(dl, ImVec2(v.a.x + S(12), v.b.y - S(24)), TR("Animation: one tick of the clock = one period of the source."), IM_COL32(100, 100, 115, 255));
}

void standingCanvas(State& s, ImDrawList* dl) {
    PView& v = s.view;
    double c = soundSpeed(s.tempC);
    double fn, lamb;
    int m = s.nh;             // number of half-wavelength segments (string / open) or odd index (closed)
    if (s.kind == 0) { fn = m / (2 * s.L) * std::sqrt(s.tension / s.mu); lamb = 2 * s.L / m; }
    else if (s.kind == 1) { fn = m * c / (2 * s.L); lamb = 2 * s.L / m; }
    else { m = 2 * s.nh - 1; fn = m * c / (4 * s.L); lamb = 4 * s.L / m; }
    double vis = 0.5 * (m);   // visual frequency in Hz: proportional to the real harmonic frequency
    double ph = std::cos(2 * PI * vis * s.t * 0.55);
    float W = v.b.x - v.a.x, H = v.b.y - v.a.y;
    float x0 = v.a.x + W * 0.1f, x1 = v.b.x - W * 0.1f, yc = v.a.y + H * 0.42f;
    ImU32 ink = IM_COL32(25, 40, 80, 255);
    auto X = [&](double u) { return (float)(x0 + (x1 - x0) * u); };
    if (s.kind == 0) {
        float amp = H * 0.18f;
        dl->AddLine(ImVec2(x0, yc), ImVec2(x1, yc), IM_COL32(0, 0, 0, 40), 1);
        std::vector<ImVec2> up, dn, cur;
        for (int i = 0; i <= 240; i++) {
            double u = i / 240.0, e = std::sin(m * PI * u);
            up.push_back(ImVec2(X(u), yc - (float)(amp * e)));
            dn.push_back(ImVec2(X(u), yc + (float)(amp * e)));
            cur.push_back(ImVec2(X(u), yc - (float)(amp * e * ph)));
        }
        dl->AddPolyline(up.data(), (int)up.size(), IM_COL32(40, 100, 200, 60), 0, 1.5f);
        dl->AddPolyline(dn.data(), (int)dn.size(), IM_COL32(40, 100, 200, 60), 0, 1.5f);
        dl->AddPolyline(cur.data(), (int)cur.size(), ink, 0, 4.0f);
        for (int i = 0; i <= m; i++) dl->AddCircleFilled(ImVec2(X((double)i / m), yc), S(5), IM_COL32(220, 60, 50, 255));
        for (int i = 0; i < m; i++) dl->AddCircleFilled(ImVec2(X((i + 0.5) / m), yc - (float)(amp * ((i % 2) ? -1 : 1) * 0.0)), S(3), IM_COL32(40, 150, 80, 255));
        dl->AddRectFilled(ImVec2(x0 - S(8), yc - S(20)), ImVec2(x0, yc + S(20)), IM_COL32(90, 90, 100, 255), 3);
        dl->AddRectFilled(ImVec2(x1, yc - S(20)), ImVec2(x1 + S(8), yc + S(20)), IM_COL32(90, 90, 100, 255), 3);
    } else {
        // pipe with 120 layers of air displaced along the axis
        float ph0 = H * 0.18f, amp = (x1 - x0) / (float)(m * 4.0) * 0.55f;
        dl->AddRectFilled(ImVec2(x0, yc - ph0), ImVec2(x1, yc + ph0), IM_COL32(210, 225, 245, 120), 6);
        for (int i = 0; i <= 150; i++) {
            double u = i / 150.0, e;
            if (s.kind == 1) e = std::cos(m * PI * u);          // open-open: displacement antinodes at both ends
            else e = std::sin(m * PI * u / 2.0);                 // closed at x=0 (node), open at x=1 (antinode)
            float xx = X(u) + (float)(amp * e * ph);
            dl->AddLine(ImVec2(xx, yc - ph0 + 3), ImVec2(xx, yc + ph0 - 3), IM_COL32(40, 100, 200, 110), 1.5f);
        }
        dl->AddLine(ImVec2(x0, yc - ph0), ImVec2(x1, yc - ph0), ink, 4);
        dl->AddLine(ImVec2(x0, yc + ph0), ImVec2(x1, yc + ph0), ink, 4);
        if (s.kind == 2) dl->AddLine(ImVec2(x0, yc - ph0), ImVec2(x0, yc + ph0), ink, 6);
        // displacement envelope below
        std::vector<ImVec2> env;
        float ey = yc + ph0 + H * 0.2f;
        for (int i = 0; i <= 200; i++) {
            double u = i / 200.0, e = s.kind == 1 ? std::cos(m * PI * u) : std::sin(m * PI * u / 2.0);
            env.push_back(ImVec2(X(u), ey - (float)(H * 0.1 * e * ph)));
        }
        dl->AddPolyline(env.data(), (int)env.size(), IM_COL32(220, 90, 40, 255), 0, 3);
        dl->AddLine(ImVec2(x0, ey), ImVec2(x1, ey), IM_COL32(0, 0, 0, 40), 1);
        label(dl, ImVec2(x0, ey + H * 0.12f), TR("Displacement of the air layers (orange): nodes have no motion, antinodes move most; pressure behaves the opposite way."), IM_COL32(90, 90, 105, 255));
    }
    std::string head = fmt("n = %d   f = %.2f Hz   \xCE\xBB = %.3f m", s.kind == 2 ? m : s.nh, fn, lamb);
    label(dl, ImVec2(v.a.x + S(12), v.a.y + S(10)), head, IM_COL32(20, 30, 50, 255), true);
    label(dl, ImVec2(v.a.x + S(12), v.a.y + S(36)), TR("Red dots: nodes. Animation frequency is scaled so that you can see it."), IM_COL32(90, 90, 105, 255));
}

std::vector<short> makeTone(double f1, double f2, double a2, double sec) {
    int rate = 44100, n = (int)(rate * sec);
    std::vector<short> out(n);
    for (int i = 0; i < n; i++) {
        double t = (double)i / rate, env = std::min({1.0, t / 0.03, (sec - t) / 0.05});
        double y = f2 > 0 ? (std::sin(2 * PI * f1 * t) + a2 * std::sin(2 * PI * f2 * t)) / (1 + a2) : std::sin(2 * PI * f1 * t);
        out[i] = (short)(y * env * 9000);
    }
    return out;
}

void beatsCanvas(State& s, ImDrawList* dl) {
    PView& v = s.view;
    float W = v.b.x - v.a.x, H = v.b.y - v.a.y;
    float gx0 = v.a.x + S(50), gx1 = v.b.x - S(20), gy = v.a.y + H * 0.30f, gh = H * 0.22f;
    // waveform of the sum with the envelope
    dl->AddText(ImVec2(gx0, v.a.y + S(8)), IM_COL32(20, 30, 50, 255), TR("Sum of the two tones"));
    dl->AddLine(ImVec2(gx0, gy), ImVec2(gx1, gy), IM_COL32(0, 0, 0, 50), 1);
    int N = (int)(gx1 - gx0) * 3;
    std::vector<ImVec2> sum, up, dn;
    double a1 = 1, a2 = s.amp2, tot = a1 + a2;
    double tshift = s.animate ? std::fmod(s.t * s.win * 0.15, 1000.0) : 0;
    for (int i = 0; i <= N; i++) {
        double u = (double)i / N, t = tshift + u * s.win;
        double y = a1 * std::sin(2 * PI * s.bf1 * t) + a2 * std::sin(2 * PI * s.bf2 * t);
        sum.push_back(ImVec2((float)(gx0 + u * (gx1 - gx0)), gy - (float)(gh * y / tot)));
        double env = std::sqrt(a1 * a1 + a2 * a2 + 2 * a1 * a2 * std::cos(2 * PI * (s.bf1 - s.bf2) * t));
        up.push_back(ImVec2(sum.back().x, gy - (float)(gh * env / tot)));
        dn.push_back(ImVec2(sum.back().x, gy + (float)(gh * env / tot)));
    }
    dl->AddPolyline(sum.data(), (int)sum.size(), IM_COL32(40, 100, 200, 230), 0, 1.2f);
    dl->AddPolyline(up.data(), (int)up.size(), IM_COL32(230, 80, 40, 255), 0, 2.2f);
    dl->AddPolyline(dn.data(), (int)dn.size(), IM_COL32(230, 80, 40, 255), 0, 2.2f);
    double fb = std::fabs(s.bf1 - s.bf2);
    label(dl, ImVec2(gx0, gy + gh + S(8)), fmt("t = 0 ... %.3g s", s.win) + "    f_beat = |f1 - f2| = " + fmt("%.3g Hz", fb) + (fb > 0 ? "    T_beat = " + fmt("%.3g s", 1 / fb) : ""), IM_COL32(60, 60, 75, 255));
    // decibel ladder
    double I = s.power / (4 * PI * s.dist * s.dist) * 1.0;
    double Lsrc = 10 * std::log10(std::max(I, 1e-30) / 1e-12), Ltot = Lsrc + 10 * std::log10(std::max(1.0, s.nsrc));
    float lx = v.a.x + W * 0.55f, ly0 = v.a.y + H * 0.65f, ly1 = v.b.y - S(26);
    struct { double db; const char* k; } ref[] = {{0, "Threshold of hearing"}, {30, "Whisper"}, {60, "Conversation"}, {85, "Heavy traffic (risk after hours)"}, {110, "Rock concert"}, {120, "Pain threshold"}, {140, "Jet engine at 30 m"}};
    dl->AddText(ImVec2(v.a.x + S(50), ly0 - S(28)), IM_COL32(20, 30, 50, 255), TR("Decibel scale"));
    auto Y = [&](double db) { return (float)(ly1 - (ly1 - ly0) * std::clamp(db, 0.0, 150.0) / 150.0); };
    dl->AddRectFilled(ImVec2(lx - S(8), ly0), ImVec2(lx + S(8), ly1), IM_COL32(230, 235, 245, 255), 6);
    for (auto& r : ref) {
        float y = Y(r.db);
        dl->AddLine(ImVec2(lx - S(14), y), ImVec2(lx + S(14), y), IM_COL32(90, 90, 105, 255), 1.5f);
        std::string t = fmt("%.0f dB  ", r.db) + TR(r.k);
        dl->AddText(ImVec2(lx + S(22), y - S(8)), IM_COL32(50, 55, 70, 255), t.c_str());
    }
    float ym = Y(Ltot);
    dl->AddTriangleFilled(ImVec2(lx - S(34), ym - S(7)), ImVec2(lx - S(34), ym + S(7)), ImVec2(lx - S(16), ym), IM_COL32(220, 60, 50, 255));
    label(dl, ImVec2(lx - S(130), ym - S(9)), fmt("%.1f dB", Ltot), IM_COL32(190, 40, 30, 255), true);
}

}  // namespace

void acousticsGoSandbox() { S_.mode = SandboxA; }
std::string acousticsStateSnapshot() {
    State& s = S_;
    std::string o;
    o += labLine("amode", {(double)s.mode, s.tempC, s.f1, s.f2, s.slow, s.s1x, s.s1y, s.s2x, s.s2y, (double)s.intensity, (double)s.haveProbe, s.px, s.py, s.f0, s.vs, (double)s.kind, (double)s.nh,
                           s.L, s.tension, s.mu, s.bf1, s.bf2, s.win, s.amp2, s.power, s.dist, s.nsrc, s.t, (double)s.animate});
    o += labLine("aview", {s.view.cx, s.view.cy, s.view.sx, s.view.sy});
    return o;
}
void acousticsStateRestore(const LabText& t) {
    State& s = S_;
    auto n = [&](size_t i, double d) { return t.num("amode", d, i); };
    s.mode = t.get("amode") ? std::clamp((int)n(1, SandboxA), 0, (int)NM - 1) : (int)SandboxA;
    s.tempC = n(2, 20); s.f1 = n(3, 440); s.f2 = n(4, 440); s.slow = n(5, 250); s.s1x = n(6, -3); s.s1y = n(7, 0); s.s2x = n(8, 3); s.s2y = n(9, 0);
    s.intensity = n(10, 0) != 0; s.haveProbe = n(11, 0) != 0; s.px = n(12, 0); s.py = n(13, 5); s.f0 = n(14, 440); s.vs = n(15, 150); s.kind = std::clamp((int)n(16, 0), 0, 8); s.nh = std::clamp((int)n(17, 3), 1, 20);
    s.L = n(18, 0.65); s.tension = n(19, 68.3); s.mu = n(20, 0.00098); s.bf1 = n(21, 440); s.bf2 = n(22, 444); s.win = n(23, 0.5); s.amp2 = n(24, 1); s.power = n(25, 1); s.dist = n(26, 10); s.nsrc = n(27, 1);
    s.t = n(28, 0); s.animate = n(29, 1) != 0;
    double sx = t.num("aview", 0, 3), sy = t.num("aview", 0, 4);
    if (sx > 0 && sy > 0) { s.view.cx = t.num("aview", 0, 1); s.view.cy = t.num("aview", 0, 2); s.view.sx = sx; s.view.sy = sy; s.init = true; }
}

void tabAcoustics() {
    State& s = S_;
    s.t += ImGui::GetIO().DeltaTime * (s.animate ? 1.0 : 0.0);
    beginLeft(0.28f, 340, 430);
    SectionTitle(TR("Acoustics Lab"));
    note("Sound is a pressure wave in a medium; its speed depends on the temperature of the air.");
    ImGui::Spacing();
    for (int i = 0; i < NM; i++) {
        if (PillButton(Icon::Acoustics, TR(modeKeys[i]), s.mode == i)) { s.mode = i; s.init = false; }
        if (i % 2 == 0) ImGui::SameLine();
    }
    ImGui::Spacing();
    if (s.mode == SandboxA) { acousticsSandboxPanel(); endLeft(); PView& vs = s.view; bool hv = beginCanvas(vs, IM_COL32(14, 17, 27, 255)); acousticsSandboxCanvas(vs, hv); endCanvas(); return; }
    SectionTitle(TR("Settings"));
    slider("Air temperature (deg C)", &s.tempC, -40, 50, "%.1f");
    double c = soundSpeed(s.tempC);
    row("Speed of sound", fmt("%.2f m/s", c), col::accent);
    ImGui::Checkbox(TR("Animate"), &s.animate);
    ImGui::Spacing();
    if (s.mode == Waves) {
        slider("Frequency of S1 (Hz)", &s.f1, 50, 2000, "%.1f", true);
        slider("Frequency of S2 (Hz)", &s.f2, 50, 2000, "%.1f", true);
        if (ImGui::SmallButton(TR("Same frequency"))) s.f2 = s.f1;
        slider("Slow motion factor (1/N)", &s.slow, 20, 2000, "%.0f", true);
        ImGui::Checkbox(TR("Show time-averaged intensity (needs equal frequencies)"), &s.intensity);
        SectionTitle(TR("Results"));
        row("Wavelength of S1", fmt("%.4g m", c / s.f1));
        row("Wavelength of S2", fmt("%.4g m", c / s.f2));
        if (s.haveProbe) {
            double r1 = std::hypot(s.px - s.s1x, s.py - s.s1y), r2 = std::hypot(s.px - s.s2x, s.py - s.s2y);
            double dl_ = (r1 - r2) / (c / s.f1);
            row("Probe: path difference", fmt("%.3f m = %.2f wavelengths", r1 - r2, dl_));
            if (std::fabs(s.f1 - s.f2) < 1e-6) {
                double fr = std::fabs(dl_ - std::round(dl_));
                row("Probe: result", fr < 0.12 ? TR("loud (constructive)") : fr > 0.38 ? TR("quiet (destructive)") : TR("in between"), col::accent);
            }
        }
        note("Click on the field to place a probe. Drag S1 and S2. Constructive interference where the path difference is a whole number of wavelengths, destructive at half-integers. (This is a flat 2D model: the amplitude falls as 1/sqrt(r).)");
    } else if (s.mode == Doppler) {
        slider("Source frequency (Hz)", &s.f0, 50, 2000, "%.1f", true);
        slider("Source speed (m/s)", &s.vs, 0, 3.2 * c, "%.1f");
        if (ImGui::SmallButton(TR("Mach 1"))) s.vs = c;
        ImGui::SameLine();
        if (ImGui::SmallButton(TR("Mach 2"))) s.vs = 2 * c;
        ImGui::SameLine();
        if (ImGui::SmallButton(TR("Car 30 m/s"))) s.vs = 30;
        double beta = s.vs / c;
        SectionTitle(TR("Results"));
        formula("f'=f\\frac{c}{c\\mp v_s}", 20);
        row("Mach number", fmt("%.3f", beta), beta > 1 ? col::bad : col::text);
        if (beta < 1) {
            row("Pitch ahead of the source", fmt("%.2f Hz", s.f0 / (1 - beta)));
            row("Pitch behind the source", fmt("%.2f Hz", s.f0 / (1 + beta)));
        } else {
            row("Mach cone half angle", fmt("%.2f deg", std::asin(1 / beta) * 180 / PI));
            row("Pitch behind the source", fmt("%.2f Hz", s.f0 / (1 + beta)));
            note("Faster than sound the source outruns its own waves: they pile up on a cone (the shock wave) that we hear as a sonic boom. sin(theta) = c / v.");
        }
    } else if (s.mode == Standing) {
        const char* kinds[] = {"String", "Open pipe", "Closed pipe"};
        for (int i = 0; i < 3; i++) { if (PillButton(TR(kinds[i]), s.kind == i)) s.kind = i; if (i < 2) ImGui::SameLine(); }
        ImGui::Spacing();
        slider("Length L (m)", &s.L, 0.1, 3.0, "%.3f");
        if (s.kind == 0) {
            slider("Tension T (N)", &s.tension, 1, 500, "%.1f", true);
            slider("Mass per length (kg/m)", &s.mu, 0.0001, 0.02, "%.5f", true);
        }
        ImGui::TextUnformatted(TR(s.kind == 2 ? "Harmonic (odd: 1, 3, 5 ...)" : "Harmonic number n"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::SliderInt("##h", &s.nh, 1, 8);
        SectionTitle(TR("Results"));
        double f1h = s.kind == 0 ? 0.5 / s.L * std::sqrt(s.tension / s.mu) : s.kind == 1 ? c / (2 * s.L) : c / (4 * s.L);
        if (s.kind == 0) formula("f_n=\\frac{n}{2L}\\sqrt{\\frac{T}{\\mu}}", 20);
        else if (s.kind == 1) formula("f_n=\\frac{n\\,v}{2L}", 20);
        else formula("f_n=\\frac{(2n-1)\\,v}{4L}", 20);
        row("Fundamental frequency", fmt("%.2f Hz", f1h));
        double fn = s.kind == 2 ? (2 * s.nh - 1) * f1h : s.nh * f1h;
        row("Selected harmonic", fmt("%.2f Hz", fn), col::accent);
        if (s.kind == 0) row("Wave speed on the string", fmt("%.2f m/s", std::sqrt(s.tension / s.mu)));
        if (ImGui::Button(TR("Play this note"))) { auto b = makeTone(std::min(fn, 8000.0), 0, 0, 2.0); plat::playPcm(b.data(), b.size(), 44100); }
        ImGui::SameLine();
        if (ImGui::Button(TR("Stop"))) plat::stopSound();
    } else {
        slider("Frequency f1 (Hz)", &s.bf1, 100, 1000, "%.1f");
        slider("Frequency f2 (Hz)", &s.bf2, 100, 1000, "%.1f");
        slider("Amplitude of tone 2", &s.amp2, 0.1, 1.0, "%.2f");
        slider("Time window (s)", &s.win, 0.05, 2.0, "%.2f", true);
        if (ImGui::Button(TR("Play tone 1"))) { auto b = makeTone(s.bf1, 0, 0, 2.0); plat::playPcm(b.data(), b.size(), 44100); }
        ImGui::SameLine();
        if (ImGui::Button(TR("Play tone 2"))) { auto b = makeTone(s.bf2, 0, 0, 2.0); plat::playPcm(b.data(), b.size(), 44100); }
        if (ImGui::Button(TR("Play both (beats)"))) { auto b = makeTone(s.bf1, s.bf2, s.amp2, 4.0); plat::playPcm(b.data(), b.size(), 44100); }
        ImGui::SameLine();
        if (ImGui::Button(TR("Stop"))) plat::stopSound();
        SectionTitle(TR("Sound level"));
        formula("L=10\\log_{10}\\frac{I}{I_0},\\quad I_0=10^{-12}\\,\\text{W/m}^{2}", 20);
        slider("Acoustic power of one source (W)", &s.power, 1e-6, 1000, "%.3g", true);
        slider("Distance (m)", &s.dist, 0.1, 1000, "%.2f", true);
        slider("Number of identical sources", &s.nsrc, 1, 100, "%.0f");
        double I = s.power / (4 * PI * s.dist * s.dist), L1 = 10 * std::log10(I / 1e-12);
        row("Intensity at the listener", fmt("%.3g W/m^2", I));
        row("Level of one source", fmt("%.1f dB", L1));
        row("Level of all sources", fmt("%.1f dB", L1 + 10 * std::log10(std::max(1.0, s.nsrc))), col::accent);
        row("Beat frequency", fmt("%.2f Hz", std::fabs(s.bf1 - s.bf2)));
        note("Doubling the distance lowers the level by about 6 dB; doubling the number of sources raises it by 3 dB.");
    }
    endLeft();
    PView& v = s.view;
    bool hov = beginCanvas(v, IM_COL32(252, 253, 255, 255));
    if (!s.init) {
        s.init = true;
        double wl = c / s.f1;
        v.cx = v.cy = 0;
        float w = v.b.x - v.a.x;
        if (s.mode == Waves) v.sx = v.sy = w / (18 * wl);
        else v.sx = v.sy = w / 28.0;
        if (s.mode == Waves) { s.s1x = -3 * wl; s.s2x = 3 * wl; s.s1y = s.s2y = 0; s.py = 5 * wl; s.haveProbe = false; }
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(v.a, v.b, true);
    if (s.mode == Waves) { plotInteract(v, hov, true, false); wavesCanvas(s, dl); }
    else if (s.mode == Doppler) { dopplerCanvas(s, dl); }
    else if (s.mode == Standing) standingCanvas(s, dl);
    else beatsCanvas(s, dl);
    dl->PopClipRect();
    endCanvas();
}

}  // namespace ui
