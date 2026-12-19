// Function Grapher tab: y=f(x), parametric, polar, relations/inequalities, vector fields, parameters, analysis.
#include "app.h"
#include "lang.h"
#include "core/expr.h"
#include "plotutil.h"
#include "labio.h"
#include "shell.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>

namespace ui {
namespace {

enum Kind { KFunc, KParam, KPolar, KRel, KField };
const char* kKindName[] = {"y = f(x)", "Parametric", "Polar", "Relation / inequality", "Vector field"};

const char* kVarNames[] = {"x", "y", "t", "a", "b", "c", "d"};
const int NV = 7;

struct Item {
    Kind kind = KFunc;
    char e1[160] = "";
    char e2[160] = "";
    char t0[32] = "0", t1[32] = "2*pi";
    ImU32 color = IM_COL32(47, 107, 230, 255);
    bool visible = true;
    bool arrowsByMagnitude = false;
    bool streamlines = false;
    // compiled
    std::string c1, c2;
    NodeP n1, n2;
    bool hasRel = false;
    RelOp op = RelOp::Eq;
    NodeP relL, relR;
    std::string err;
    double tmin = 0, tmax = 6.283185307179586;
};

struct Param {
    float v = 1.0f;
    float range = 5.0f;
    bool anim = false;
    float phase = 0;
};

struct Grapher {
    std::vector<Item> items;
    Param params[4];
    PView view;
    bool viewInit = false;
    bool lockAspect = false;
    bool showAnalysis = true;
    bool first = true;
    int analysisItem = -1;
    bool showHover = true;
    double animTime = 0;
};
Grapher G;

ImU32 palette(int i) {
    static const ImU32 p[] = {IM_COL32(47, 107, 230, 255), IM_COL32(220, 80, 60, 255), IM_COL32(30, 150, 85, 255), IM_COL32(150, 80, 200, 255),
                              IM_COL32(232, 140, 20, 255), IM_COL32(0, 150, 160, 255), IM_COL32(200, 60, 140, 255), IM_COL32(110, 120, 40, 255)};
    return p[i % 8];
}
ImU32 alphaOf(ImU32 c, int a) { return (c & 0x00FFFFFF) | ((ImU32)a << 24); }

void addItem(Kind k, const char* e1, const char* e2 = "", const char* t0 = "0", const char* t1 = "2*pi") {
    Item it;
    it.kind = k;
    std::snprintf(it.e1, sizeof it.e1, "%s", e1);
    std::snprintf(it.e2, sizeof it.e2, "%s", e2);
    std::snprintf(it.t0, sizeof it.t0, "%s", t0);
    std::snprintf(it.t1, sizeof it.t1, "%s", t1);
    it.color = palette((int)G.items.size());
    G.items.push_back(it);
}

struct Example { const char* name; void (*fn)(); };
void exSineCos() { addItem(KFunc, "sin(x)"); addItem(KFunc, "cos(x)"); }
void exPoly() { addItem(KFunc, "x^3 - 3x"); addItem(KFunc, "x"); addItem(KFunc, "-2"); }
void exRational() { addItem(KFunc, "1/(x-1)"); addItem(KFunc, "(x^2-1)/(x-1)"); addItem(KFunc, "tan(x)"); }
void exAbs() { addItem(KFunc, "abs(x-2) - 1"); addItem(KFunc, "sqrt(x+3)"); }
void exSliders() { addItem(KFunc, "a*sin(b*x + c)"); addItem(KFunc, "d*x"); G.params[0].v = 2; G.params[1].v = 1.5f; G.params[2].v = 0; G.params[3].v = 0.5f; }
void exCircle() { addItem(KRel, "x^2 + y^2 = 9"); addItem(KRel, "y = x"); G.lockAspect = true; }
void exIneq() { addItem(KRel, "y > x^2 - 2"); addItem(KRel, "x + y < 3"); addItem(KRel, "y >= -1"); }
void exParam() { addItem(KParam, "sin(3*t)", "sin(2*t)", "0", "2*pi"); }
void exRose() { addItem(KPolar, "cos(3*t)", "", "0", "pi"); addItem(KPolar, "1 + cos(t)", "", "0", "2*pi"); G.lockAspect = true; }
void exField() { addItem(KField, "-y", "x"); G.lockAspect = true; }
void exField2() { addItem(KField, "y", "-sin(x)"); G.items.back().streamlines = true; }
void exHeart() { addItem(KRel, "(x^2 + y^2 - 1)^3 = x^2*y^3"); G.lockAspect = true; }
const Example kExamples[] = {
    {"Sine and cosine", exSineCos},     {"Cubic, line and horizontal", exPoly},   {"Rational functions and tan (asymptotes)", exRational},
    {"Absolute value and square root", exAbs}, {"Sliders: a sin(bx + c) and d x", exSliders},
    {"Circle and a line (implicit)", exCircle}, {"Inequalities: shaded region", exIneq},
    {"Parametric curve (Lissajous)", exParam}, {"Polar: rose and cardioid", exRose},
    {"Vector field (rotation)", exField},  {"Vector field + streamlines (pendulum)", exField2}, {"Heart curve", exHeart},
};

void loadExample(int i) {
    G.items.clear();
    for (auto& p : G.params) { p = Param(); }
    G.lockAspect = false;
    kExamples[i].fn();
    G.viewInit = false;
}

bool compile(const char* text, NodeP& out, std::string& err, bool needsStatement = false) {
    (void)needsStatement;
    try {
        out = parseExpression(text);
        std::set<std::string> vs;
        collectVars(out, vs);
        for (auto& v : vs) {
            bool ok = false;
            for (auto n : kVarNames) if (v == n) ok = true;
            if (!ok) { err = lang::Tf("Unknown variable '{0}'. Use x, y, t and the parameters a, b, c, d.", {v}); return false; }
        }
        std::vector<std::string> names(kVarNames, kVarNames + NV);
        bindVars(out, names);
        return true;
    } catch (const std::exception& e) {
        err = e.what();
        return false;
    }
}

double evalConstText(const char* s, double fallback) {
    try {
        NodeP n = parseExpression(s);
        std::vector<std::string> names;
        bindVars(n, names);
        double v = evalBound(n.get(), nullptr);
        return std::isfinite(v) ? v : fallback;
    } catch (...) { return fallback; }
}

void refresh(Item& it) {
    if (it.c1 != it.e1 || it.c2 != it.e2 || it.kind == KRel) {
        // compile only when text changed
    }
    bool changed = it.c1 != it.e1 || it.c2 != it.e2;
    if (changed) {
        it.c1 = it.e1;
        it.c2 = it.e2;
        it.err.clear();
        it.n1 = it.n2 = nullptr;
        it.relL = it.relR = nullptr;
        it.hasRel = false;
        if (std::strlen(it.e1) == 0) { it.err = TR("(empty)"); return; }
        if (it.kind == KRel) {
            try {
                Statement st = parseStatement(it.e1);
                if (!st.hasRelation) { it.err = TR("Write a relation such as y > x^2 or x^2 + y^2 = 4."); return; }
                std::set<std::string> vs;
                collectVars(st.lhs, vs);
                collectVars(st.rhs, vs);
                for (auto& v : vs) {
                    bool ok = false;
                    for (auto n : kVarNames) if (v == n) ok = true;
                    if (!ok) { it.err = lang::Tf("Unknown variable '{0}'.", {v}); return; }
                }
                std::vector<std::string> names(kVarNames, kVarNames + NV);
                bindVars(st.lhs, names);
                bindVars(st.rhs, names);
                it.relL = st.lhs; it.relR = st.rhs; it.op = st.op; it.hasRel = true;
            } catch (const std::exception& e) { it.err = e.what(); }
        } else {
            compile(it.e1, it.n1, it.err);
            if ((it.kind == KParam || it.kind == KField) && it.err.empty()) compile(it.e2, it.n2, it.err);
        }
    }
    it.tmin = evalConstText(it.t0, 0);
    it.tmax = evalConstText(it.t1, 6.283185307179586);
}

inline double ev(const NodeP& n, double* vals) { return evalBound(n.get(), vals); }

struct Ctx {
    double vals[NV];
    Ctx() { for (double& v : vals) v = 0; for (int i = 0; i < 4; i++) vals[3 + i] = G.params[i].v; }
};

// -------------------------------------------------------------- drawing
void drawFunction(ImDrawList* dl, const Item& it, Ctx& cx) {
    int w = (int)(G.view.b.x - G.view.a.x);
    float H = G.view.b.y - G.view.a.y;
    bool pen = false;
    ImVec2 last;
    double lastY = 0;
    for (int i = 0; i <= w; i++) {
        double x = G.view.wx(G.view.a.x + (float)i);
        cx.vals[0] = x;
        double y = ev(it.n1, cx.vals);
        if (!std::isfinite(y) || std::fabs(y) > 1e12) { pen = false; continue; }
        ImVec2 sp = G.view.toScreen(x, y);
        bool jump = pen && std::fabs(sp.y - last.y) > H * 0.9f && ((lastY < 0) != (y < 0));
        if (pen && !jump && std::fabs(sp.y - last.y) < H * 4) dl->AddLine(last, sp, it.color, 2.4f);
        if (jump) {
            float mx = (last.x + sp.x) * 0.5f;
            drawDashedLine(dl, ImVec2(mx, G.view.a.y), ImVec2(mx, G.view.b.y), alphaOf(it.color, 90), 1.2f, 6);
        }
        last = sp;
        lastY = y;
        pen = true;
    }
}

void drawParametric(ImDrawList* dl, const Item& it, Ctx& cx, bool polar) {
    int n = 3000;
    bool pen = false;
    ImVec2 last;
    for (int i = 0; i <= n; i++) {
        double t = it.tmin + (it.tmax - it.tmin) * i / n;
        cx.vals[2] = t;
        double x, y;
        if (polar) {
            double r = ev(it.n1, cx.vals);
            x = r * std::cos(t); y = r * std::sin(t);
        } else {
            x = ev(it.n1, cx.vals); y = ev(it.n2, cx.vals);
        }
        if (!std::isfinite(x) || !std::isfinite(y) || std::fabs(x) > 1e9 || std::fabs(y) > 1e9) { pen = false; continue; }
        ImVec2 sp = G.view.toScreen(x, y);
        if (pen && std::fabs(sp.x - last.x) < 3000 && std::fabs(sp.y - last.y) < 3000) dl->AddLine(last, sp, it.color, 2.4f);
        last = sp;
        pen = true;
    }
}

bool holds(RelOp op, double g) {
    switch (op) {
        case RelOp::Lt: return g < 0;
        case RelOp::Le: return g <= 0;
        case RelOp::Gt: return g > 0;
        case RelOp::Ge: return g >= 0;
        case RelOp::Ne: return g != 0;
        default: return false;
    }
}

void drawRelation(ImDrawList* dl, const Item& it, Ctx& cx) {
    float cell = 5.0f * dpiScale;
    float W = G.view.b.x - G.view.a.x, H = G.view.b.y - G.view.a.y;
    int nx = (int)(W / cell) + 1, ny = (int)(H / cell) + 1;
    std::vector<double> g((nx + 1) * (ny + 1));
    for (int j = 0; j <= ny; j++)
        for (int i = 0; i <= nx; i++) {
            cx.vals[0] = G.view.wx(G.view.a.x + i * cell);
            cx.vals[1] = G.view.wy(G.view.a.y + j * cell);
            double v = ev(it.relL, cx.vals) - ev(it.relR, cx.vals);
            g[j * (nx + 1) + i] = std::isfinite(v) ? v : NAN;
        }
    auto G_ = [&](int i, int j) { return g[j * (nx + 1) + i]; };
    bool shade = it.op != RelOp::Eq;
    if (shade) {
        ImU32 fill = alphaOf(it.color, 55);
        for (int j = 0; j < ny; j++) {
            int runStart = -1;
            for (int i = 0; i <= nx; i++) {
                bool in = false;
                if (i < nx) {
                    double a = G_(i, j), b = G_(i + 1, j), c = G_(i, j + 1), d = G_(i + 1, j + 1);
                    if (std::isfinite(a) && std::isfinite(b) && std::isfinite(c) && std::isfinite(d)) in = holds(it.op, 0.25 * (a + b + c + d));
                }
                if (in && runStart < 0) runStart = i;
                if (!in && runStart >= 0) {
                    ImVec2 p0(G.view.a.x + runStart * cell, G.view.a.y + j * cell);
                    ImVec2 p1(std::min(G.view.a.x + i * cell, G.view.b.x), std::min(G.view.a.y + (j + 1) * cell, G.view.b.y));
                    dl->AddRectFilled(p0, p1, fill);
                    runStart = -1;
                }
            }
        }
    }
    // boundary by marching squares
    bool dashed = it.op == RelOp::Lt || it.op == RelOp::Gt || it.op == RelOp::Ne;
    ImU32 lc = it.color;
    int counter = 0;
    for (int j = 0; j < ny; j++)
        for (int i = 0; i < nx; i++) {
            double v[4] = {G_(i, j), G_(i + 1, j), G_(i + 1, j + 1), G_(i, j + 1)};
            if (!(std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]) && std::isfinite(v[3]))) continue;
            ImVec2 corner[4] = {ImVec2(G.view.a.x + i * cell, G.view.a.y + j * cell), ImVec2(G.view.a.x + (i + 1) * cell, G.view.a.y + j * cell),
                                ImVec2(G.view.a.x + (i + 1) * cell, G.view.a.y + (j + 1) * cell), ImVec2(G.view.a.x + i * cell, G.view.a.y + (j + 1) * cell)};
            ImVec2 pts[4];
            int np = 0;
            for (int e = 0; e < 4; e++) {
                int a = e, b = (e + 1) % 4;
                if ((v[a] < 0) != (v[b] < 0)) {
                    // reject sign flips at poles (huge values of opposite sign)
                    if (std::fabs(v[a]) > 1e8 && std::fabs(v[b]) > 1e8) continue;
                    double t = v[a] / (v[a] - v[b]);
                    pts[np++] = ImVec2(corner[a].x + (corner[b].x - corner[a].x) * (float)t, corner[a].y + (corner[b].y - corner[a].y) * (float)t);
                }
            }
            if (np == 2 || np == 4) {
                for (int k = 0; k + 1 < np; k += 2) {
                    counter++;
                    if (dashed && (counter / 3) % 2 == 1) continue;
                    dl->AddLine(pts[k], pts[k + 1], lc, 2.2f);
                }
            }
        }
}

