#include "quantum.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace phys {
static const double PI = 3.14159265358979323846;

void Schrod1D::init(int n, double x0, double x1) {
    N = n; xmin = x0; xmax = x1; dx = (x1 - x0) / n;
    V.assign(N, 0.0);
    psi.assign(N, cplx(0, 0));
    kk_.resize(N);
    for (int m = 0; m < N; m++) { int mm = m < N / 2 ? m : m - N; kk_[m] = 2 * PI * mm / (N * dx); }
    absorb_.assign(N, 0.0);
    int w = N / 10;
    for (int i = 0; i < N; i++) {
        double d = std::min(i, N - 1 - i);
        if (d < w) { double t = (w - d) / (double)w; absorb_[i] = 40.0 * t * t; }
    }
    time = 0;
}

void Schrod1D::setGaussian(double x0, double sigma, double k0) {
    for (int i = 0; i < N; i++) {
        double xx = x(i) - x0;
        psi[i] = std::exp(-xx * xx / (4 * sigma * sigma)) * std::polar(1.0, k0 * xx);
    }
    normalize();
    time = 0;
}

void Schrod1D::fft(std::vector<cplx>& a, bool inverse) const {
    int n = (int)a.size();
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (int len = 2; len <= n; len <<= 1) {
        double ang = 2 * PI / len * (inverse ? 1 : -1);
        cplx wl(std::cos(ang), std::sin(ang));
        for (int i = 0; i < n; i += len) {
            cplx w(1, 0);
            for (int j = 0; j < len / 2; j++) {
                cplx u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v; a[i + j + len / 2] = u - v;
                w *= wl;
            }
        }
    }
    if (inverse) for (auto& c : a) c /= (double)n;
}

void Schrod1D::step(double dt) {
    for (int i = 0; i < N; i++) {
        double damp = absorbing ? std::exp(-absorb_[i] * dt * 0.5) : 1.0;
        psi[i] *= std::polar(damp, -V[i] * dt * 0.5);
    }
    fft(psi, false);
    for (int m = 0; m < N; m++) psi[m] *= std::polar(1.0, -0.5 * kk_[m] * kk_[m] * dt);
    fft(psi, true);
    for (int i = 0; i < N; i++) {
        double damp = absorbing ? std::exp(-absorb_[i] * dt * 0.5) : 1.0;
        psi[i] *= std::polar(damp, -V[i] * dt * 0.5);
    }
    time += dt;
}

double Schrod1D::norm() const { double s = 0; for (auto& c : psi) s += std::norm(c); return s * dx; }
void Schrod1D::normalize() { double n = std::sqrt(norm()); if (n > 0) for (auto& c : psi) c /= n; }
double Schrod1D::meanX() const { double s = 0, n = norm(); for (int i = 0; i < N; i++) s += x(i) * std::norm(psi[i]); return n > 0 ? s * dx / n : 0; }
double Schrod1D::sigmaX() const { double m = meanX(), s = 0, n = norm(); for (int i = 0; i < N; i++) s += (x(i) - m) * (x(i) - m) * std::norm(psi[i]); return n > 0 ? std::sqrt(s * dx / n) : 0; }

void Schrod1D::moments(double& mean, double& var, double& kinetic) const {
    std::vector<cplx> a = psi;
    fft(a, false);
    double n = 0, p1 = 0, p2 = 0;
    for (int m = 0; m < N; m++) { double w = std::norm(a[m]); n += w; p1 += kk_[m] * w; p2 += kk_[m] * kk_[m] * w; }
    if (n <= 0) { mean = var = kinetic = 0; return; }
    mean = p1 / n; double m2 = p2 / n; var = std::max(m2 - mean * mean, 0.0); kinetic = 0.5 * m2;
}
double Schrod1D::meanP() const { double m, v, k; moments(m, v, k); return m; }
double Schrod1D::sigmaP() const { double m, v, k; moments(m, v, k); return std::sqrt(v); }
double Schrod1D::meanE() const {
    double m, v, k; moments(m, v, k);
    double n = norm(), pot = 0;
    for (int i = 0; i < N; i++) pot += V[i] * std::norm(psi[i]);
    return n > 0 ? k + pot * dx / n : 0;
}
double Schrod1D::probIn(double a, double b) const {
    double s = 0;
    for (int i = 0; i < N; i++) if (x(i) >= a && x(i) < b) s += std::norm(psi[i]);
    return s * dx;
}
double Schrod1D::measure(std::mt19937& rng, double res) {
    double n = norm();
    if (n <= 0) return 0;
    std::uniform_real_distribution<double> U(0, n / dx);
    double r = U(rng), acc = 0, xm = x(N - 1);
    for (int i = 0; i < N; i++) { acc += std::norm(psi[i]); if (acc >= r) { xm = x(i); break; } }
    for (int i = 0; i < N; i++) { double d = x(i) - xm; psi[i] *= std::exp(-d * d / (4 * res * res)); }
    normalize();
    return xm;
}

