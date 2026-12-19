#include "phys/quantum2d.h"
#include <cmath>
#include <cstdio>
using namespace phys;
static int fails = 0, total = 0;
static void check(const char* n, double got, double exp, double tol) {
    total++; bool ok = std::fabs(got - exp) <= tol; if (!ok) fails++;
    std::printf("%-58s got %12.6g expect %12.6g %s\n", n, got, exp, ok ? "ok" : "**FAIL**");
}
int main() {
    // free packet: mean position moves with k, norm conserved, width follows sigma(t)
    {
        Schrod2D q; q.init(128, 64); q.absorbing = false;
        double s0 = 2.0, kx = 1.5, ky = -0.8;
        q.addPacket(-10, 8, s0, kx, ky);
        check("norm = 1 at t = 0", q.norm(), 1.0, 1e-9);
        double E0 = q.meanE();
        check("<E> of a free packet = k^2/2 + 1/(4 sigma^2)", E0, 0.5 * (kx * kx + ky * ky) + 1.0 / (4 * s0 * s0), 2e-3);
        double T = 8;
        for (int i = 0; i < 160; i++) q.step(T / 160);
        check("norm conserved (periodic)", q.norm(), 1.0, 1e-9);
        check("<x> = x0 + kx t", q.meanX(), -10 + kx * T, 0.02);
        check("<y> = y0 + ky t", q.meanY(), 8 + ky * T, 0.02);
        check("<E> conserved", q.meanE(), E0, 1e-6);
    }
    // spreading: sigma(t) = sigma sqrt(1 + (t / (2 sigma^2))^2)
    {
        Schrod2D q; q.init(128, 64); q.absorbing = false;
        double s0 = 1.5; q.addPacket(0, 0, s0, 0, 0);
        double T = 6; for (int i = 0; i < 120; i++) q.step(T / 120);
        double var = 0; for (int iy = 0; iy < q.N; iy++) for (int ix = 0; ix < q.N; ix++) { double x = q.coord(ix); var += x * x * std::norm(q.psi[(size_t)iy * q.N + ix]); }
        var *= q.dx * q.dx;
        double exp = s0 * std::sqrt(1 + std::pow(T / (2 * s0 * s0), 2));
        check("packet width follows sigma(t)", std::sqrt(var), exp, 5e-3);
    }
    // hard wall: packet reflects, almost nothing on the far side
    {
        Schrod2D q; q.init(128, 64); q.absorbing = false;
        q.paintSegment(0, -30, 0, 30, 1.0, 60.0);
        q.addPacket(-12, 0, 2.0, 2.0, 0);
        for (int i = 0; i < 200; i++) q.step(0.05);
        check("hard wall: right side probability ~ 0", q.probInRect(2, -32, 32, 32), 0.0, 1e-3);
        check("hard wall: norm conserved", q.norm(), 1.0, 1e-6);
    }
    // measurement: collapse keeps the norm
    {
        Schrod2D q; q.init(64, 32); q.addPacket(0, 0, 2.0, 0, 0);
        std::mt19937 rng(7);
        bool click = q.measureDisk(rng, 0, 0, 3.0);
        check("measurement keeps norm", q.norm(), 1.0, 1e-9);
        check("after a click the wave function is inside the detector", q.probInDisk(0, 0, 3.0), click ? 1.0 : 0.0, 1e-9);
    }
    // absorbing edges remove the outgoing packet
    {
        Schrod2D q; q.init(128, 64); q.addPacket(0, 0, 2.0, 3.0, 0);
        for (int i = 0; i < 400; i++) q.step(0.05);
        check("absorbing edge: packet leaves the grid", q.norm(), 0.0, 0.05);
    }
    std::printf("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