void drawField(ImDrawList* dl, const Item& it, Ctx& cx) {
    float sp = 34.0f * dpiScale;
    auto field = [&](double x, double y, double& P, double& Q) {
        cx.vals[0] = x; cx.vals[1] = y;
        P = ev(it.n1, cx.vals); Q = ev(it.n2, cx.vals);
        return std::isfinite(P) && std::isfinite(Q);
    };
    // magnitude range
    double mmax = 1e-12;
    for (float y = G.view.a.y + sp * 0.5f; y < G.view.b.y; y += sp)
        for (float x = G.view.a.x + sp * 0.5f; x < G.view.b.x; x += sp) {
            double P, Q;
            if (field(G.view.wx(x), G.view.wy(y), P, Q)) mmax = std::max(mmax, std::hypot(P, Q));
        }
    for (float y = G.view.a.y + sp * 0.5f; y < G.view.b.y; y += sp)
        for (float x = G.view.a.x + sp * 0.5f; x < G.view.b.x; x += sp) {
            double P, Q;
            if (!field(G.view.wx(x), G.view.wy(y), P, Q)) continue;
            double m = std::hypot(P, Q);
            if (m < 1e-12) { dl->AddCircleFilled(ImVec2(x, y), 2, alphaOf(it.color, 160)); continue; }
            float L = it.arrowsByMagnitude ? (float)(sp * 0.9 * m / mmax) : sp * 0.62f;
            L = std::max(L, 4.0f);
            double ux = P / m, uy = Q / m;
            double t = std::sqrt(m / mmax);
            ImU32 c = IM_COL32((int)(60 + 170 * t), (int)(110 - 40 * t), (int)(230 - 150 * t), 220);
            if (it.color != palette(0)) c = alphaOf(it.color, 210);
            ImVec2 a(x - (float)ux * L * 0.5f, y + (float)uy * L * 0.5f), b(x + (float)ux * L * 0.5f, y - (float)uy * L * 0.5f);
            drawArrow(dl, a, b, c, 1.8f, std::min(7.0f * dpiScale, L * 0.6f));
        }
    if (it.streamlines) {
        float seedSp = 80.0f * dpiScale;
        for (float y0 = G.view.a.y + seedSp * 0.5f; y0 < G.view.b.y; y0 += seedSp)
            for (float x0 = G.view.a.x + seedSp * 0.5f; x0 < G.view.b.x; x0 += seedSp)
                for (int dir = -1; dir <= 1; dir += 2) {
                    double wx = G.view.wx(x0), wy = G.view.wy(y0);
                    std::vector<ImVec2> pts;
                    pts.push_back(ImVec2(x0, y0));
                    double h = 4.0 / G.view.sx;
                    for (int s = 0; s < 220; s++) {
                        auto dirAt = [&](double px, double py, double& ux, double& uy) {
                            double P, Q;
                            if (!field(px, py, P, Q)) return false;
                            double m = std::hypot(P, Q);
                            if (m < 1e-12) return false;
                            ux = dir * P / m; uy = dir * Q / m;
                            return true;
                        };
                        double k1x, k1y, k2x, k2y, k3x, k3y, k4x, k4y;
                        if (!dirAt(wx, wy, k1x, k1y)) break;
                        if (!dirAt(wx + 0.5 * h * k1x, wy + 0.5 * h * k1y, k2x, k2y)) break;
                        if (!dirAt(wx + 0.5 * h * k2x, wy + 0.5 * h * k2y, k3x, k3y)) break;
                        if (!dirAt(wx + h * k3x, wy + h * k3y, k4x, k4y)) break;
                        wx += h / 6 * (k1x + 2 * k2x + 2 * k3x + k4x);
                        wy += h / 6 * (k1y + 2 * k2y + 2 * k3y + k4y);
                        ImVec2 p = G.view.toScreen(wx, wy);
                        if (p.x < G.view.a.x - 20 || p.x > G.view.b.x + 20 || p.y < G.view.a.y - 20 || p.y > G.view.b.y + 20) break;
                        pts.push_back(p);
                    }
                    if (pts.size() > 2) dl->AddPolyline(pts.data(), (int)pts.size(), alphaOf(it.color, 120), 0, 1.6f);
                }
    }
}

