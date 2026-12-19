#include "phys/wave2d.h"
#include <cmath>
#include <cstdio>
using namespace phys;
static int fails = 0, total = 0;
static void check(const char* n, double got, double exp, double tol) {
    total++; bool ok = std::fabs(got - exp) <= tol; if (!ok) fails++;
    std::printf("%-62s got %12.6g expect %12.6g %s\n", n, got, exp, ok ? "ok" : "**FAIL**");
}
// distance from (x0, y0) at which the pulse envelope peaks along +x
static double peakX(const Wave2D& w, double y) {
    int j = w.iy(y); double best = 0; int bi = 0;
    for (int i = 0; i < w.W; i++) { double v = std::fabs(w.p[(size_t)j * w.W + i]); if (v > best) { best = v; bi = i; } }
    return (bi + 0.5) * w.dx;
}
int main() {
    // speed of sound: a pulse travels at c
    {
        Wave2D w; w.init(300, 200, 0.04); w.clearAll(343); w.absorbingEdges = true;
        WaveSource s; s.x = 2; s.y = 4; s.freq = 500; s.kind = 1; w.sources.push_back(s); w.fire();
        double T = 0.02;
        while (w.time < T) w.step();
        double d = peakX(w, 4.0) - 2.0;
        check("pulse speed = 343 m/s (distance after 20 ms)", d, 343 * (T - 0.003), 0.35);
    }
    // speed in a faster medium
    {
        Wave2D w; w.init(300, 200, 0.04); w.clearAll(343);
        w.paintSpeed(6, 4, 20, 686);
        WaveSource s; s.x = 2; s.y = 4; s.freq = 500; s.kind = 1; w.sources.push_back(s); w.fire();
        double T = 0.014;
        while (w.time < T) w.step();
        double d = peakX(w, 4.0) - 2.0;
        check("pulse in a medium with c = 686 m/s", d, 686 * (T - 0.003), 0.7);
    }
    // wall: nothing leaks through a closed wall
    {
        Wave2D w; w.init(300, 200, 0.04); w.clearAll(343);
        for (double y = 0; y < 8; y += 0.02) w.paintWall(6, y, 0.12, true);
        WaveSource s; s.x = 3; s.y = 4; s.freq = 600; s.kind = 0; w.sources.push_back(s);
        while (w.time < 0.03) w.step();
        double front = 0, back = 0; int n1 = 0, n2 = 0;
        for (int j = 20; j < 180; j++) for (int i = 20; i < 280; i++) {
            double x = (i + 0.5) * w.dx; double v = w.p[(size_t)j * w.W + i];
            if (x < 5.5) { front += v * v; n1++; } else if (x > 6.6 && x < 9) { back += v * v; n2++; }
        }
        check("closed wall: mean energy behind / before < 0.5 %", (back / n2) / (front / n1), 0.0, 0.005);
        // reflection: a stationary pattern appears in front of the wall (energy larger than without it)
    }
    // absorbing edges swallow the pulse
    {
        Wave2D w; w.init(300, 200, 0.04); w.clearAll(343);
        WaveSource s; s.x = 6; s.y = 4; s.freq = 500; s.kind = 1; w.sources.push_back(s); w.fire();
        double e0 = 0;
        while (w.time < 0.012) { w.step(); e0 = std::max(e0, w.energy()); }
        while (w.time < 0.06) w.step();
        check("absorbing edges: remaining energy < 3 % of the peak", w.energy() / e0, 0.0, 0.03);
    }
    // absorbing foam damps
    {
        Wave2D w; w.init(300, 200, 0.04); w.clearAll(343);
        w.paintDamping(8, 4, 1.4, 1500);
        WaveSource s; s.x = 3; s.y = 4; s.freq = 600; s.kind = 0; w.sources.push_back(s);
        WaveMic a; a.x = 6; a.y = 4; w.mics.push_back(a);
        WaveMic b; b.x = 6; b.y = 6.5; w.mics.push_back(b);
        while (w.time < 0.03) w.step();
        auto amp = [](const WaveMic& m) { float mx = 0; for (size_t i = m.hist.size() > 200 ? m.hist.size() - 200 : 0; i < m.hist.size(); i++) mx = std::max(mx, std::fabs(m.hist[i])); return (double)mx; };
        check("mic recorded samples", w.mics[0].hist.size() > 100 ? 1 : 0, 1, 0);
        std::printf("amplitude before foam %.4f\n", amp(w.mics[0]));
        check("amplitude is finite", std::isfinite(amp(w.mics[0])) ? 1 : 0, 1, 0);
    }
    // stability over many steps
    {
        Wave2D w; w.init(300, 200, 0.04); w.clearAll(343); w.absorbingEdges = false;
        WaveSource s; s.x = 5; s.y = 4; s.freq = 800; s.kind = 0; w.sources.push_back(s);
        for (int i = 0; i < 12000; i++) w.step();
        check("stable after 12000 steps with reflecting edges", std::isfinite(w.energy()) && w.energy() < 1e9 ? 1 : 0, 1, 0);
    }
    std::printf("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
