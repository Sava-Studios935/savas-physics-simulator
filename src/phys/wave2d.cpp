#include "wave2d.h"
#include <algorithm>
#include <cmath>

namespace phys {
static const double kPi = 3.14159265358979323846;

void Wave2D::init(int w, int h, double cell) {
    W = w; H = h; dx = cell;
    dt = 0.5 * dx / kMaxSpeed;
    time = 0;
    p.assign((size_t)W * H, 0.f); pPrev = p;
    wall.assign((size_t)W * H, 0);
    speed.assign((size_t)W * H, 343.f);
    damping.assign((size_t)W * H, 0.f);
    rebuildEdges();
}

void Wave2D::rebuildEdges() {
    gammaEdge_.assign((size_t)W * H, 0.f);
    const int w = 14;
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++) {
            int d = std::min(std::min(i, W - 1 - i), std::min(j, H - 1 - j));
            if (d < w) { double t = (w - d) / (double)w; gammaEdge_[(size_t)j * W + i] = (float)(t * t * 9000.0); }
        }
}

void Wave2D::clearField() { std::fill(p.begin(), p.end(), 0.f); std::fill(pPrev.begin(), pPrev.end(), 0.f); time = 0; fire(); for (auto& m : mics) m.hist.clear(); }
void Wave2D::clearAll(double air) {
    clearField();
    std::fill(wall.begin(), wall.end(), 0);
    std::fill(speed.begin(), speed.end(), (float)air);
    std::fill(damping.begin(), damping.end(), 0.f);
}
void Wave2D::fire() { for (auto& s : sources) s.t0 = time; }
int Wave2D::ix(double x) const { return std::clamp((int)std::floor(x / dx), 0, W - 1); }
int Wave2D::iy(double y) const { return std::clamp((int)std::floor(y / dx), 0, H - 1); }

static void paintDisk(Wave2D& w, double x, double y, double r, const std::function<void(size_t)>& f) {
    int R = (int)std::ceil(r / w.dx) + 1, cx = w.ix(x), cy = w.iy(y);
    for (int j = std::max(0, cy - R); j <= std::min(w.H - 1, cy + R); j++)
        for (int i = std::max(0, cx - R); i <= std::min(w.W - 1, cx + R); i++) {
            double a = (i + 0.5) * w.dx - x, b = (j + 0.5) * w.dx - y;
            if (a * a + b * b <= r * r) f((size_t)j * w.W + i);
        }
}
void Wave2D::paintWall(double x, double y, double r, bool on) {
    paintDisk(*this, x, y, r, [&](size_t k) { wall[k] = on ? 1 : 0; if (on) { p[k] = 0; pPrev[k] = 0; } });
}
void Wave2D::paintDamping(double x, double y, double r, double g) { paintDisk(*this, x, y, r, [&](size_t k) { damping[k] = (float)g; }); }
void Wave2D::paintSpeed(double x, double y, double r, double c) { paintDisk(*this, x, y, r, [&](size_t k) { speed[k] = (float)std::clamp(c, 100.0, kMaxSpeed); }); }

static double ricker(double t, double f) { double a = kPi * f * t; return (1 - 2 * a * a) * std::exp(-a * a); }

void Wave2D::step() {
    std::vector<float>& cur = p;
    if (next_.size() != p.size()) next_.assign(p.size(), 0.f);
    std::vector<float>& next = next_;
    const double k0 = dt * dt / (dx * dx);
    for (int j = 0; j < H; j++) {
        for (int i = 0; i < W; i++) {
            size_t k = (size_t)j * W + i;
            if (wall[k]) { next[k] = 0; continue; }
            float c0 = cur[k], lap = 0;
            // Neumann at walls and, when the edges are not absorbing, at the domain border
            if (i > 0) { if (!wall[k - 1]) lap += cur[k - 1] - c0; }
            if (i < W - 1) { if (!wall[k + 1]) lap += cur[k + 1] - c0; }
            if (j > 0) { if (!wall[k - W]) lap += cur[k - W] - c0; }
            if (j < H - 1) { if (!wall[k + W]) lap += cur[k + W] - c0; }
            double g = damping[k] + (absorbingEdges ? gammaEdge_[k] : 0.f);
            double c = speed[k];
            double a = g * dt * 0.5;
            next[k] = (float)((2.0 * c0 - (1.0 - a) * pPrev[k] + k0 * c * c * lap) / (1.0 + a));
        }
    }
    // sources (soft: added to the pressure)
    for (auto& s : sources) {
        if (!s.on) continue;
        int i = ix(s.x), j = iy(s.y);
        size_t k = (size_t)j * W + i;
        if (wall[k]) continue;
        double v;
        if (s.kind == 0) v = std::sin(2 * kPi * s.freq * time + s.phase);
        else { double tt = time - s.t0 - 1.5 / s.freq; v = std::fabs(tt) < 2.0 / s.freq ? ricker(tt, s.freq) : 0.0; }
        // injected pressure per step is scaled so that the radiated amplitude is of order 1 at one wavelength
        next[k] += (float)(s.amp * v * 0.35);
    }
    pPrev.swap(cur);
    cur.swap(next);   // after this: cur = new field, next = old pPrev (reused buffer)
    time += dt;
    if (++sampleCounter_ % 4 == 0)
        for (auto& m : mics) {
            m.hist.push_back(cur[(size_t)iy(m.y) * W + ix(m.x)]);
            if (m.hist.size() > 2400) m.hist.erase(m.hist.begin(), m.hist.begin() + 400);
        }
}

double Wave2D::energy() const {
    double e = 0;
    for (size_t k = 0; k < p.size(); k++) if (!wall[k]) e += (double)p[k] * p[k];
    return e;
}

}  // namespace phys