// ---------------------------------------------------------------- eigenstates (EISPACK tql2)
static bool tql2(int n, std::vector<double>& d, std::vector<double>& e, std::vector<std::vector<double>>& z) {
    for (int l = 0; l < n; l++) {
        int iter = 0, m;
        do {
            for (m = l; m < n - 1; m++) {
                double dd = std::fabs(d[m]) + std::fabs(d[m + 1]);
                if (std::fabs(e[m]) <= 1e-15 * dd) break;
            }
            if (m != l) {
                if (iter++ == 80) return false;
                double g = (d[l + 1] - d[l]) / (2.0 * e[l]);
                double r = std::hypot(g, 1.0);
                g = d[m] - d[l] + e[l] / (g + (g >= 0 ? std::fabs(r) : -std::fabs(r)));
                double s = 1, c = 1, p = 0;
                int i;
                for (i = m - 1; i >= l; i--) {
                    double f = s * e[i], b = c * e[i];
                    r = std::hypot(f, g);
                    e[i + 1] = r;
                    if (r == 0) { d[i + 1] -= p; e[m] = 0; break; }
                    s = f / r; c = g / r;
                    g = d[i + 1] - p;
                    r = (d[i] - g) * s + 2 * c * b;
                    p = s * r;
                    d[i + 1] = g + p;
                    g = c * r - b;
                    for (int k = 0; k < n; k++) { f = z[k][i + 1]; z[k][i + 1] = s * z[k][i] + c * f; z[k][i] = c * z[k][i] - s * f; }
                }
                if (r == 0 && i >= l) continue;
                d[l] -= p; e[l] = g; e[m] = 0;
            }
        } while (m != l);
    }
    return true;
}

bool eigenStates(const std::vector<double>& V, double dx, int nStates, std::vector<double>& E, std::vector<std::vector<double>>& phi) {
    int n = (int)V.size();
    std::vector<double> d(n), e(n, 0.0);
    for (int i = 0; i < n; i++) d[i] = 1.0 / (dx * dx) + V[i];
    for (int i = 0; i + 1 < n; i++) e[i] = -0.5 / (dx * dx);
    std::vector<std::vector<double>> z(n, std::vector<double>(n, 0.0));
    for (int i = 0; i < n; i++) z[i][i] = 1;
    if (!tql2(n, d, e, z)) return false;
    std::vector<int> idx(n);
    std::iota(idx.begin(), idx.end(), 0);
    std::sort(idx.begin(), idx.end(), [&](int a, int b) { return d[a] < d[b]; });
    nStates = std::min(nStates, n);
    E.assign(nStates, 0.0);
    phi.assign(nStates, std::vector<double>(n, 0.0));
    for (int k = 0; k < nStates; k++) {
        int c = idx[k];
        E[k] = d[c];
        double s = 0;
        for (int i = 0; i < n; i++) s += z[i][c] * z[i][c];
        s = std::sqrt(s * dx);
        // fix the sign: first lobe positive
        double sign = 1;
        for (int i = 0; i < n; i++) if (std::fabs(z[i][c]) > 1e-3 * std::sqrt(1.0 / n)) { sign = z[i][c] < 0 ? -1 : 1; break; }
        for (int i = 0; i < n; i++) phi[k][i] = sign * z[i][c] / s;
    }
    return true;
}

// ---------------------------------------------------------------- hydrogen
double legendreP(int l, int m, double x) {
    if (m > l) return 0;
    double pmm = 1;
    if (m > 0) {
        double somx2 = std::sqrt(std::max(0.0, (1 - x) * (1 + x))), fact = 1;
        for (int i = 1; i <= m; i++) { pmm *= fact * somx2; fact += 2; }
    }
    if (l == m) return pmm;
    double pmmp1 = x * (2 * m + 1) * pmm;
    if (l == m + 1) return pmmp1;
    double pll = 0;
    for (int ll = m + 2; ll <= l; ll++) { pll = (x * (2 * ll - 1) * pmmp1 - (ll + m - 1) * pmm) / (ll - m); pmm = pmmp1; pmmp1 = pll; }
    return pll;
}

static double fact(int n) { double f = 1; for (int i = 2; i <= n; i++) f *= i; return f; }

double hydrogenRadial(int n, int l, double r) {
    if (l >= n || l < 0 || n < 1) return 0;
    double rho = 2 * r / n, alpha = 2 * l + 1;
    int k = n - l - 1;
    double L0 = 1, L1 = 1 + alpha - rho, Lk = k == 0 ? L0 : L1;
    for (int j = 1; j < k; j++) { double Ln = ((2 * j + 1 + alpha - rho) * L1 - (j + alpha) * L0) / (j + 1); L0 = L1; L1 = Ln; Lk = Ln; }
    double norm = std::sqrt(std::pow(2.0 / n, 3) * fact(n - l - 1) / (2.0 * n * fact(n + l)));
    return norm * std::exp(-rho / 2) * std::pow(rho, l) * Lk;
}
double hydrogenEnergyEV(int n) { return -13.605693 / (double)(n * n); }

double hydrogenDensity(int n, int l, int m, double x, double z) {
    double r = std::hypot(x, z);
    double ct = r > 0 ? z / r : 1.0;
    m = std::abs(m);
    double Rn = hydrogenRadial(n, l, r);
    double P = legendreP(l, m, ct);
    double Y2 = (2 * l + 1) / (4 * PI) * fact(l - m) / fact(l + m) * P * P * (m == 0 ? 1.0 : 2.0);   // real orbital cos(m phi), evaluated at phi = 0 or pi
    return Rn * Rn * Y2;
}

// ---------------------------------------------------------------- double slit
double doubleSlit(double y, double d, double a, double lambda, double L, bool whichPath) {
    double s = y / std::hypot(y, L);
    double b = PI * a * s / lambda, g = PI * d * s / lambda;
    double env = std::fabs(b) < 1e-9 ? 1.0 : std::sin(b) / b;
    env *= env;
    return whichPath ? env : env * std::cos(g) * std::cos(g);
}

}  // namespace phys
