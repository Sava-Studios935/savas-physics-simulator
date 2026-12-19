// Circuit solver validation against textbook results.
#include "phys/circuit.h"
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
static int add(Scene& s, PartType t, double v, double v2 = 0) {
    CircuitPart p;
    p.type = t; p.value = v; p.value2 = v2;
    return s.addPart(p).id;
}
static void wire(Scene& s, int a, int ta, int b, int tb) { s.wires.push_back({a, ta, b, tb}); }

int main() {
    {   // series: 9 V, 3 + 6 ohm
        Scene s;
        int B = add(s, PartType::Battery, 9), R1 = add(s, PartType::Resistor, 3), R2 = add(s, PartType::Resistor, 6);
        wire(s, B, 1, R1, 0); wire(s, R1, 1, R2, 0); wire(s, R2, 1, B, 0);
        Circuit c; c.load(s);
        check("series: I = V / (R1+R2) = 1 A", c.state(R1)->i, 1.0, 1e-9);
        check("series: voltage across R1 = 3 V", std::fabs(c.state(R1)->v), 3.0, 1e-9);
        check("series: voltage across R2 = 6 V", std::fabs(c.state(R2)->v), 6.0, 1e-9);
        check("series: battery supplies 9 W", c.totalSourcePower(), 9.0, 1e-9);
        check("series: load power = source power", c.totalLoadPower(), c.totalSourcePower(), 1e-9);
        check("series: battery current positive", c.state(B)->i, 1.0, 1e-9);
    }
    {   // parallel 6 || 3 = 2 ohm on 12 V -> 6 A; branch currents 2 and 4
        Scene s;
        int B = add(s, PartType::Battery, 12), R1 = add(s, PartType::Resistor, 6), R2 = add(s, PartType::Resistor, 3);
        wire(s, B, 1, R1, 0); wire(s, B, 1, R2, 0); wire(s, R1, 1, B, 0); wire(s, R2, 1, B, 0);
        Circuit c; c.load(s);
        check("parallel: total current 6 A", c.state(B)->i, 6.0, 1e-9);
        check("parallel: branch 2 A", c.state(R1)->i, 2.0, 1e-9);
        check("parallel: branch 4 A", c.state(R2)->i, 4.0, 1e-9);
        check("parallel: Kirchhoff current law", c.state(R1)->i + c.state(R2)->i - c.state(B)->i, 0.0, 0, 1e-9);
    }
    {   // internal resistance: 10 V, r = 2, load 8 -> I = 1 A, terminal voltage 8 V
        Scene s;
        int B = add(s, PartType::Battery, 10, 2), R = add(s, PartType::Resistor, 8);
        wire(s, B, 1, R, 0); wire(s, R, 1, B, 0);
        Circuit c; c.load(s);
        check("internal resistance: I = E / (R + r)", c.state(R)->i, 1.0, 1e-9);
        check("internal resistance: terminal voltage", std::fabs(c.state(R)->v), 8.0, 1e-9);
    }
    {   // voltage divider with a switch and a voltmeter
        Scene s;
        int B = add(s, PartType::Battery, 10), R1 = add(s, PartType::Resistor, 1000), R2 = add(s, PartType::Resistor, 3000);
        int SW = add(s, PartType::Switch, 0), V = add(s, PartType::Voltmeter, 0);
        wire(s, B, 1, SW, 0); wire(s, SW, 1, R1, 0); wire(s, R1, 1, R2, 0); wire(s, R2, 1, B, 0);
        wire(s, V, 0, R1, 1); wire(s, V, 1, B, 0);
        Circuit c; c.load(s);
        check("divider: voltmeter reads 7.5 V across R2", std::fabs(c.state(V)->v), 7.5, 1e-5);
        s.parts[3].closed = false;
        c.updateParams(s); c.step(1.0 / 240);
        check("open switch: no current", c.state(R1)->i, 0.0, 0, 1e-9);
    }
    {   // RC charging: V(t) = E (1 - exp(-t/RC)), R = 1000, C = 1 mF -> tau = 1 s
        Scene s;
        int B = add(s, PartType::Battery, 5), R = add(s, PartType::Resistor, 1000), C = add(s, PartType::Capacitor, 1e-3);
        wire(s, B, 1, R, 0); wire(s, R, 1, C, 1); wire(s, C, 0, B, 0);
        Circuit c; c.load(s);
        double dt = 1.0 / 240;
        for (int i = 0; i < 240; i++) c.step(dt);
        check("RC: V(1 tau) = E (1 - 1/e)", c.state(C)->v, 5 * (1 - std::exp(-1.0)), 5e-3);
        for (int i = 0; i < 240 * 4; i++) c.step(dt);
        check("RC: V(5 tau) -> E", c.state(C)->v, 5 * (1 - std::exp(-5.0)), 2e-3);
        check("RC: energy 1/2 C V^2", c.state(C)->energy, 0.5 * 1e-3 * c.state(C)->v * c.state(C)->v, 1e-9);
    }
    {   // RC discharge from 10 V through 2 kohm, C = 500 uF -> tau = 1 s
        Scene s;
        int R = add(s, PartType::Resistor, 2000), C = add(s, PartType::Capacitor, 5e-4, 10.0);
        wire(s, R, 1, C, 1); wire(s, C, 0, R, 0);
        Circuit c; c.load(s);
        for (int i = 0; i < 240; i++) c.step(1.0 / 240);
        check("RC discharge: V(tau) = V0 / e", c.state(C)->v, 10 * std::exp(-1.0), 5e-3);
    }
    {   // bulb: 12 V on 24 ohm = 6 W, rated 6 W -> brightness 1; overdriven bulb blows
        Scene s;
        int B = add(s, PartType::Battery, 12), L = add(s, PartType::Bulb, 24, 6);
        wire(s, B, 1, L, 0); wire(s, L, 1, B, 0);
        Circuit c; c.load(s);
        check("bulb: power 6 W", c.state(L)->power, 6.0, 1e-9);
        check("bulb: brightness 1", c.state(L)->brightness, 1.0, 1e-9);
        s.parts[0].value = 40;
        c.updateParams(s); c.step(1.0 / 240); c.step(1.0 / 240);
        check("bulb: burns out when overdriven", c.state(L)->burned ? 1 : 0, 1, 0);
        check("bulb: no current once blown", std::fabs(c.state(L)->i), 0.0, 0, 1e-6);
    }
    {   // silicon diode, forward biased: 5 V, 430 ohm -> about 10 mA, drop about 0.7 V
        Scene s;
        int B = add(s, PartType::Battery, 5), R = add(s, PartType::Resistor, 430), D = add(s, PartType::Diode, 0.7);
        wire(s, B, 1, R, 0); wire(s, R, 1, D, 0); wire(s, D, 1, B, 0);
        Circuit c; c.load(s);
        check("diode forward: current ~ 10 mA", c.state(D)->i, 0.01, 0.06);
        check("diode forward: drop ~ 0.7 V", std::fabs(c.state(D)->v), 0.7, 0.05);
        check("diode forward: KVL (V_R + V_D = 5)", std::fabs(c.state(R)->v) + std::fabs(c.state(D)->v), 5.0, 1e-6);
    }
    {   // reversed diode blocks
        Scene s;
        int B = add(s, PartType::Battery, 5), R = add(s, PartType::Resistor, 430), D = add(s, PartType::Diode, 0.7);
        wire(s, B, 1, R, 0); wire(s, R, 1, D, 1); wire(s, D, 0, B, 0);
        Circuit c; c.load(s);
        check("diode reverse: no current", std::fabs(c.state(R)->i), 0.0, 0, 1e-9);
    }
    {   // LED with a proper series resistor lights; without one it burns out
        Scene s;
        int B = add(s, PartType::Battery, 9), R = add(s, PartType::Resistor, 470), D = add(s, PartType::LED, 2.0, 0.05);
        wire(s, B, 1, R, 0); wire(s, R, 1, D, 0); wire(s, D, 1, B, 0);
        Circuit c; c.load(s);
        check("LED: current ~ (9-2)/470 = 14.9 mA", c.state(D)->i, 7.0 / 470, 0.06);
        check("LED: not burnt with 470 ohm", c.state(D)->burned ? 1 : 0, 0, 0);
        s.parts[1].value = 100;
        c.updateParams(s); c.step(1.0 / 240);
        check("LED: burnt with 100 ohm (70 mA > 50 mA)", c.state(D)->burned ? 1 : 0, 1, 0);
    }
    {   // RL rise: 10 V, 10 ohm, 1 H -> tau = 0.1 s
        Scene s;
        int B = add(s, PartType::Battery, 10), R = add(s, PartType::Resistor, 10), L = add(s, PartType::Inductor, 1.0, 0.0);
        wire(s, B, 1, R, 0); wire(s, R, 1, L, 0); wire(s, L, 1, B, 0);
        Circuit c; c.load(s);
        check("RL: I(0) = 0", std::fabs(c.state(L)->i), 0.0, 0, 1e-6);
        for (int i = 0; i < 24; i++) c.step(1.0 / 240);
        check("RL: I(tau) = (1 - 1/e) A", c.state(L)->i, 1 - std::exp(-1.0), 0.03);
        for (int i = 0; i < 240; i++) c.step(1.0 / 240);
        check("RL: final current 1 A", c.state(L)->i, 1.0, 1e-3);
        check("RL: energy 1/2 L I^2", c.state(L)->energy, 0.5 * c.state(L)->i * c.state(L)->i, 1e-6);
    }
    {   // AC source 10 V amplitude, 1 Hz, 10 ohm: peak 1 A, mean power V^2/(2R) = 5 W
        Scene s;
        int A = add(s, PartType::ACSource, 10, 1.0), R = add(s, PartType::Resistor, 10);
        wire(s, A, 1, R, 0); wire(s, R, 1, A, 0);
        Circuit c; c.load(s);
        double pm = 0, peak = 0;
        for (int i = 0; i < 240; i++) { c.step(1.0 / 240); pm += c.state(R)->power / 240; peak = std::max(peak, std::fabs(c.state(R)->i)); }
        check("AC: mean power = V0^2 / 2R", pm, 5.0, 0.02);
        check("AC: peak current = V0 / R", peak, 1.0, 0.02);
    }
    {   // AC through an inductor: |Z| = 2 pi f L; 10 V, 50 Hz, 0.1 H -> Z = 31.4 ohm, I_peak = 0.318 A
        Scene s;
        int A = add(s, PartType::ACSource, 10, 50.0), L = add(s, PartType::Inductor, 0.1, 0.0);
        wire(s, A, 1, L, 0); wire(s, L, 1, A, 0);
        Circuit c; c.load(s);
        double mx = -1e9, mn = 1e9;
        for (int i = 0; i < 480; i++) { c.step(1.0 / 240); if (i > 240) { mx = std::max(mx, c.state(L)->i); mn = std::min(mn, c.state(L)->i); } }
        double peak = 0.5 * (mx - mn);   // the start-up transient only adds a DC offset (no resistance to damp it)
        check("AC inductor: I_peak = V0 / (2 pi f L)", peak, 10 / (2 * 3.14159265 * 50 * 0.1), 0.05);
    }
    {   // current source 2 mA into 1 kohm -> 2 V
        Scene s;
        int I = add(s, PartType::CurrentSource, 0.002), R = add(s, PartType::Resistor, 1000);
        wire(s, I, 1, R, 0); wire(s, R, 1, I, 0);
        Circuit c; c.load(s);
        check("current source: V = I R = 2 V", std::fabs(c.state(R)->v), 2.0, 1e-6);
    }
    {   // fuse 1 A in a 10 V / 5 ohm circuit blows; rheostat sets current
        Scene s;
        int B = add(s, PartType::Battery, 10), R = add(s, PartType::Resistor, 5), F = add(s, PartType::Fuse, 1.0);
        wire(s, B, 1, F, 0); wire(s, F, 1, R, 0); wire(s, R, 1, B, 0);
        Circuit c; c.load(s); c.step(1.0 / 240);
        check("fuse: blows above its rating", c.state(F)->burned ? 1 : 0, 1, 0);
        c.step(1.0 / 240);
        check("fuse: circuit open afterwards", std::fabs(c.state(R)->i), 0.0, 0, 1e-6);
        Scene s2;
        int B2 = add(s2, PartType::Battery, 10), H = add(s2, PartType::Rheostat, 100, 0.25);
        wire(s2, B2, 1, H, 0); wire(s2, H, 1, B2, 0);
        Circuit c2; c2.load(s2);
        check("rheostat: R = 25 ohm -> 0.4 A", std::fabs(c2.state(H)->i), 0.4, 1e-6);
    }
    std::printf("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
