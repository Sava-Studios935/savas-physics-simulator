// Stress test: many bombs in a walled room. Checks nothing escapes through floor/walls, fragment cap holds, no NaN, and speed.
#include "phys/geom.h"
#include "phys/presets.h"
#include "phys/sim.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace phys;
static int fails = 0, total = 0;
static void checkTrue(const char* n, bool v) { total++; if (!v) fails++; std::printf("%-70s %s\n", n, v ? "ok" : "**FAIL**"); }

static double run(int bombs, bool selfCollide, int cap, int& maxFrag, bool& escaped, bool& nan) {
    simQuality() = SimQuality(); if (std::getenv("OLD")) simQuality().ccdAlways = true;
    simQuality().maxFragments = cap; simQuality().fragSelfCollide = selfCollide;
    Scene s; s.env = envPreset("Earth (still air)");
    s.add(makeFloor());
    // closed room: two thick walls and a ceiling (static blocks)
    for (double x : {-8.0, 8.0}) { ObjectDesc w = makeBlock(Vec2(x, 5), 1.0, 12.0, 1.0); w.type = BodyType::Static; s.add(w); }
    { ObjectDesc c = makeBlock(Vec2(0, 11), 18.0, 1.0, 1.0); c.type = BodyType::Static; s.add(c); }
    for (int i = 0; i < bombs; i++) {
        ObjectDesc b = makeBall(std::getenv("FLOOR") ? Vec2(-6 + 0.82 * (i % 15), 0.4005 + 0.8 * (i / 15)) : Vec2(-6 + 12.0 * (i % 10) / 9.0, 1.0 + 0.9 * (i / 10)), 0.4, 5.0);
        b.explosive = true; b.blastEnergy = 0.1 * kTNT; b.fuse = std::getenv("FLOOR") ? 0.5 : 0.5 + 0.02 * i; b.fragments = 14; b.fragKinetic = 0.5; b.blastShare = 0.2;
        s.add(b);
    }
    for (int i = 0; i < 12; i++) s.add(makeBlock(Vec2(-5 + i * 0.9, 0.4005), 0.8, 0.8, 8.0));
    Simulation sim; sim.load(s);
    maxFrag = 0; escaped = false; nan = false;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 240 * 6; i++) {
        sim.step();
        if (i % 12) continue;
        int nf = 0;
        for (int id : sim.ids()) {
            const BodyState* st = sim.state(id);
            if (!st || !st->dynamic) continue;
            if (id >= 1000000) nf++;
            if (!std::isfinite(st->pos.x) || !std::isfinite(st->pos.y)) nan = true;
            if (st->pos.y < -0.5 || st->pos.y > 11.5 || std::fabs(st->pos.x) > 8.5) { if (!escaped && std::getenv("DBG")) std::printf("escape id %d at %.2f %.2f v %.1f %.1f t=%.3f\n", id, st->pos.x, st->pos.y, st->vel.x, st->vel.y, sim.time()); escaped = true; }
        }
        maxFrag = std::max(maxFrag, nf);
    }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return ms / (240.0 * 6);
}

int main() {
    int mf; bool esc, nan;
    double a = run(30, false, 400, mf, esc, nan);
    std::printf("30 bombs, no self-collision, cap 400: %.3f ms/step, peak fragments %d\n", a, mf);
    checkTrue("30 bombs: nothing escaped the room", !esc);
    checkTrue("30 bombs: no NaN", !nan);
    checkTrue("30 bombs: fragment cap respected", mf <= 400);
    double b = run(30, true, 0, mf, esc, nan);
    std::printf("30 bombs, self-collision, unlimited: %.3f ms/step, peak fragments %d, escaped=%d\n", b, mf, (int)esc);
    checkTrue("self-collision mode is not faster than default (sanity)", b >= a * 0.5);
    double c = run(60, false, 400, mf, esc, nan);
    std::printf("60 bombs: %.3f ms/step, peak %d\n", c, mf);
    checkTrue("60 bombs: nothing escaped", !esc);
    checkTrue("60 bombs: step stays under 4 ms", c < 4.0);
    std::printf("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
