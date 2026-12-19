#include "phys/quantum.h"
#include <cmath>
#include <cstdio>
using namespace phys;
static int fails = 0, total = 0;
static void check(const char* name, double got, double expect, double relTol, double absTol = 0) {
    total++;
    bool ok = std::fabs(got - expect) <= absTol + relTol * std::fabs(expect);
    if (!ok) fails++;
    std::printf("%-58s got %12.6g  expect %12.6g  %s\n", name, got, expect, ok ? "ok" : "**FAIL**");
}
int main() {
    const double PI = 3.14159265358979323846;
    {   // eigenstates: infinite well of width 10 (hard walls = grid edges) -> E_n = n^2 pi^2 / (2 L^2)
        int N = 256; double dx = 10.0 / (N + 1), L = 10;   // hard walls sit one grid step outside the first/last point
        std::vector<double> V(N, 0.0), E; std::vector<std::vector<double>> phi;
        bool ok = eigenStates(V, dx, 4, E, phi);
        check("well: solver converged", ok ? 1 : 0, 1, 0);
        for (int n = 1; n <= 4; n++) { char b[64]; std::snprintf(b, sizeof b, "well: E_%d = n^2 pi^2/(2L^2)", n); check(b, E[n - 1], n * n * PI * PI / (2 * L * L), 0.002); }
        double s = 0; for (double v : phi[1]) s += v * v * dx;
        check("well: normalisation of state 2", s, 1.0, 1e-9);
        double ov = 0; for (int i = 0; i < N; i++) ov += phi[0][i] * phi[2][i] * dx;
        check("well: orthogonality of states 1 and 3", ov, 0.0, 0, 1e-9);
    }
    {   // harmonic oscillator omega = 1: E_n = n + 1/2
        int N = 256; double xmin = -10, dx = 20.0 / N;
        std::vector<double> V(N), E; std::vector<std::vector<double>> phi;
        for (int i = 0; i < N; i++) { double x = xmin + (i + 0.5) * dx; V[i] = 0.5 * x * x; }
        eigenStates(V, dx, 5, E, phi);
        for (int n = 0; n < 5; n++) { char b[64]; std::snprintf(b, sizeof b, "oscillator: E_%d = n + 1/2", n); check(b, E[n], n + 0.5, 0.002); }
    }
    {   // free packet: norm conserved, <x> moves with k0, <p> = k0, sigma_x sigma_p >= 1/2
        Schrod1D q; q.init(512, -20, 20); q.absorbing = false;
        q.setGaussian(-5, 1.5, 2.0);
        double sx0 = q.sigmaX(), sp0 = q.sigmaP();
        check("packet: initial Delta x Delta p = 1/2", sx0 * sp0, 0.5, 0.01);
        for (int i = 0; i < 500; i++) q.step(0.01);
        check("packet: norm conserved", q.norm(), 1.0, 1e-9);
        check("packet: <x> = x0 + k0 t = 5", q.meanX(), 5.0, 1e-3);
        check("packet: <p> = k0", q.meanP(), 2.0, 5e-3);
        check("packet: energy conserved", q.meanE(), 2.0 * 2.0 / 2 + 0.5 * sp0 * sp0, 5e-3);
        double s = 1.5, t = 5.0;
        check("packet: spreading sigma(t) = s sqrt(1 + (t/(2 s^2))^2)", q.sigmaX(), s * std::sqrt(1 + (t / (2 * s * s)) * (t / (2 * s * s))), 2e-3);
    }
    {   // tunnelling through a square barrier V0 = 2, width 1, mean E = 1: compare with T(E) averaged over the packet's momentum distribution
        Schrod1D q; q.init(1024, -40, 40);
        double V0 = 2, a = 16 * q.dx, k0 = std::sqrt(2.0), sig = 2.5;   // barrier = exactly 16 grid cells
        for (int i = 0; i < q.N; i++) q.V[i] = (std::fabs(q.x(i)) < a / 2) ? V0 : 0;
        q.setGaussian(-15, sig, k0);
        for (int i = 0; i < 1900; i++) q.step(0.01);
        auto Tk = [&](double k) {
            double E = k * k / 2;
            if (E <= 0) return 0.0;
            if (E < V0) { double kap = std::sqrt(2 * (V0 - E)), sh = std::sinh(kap * a); return 1 / (1 + V0 * V0 * sh * sh / (4 * E * (V0 - E))); }
            if (std::fabs(E - V0) < 1e-9) return 1 / (1 + V0 * a * a / 2);
            double kq = std::sqrt(2 * (E - V0)), sn = std::sin(kq * a);
            return 1 / (1 + V0 * V0 * sn * sn / (4 * E * (E - V0)));
        };
        double sk = 1 / (2 * sig), num = 0, den = 0;
        for (double k = k0 - 6 * sk; k <= k0 + 6 * sk; k += sk / 50) { double w = std::exp(-(k - k0) * (k - k0) / (2 * sk * sk)); num += w * Tk(k); den += w; }
        double T = num / den;
        double Tn = q.probIn(a, 40), Rn = q.probIn(-40, -a);
        check("tunnelling: transmitted fraction", Tn, T, 0.03);
        check("tunnelling: T + R = 1 (tails lost in the absorbing edges)", Tn + Rn, 1.0, 1e-2);
        
    }
    {   // hydrogen radial functions are normalised, E_n = -13.6/n^2
        for (int n = 1; n <= 5; n++)
            for (int l = 0; l < n; l++) {
                double s = 0, dr = 0.002;
                for (double r = dr / 2; r < 200; r += dr) { double R = hydrogenRadial(n, l, r); s += R * R * r * r * dr; }
                char b[64]; std::snprintf(b, sizeof b, "hydrogen: R_%d%d normalised", n, l);
                check(b, s, 1.0, 1e-4);
            }
        check("hydrogen: E_1 = -13.6057 eV", hydrogenEnergyEV(1), -13.6057, 1e-4);
        // 1s density at the origin = 1/pi
        check("hydrogen: |psi_1s(0)|^2 = 1/pi", hydrogenDensity(1, 0, 0, 0, 1e-9), 1 / PI, 1e-6);
        // full 3D normalisation of 2p (m = 0) via the xz-plane density rotated about z: integral 2 pi |x| rho dx dz
        double s = 0, h = 0.05;
        for (double x = h / 2; x < 40; x += h) for (double z = -40; z < 40; z += h) s += 2 * PI * x * hydrogenDensity(2, 1, 0, x, z) * h * h;
        check("hydrogen: 2p_z density integrates to 1 over space", s, 1.0, 5e-3);
        double s2 = 0;
        for (double x = h / 2; x < 40; x += h) for (double z = -40; z < 40; z += h) s2 += 3.14159265358979 * 2 * x * hydrogenDensity(3, 2, 0, x, z) * h * h;
        check("hydrogen: 3d_z2 density integrates to 1 over space", s2, 1.0, 5e-3);
    }
    {   // double slit: central maximum 1, first interference minimum at y = lambda L / (2 d), which-path removes the fringes
        double lam = 1e-10, d = 1e-6, a = 1e-7, L = 1.0;
        check("slit: central maximum = 1", doubleSlit(0, d, a, lam, L, false), 1.0, 1e-9);
        check("slit: first minimum", doubleSlit(lam * L / (2 * d), d, a, lam, L, false), 0.0, 0, 1e-6);
        check("slit: fringe maximum at lambda L / d", doubleSlit(lam * L / d, d, a, lam, L, false) / doubleSlit(lam * L / d, d, a, lam, L, true), 1.0, 1e-6);
        check("slit: no fringes with which-path information (only the broad envelope)", doubleSlit(lam * L / (2 * d), d, a, lam, L, true), 1.0, 0.01);
    }
    std::printf("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