// -------------------------------------------------------------- analysis
struct Mark { double x, y; int kind; };  // 0 root, 1 extremum, 2 y-intercept, 3 intersection, 4 asymptote
std::vector<Mark> g_marks;
std::vector<std::string> g_lines;

void analyze() {
    g_marks.clear();
    g_lines.clear();
    Ctx cx;
    std::vector<const Item*> fs;
    for (auto& it : G.items)
        if (it.visible && it.kind == KFunc && it.err.empty() && it.n1) fs.push_back(&it);
    double x0 = G.view.xmin(), x1 = G.view.xmax();
    int N = 1600;
    auto f = [&](const Item* it, double x) { cx.vals[0] = x; double y = ev(it->n1, cx.vals); return std::isfinite(y) ? y : NAN; };
    int idx = 0;
    for (auto* it : fs) {
        idx++;
        std::string name = "f" + std::to_string(idx) + "(x) = " + it->e1;
        g_lines.push_back(name);
        // y-intercept
        double y0 = f(it, 0);
        if (std::isfinite(y0)) {
            g_marks.push_back({0, y0, 2});
            g_lines.push_back("   " + lang::Tf("y-intercept: (0, {0})", {num(y0, 5)}));
        }
        int rootCount = 0, extCount = 0;
        std::vector<double> ys(N + 1);
        for (int i = 0; i <= N; i++) ys[i] = f(it, x0 + (x1 - x0) * i / N);
        for (int i = 0; i < N; i++) {
            double a = ys[i], b = ys[i + 1];
            if (!std::isfinite(a) || !std::isfinite(b)) continue;
            double xa = x0 + (x1 - x0) * i / N, xb = x0 + (x1 - x0) * (i + 1) / N;
            if (a == 0 && rootCount < 12) { g_marks.push_back({xa, 0, 0}); g_lines.push_back("   " + lang::Tf("root: x = {0}", {num(xa, 6)})); rootCount++; }
            else if ((a < 0) != (b < 0) && b != 0) {
                // bisection; reject poles
                double lo = xa, hi = xb, flo = a;
                for (int k = 0; k < 60; k++) {
                    double m = 0.5 * (lo + hi), fm = f(it, m);
                    if (!std::isfinite(fm)) break;
                    if ((fm < 0) == (flo < 0)) { lo = m; flo = fm; } else hi = m;
                }
                double r = 0.5 * (lo + hi), fr = f(it, r);
                if (std::isfinite(fr) && std::fabs(fr) < 1e-6 * (1 + std::fabs(a) + std::fabs(b)) && rootCount < 12) {
                    g_marks.push_back({r, 0, 0});
                    g_lines.push_back("   " + lang::Tf("root: x = {0}", {num(r, 6)}));
                    rootCount++;
                } else if (!std::isfinite(fr) || std::fabs(fr) > 1e3) {
                    g_marks.push_back({r, 0, 4});
                    g_lines.push_back("   " + lang::Tf("discontinuity (pole / jump) near x = {0}", {num(r, 5)}));
                }
            }
            // local extrema: slope sign change of the sampled curve
            if (i > 0 && std::isfinite(ys[i - 1]) && std::isfinite(a) && std::isfinite(b) && extCount < 10) {
                double d1 = a - ys[i - 1], d2 = b - a;
                if (d1 * d2 < 0 && std::fabs(d1) < (G.view.ymax() - G.view.ymin()) * 0.2 && std::fabs(d2) < (G.view.ymax() - G.view.ymin()) * 0.2) {
                    // golden-section refinement around xa
                    double lo = xa - (x1 - x0) / N, hi = xa + (x1 - x0) / N;
                    bool isMax = d1 > 0;
                    for (int k = 0; k < 80; k++) {
                        double m1 = lo + (hi - lo) / 3, m2 = hi - (hi - lo) / 3;
                        double f1 = f(it, m1), f2 = f(it, m2);
                        if (!std::isfinite(f1) || !std::isfinite(f2)) break;
                        if (isMax ? f1 < f2 : f1 > f2) lo = m1; else hi = m2;
                    }
                    double xm = 0.5 * (lo + hi), ym = f(it, xm);
                    if (std::isfinite(ym)) {
                        g_marks.push_back({xm, ym, 1});
                        g_lines.push_back("   " + lang::Tf(isMax ? "local maximum: ({0}, {1})" : "local minimum: ({0}, {1})", {num(xm, 5), num(ym, 5)}));
                        extCount++;
                    }
                }
            }
        }
    }
    // intersections between pairs
    for (size_t a = 0; a < fs.size(); a++)
        for (size_t b = a + 1; b < fs.size(); b++) {
            int found = 0;
            double pd = NAN;
            double px = x0;
            for (int i = 0; i <= N && found < 8; i++) {
                double x = x0 + (x1 - x0) * i / N;
                double d = f(fs[a], x) - f(fs[b], x);
                if (std::isfinite(d) && std::isfinite(pd) && ((d < 0) != (pd < 0)) && d != 0) {
                    double lo = px, hi = x, flo = pd;
                    for (int k = 0; k < 60; k++) {
                        double m = 0.5 * (lo + hi);
                        double fm = f(fs[a], m) - f(fs[b], m);
                        if (!std::isfinite(fm)) break;
                        if ((fm < 0) == (flo < 0)) { lo = m; flo = fm; } else hi = m;
                    }
                    double r = 0.5 * (lo + hi);
                    double yr = f(fs[a], r), dr = std::fabs(f(fs[a], r) - f(fs[b], r));
                    if (std::isfinite(yr) && dr < 1e-6 * (1 + std::fabs(yr))) {
                        g_marks.push_back({r, yr, 3});
                        g_lines.push_back(lang::Tf("intersection of f{0} and f{1}: ({2}, {3})", {std::to_string(a + 1), std::to_string(b + 1), num(r, 5), num(yr, 5)}));
                        found++;
                    }
                }
                pd = d;
                px = x;
            }
        }
}

