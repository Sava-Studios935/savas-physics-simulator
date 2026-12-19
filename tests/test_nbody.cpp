#include "phys/nbody.h"
#include <cstdio>
#include <cmath>
using namespace phys;
int main() {
    int bad = 0;
    auto chk = [&](const char* n, double got, double exp, double tol) { bool ok = std::fabs(got - exp) <= tol * std::fabs(exp); if (!ok) bad++; std::printf("%s %-28s got %.9g expected %.9g\n", ok ? "ok  " : "FAIL", n, got, exp); };
    {   // Earth on a circular orbit: period 2*pi*sqrt(a^3/GM)
        Space s; SBody sun; sun.m = kSun; sun.radius = 7e8; SBody e; e.m = kEarth; e.radius = 6.4e6; e.x = kAU; e.vy = std::sqrt(kG * kSun / kAU);
        s.b = {sun, e};
        double T = 2 * M_PI * std::sqrt(kAU * kAU * kAU / (kG * (kSun + kEarth)));
        double E0 = s.kinetic() + s.potential(), L0 = s.angular();
        s.step(T);
        chk("Earth returns x", s.b[1].x - s.b[0].x, kAU, 1e-4);
        chk("energy conserved", s.kinetic() + s.potential(), E0, 1e-6);
        chk("angular momentum", s.angular(), L0, 1e-9);
        std::printf("substeps %ld\n", s.substeps);
    }
    {   // eccentric orbit (e=0.88) for 3 periods
        Space s; SBody bh; bh.m = 4.3e6 * kSun; bh.radius = 1; SBody st; st.m = 14 * kSun; st.radius = 1;
        double a = 1.45e14, e = 0.88, ra = a * (1 + e);
        st.x = ra; st.vy = std::sqrt(kG * bh.m * (1 - e) / (a * (1 + e)));
        s.b = {bh, st};
        double T = 2 * M_PI * std::sqrt(a * a * a / (kG * (bh.m + st.m)));
        double E0 = s.kinetic() + s.potential();
        s.step(3 * T);
        chk("S2 apocentre after 3 T", std::hypot(s.b[1].x - s.b[0].x, s.b[1].y - s.b[0].y), ra, 2e-3);
        chk("S2 energy", s.kinetic() + s.potential(), E0, 1e-5);
        std::printf("period %.3f years\n", T / 3.15576e7);
    }
    {   // figure-eight three-body choreography, one period 6.3259 (G=m=1 units) -> SI scaling
        Space s; double M = 2e30, R = 1e11, V = std::sqrt(kG * M / R), Tu = R / V;
        SBody a, b2, c; a.m = b2.m = c.m = M; a.radius = b2.radius = c.radius = 1;
        a.x = -0.97000436 * R; a.y = 0.24308753 * R; b2.x = -a.x; b2.y = -a.y;
        c.vx = -0.93240737 * V; c.vy = -0.86473146 * V; a.vx = b2.vx = -c.vx / 2; a.vy = b2.vy = -c.vy / 2;
        s.b = {a, b2, c};
        double E0 = s.kinetic() + s.potential();
        s.step(6.32591398 * Tu);
        chk("8: body a returns x", s.b[0].x, -0.97000436 * R, 2e-3);
        chk("8: energy", s.kinetic() + s.potential(), E0, 1e-5);
    }
    std::printf("%s\n", bad ? "FAILED" : "all passed");
    return bad;
}
