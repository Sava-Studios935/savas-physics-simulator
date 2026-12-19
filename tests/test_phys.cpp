// Numeric validation of the physics engine against analytic results.
#include "phys/presets.h"
#include "phys/sim.h"
#include <cstdio>
#include <cmath>

using namespace phys;
static int fails = 0, total = 0;
static void check(const char* name, double got, double expect, double relTol, double absTol = 0) {
    total++;
    double err = std::fabs(got - expect);
    bool ok = err <= absTol + relTol * std::fabs(expect);
    if (!ok) fails++;
    std::printf("%-58s got %12.5f  expect %12.5f  %s\n", name, got, expect, ok ? "ok" : "**FAIL**");
}

static Scene rampScene(double angleDeg, double mu_s, double mu_k, bool ball, double mass = 100, double radius = 1.0, InertiaModel im = InertiaModel::SolidSphere) {
    Scene s;
    s.env = envPreset("Earth (vacuum)");
    s.add(makeFloor(-50));
    ObjectDesc ramp = makeRamp(angleDeg, 60, Vec2(40, 0));
    ramp.muStatic = ramp.muKinetic = 0;  // set via the body below (geometric mean of the pair!)
    ramp.muStatic = mu_s;
    ramp.muKinetic = mu_k;
    s.add(ramp);
    ObjectDesc o;
    if (ball) {
        o = makeBall(rampPoint(ramp, 55, radius + 0.0005), radius, mass);
        o.inertia = im;
    } else {
        o = makeBlock(Vec2(), 1.0, 1.0, mass);
        Vec2 d = rampDown(ramp);
        o.angle = std::atan2(d.y, d.x);
        o.pos = rampPoint(ramp, 55, 0.5005);
    }
    o.muStatic = mu_s;
    o.muKinetic = mu_k;
    o.restitution = 0;
    s.add(o);
    return s;
}