void drawMarks(ImDrawList* dl) {
    for (auto& m : g_marks) {
        ImVec2 p = G.view.toScreen(m.x, m.y);
        if (m.kind == 4) { drawDashedLine(dl, ImVec2(p.x, G.view.a.y), ImVec2(p.x, G.view.b.y), IM_COL32(200, 60, 60, 120), 1.2f, 6); continue; }
        ImU32 c = m.kind == 0 ? IM_COL32(30, 150, 85, 255) : m.kind == 1 ? IM_COL32(232, 140, 20, 255) : m.kind == 2 ? IM_COL32(47, 107, 230, 255) : IM_COL32(150, 60, 200, 255);
        float r = 5.0f * dpiScale;
        if (m.kind == 1) dl->AddRectFilled(ImVec2(p.x - r, p.y - r), ImVec2(p.x + r, p.y + r), c, 2);
        else dl->AddCircleFilled(p, r, c);
        dl->AddCircle(p, r, IM_COL32(255, 255, 255, 255), 0, 1.5f);
    }
}

void drawPlot(ImVec2 size) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##gplot", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
    bool hov = ImGui::IsItemHovered();
    G.view.a = p0;
    G.view.b = ImVec2(p0.x + size.x, p0.y + size.y);
    if (!G.viewInit) {
        G.viewInit = true;
        double h = 5.0, w = h * size.x / std::max(size.y, 1.0f);
        G.view.fit(-w, w, -h, h);
    }
    if (plotInteract(G.view, hov, G.lockAspect) && G.lockAspect) { double s = std::sqrt(G.view.sx * G.view.sy); G.view.sx = G.view.sy = s; }
    dl->AddRectFilled(G.view.a, G.view.b, col::canvas, 8);
    drawGrid(dl, G.view);
    dl->PushClipRect(G.view.a, G.view.b, true);
    Ctx cx;
    for (auto& it : G.items) {
        if (!it.visible || !it.err.empty()) continue;
        switch (it.kind) {
            case KFunc: if (it.n1) drawFunction(dl, it, cx); break;
            case KParam: if (it.n1 && it.n2) drawParametric(dl, it, cx, false); break;
            case KPolar: if (it.n1) drawParametric(dl, it, cx, true); break;
            case KRel: if (it.hasRel) drawRelation(dl, it, cx); break;
            case KField: if (it.n1 && it.n2) drawField(dl, it, cx); break;
        }
    }
    if (G.showAnalysis) {
        analyze();
        drawMarks(dl);
    } else { g_marks.clear(); g_lines.clear(); }
    // hover readout
    if (hov) {
        ImVec2 m = ImGui::GetIO().MousePos;
        double mx = G.view.wx(m.x), my = G.view.wy(m.y);
        dl->AddLine(ImVec2(m.x, G.view.a.y), ImVec2(m.x, G.view.b.y), IM_COL32(100, 110, 130, 60), 1);
        dl->AddLine(ImVec2(G.view.a.x, m.y), ImVec2(G.view.b.x, m.y), IM_COL32(100, 110, 130, 60), 1);
        std::string t = "(" + num(mx, 4) + ", " + num(my, 4) + ")";
        int k = 0;
        for (auto& it : G.items) {
            if (!it.visible || it.kind != KFunc || !it.n1 || !it.err.empty()) continue;
            cx.vals[0] = mx;
            double y = ev(it.n1, cx.vals);
            if (std::isfinite(y)) {
                ImVec2 sp = G.view.toScreen(mx, y);
                dl->AddCircleFilled(sp, 4.5f * dpiScale, it.color);
                dl->AddCircle(sp, 4.5f * dpiScale, IM_COL32(255, 255, 255, 255), 0, 1.5f);
                t += "\n  f" + std::to_string(++k) + " = " + num(y, 5);
            } else k++;
        }
        ImVec2 ts = ImGui::CalcTextSize(t.c_str());
        ImVec2 tp(std::min(m.x + 14, G.view.b.x - ts.x - 14), std::min(m.y + 14, G.view.b.y - ts.y - 12));
        dl->AddRectFilled(ImVec2(tp.x - 6, tp.y - 4), ImVec2(tp.x + ts.x + 6, tp.y + ts.y + 4), IM_COL32(255, 255, 255, 235), 6);
        dl->AddRect(ImVec2(tp.x - 6, tp.y - 4), ImVec2(tp.x + ts.x + 6, tp.y + ts.y + 4), col::border, 6);
        dl->AddText(tp, col::text, t.c_str());
    }
    dl->PopClipRect();
    dl->AddRect(G.view.a, G.view.b, col::border, 8, 0, 1.5f);
}

}  // namespace

