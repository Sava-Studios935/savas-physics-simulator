// Validation of the extended physics: relativity, mutual gravity, buoyancy, joints, explosions, shapes.
#include "phys/geom.h"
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
    std::printf("%-62s got %14.6g  expect %14.6g  %s\n", name, got, expect, ok ? "ok" : "**FAIL**");
}
static void checkTrue(const char* name, bool v) { check(name, v ? 1 : 0, 1, 0); }

static Scene space() {
    Scene s;
    s.env = envPreset("Earth (vacuum)");
    s.env.g = 0;
    return s;
}

int main() {
    const double g = 9.81, PI = 3.14159265358979323846;
    // ---- 1. relativistic force law: p = gamma m v, p = F t
    {
        Scene s = space();
        ObjectDesc b = makeBall(Vec2(0, 0), 0.5, 1.0);
        b.force = Vec2(1e9, 0);
        s.add(b);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240; i++) sim.step();           // t = 1 s, p = 1e9
        double p = 1e9, m = 1;
        double vexp = p / std::sqrt(m * m + p * p / (kC * kC));
        const BodyState* st = sim.state(1);
        check("relativity: v(1 s) under constant force", st->vel.x, vexp, 1e-4);
        check("relativity: v < c", st->vel.x < kC ? 1 : 0, 1, 0);
        check("relativity: momentum = F t", st->momentum.x, p, 1e-3);
        double gam = 1 / std::sqrt(1 - vexp * vexp / (kC * kC));
        check("relativity: kinetic energy (gamma-1) m c^2", st->keTrans, (gam - 1) * m * kC * kC, 2e-3);
        check("relativity: gamma reported", st->gamma, gam, 1e-3);
    }
    {
        Scene s = space();
        ObjectDesc b = makeBall(Vec2(0, 0), 0.5, 1.0);
        b.force = Vec2(1e18, 0);
        s.add(b);
        Simulation sim;
        sim.load(s);
        double vmax = 0;
        for (int i = 0; i < 2400; i++) { sim.step(); vmax = std::max(vmax, sim.state(1)->vel.len()); }
        checkTrue("relativity: enormous force never reaches c", vmax < kC);
        check("relativity: ... but gets very close", vmax / kC, 1.0, 1e-6);
    }
    {
        Scene s = space();
        ObjectDesc b = makeBall(Vec2(0, 0), 0.5, 1.0);
        b.vel = Vec2(4e8, 0);   // faster than light: must be rejected/clamped
        s.add(b);
        Simulation sim;
        sim.load(s);
        checkTrue("speed limit: initial v >= c is clamped below c", sim.state(1)->vel.len() < kC);
    }
    {
        // slow bodies: identical to Newton
        Scene s = space();
        ObjectDesc b = makeBall(Vec2(0, 0), 0.5, 2.0);
        b.force = Vec2(10, 0);
        s.add(b);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240; i++) sim.step();
        check("Newtonian limit: v = F t / m", sim.state(1)->vel.x, 5.0, 1e-5);
    }
    // ---- 2. mutual gravity
    {
        Scene s = space();
        s.env.mutualGravity = true;
        ObjectDesc big = makeBall(Vec2(0, 0), 0.5, 1e10);
        big.type = BodyType::Static;
        s.add(big);
        ObjectDesc small = makeBall(Vec2(2, 0), 0.5, 1.0);
        s.add(small);
        Simulation sim;
        sim.load(s);
        sim.step();
        double expect = kG * 1e10 * 1.0 / 4.0;
        check("mutual gravity: force G M m / r^2 (10^10 kg, 2 m)", sim.state(2)->f.gravity.len(), expect, 1e-6);
        checkTrue("mutual gravity: attracts toward the heavy body", sim.state(2)->f.gravity.x < 0);
        // free fall time from rest, short interval: x = x0 - a t^2/2 (a changes little)
        for (int i = 0; i < 239; i++) sim.step();
        double a = expect;
        check("mutual gravity: displacement after 1 s", 2 - sim.state(2)->pos.x, 0.5 * a * 1.0, 0.02);
    }
    {
        // two free bodies: momentum conserved, they approach each other
        Scene s = space();
        s.env.mutualGravity = true;
        s.add(makeBall(Vec2(-3, 0), 0.3, 1e9));
        s.add(makeBall(Vec2(3, 0), 0.3, 3e9));
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 2400; i++) sim.step();
        Vec2 p = sim.state(1)->momentum + sim.state(2)->momentum;
        check("mutual gravity: total momentum stays 0 (rel. to 1e9*v)", p.len() / (1e9 * std::fabs(sim.state(1)->vel.x)), 0, 0, 1e-5);
        checkTrue("mutual gravity: bodies moved toward each other", sim.state(1)->pos.x > -3 && sim.state(2)->pos.x < 3);
    }
    // ---- 3. buoyancy
    {
        Scene s;
        s.env = envPreset("Earth (vacuum)");
        s.env.fluidDensity = 1000;
        s.env.fluidLevel = 10;
        ObjectDesc b = makeBall(Vec2(0, 0), 0.5, 10.0);
        s.add(b);
        Simulation sim;
        sim.load(s);
        sim.step();
        check("buoyancy: fully submerged ball, F = rho g A", sim.state(1)->f.buoyancy.y, 1000 * g * PI * 0.25, 1e-4);
    }
    {
        Scene s;
        s.env = envPreset("Earth (vacuum)");
        s.env.fluidDensity = 1000;
        s.env.fluidLevel = 0;
        s.env.linearDrag = 800;
        ObjectDesc b = makeBlock(Vec2(0, 0.4), 1.0, 1.0, 500.0);   // floats with half of it under water
        b.dragCd = 1.0;
        s.add(b);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240 * 20; i++) sim.step();
        check("buoyancy: block of 500 kg/m^2 floats, centre at y = 0", sim.state(1)->pos.y, 0.0, 0, 0.01);
        check("buoyancy: floating block is at rest", sim.state(1)->vel.len(), 0, 0, 0.01);
    }
    // ---- 4. joints
    {   // rigid rod pendulum
        Scene s;
        s.env = envPreset("Earth (vacuum)");
        ObjectDesc bob = makeBall(Vec2(2, 5), 0.2, 1.0);
        s.add(bob);
        JointDesc j;
        j.type = JointType::Rod;
        j.a = -1; j.anchorA = Vec2(0, 5);
        j.b = 1; j.anchorB = Vec2(0, 0);
        s.addJoint(j);
        Simulation sim;
        sim.load(s);
        double e0 = sim.state(1)->keTrans + sim.state(1)->pe;
        double dmax = 0, emax = 0;
        for (int i = 0; i < 240 * 3; i++) {
            sim.step();
            const BodyState* st = sim.state(1);
            dmax = std::max(dmax, std::fabs((st->pos - Vec2(0, 5)).len() - 2.0));
            emax = std::max(emax, std::fabs(st->keTrans + st->pe - e0));
        }
        check("rod pendulum: length constant", dmax, 0, 0, 0.01);
        check("rod pendulum: energy loss over 3 s < 5% of swing energy (numerical damping)", emax, 0, 0, 1.0);
    }
    {   // rope tension at the bottom of the swing = m g (3 - 2 cos(theta0)) with theta0 = 90 deg
        Scene s;
        s.env = envPreset("Earth (vacuum)");
        s.add(makeBall(Vec2(2, 5), 0.1, 1.0));
        JointDesc j;
        j.type = JointType::Rope;
        j.a = -1; j.anchorA = Vec2(0, 5);
        j.b = 1; j.anchorB = Vec2(0, 0);
        s.addJoint(j);
        Simulation sim;
        sim.load(s);
        double period4 = 0;
        double best = 0;
        for (int i = 0; i < 240 * 2; i++) {
            sim.step();
            if (std::fabs(sim.state(1)->pos.x) < 0.05) {
                auto jv = sim.jointViews();
                best = jv[0].tension;
                period4 = sim.time();
                break;
            }
        }
        check("rope pendulum: tension at the bottom = 3 m g", best, 3 * g, 0.06);
        checkTrue("rope pendulum: bottom reached in about T/4", period4 > 0.8 && period4 < 1.2);
    }
    {   // spring: hanging mass settles at extension m g / k
        Scene s;
        s.env = envPreset("Earth (vacuum)");
        s.add(makeBall(Vec2(0, 4), 0.1, 1.0));
        JointDesc j;
        j.type = JointType::Spring;
        j.a = -1; j.anchorA = Vec2(0, 6);
        j.b = 1; j.anchorB = Vec2(0, 0);
        j.length = 2.0; j.stiffness = 100; j.damping = 8;
        s.addJoint(j);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240 * 8; i++) sim.step();
        check("spring: static extension m g / k", 6 - sim.state(1)->pos.y - 2.0, g / 100.0, 0.03);
    }
    {   // Atwood machine
        Scene s;
        s.env = envPreset("Earth (vacuum)");
        s.add(makeBall(Vec2(-1, 3), 0.15, 2.0));
        s.add(makeBall(Vec2(1, 3), 0.15, 1.0));
        JointDesc j;
        j.type = JointType::Pulley;
        j.a = 1; j.anchorA = Vec2(0, 0);
        j.b = 2; j.anchorB = Vec2(0, 0);
        j.groundA = Vec2(-1, 8); j.groundB = Vec2(1, 8);
        j.ratio = 1;
        s.addJoint(j);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 120; i++) sim.step();
        double a = 2 * (3 - sim.state(1)->pos.y) / (0.5 * 0.5);
        check("Atwood machine: a = (m1-m2) g / (m1+m2)", a, 1.0 / 3.0 * g, 0.04);
        auto jv = sim.jointViews();
        (void)jv;
    }
    {   // seesaw: torques balanced -> stays level; torque terms about the pivot sum to ~0
        Scene s;
        s.env = envPreset("Earth (vacuum)");
        ObjectDesc plank = makeBlock(Vec2(0, 1.0), 6.0, 0.2, 10.0);
        plank.name = "plank";
        s.add(plank);   // id 1
        ObjectDesc A = makeBlock(Vec2(1.0, 1.3005), 0.4, 0.4, 5.0);   // 5 kg at +1 m
        s.add(A);
        ObjectDesc B = makeBlock(Vec2(-0.5, 1.3005), 0.4, 0.4, 10.0);  // 10 kg at -0.5 m
        s.add(B);
        JointDesc j;
        j.type = JointType::Pivot;
        j.a = -1; j.anchorA = Vec2(0, 1.0);
        j.b = 1; j.anchorB = Vec2(0, 0);
        s.addJoint(j);
        Simulation sim;
        sim.load(s);
        double maxAng = 0;
        for (int i = 0; i < 240 * 4; i++) { sim.step(); if (i > 240) maxAng = std::max(maxAng, std::fabs(sim.state(1)->angle)); }
        check("seesaw: balanced (5 kg x 1 m = 10 kg x 0.5 m) stays level", maxAng * 180 / PI, 0, 0, 1.5);
        auto terms = sim.torqueTerms(1, Vec2(0, 1.0));
        double tsum = 0;
        for (auto& t : terms) tsum += t.torque;
        check("seesaw: sum of torques about the pivot = 0", tsum, 0, 0, 3.0);
    }
    {   // unbalanced seesaw tilts to the heavy side
        Scene s;
        s.env = envPreset("Earth (vacuum)");
        ObjectDesc plank = makeBlock(Vec2(0, 1.0), 6.0, 0.2, 10.0);
        s.add(plank);
        s.add(makeBlock(Vec2(2.0, 1.4), 0.4, 0.4, 20.0));
        JointDesc j;
        j.type = JointType::Pivot;
        j.a = -1; j.anchorA = Vec2(0, 1.0);
        j.b = 1; j.anchorB = Vec2(0, 0);
        s.addJoint(j);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240; i++) sim.step();
        checkTrue("seesaw: heavy end goes down (angle < 0)", sim.state(1)->angle < -0.05);
    }
    // ---- 5. explosions
    {
        Scene s = space();
        ObjectDesc b = makeBlock(Vec2(0, 0), 1.0, 1.0, 10.0);
        b.explosive = true; b.blastEnergy = 1e5; b.fuse = 0.5; b.fragments = 8; b.fragKinetic = 0.5; b.blastShare = 0.0;
        b.vel = Vec2(3, 0);
        s.add(b);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240; i++) sim.step();   // 1 s
        auto ids = sim.ids();
        check("explosion: body replaced by 8 fragments", (double)ids.size(), 8, 0);
        double ke = 0;
        Vec2 p;
        for (int id : ids) { const BodyState* st = sim.state(id); ke += st->keTrans; p += st->momentum; }
        check("explosion: momentum conserved", p.x, 30.0, 1e-4);
        check("explosion: kinetic energy = KE0 + 50 kJ", ke, 0.5 * 10 * 9 + 5e4, 2e-3);
        const auto& ev = sim.explosions();
        checkTrue("explosion: event recorded", ev.size() == 1);
        check("explosion: energy budget closes", ev[0].fragKinetic + ev[0].blast + ev[0].heat, 1e5, 1e-12);
        check("explosion: heat = 50 kJ", ev[0].heat, 5e4, 1e-9);
    }
    {
        Scene s = space();
        ObjectDesc b = makeBall(Vec2(0, 0), 0.4, 5.0);
        b.explosive = true; b.blastEnergy = 2e4; b.fuse = 0.0; b.fragments = 6; b.fragKinetic = 0.3; b.blastShare = 0.4;
        s.add(b);
        ObjectDesc t = makeBlock(Vec2(3, 0), 1, 1, 20.0);
        s.add(t);
        Simulation sim;
        sim.load(s);
        double ke0 = sim.totalKinetic();
        sim.step();
        const auto& ev = sim.explosions();
        checkTrue("blast: event recorded", ev.size() == 1);
        double dke = sim.totalKinetic() - ke0;
        check("blast: kinetic energy gained = fragments + blast", dke, ev[0].fragKinetic + ev[0].blast, 5e-3);
        checkTrue("blast: the neighbour is pushed away", sim.state(2)->vel.x > 0.1);
        check("blast: energy budget closes", ev[0].fragKinetic + ev[0].blast + ev[0].heat, 2e4, 1e-12);
    }
    // ---- 6. shapes and geometry
    {
        ObjectDesc o;
        o.shape = ShapeType::Sector; o.radius = 2; o.sweepDeg = 120; o.mass = 3;
        check("sector: area = R^2 alpha / 2", shapeArea(o), 0.5 * 4 * (120 * PI / 180), 0.01);
        o.shape = ShapeType::Capsule; o.width = 4; o.height = 1;
        check("capsule: area", shapeArea(o), PI * 0.25 + 3 * 1, 0.01);
        o.shape = ShapeType::Ellipse; o.width = 4; o.height = 2;
        check("ellipse: area = pi a b", shapeArea(o), PI * 2 * 1, 0.01);
        check("ellipse: I = m (a^2+b^2)/4", momentOfInertia(o) / o.mass, (4 + 1) / 4.0, 0.01);
        o.shape = ShapeType::Star; o.radius = 1; o.sides = 5; o.innerRatio = 0.5;
        auto pcs = collisionPieces(o);
        double sum = 0; bool allConvex = true;
        for (auto& p : pcs) { sum += std::fabs(polyArea(p)); allConvex = allConvex && isConvex(p); }
        check("star: convex pieces cover the area", sum, shapeArea(o), 1e-9);
        checkTrue("star: all pieces convex", allConvex && pcs.size() >= 3);
    }
    {   // freehand L-shape
        ObjectDesc o;
        o.shape = ShapeType::Freehand;
        o.points = {{0, 0}, {3, 0}, {3, 1}, {1, 1}, {1, 3}, {0, 3}};
        o.mass = 5;
        check("freehand L: area", shapeArea(o), 5.0, 1e-9);
        auto pcs = collisionPieces(o);
        double sum = 0; bool allConvex = true;
        for (auto& p : pcs) { sum += std::fabs(polyArea(p)); allConvex = allConvex && isConvex(p); }
        check("freehand L: decomposition area", sum, 5.0, 1e-9);
        checkTrue("freehand L: pieces convex", allConvex);
        // I about the centroid of an L made of 3x1 and 1x2 rectangles (mass 5, area 5)
        // compute independently by splitting into two rectangles
        double A1 = 3, A2 = 2;
        Vec2 c1(1.5, 0.5), c2(0.5, 2.0), cc = (c1 * A1 + c2 * A2) / 5.0;
        double J1 = (3 * 3 + 1 * 1) / 12.0 * A1 + A1 * (c1 - cc).len2();
        double J2 = (1 * 1 + 2 * 2) / 12.0 * A2 + A2 * (c2 - cc).len2();
        check("freehand L: moment of inertia", momentOfInertia(o), 5.0 * (J1 + J2) / 5.0, 1e-9);
        // simulate: lands on the floor and settles
        Scene s;
        s.env = envPreset("Earth (vacuum)");
        s.add(makeFloor(0));
        o.pos = Vec2(0, 3);
        o.muStatic = o.muKinetic = 0.6;
        o.restitution = 0.1;
        s.add(o);
        Simulation sim;
        sim.load(s);
        for (int i = 0; i < 240 * 6; i++) sim.step();
        const BodyState* st = sim.state(2);
        checkTrue("freehand L: comes to rest on the floor", st->vel.len() < 0.05 && std::isfinite(st->pos.y) && st->pos.y < 1.5);
    }
    // ---- 7. file round trip
    {
        Scene s;
        s.env = envPreset("Earth (vacuum)");
        s.env.mutualGravity = true; s.env.fluidDensity = 1000; s.env.fluidLevel = -2;
        ObjectDesc o = makeBlock(Vec2(1, 2), 1, 1, 3);
        o.shape = ShapeType::Sector; o.sweepDeg = 77; o.explosive = true; o.fuse = 1.5; o.fragments = 9;
        s.add(o);
        s.add(makeBall(Vec2(0, 5), 0.3, 1));
        JointDesc j; j.type = JointType::Spring; j.a = 1; j.b = 2; j.stiffness = 321; j.length = 2.5;
        s.addJoint(j);
        CircuitPart p; p.type = PartType::Battery; p.value = 9; p.pos = Vec2(1, 1);
        s.addPart(p);
        CircuitPart p2; p2.type = PartType::Bulb; p2.value = 12; p2.name = "lamp 1";
        s.addPart(p2);
        s.wires.push_back({1, 1, 2, 0});
        std::string t = sceneToText(s);
        Scene r;
        checkTrue("file: parse", sceneFromText(r, t));
        checkTrue("file: round trip is stable", sceneToText(r) == t);
        checkTrue("file: shape params kept", r.objects[0].shape == ShapeType::Sector && std::fabs(r.objects[0].sweepDeg - 77) < 1e-12 && r.objects[0].explosive);
        checkTrue("file: joint kept", r.joints.size() == 1 && r.joints[0].type == JointType::Spring && std::fabs(r.joints[0].stiffness - 321) < 1e-12);
        checkTrue("file: circuit kept", r.parts.size() == 2 && r.wires.size() == 1 && r.parts[1].name == "lamp 1");
        Scene legacy;
        checkTrue("file: legacy header still opens", sceneFromText(legacy, "fizlab-scene 1\nname=\"x\"\n"));
        Scene fast;
        checkTrue("file: v >= c in a file is clamped", sceneFromText(fast, "sps-scene 2\nobject id=1 shape=circle radius=1 mass=1 vx=5e8 vy=0\n") && fast.objects[0].vel.len() < kC);
    }
    std::printf("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