int main() {
    const double g = 9.81;
    // ---- 1. frictionless block on 45 deg
    {
        Scene s = rampScene(45, 0, 0, false, 10);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240 * 1; i++) sim.step();
        const BodyState* b = sim.state(3);
        Vec2 d = rampDown(s.objects[1]);
        double vAlong = b->vel.dot(d);
        check("frictionless 45deg: speed after 1 s", vAlong, g * std::sin(M_PI / 4), 0.01);
        check("frictionless 45deg: |N| = m g cos(theta)", b->f.normal.len(), 10 * g * std::cos(M_PI / 4), 0.01);
        check("frictionless 45deg: friction force", b->f.friction.len(), 0, 0, 0.5);
        check("frictionless 45deg: net force = m g sin(theta)", b->f.net.len(), 10 * g * std::sin(M_PI / 4), 0.02);
        check("F=ma consistency: |m*a_measured - F_net|", (b->measuredAccel * 10 - b->f.net).len(), 0, 0, 2.0);
    }
    // ---- 2. sliding with kinetic friction
    {
        double mu = 0.2;
        Scene s = rampScene(45, mu, mu, false, 10);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240 * 2; i++) sim.step();
        const BodyState* b = sim.state(3);
        Vec2 d = rampDown(s.objects[1]);
        double aExpect = g * (std::sin(M_PI / 4) - mu * std::cos(M_PI / 4));
        check("sliding mu=0.2 45deg: speed after 2 s", b->vel.dot(d), aExpect * 2, 0.02);
        check("sliding: kinetic friction = mu m g cos", b->f.friction.len(), mu * 10 * g * std::cos(M_PI / 4), 0.03);
        check("sliding: friction flagged kinetic", b->f.frictionStatic ? 1 : 0, 0, 0);
    }
    // ---- 3. rolling ball (solid sphere), enough friction
    {
        Scene s = rampScene(45, 1.5, 1.2, true, 100, 1.0);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240 * 2; i++) sim.step();
        const BodyState* b = sim.state(3);
        Vec2 d = rampDown(s.objects[1]);
        double aExpect = g * std::sin(M_PI / 4) / (1 + 0.4);
        check("rolling sphere 45deg: speed after 2 s (5/7 g sin)", b->vel.dot(d), aExpect * 2, 0.02);
        check("rolling: static friction = (2/7) m g sin", b->f.friction.len(), 100 * g * std::sin(M_PI / 4) * 0.4 / 1.4, 0.03);
        check("rolling: N = m g cos", b->f.normal.len(), 100 * g * std::cos(M_PI / 4), 0.02);
        check("rolling: friction flagged static", b->f.frictionStatic ? 1 : 0, 1, 0);
        check("rolling: omega = v/r (no slipping)", -b->angVel * 1.0, b->vel.dot(d), 0.03, 0.02);
    }
    // ---- 3b. rolling disk (2D circle)
    {
        Scene s = rampScene(30, 2, 2, true, 50, 0.5, InertiaModel::Disk);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240 * 2; i++) sim.step();
        const BodyState* b = sim.state(3);
        Vec2 d = rampDown(s.objects[1]);
        check("rolling disk 30deg: a = 2/3 g sin", b->vel.dot(d) / 2.0, 2.0 / 3.0 * g * std::sin(M_PI / 6), 0.02);
    }
    // ---- 4. block at rest (static friction holds)
    {
        Scene s = rampScene(30, 0.9, 0.7, false, 20);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240 * 3; i++) sim.step();
        const BodyState* b = sim.state(3);
        Vec2 d = rampDown(s.objects[1]);
        check("static: speed stays ~0", b->vel.len(), 0, 0, 0.02);
        check("static: N = m g cos30", b->f.normal.len(), 20 * g * std::cos(M_PI / 6), 0.01);
        check("static: f = m g sin30", b->f.friction.len(), 20 * g * std::sin(M_PI / 6), 0.02);
        check("static: friction flagged static", b->f.frictionStatic ? 1 : 0, 1, 0);
        check("static: net force ~ 0", b->f.net.len(), 0, 0, 1.5);
        (void)d;
    }
    // ---- 5. terminal velocity
    {
        Scene s;
        s.env = envPreset("Earth (still air)");
        s.add(makeFloor(-5000));
        ObjectDesc b = makeBall(Vec2(0, 0), 0.5, 10);
        b.dragCd = 0.47;
        s.add(b);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240 * 40; i++) sim.step();
        const BodyState* st = sim.state(2);
        double A = M_PI * 0.25;
        double vt = std::sqrt(2 * 10 * g / (1.225 * 0.47 * A));
        check("terminal velocity (drag = weight)", -st->vel.y, vt, 0.01);
        check("at terminal velocity: net force ~ 0", st->f.net.len(), 0, 0, 0.5);
    }
    // ---- 5b. wind: drag relative to moving air
    {
        Scene s;
        s.env = envPreset("Earth (still air)");
        s.env.g = 0;
        s.env.wind = Vec2(10, 0);
        ObjectDesc b = makeBall(Vec2(0, 0), 0.5, 1);
        s.add(b);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240 * 60; i++) sim.step();
        check("wind: body is blown to wind speed", sim.state(1)->vel.x, 10, 0.01);
    }
    // ---- 6. elastic bounce
    {
        Scene s;
        s.env = envPreset("Earth (vacuum)");
        ObjectDesc fl = makeFloor(0);
        fl.restitution = 1;
        s.add(fl);
        ObjectDesc b = makeBall(Vec2(0, 5.5), 0.5, 1);
        b.restitution = 1;
        b.muStatic = b.muKinetic = 0;
        s.add(b);
        Simulation sim;
        sim.load(s);
        double maxAfter = 0;
        bool bounced = false;
        for (int i = 0; i < 240 * 4; i++) {
            sim.step();
            const BodyState* st = sim.state(2);
            if (st->vel.y > 0) bounced = true;
            if (bounced) maxAfter = std::max(maxAfter, st->pos.y);
        }
        check("elastic bounce: rebound height (start 5.5)", maxAfter, 5.5, 0.03);
    }
    // ---- 7. determinism
    {
        Scene s = makeScenePreset(12);
        Simulation a, b;
        a.load(s);
        b.load(s);
        for (int i = 0; i < 240 * 3; i++) {
            a.step();
            b.step();
        }
        check("determinism: identical state hash", a.stateHash() == b.stateHash() ? 1 : 0, 1, 0);
        a.reset();
        for (int i = 0; i < 240 * 3; i++) a.step();
        check("determinism: reset reproduces the run", a.stateHash() == b.stateHash() ? 1 : 0, 1, 0);
    }
    // ---- 8. momentum in an elastic collision (zero g)
    {
        Scene s = makeScenePreset(7);
        Simulation sim;
        sim.load(s);
        Vec2 p0;
        double ke0 = 0;
        for (int id : sim.ids()) {
            const BodyState* st = sim.state(id);
            if (id == 1 || id == 2) {
                p0 += st->momentum;
                ke0 += st->keTrans;
            }
        }
        for (int i = 0; i < 240 * 6; i++) sim.step();
        Vec2 p1;
        double ke1 = 0;
        for (int id : {1, 2}) {
            p1 += sim.state(id)->momentum;
            ke1 += sim.state(id)->keTrans;
        }
        check("elastic collision: momentum conserved (x)", p1.x, p0.x, 0.01);
        check("elastic collision: kinetic energy conserved", ke1, ke0, 0.02);
        // inelastic pair: momentum conserved, KE lost
        Vec2 q;
        double ke2 = 0;
        for (int id : {3, 4}) {
            q += sim.state(id)->momentum;
            ke2 += sim.state(id)->keTrans;
        }
        check("inelastic collision: momentum conserved (x)", q.x, 8, 0.01);
        check("inelastic collision: both move together", sim.state(3)->vel.x - sim.state(4)->vel.x, 0, 0, 0.05);
        check("inelastic collision: v = 8/3", sim.state(3)->vel.x, 8.0 / 3.0, 0.02);
    }
    // ---- 9. wind against ball on ramp: equilibrium shifts
    {
        Scene s = makeScenePreset(3);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240 * 3; i++) sim.step();
        const BodyState* b = sim.state(3);
        std::printf("   ball on 60deg ramp w/ 25 m/s headwind after 3 s: v=(%.2f, %.2f) drag=(%.1f, %.1f) N\n", b->vel.x, b->vel.y, b->f.drag.x, b->f.drag.y);
        check("headwind: drag opposes motion (dot < 0)", b->f.drag.dot(b->vel) < 0 ? 1 : 0, 1, 0);
        check("force balance: |F_net - m*a_meas|", (b->f.net - b->measuredAccel * 100).len(), 0, 0, 25.0);
    }
    // ---- 10. scene round trip
    {
        Scene s = makeScenePreset(8);
        std::string t = sceneToText(s);
        Scene r;
        std::string err;
        bool ok = sceneFromText(r, t, &err);
        check("scene file round trip", ok && sceneToText(r) == t ? 1 : 0, 1, 0);
    }
    std::printf("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