std::string grapherSnapshot() {
    if (G.first) { G.first = false; addItem(KFunc, "sin(x)"); addItem(KFunc, "x^2/4 - 2"); addItem(KFunc, "1/x"); }
    std::string o;
    for (auto& it : G.items) {
        o += "item " + std::to_string((int)it.kind) + " " + labEnc(it.e1) + " " + labEnc(it.e2) + " " + labEnc(it.t0) + " " + labEnc(it.t1) + " " + std::to_string((unsigned)it.color) + " " +
             std::to_string((int)it.visible) + " " + std::to_string((int)it.arrowsByMagnitude) + " " + std::to_string((int)it.streamlines) + "\n";
    }
    for (int i = 0; i < 4; i++) o += labLine("param", {(double)i, G.params[i].v, G.params[i].range, (double)G.params[i].anim, G.params[i].phase});
    o += labLine("view", {G.view.cx, G.view.cy, G.view.sx, G.view.sy, (double)G.viewInit});
    o += labLine("gfl", {(double)G.lockAspect, (double)G.showAnalysis, (double)G.analysisItem, (double)G.showHover});
    return o;
}
bool grapherRestore(const std::string& body) {
    LabText t(body);
    std::vector<Item> items;
    for (auto l : t.all("item")) {
        if (l->size() < 10) return false;
        int k = std::atoi((*l)[1].c_str());
        if (k < 0 || k > (int)KField) return false;
        Item it;
        it.kind = (Kind)k;
        std::snprintf(it.e1, sizeof it.e1, "%s", labDec((*l)[2]).c_str());
        std::snprintf(it.e2, sizeof it.e2, "%s", labDec((*l)[3]).c_str());
        std::snprintf(it.t0, sizeof it.t0, "%s", labDec((*l)[4]).c_str());
        std::snprintf(it.t1, sizeof it.t1, "%s", labDec((*l)[5]).c_str());
        it.color = (ImU32)std::strtoul((*l)[6].c_str(), nullptr, 10);
        it.visible = std::atoi((*l)[7].c_str()) != 0; it.arrowsByMagnitude = std::atoi((*l)[8].c_str()) != 0; it.streamlines = std::atoi((*l)[9].c_str()) != 0;
        items.push_back(it);
        if (items.size() > 200) return false;
    }
    if (items.empty() && !t.get("view")) return false;
    G.first = false;
    G.items = items;                       // the expressions are compiled again on the next frame
    for (auto l : t.all("param")) {
        if (l->size() < 6) continue;
        int i = std::atoi((*l)[1].c_str());
        if (i < 0 || i > 3) continue;
        G.params[i].v = (float)std::atof((*l)[2].c_str()); G.params[i].range = (float)std::atof((*l)[3].c_str()); G.params[i].anim = std::atoi((*l)[4].c_str()) != 0; G.params[i].phase = (float)std::atof((*l)[5].c_str());
    }
    double sx = t.num("view", 0, 3), sy = t.num("view", 0, 4);
    if (sx > 0 && sy > 0) { G.view.cx = t.num("view", 0, 1); G.view.cy = t.num("view", 0, 2); G.view.sx = sx; G.view.sy = sy; G.viewInit = t.num("view", 1, 5) != 0; } else G.viewInit = false;
    G.lockAspect = t.num("gfl", 0, 1) != 0; G.showAnalysis = t.num("gfl", 1, 2) != 0; G.analysisItem = std::min((int)t.num("gfl", -1, 3), (int)G.items.size() - 1); G.showHover = t.num("gfl", 1, 4) != 0;
    return true;
}

