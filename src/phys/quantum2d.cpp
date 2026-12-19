#include "quantum2d.h"
#include <algorithm>
#include <cmath>

namespace phys {
static const double kPi = 3.14159265358979323846;

void Schrod2D::init(int n, double side) {
    N = n; L = side; dx = L / N; time = 0;
    psi.assign((size_t)N * N, cplx(0, 0));
    V.assign((size_t)N * N, 0.0);
    kk_.assign(N, 0.0);
    for (int i = 0; i < N; i++) { int m = i <= N / 2 ? i : i - N; double k = 2 * kPi * m / L; kk_[i] = k * k; }
    // absorbing layer: smooth damping over the outer 8 cells
    absorb_.assign(N, 1.0);
    const int w = 8;
    for (int i = 0; i < N; i++) {
        int d = std::min(i, N - 1 - i);
        if (d < w) { double t = (w - d) / (double)w; absorb_[i] = std::exp(-0.18 * t * t * 4.0); }
    }
}

int Schrod2D::index(double x) const { return std::clamp((int)std::floor((x + L / 2) / dx), 0, N - 1); }

void Schrod2D::addPacket(double x0, double y0, double sigma, double kx, double ky, double weight) {
    std::vector<cplx> p((size_t)N * N);
    double s = 0;
    for (int iy = 0; iy < N; iy++)
        for (int ix = 0; ix < N; ix++) {
            double x = coord(ix) - x0, y = coord(iy) - y0;
            double a = std::exp(-(x * x + y * y) / (4 * sigma * sigma));
            cplx v = a * std::exp(cplx(0, kx * coord(ix) + ky * coord(iy)));
            p[(size_t)iy * N + ix] = v;
            s += std::norm(v);
        }
    s *= dx * dx;
    double f = s > 0 ? std::sqrt(weight / s) : 0;
    for (size_t i = 0; i < p.size(); i++) psi[i] += f * p[i];
}

void Schrod2D::clearWave() { std::fill(psi.begin(), psi.end(), cplx(0, 0)); time = 0; }
void Schrod2D::clearPotential() { std::fill(V.begin(), V.end(), 0.0); }

void Schrod2D::paintDisk(double x, double y, double radius, double value) {
    int r = (int)std::ceil(radius / dx) + 1;
    int cx = index(x), cy = index(y);
    for (int iy = std::max(0, cy - r); iy <= std::min(N - 1, cy + r); iy++)
        for (int ix = std::max(0, cx - r); ix <= std::min(N - 1, cx + r); ix++) {
            double ddx = coord(ix) - x, ddy = coord(iy) - y;
            if (ddx * ddx + ddy * ddy <= radius * radius) V[(size_t)iy * N + ix] = value;
        }
}

void Schrod2D::paintSegment(double x0, double y0, double x1, double y1, double hw, double value) {
    double len = std::hypot(x1 - x0, y1 - y0);
    int n = std::max(1, (int)std::ceil(len / (dx * 0.5)));
    for (int i = 0; i <= n; i++) paintDisk(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, hw, value);
}

void Schrod2D::fft1(cplx* a, int stride, bool inverse) const {
    std::vector<cplx> t(N);
    for (int i = 0; i < N; i++) t[i] = a[(size_t)i * stride];
    for (int i = 1, j = 0; i < N; i++) {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(t[i], t[j]);
    }
    for (int len = 2; len <= N; len <<= 1) {
        double ang = 2 * kPi / len * (inverse ? 1 : -1);
        cplx wl(std::cos(ang), std::sin(ang));
        for (int i = 0; i < N; i += len) {
            cplx w(1, 0);
            for (int k = 0; k < len / 2; k++) {
                cplx u = t[i + k], v = t[i + k + len / 2] * w;
                t[i + k] = u + v; t[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
    double sc = inverse ? 1.0 / N : 1.0;
    for (int i = 0; i < N; i++) a[(size_t)i * stride] = t[i] * sc;
}

void Schrod2D::fft2(std::vector<cplx>& a, bool inverse) const {
    for (int iy = 0; iy < N; iy++) fft1(&a[(size_t)iy * N], 1, inverse);
    for (int ix = 0; ix < N; ix++) fft1(&a[ix], N, inverse);
}

void Schrod2D::step(double dt) {
    const size_t n = psi.size();
    for (size_t i = 0; i < n; i++) if (V[i] != 0) psi[i] *= std::exp(cplx(0, -V[i] * dt * 0.5));
    fft2(psi, false);
    for (int iy = 0; iy < N; iy++)
        for (int ix = 0; ix < N; ix++) psi[(size_t)iy * N + ix] *= std::exp(cplx(0, -0.5 * (kk_[ix] + kk_[iy]) * dt));
    fft2(psi, true);
    for (size_t i = 0; i < n; i++) if (V[i] != 0) psi[i] *= std::exp(cplx(0, -V[i] * dt * 0.5));
    if (absorbing)
        for (int iy = 0; iy < N; iy++)
            for (int ix = 0; ix < N; ix++) psi[(size_t)iy * N + ix] *= absorb_[ix] * absorb_[iy];
    time += dt;
}

double Schrod2D::norm() const { double s = 0; for (auto& c : psi) s += std::norm(c); return s * dx * dx; }
void Schrod2D::normalize(double target) {
    double s = norm();
    if (s <= 0) return;
    double f = std::sqrt(target / s);
    for (auto& c : psi) c *= f;
}
double Schrod2D::probInDisk(double x, double y, double r) const {
    double s = 0;
    for (int iy = 0; iy < N; iy++)
        for (int ix = 0; ix < N; ix++) {
            double a = coord(ix) - x, b = coord(iy) - y;
            if (a * a + b * b <= r * r) s += std::norm(psi[(size_t)iy * N + ix]);
        }
    return s * dx * dx;
}
double Schrod2D::probInRect(double x0, double y0, double x1, double y1) const {
    double s = 0;
    for (int iy = 0; iy < N; iy++)
        for (int ix = 0; ix < N; ix++) {
            double x = coord(ix), y = coord(iy);
            if (x >= x0 && x <= x1 && y >= y0 && y <= y1) s += std::norm(psi[(size_t)iy * N + ix]);
        }
    return s * dx * dx;
}
double Schrod2D::meanX() const {
    double s = 0, n = 0;
    for (int iy = 0; iy < N; iy++) for (int ix = 0; ix < N; ix++) { double p = std::norm(psi[(size_t)iy * N + ix]); s += p * coord(ix); n += p; }
    return n > 0 ? s / n : 0;
}
double Schrod2D::meanY() const {
    double s = 0, n = 0;
    for (int iy = 0; iy < N; iy++) for (int ix = 0; ix < N; ix++) { double p = std::norm(psi[(size_t)iy * N + ix]); s += p * coord(iy); n += p; }
    return n > 0 ? s / n : 0;
}
double Schrod2D::meanE() const {
    // <T> in momentum space + <V>
    std::vector<cplx> a = psi;
    fft2(a, false);
    double t = 0, tot = 0;
    for (int iy = 0; iy < N; iy++)
        for (int ix = 0; ix < N; ix++) { double p = std::norm(a[(size_t)iy * N + ix]); t += 0.5 * (kk_[ix] + kk_[iy]) * p; tot += p; }
    double v = 0, n = 0;
    for (size_t i = 0; i < psi.size(); i++) { double p = std::norm(psi[i]); v += V[i] * p; n += p; }
    return (tot > 0 ? t / tot : 0) + (n > 0 ? v / n : 0);
}

bool Schrod2D::measureDisk(std::mt19937& rng, double x, double y, double r) {
    double n0 = norm();
    double pin = probInDisk(x, y, r) / std::max(n0, 1e-300);
    bool click = std::uniform_real_distribution<double>(0, 1)(rng) < pin;
    for (int iy = 0; iy < N; iy++)
        for (int ix = 0; ix < N; ix++) {
            double a = coord(ix) - x, b = coord(iy) - y;
            bool in = a * a + b * b <= r * r;
            if (in != click) psi[(size_t)iy * N + ix] = 0;
        }
    normalize(n0);
    return click;
}

}  // namespace phys