void tabGrapher() {
    if (G.first) {
        G.first = false;
        addItem(KFunc, "sin(x)");
        addItem(KFunc, "x^2/4 - 2");
        addItem(KFunc, "1/x");
    }
    ImGuiIO& io = ImGui::GetIO();
    // parameter animation
    for (int i = 0; i < 4; i++)
        if (G.params[i].anim) {
            G.params[i].phase += io.DeltaTime * 0.8f;
            G.params[i].v = G.params[i].range * std::sin(G.params[i].phase);
        }
    for (auto& it : G.items) refresh(it);

    ImVec2 avail = ImGui::GetContentRegionAvail();
    float leftW = std::clamp(avail.x * 0.30f, 360.0f * dpiScale, 460.0f * dpiScale);
    ImGui::BeginChild("##gleft", ImVec2(leftW, avail.y), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    SectionTitle(TR("Curves"));
    if (ImGui::Button(TR("+ Add  \xE2\x96\xBE"))) ImGui::OpenPopup("##addmenu");
    ImGui::SameLine();
    if (ImGui::Button(TR("Examples  \xE2\x96\xBE"))) ImGui::OpenPopup("##exmenu");
    ImGui::SameLine();
    if (ImGui::Button(TR("Reset view"))) { G.viewInit = false; }
    if (ImGui::BeginPopup("##addmenu")) {
        for (int k = 0; k < 5; k++) {
            if (ImGui::Selectable(TR(kKindName[k]))) {
                switch (k) {
                    case KFunc: addItem(KFunc, "x"); break;
                    case KParam: addItem(KParam, "cos(t)", "sin(t)"); break;
                    case KPolar: addItem(KPolar, "1 + cos(t)"); break;
                    case KRel: addItem(KRel, "y > x"); break;
                    case KField: addItem(KField, "-y", "x"); break;
                }
            }
        }
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("##exmenu")) {
        for (int i = 0; i < (int)(sizeof kExamples / sizeof kExamples[0]); i++)
            if (ImGui::Selectable(TR(kExamples[i].name))) loadExample(i);
        ImGui::EndPopup();
    }
    int del = -1;
    for (size_t i = 0; i < G.items.size(); i++) {
        Item& it = G.items[i];
        ImGui::PushID((int)i);
        ImGui::Spacing();
        float c4[4];
        ImVec4 cv = ImGui::ColorConvertU32ToFloat4(it.color);
        c4[0] = cv.x; c4[1] = cv.y; c4[2] = cv.z; c4[3] = 1;
        ImGui::Checkbox("##vis", &it.visible);
        ImGui::SameLine();
        if (ImGui::ColorEdit3("##col", c4, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) it.color = ImGui::ColorConvertFloat4ToU32(ImVec4(c4[0], c4[1], c4[2], 1));
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
        ImGui::TextUnformatted(TR(kKindName[it.kind]));
        ImGui::PopStyleColor();
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 6 * dpiScale);
        if (ImGui::SmallButton("x")) del = (int)i;
        const char* l1 = it.kind == KFunc ? "y =" : it.kind == KParam ? "x(t) =" : it.kind == KPolar ? "r(t) =" : it.kind == KRel ? "" : "P(x,y) =";
        if (*l1) { ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(l1); ImGui::SameLine(); }
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputText("##e1", it.e1, sizeof it.e1);
        if (it.kind == KParam || it.kind == KField) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(it.kind == KParam ? "y(t) =" : "Q(x,y) =");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::InputText("##e2", it.e2, sizeof it.e2);
        }
        if (it.kind == KParam || it.kind == KPolar) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(TR("t from"));
            ImGui::SameLine();
            ImGui::SetNextItemWidth(70 * dpiScale);
            ImGui::InputText("##t0", it.t0, sizeof it.t0);
            ImGui::SameLine();
            ImGui::TextUnformatted("to");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(70 * dpiScale);
            ImGui::InputText("##t1", it.t1, sizeof it.t1);
        }
        if (it.kind == KField) {
            ImGui::Checkbox(TR("Length ~ magnitude"), &it.arrowsByMagnitude);
            ImGui::SameLine();
            ImGui::Checkbox(TR("Streamlines"), &it.streamlines);
        }
        if (!it.err.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, col::bad);
            ImGui::PushTextWrapPos(0);
            ImGui::TextUnformatted(it.err.c_str());
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
        }
        ImGui::PopID();
        ImGui::Separator();
    }
    if (del >= 0) G.items.erase(G.items.begin() + del);
    if (G.items.empty()) TextDim(TR("Nothing to draw. Add a curve or pick an example."));

    ImGui::Spacing();
    SectionTitle(TR("Parameters (use a, b, c, d in any formula)"));
    const char* pn[] = {"a", "b", "c", "d"};
    for (int i = 0; i < 4; i++) {
        Param& p = G.params[i];
        ImGui::PushID(i);
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s", pn[i]);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 150 * dpiScale);
        ImGui::SliderFloat("##v", &p.v, -p.range, p.range, "%.3f");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(56 * dpiScale);
        ImGui::DragFloat("##r", &p.range, 0.1f, 0.1f, 1000, "\xC2\xB1%.0f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip(TR("Slider range"));
        ImGui::SameLine();
        if (ImGui::Checkbox(TR("anim"), &p.anim)) p.phase = std::asin(std::clamp(p.v / p.range, -1.0f, 1.0f));
        ImGui::PopID();
    }
    ImGui::Spacing();
    SectionTitle(TR("View"));
    if (ImGui::Checkbox(TR("Equal axis scale (1:1)"), &G.lockAspect) && G.lockAspect) { double s = std::sqrt(G.view.sx * G.view.sy); G.view.sx = G.view.sy = s; }
    ImGui::Checkbox(TR("Mark roots, extrema, intersections, asymptotes"), &G.showAnalysis);
    if (G.showAnalysis && !g_lines.empty()) {
        ImGui::BeginChild("##analysis", ImVec2(0, std::min(260.0f * dpiScale, ImGui::GetTextLineHeightWithSpacing() * (g_lines.size() + 1))), true);
        for (auto& l : g_lines) {
            bool head = l[0] == 'f' || l[0] == 'i';
            if (head) ImGui::PushFont(fonts.bold);
            ImGui::TextUnformatted(l.c_str());
            if (head) ImGui::PopFont();
        }
        ImGui::EndChild();
        TextDim(TR("Only the visible part of the graph is analysed."));
    }
    TextDim(TR("Type formulas with ^ for powers, abs(), sqrt(), ln(), sin(), pi, e. Multiplication signs are optional: 2x, a sin(bx)."));
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("##gmain", ImVec2(0, avail.y), false);
    drawPlot(ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y - 26 * dpiScale));
    TextDim(TR("Drag = pan   \xC2\xB7   wheel = zoom (Shift: x only, Ctrl: y only)   \xC2\xB7   dashed vertical lines = asymptotes / discontinuities"));
    ImGui::EndChild();
}

}  // namespace ui
