#include "presets.h"
#include <cmath>

namespace phys {

static const double PI = 3.14159265358979323846;
static Color4 rgb(float r, float g, float b) { Color4 c; c.r = r; c.g = g; c.b = b; c.a = 1; return c; }
static const Color4 kStatic = rgb(0.38f, 0.42f, 0.50f);

// ----------------------------------------------------------------- environments
std::vector<std::string> envPresetNames() {
    return {"Earth (vacuum)",       "Earth (still air)",      "Earth (breeze 5 m/s)",    "Earth (strong wind 20 m/s)",
            "Earth (storm 40 m/s)", "Moon",                   "Mars",                    "Jupiter",
            "Venus (dense air)",    "Space (zero gravity)",   "Underwater (no buoyancy)", "Ice (very low friction)",
            "Sticky surfaces",      "Sun surface",            "Neutron star surface",    "Everest summit",
            "Titan",                "Saturn",                 "Pool (water below y = 0)", "Deep sea (fully submerged)",
            "Deep space (mutual gravity)", "Custom"};
}

Environment envPreset(const std::string& name) {
    Environment e;
    e.presetName = name;
    e.g = 9.81;
    e.gDirDeg = -90;
    e.airDensity = 0;
    if (name == "Earth (vacuum)") {
    } else if (name == "Earth (still air)") {
        e.airDensity = 1.225;
    } else if (name == "Earth (breeze 5 m/s)") {
        e.airDensity = 1.225;
        e.wind = Vec2(-5, 0);
    } else if (name == "Earth (strong wind 20 m/s)") {
        e.airDensity = 1.225;
        e.wind = Vec2(-20, 0);
    } else if (name == "Earth (storm 40 m/s)") {
        e.airDensity = 1.225;
        e.wind = Vec2(-40, 0);
    } else if (name == "Moon") {
        e.g = 1.62;
    } else if (name == "Mars") {
        e.g = 3.71;
        e.airDensity = 0.020;
    } else if (name == "Jupiter") {
        e.g = 24.79;
    } else if (name == "Venus (dense air)") {
        e.g = 8.87;
        e.airDensity = 65;
    } else if (name == "Space (zero gravity)") {
        e.g = 0;
    } else if (name == "Underwater (no buoyancy)") {
        e.airDensity = 1000;
    } else if (name == "Ice (very low friction)") {
        e.frictionScale = 0.05;
    } else if (name == "Sticky surfaces") {
        e.frictionScale = 2.0;
    } else if (name == "Sun surface") {
        e.g = 274.0;
        e.airDensity = 2.0e-4;
    } else if (name == "Neutron star surface") {
        e.g = 1.3e12;       // about 1.4 solar masses within 12 km; relativity matters here
    } else if (name == "Everest summit") {
        e.g = 9.77;
        e.airDensity = 0.43;
    } else if (name == "Titan") {
        e.g = 1.35;
        e.airDensity = 5.3;
    } else if (name == "Saturn") {
        e.g = 10.44;
    } else if (name == "Pool (water below y = 0)") {
        e.airDensity = 1.225;
        e.fluidDensity = 1000;
        e.fluidViscosity = 0.001; e.fluidKind = 1;
        e.fluidLevel = 0;
    } else if (name == "Deep sea (fully submerged)") {
        e.airDensity = 0;
        e.fluidDensity = 1025;
        e.fluidViscosity = 0.00108; e.fluidKind = 2;
        e.fluidLevel = 1.0e6;
    } else if (name == "Deep space (mutual gravity)") {
        e.g = 0;
        e.mutualGravity = true;
    }
    return e;
}

// ----------------------------------------------------------------- builders
ObjectDesc makeBall(Vec2 pos, double radius, double mass, Color4 c) {
    ObjectDesc o;
    o.name = "Ball";
    o.shape = ShapeType::Circle;
    o.radius = radius;
    o.pos = pos;
    o.mass = mass;
    o.color = c.r == 0.4f && c.g == 0.6f ? rgb(0.95f, 0.45f, 0.25f) : c;
    o.muStatic = 0.5;
    o.muKinetic = 0.4;
    o.restitution = 0.3;
    o.dragCd = 0.47;
    o.inertia = InertiaModel::SolidSphere;
    return o;
}
ObjectDesc makeBlock(Vec2 pos, double w, double h, double mass, Color4 c) {
    ObjectDesc o;
    o.name = "Block";
    o.shape = ShapeType::Box;
    o.width = w;
    o.height = h;
    o.pos = pos;
    o.mass = mass;
    o.color = c.r == 0.4f && c.g == 0.6f ? rgb(0.30f, 0.65f, 0.95f) : c;
    o.muStatic = 0.5;
    o.muKinetic = 0.4;
    o.restitution = 0.1;
    o.dragCd = 1.05;
    return o;
}
ObjectDesc makeFloor(double y, double halfWidth, double thickness) {
    ObjectDesc o;
    o.name = "Floor";
    o.type = BodyType::Static;
    o.shape = ShapeType::Box;
    o.width = halfWidth * 2;
    o.height = thickness;
    o.pos = Vec2(0, y - thickness / 2);
    o.mass = 0;
    o.color = kStatic;
    o.muStatic = 0.6;
    o.muKinetic = 0.5;
    o.restitution = 0.2;
    return o;
}
ObjectDesc makeRamp(double angleDeg, double hyp, Vec2 bottom, bool risesToRight) {
    double a = angleDeg * PI / 180.0;
    ObjectDesc o;
    o.name = "Ramp";
    o.type = BodyType::Static;
    o.shape = ShapeType::RightTriangle;
    o.width = hyp * std::cos(a);
    o.height = hyp * std::sin(a);
    o.flip = risesToRight;
    o.mass = 0;
    o.color = kStatic;
    o.muStatic = 0.6;
    o.muKinetic = 0.5;
    o.restitution = 0.2;
    // lowest point of the slope surface:
    //  not flipped: the slope goes from the top-left (0,h) down to the bottom-right (w,0) -> lowest point (w,0)
    //  flipped    : the slope goes from the bottom-left (0,0) up to the top-right (w,h)   -> lowest point (0,0)
    Vec2 centroid = o.flip ? Vec2(2 * o.width / 3, o.height / 3) : Vec2(o.width / 3, o.height / 3);
    Vec2 lowLocal = o.flip ? Vec2(0, 0) : Vec2(o.width, 0);
    o.pos = bottom - (lowLocal - centroid);
    return o;
}
Vec2 rampDown(const ObjectDesc& r) {
    double L = std::sqrt(r.width * r.width + r.height * r.height);
    return r.flip ? Vec2(-r.width, -r.height) / L : Vec2(r.width, -r.height) / L;
}
Vec2 rampNormal(const ObjectDesc& r) {
    double L = std::sqrt(r.width * r.width + r.height * r.height);
    return r.flip ? Vec2(-r.height, r.width) / L : Vec2(r.height, r.width) / L;
}
Vec2 rampPoint(const ObjectDesc& r, double s, double offset) {
    Vec2 centroid = r.flip ? Vec2(2 * r.width / 3, r.height / 3) : Vec2(r.width / 3, r.height / 3);
    Vec2 lowLocal = r.flip ? Vec2(0, 0) : Vec2(r.width, 0);
    Vec2 low = r.pos + (lowLocal - centroid);
    Vec2 up = rampDown(r) * -1.0;
    return low + up * s + rampNormal(r) * offset;
}
ObjectDesc makeChain(const std::vector<Vec2>& w) {
    ObjectDesc o;
    o.name = "Curve";
    o.type = BodyType::Static;
    o.shape = ShapeType::Chain;
    o.mass = 0;
    o.color = kStatic;
    o.muStatic = 0.6;
    o.muKinetic = 0.5;
    o.restitution = 0.2;
    o.pos = Vec2(0, 0);
    o.points = w;
    return o;
}
std::vector<Vec2> halfPipePoints(Vec2 c, double R, int n) {
    std::vector<Vec2> p;
    // the bowl is the lower half of a circle centred at c (+ short vertical lips)
    p.push_back(Vec2(c.x - R, c.y + R * 0.6));
    for (int i = 0; i <= n; i++) {
        double a = PI + PI * i / n;
        p.push_back(Vec2(c.x + R * std::cos(a), c.y + R * std::sin(a)));
    }
    p.push_back(Vec2(c.x + R, c.y + R * 0.6));
    return p;
}
std::vector<Vec2> sinePoints(Vec2 s, double L, double A, double lambda, int n) {
    std::vector<Vec2> p;
    for (int i = 0; i <= n; i++) {
        double x = L * i / n;
        p.push_back(Vec2(s.x + x, s.y + A * std::sin(2 * PI * x / lambda)));
    }
    return p;
}

// ----------------------------------------------------------------- scene presets
static Scene base(const std::string& name, const std::string& env = "Earth (vacuum)") {
    Scene s;
    s.name = name;
    s.env = envPreset(env);
    return s;
}

std::vector<ScenePresetInfo> scenePresets() {
    return {
        {"Empty (floor only)", "A floor and nothing else. Add shapes from the Add menu."},
        {"Ball on a 45\xC2\xB0 ramp (100 kg)", "The classic: a 100 kg ball rolls down a 45\xC2\xB0 ramp. Look at weight, normal force, friction, the weight components, net force and acceleration."},
        {"Block on an incline: stick or slip?", "A 20 kg block on a 30\xC2\xB0 slope. Change the friction coefficients (or the angle) to see when it starts to slide."},
        {"Ball on a 60\xC2\xB0 ramp against a strong wind", "A 100 kg ball rolls down a steep ramp while a 25 m/s wind blows against it (air drag on)."},
        {"Push a crate along the floor", "A 50 kg crate, a constant applied force of 300 N and kinetic friction."},
        {"Projectile: heavy ball vs light ball in air", "Two balls launched with the same velocity: air resistance affects the light one much more."},
        {"Free fall: air resistance and terminal velocity", "A ball falling through air approaches a terminal velocity where drag equals weight."},
        {"Collision: elastic vs inelastic", "Two pairs of carts collide. Compare momentum and kinetic energy before and after."},
        {"Half-pipe (curved surface)", "A ball oscillates in a half-pipe. Watch kinetic and potential energy trade places."},
        {"Rolling hills (sine terrain)", "A ball rolls over a hilly freehand-style surface."},
        {"Zero gravity: bouncing in a box", "No gravity: balls fly in straight lines and bounce elastically off the walls."},
        {"Charged particles in an electric field", "Positive and negative charges move in a uniform electric field and attract/repel each other."},
        {"Stack of boxes", "Boxes of different mass on a floor. Try pushing the bottom one with a force."},
        {"Seesaw (balanced)", "A plank on a pivot. 5 kg at 1.5 m balances 15 kg at 0.5 m because the torques are equal (m g d)."},
        {"Lever: 40 kg at 1 m balanced by 10 kg at 4 m", "The lever law: effort x effort arm = load x load arm. Move a mass and watch the plank tilt."},
        {"Pendulum on a rope", "A 2 kg ball swings on a 3 m rope. Select the rope to read the tension, which is largest at the bottom."},
        {"Atwood machine (pulley)", "Two masses (2 kg and 1 kg) over a pulley: a = (m1 - m2) g / (m1 + m2)."},
        {"Mass on a spring", "A 3 kg ball on a spring (k = 120 N/m). Period T = 2 pi sqrt(m / k)."},
        {"Circuit: battery, switch, bulb, resistor", "Click the switch. The bulb glows with the current; the ammeter shows I, I = V / R_total."},
        {"Circuit: charging a capacitor (RC)", "A capacitor charges through a resistor: V = E (1 - e^(-t/RC)), here RC = 1 s."},
        {"Explosion: a bomb next to crates", "0.1 kg of TNT: 50% of the energy becomes kinetic energy of fragments, 20% a blast wave, the rest heat and light."},
        {"Gravity: a 10^12 kg planet and satellites", "Mutual gravity is on. Bodies attract each other with G m1 m2 / r^2; the green satellite is on a circular orbit."},
        {"Pool: what floats and what sinks", "Cylinders 1 m long dropped into water: floating needs a density below 1000 kg/m^3 (Archimedes)."},
        {"Shapes: sector, capsule, ellipse, star, freehand", "Every shape has the correct area, centre of mass and moment of inertia."},
        {"Relativity: a constant force never reaches c", "A 1 kg ball pushed by a constant 10^9 N force. Its speed approaches c = 299 792 458 m/s but never reaches it."},
        {"Circuit: LED and a half-wave rectifier", "Left: a 9 V battery, a resistor and an LED (try removing the resistor: the LED burns out). Right: an AC source, a diode and a resistor; the diode lets only one half of the wave through."},
        {"Magnets: attract, repel, and iron", "Zero gravity. Top left: two magnets face opposite poles and attract; top right: equal poles face each other and repel. Bottom: an iron ball is pulled towards a magnet (soft iron is attracted by either pole). Select a magnet to change its strength."},
        {"Gravity between bodies: 10^7 kg pulls 1 kg", "Mutual gravity is on in deep space. At the real G the pull of 10^7 kg on 1 kg is only 6.7e-4 N at 1 m, far too slow to watch, so G is multiplied by 10^4 here (Environment > More settings > G). Reset it to 6.674e-11 to see the true value."},
    };
}

Scene makeScenePreset(int index) {
    switch (index) {
        default:
        case 0: {
            Scene s = base("Empty");
            s.add(makeFloor());
            return s;
        }
        case 1: {
            Scene s = base("Ball on a 45 degree ramp");
            ObjectDesc fl = makeFloor();
            fl.pos.y = -0.5;
            s.add(fl);
            ObjectDesc ramp = makeRamp(45, 14.14, Vec2(10, 0));
            ramp.muStatic = 0.8;
            ramp.muKinetic = 0.6;
            s.add(ramp);
            ObjectDesc ball = makeBall(rampPoint(ramp, 14.14 - 1.5, 1.0), 1.0, 100);
            ball.name = "Ball (100 kg)";
            ball.muStatic = 0.8;
            ball.muKinetic = 0.6;
            ball.restitution = 0.05;
            s.add(ball);
            return s;
        }
        case 2: {
            Scene s = base("Block on an incline");
            s.add(makeFloor());
            ObjectDesc ramp = makeRamp(30, 16, Vec2(10, 0));
            s.add(ramp);
            Vec2 d = rampDown(ramp);
            ObjectDesc b = makeBlock(rampPoint(ramp, 12, 0.5), 1.2, 1.0, 20);
            b.angle = std::atan2(d.y, d.x);
            b.muStatic = 0.6;
            b.muKinetic = 0.4;
            b.name = "Block (20 kg)";
            s.add(b);
            return s;
        }
        case 3: {
            Scene s = base("Ball on a 60 degree ramp, strong wind", "Earth (strong wind 20 m/s)");
            s.env.wind = Vec2(-25, 0);
            s.env.presetName = "Custom";
            s.add(makeFloor());
            ObjectDesc ramp = makeRamp(60, 16, Vec2(10, 0));
            ramp.muStatic = 0.9;
            ramp.muKinetic = 0.8;
            s.add(ramp);
            ObjectDesc ball = makeBall(rampPoint(ramp, 14.0, 1.0), 1.0, 100);
            ball.muStatic = 0.9;
            ball.muKinetic = 0.8;
            ball.restitution = 0.05;
            ball.name = "Ball (100 kg)";
            s.add(ball);
            return s;
        }
        case 4: {
            Scene s = base("Push a crate");
            s.add(makeFloor());
            ObjectDesc b = makeBlock(Vec2(-6, 0.6), 1.6, 1.2, 50);
            b.name = "Crate (50 kg)";
            b.force = Vec2(300, 0);
            b.muStatic = 0.5;
            b.muKinetic = 0.4;
            s.add(b);
            return s;
        }
        case 5: {
            Scene s = base("Projectile in air", "Earth (still air)");
            s.add(makeFloor());
            ObjectDesc heavy = makeBall(Vec2(-20, 0.5), 0.5, 20);
            heavy.name = "Heavy ball (20 kg)";
            heavy.vel = Vec2(25, 25);
            heavy.restitution = 0.3;
            ObjectDesc light = makeBall(Vec2(-20, 1.2), 0.6, 0.5, rgb(0.35f, 0.75f, 0.45f));
            light.name = "Light ball (0.5 kg)";
            light.vel = Vec2(25, 25);
            light.restitution = 0.3;
            s.add(heavy);
            s.add(light);
            return s;
        }
        case 6: {
            Scene s = base("Free fall with drag", "Earth (still air)");
            s.add(makeFloor());
            ObjectDesc a = makeBall(Vec2(-2, 200), 0.5, 10);
            a.name = "Ball (10 kg)";
            ObjectDesc b = makeBall(Vec2(2, 200), 0.5, 10, rgb(0.35f, 0.75f, 0.45f));
            b.name = "Ball (10 kg) in vacuum-like";
            b.dragCd = 0;
            b.name = "Ball without drag";
            s.add(a);
            s.add(b);
            return s;
        }
        case 7: {
            Scene s = base("Collisions");
            s.env = envPreset("Space (zero gravity)");
            ObjectDesc a = makeBlock(Vec2(-8, 4), 1, 1, 2, rgb(0.95f, 0.45f, 0.25f));
            a.name = "A (2 kg)";
            a.vel = Vec2(4, 0);
            a.restitution = 1;
            a.muStatic = a.muKinetic = 0;
            ObjectDesc b = a;
            b.name = "B (1 kg)";
            b.pos = Vec2(0, 4);
            b.mass = 1;
            b.vel = Vec2(0, 0);
            b.color = rgb(0.3f, 0.65f, 0.95f);
            ObjectDesc c = makeBlock(Vec2(-8, -4), 1, 1, 2, rgb(0.95f, 0.45f, 0.25f));
            c.name = "C (2 kg, inelastic)";
            c.vel = Vec2(4, 0);
            c.restitution = 0;
            c.muStatic = c.muKinetic = 0;
            ObjectDesc d = c;
            d.name = "D (1 kg, inelastic)";
            d.pos = Vec2(0, -4);
            d.mass = 1;
            d.vel = Vec2(0, 0);
            d.color = rgb(0.3f, 0.65f, 0.95f);
            s.add(a);
            s.add(b);
            s.add(c);
            s.add(d);
            return s;
        }
        case 8: {
            Scene s = base("Half-pipe");
            s.add(makeFloor(-8));
            ObjectDesc hp = makeChain(halfPipePoints(Vec2(0, 8), 8));
            hp.muStatic = hp.muKinetic = 0.02;
            hp.name = "Half-pipe";
            s.add(hp);
            ObjectDesc ball = makeBall(Vec2(-6.5, 5.5), 0.6, 5);
            ball.muStatic = ball.muKinetic = 0.02;
            ball.restitution = 0;
            ball.inertia = InertiaModel::SolidSphere;
            s.add(ball);
            return s;
        }
        case 9: {
            Scene s = base("Rolling hills");
            ObjectDesc hills = makeChain(sinePoints(Vec2(-20, 0), 60, 2.0, 20, 240));
            hills.muStatic = hills.muKinetic = 0.5;
            s.add(hills);
            ObjectDesc ball = makeBall(Vec2(-19, 4.5), 0.6, 10);
            ball.restitution = 0.1;
            s.add(ball);
            ObjectDesc block = makeBlock(Vec2(-15, 6), 1, 1, 10);
            s.add(block);
            return s;
        }
        case 10: {
            Scene s = base("Zero gravity box");
            s.env = envPreset("Space (zero gravity)");
            double W = 12, H = 8, t = 1;
            auto wall = [&](double x, double y, double w, double h) {
                ObjectDesc o = makeFloor();
                o.name = "Wall";
                o.width = w;
                o.height = h;
                o.pos = Vec2(x, y);
                o.restitution = 1;
                o.muStatic = o.muKinetic = 0;
                s.add(o);
            };
            wall(0, -H - t / 2, 2 * W + 2 * t, t);
            wall(0, H + t / 2, 2 * W + 2 * t, t);
            wall(-W - t / 2, 0, t, 2 * H);
            wall(W + t / 2, 0, t, 2 * H);
            ObjectDesc a = makeBall(Vec2(-6, 2), 0.8, 3);
            a.vel = Vec2(5, 3);
            a.restitution = 1;
            a.muStatic = a.muKinetic = 0;
            ObjectDesc b = makeBall(Vec2(5, -3), 0.6, 1, rgb(0.35f, 0.75f, 0.45f));
            b.vel = Vec2(-4, 2);
            b.restitution = 1;
            b.muStatic = b.muKinetic = 0;
            s.add(a);
            s.add(b);
            return s;
        }
        case 11: {
            Scene s = base("Charges in a field");
            s.env = envPreset("Space (zero gravity)");
            s.env.electricField = Vec2(0, 0);
            s.env.coulomb = true;
            ObjectDesc p = makeBall(Vec2(-3, 0), 0.4, 0.01, rgb(0.95f, 0.30f, 0.30f));
            p.name = "+ charge";
            p.charge = 2e-6;
            p.restitution = 1;
            p.muStatic = p.muKinetic = 0;
            ObjectDesc n = makeBall(Vec2(3, 0), 0.4, 0.01, rgb(0.30f, 0.45f, 0.95f));
            n.name = "\xE2\x88\x92 charge";
            n.charge = -2e-6;
            n.restitution = 1;
            n.muStatic = n.muKinetic = 0;
            ObjectDesc fixedQ = makeBall(Vec2(0, 5), 0.5, 1, rgb(0.95f, 0.30f, 0.30f));
            fixedQ.type = BodyType::Static;
            fixedQ.name = "Fixed + charge";
            fixedQ.charge = 4e-6;
            s.add(p);
            s.add(n);
            s.add(fixedQ);
            return s;
        }
        case 12: {
            Scene s = base("Stack of boxes");
            s.add(makeFloor());
            ObjectDesc a = makeBlock(Vec2(0, 0.5), 2, 1, 60);
            a.name = "Bottom (60 kg)";
            ObjectDesc b = makeBlock(Vec2(0, 1.5), 1.6, 1, 30, rgb(0.35f, 0.75f, 0.45f));
            b.name = "Middle (30 kg)";
            ObjectDesc c = makeBlock(Vec2(0, 2.5), 1.2, 1, 10, rgb(0.95f, 0.75f, 0.25f));
            c.name = "Top (10 kg)";
            s.add(a);
            s.add(b);
            s.add(c);
            return s;
        }
        case 13: {
            Scene s = base("Seesaw", "Earth (vacuum)");
            s.add(makeFloor());
            ObjectDesc ful = makeBlock(Vec2(0, 0.3), 1.2, 1.0, 1);
            ful.shape = ShapeType::Triangle; ful.type = BodyType::Static; ful.color = kStatic; ful.name = "Fulcrum";
            ful.pos = Vec2(0, 1.0 / 3.0 - 0.1);
            s.add(ful);
            ObjectDesc plank = makeBlock(Vec2(0, 1.1), 6.0, 0.2, 12.0, rgb(0.78f, 0.60f, 0.35f));
            plank.name = "Plank (12 kg)";
            plank.muStatic = plank.muKinetic = 0.7;
            int pid = s.add(plank).id;
            ObjectDesc a = makeBlock(Vec2(1.5, 1.4005), 0.4, 0.4, 5, rgb(0.30f, 0.65f, 0.95f));
            a.name = "5 kg"; a.muStatic = a.muKinetic = 0.8; a.restitution = 0;
            s.add(a);
            ObjectDesc b = makeBlock(Vec2(-0.5, 1.4005), 0.6, 0.6, 15, rgb(0.95f, 0.50f, 0.25f));
            b.pos.y = 1.5005; b.name = "15 kg"; b.muStatic = b.muKinetic = 0.8; b.restitution = 0;
            s.add(b);
            JointDesc j; j.type = JointType::Pivot; j.a = -1; j.anchorA = Vec2(0, 1.1); j.b = pid; j.anchorB = Vec2(0, 0);
            s.addJoint(j);
            return s;
        }
        case 14: {
            Scene s = base("Lever", "Earth (vacuum)");
            s.add(makeFloor());
            ObjectDesc ful = makeBlock(Vec2(1, 0.3), 1.2, 1.0, 1);
            ful.shape = ShapeType::Triangle; ful.type = BodyType::Static; ful.color = kStatic; ful.name = "Fulcrum";
            ful.pos = Vec2(1, 1.0 / 3.0 - 0.1);
            s.add(ful);
            ObjectDesc plank = makeBlock(Vec2(1, 1.1), 10.0, 0.2, 10.0, rgb(0.78f, 0.60f, 0.35f));
            plank.name = "Lever (10 kg)"; plank.muStatic = plank.muKinetic = 0.7;
            int pid = s.add(plank).id;
            ObjectDesc load = makeBlock(Vec2(0, 1.2 + 0.4 + 0.0005), 0.8, 0.8, 40, rgb(0.55f, 0.55f, 0.65f));
            load.name = "Load (40 kg)"; load.muStatic = load.muKinetic = 0.8; load.restitution = 0;
            s.add(load);
            ObjectDesc eff = makeBall(Vec2(5, 1.2 + 0.3 + 0.0005), 0.3, 10, rgb(0.95f, 0.50f, 0.25f));
            eff.name = "Effort (10 kg)"; eff.restitution = 0;
            s.add(eff);
            JointDesc j; j.type = JointType::Pivot; j.a = -1; j.anchorA = Vec2(1, 1.1); j.b = pid; j.anchorB = Vec2(0, 0);
            s.addJoint(j);
            return s;
        }
        case 15: {
            Scene s = base("Pendulum", "Earth (vacuum)");
            ObjectDesc top = makeBlock(Vec2(0, 6.15), 1.6, 0.3, 1);
            top.type = BodyType::Static; top.color = kStatic; top.name = "Support";
            s.add(top);
            double L = 3.0, th = 60.0 * PI / 180.0;
            ObjectDesc bob = makeBall(Vec2(L * std::sin(th), 6.0 - L * std::cos(th)), 0.3, 2.0);
            bob.name = "Bob (2 kg)"; bob.restitution = 0.5;
            int bid = s.add(bob).id;
            JointDesc j; j.type = JointType::Rope; j.a = -1; j.anchorA = Vec2(0, 6.0); j.b = bid; j.anchorB = Vec2(0, 0);
            j.length = L;
            s.addJoint(j);
            return s;
        }
        case 16: {
            Scene s = base("Atwood machine", "Earth (vacuum)");
            ObjectDesc top = makeBlock(Vec2(0, 8.15), 3.0, 0.3, 1);
            top.type = BodyType::Static; top.color = kStatic; top.name = "Pulley support";
            s.add(top);
            ObjectDesc m1 = makeBall(Vec2(-1, 4), 0.25, 2.0, rgb(0.95f, 0.50f, 0.25f)); m1.name = "m1 = 2 kg"; m1.restitution = 0;
            ObjectDesc m2 = makeBall(Vec2(1, 4), 0.25, 1.0, rgb(0.30f, 0.65f, 0.95f)); m2.name = "m2 = 1 kg"; m2.restitution = 0;
            int a = s.add(m1).id, b = s.add(m2).id;
            JointDesc j; j.type = JointType::Pulley; j.a = a; j.b = b; j.groundA = Vec2(-1, 8); j.groundB = Vec2(1, 8); j.ratio = 1;
            s.addJoint(j);
            s.add(makeFloor(0));
            return s;
        }
        case 17: {
            Scene s = base("Mass on a spring", "Earth (vacuum)");
            ObjectDesc top = makeBlock(Vec2(0, 7.15), 2.0, 0.3, 1);
            top.type = BodyType::Static; top.color = kStatic; top.name = "Support";
            s.add(top);
            ObjectDesc m = makeBall(Vec2(0, 3.2), 0.35, 3.0, rgb(0.30f, 0.75f, 0.50f)); m.name = "Mass (3 kg)";
            int id = s.add(m).id;
            JointDesc j; j.type = JointType::Spring; j.a = -1; j.anchorA = Vec2(0, 7.0); j.b = id; j.anchorB = Vec2(0, 0);
            j.length = 2.5; j.stiffness = 120; j.damping = 1.0;
            s.addJoint(j);
            s.add(makeFloor(0));
            return s;
        }
        case 18: {
            Scene s = base("Circuit", "Earth (vacuum)");
            CircuitPart b; b.type = PartType::Battery; b.pos = Vec2(-3, 1.5); b.rot = 1; b.value = 9; b.value2 = 0.2; b.name = "Battery 9 V";
            CircuitPart sw; sw.type = PartType::Switch; sw.pos = Vec2(-1.2, 3); sw.rot = 0; sw.name = "Switch";
            CircuitPart bu; bu.type = PartType::Bulb; bu.pos = Vec2(1.2, 3); bu.rot = 0; bu.value = 12; bu.value2 = 6; bu.name = "Bulb 12 ohm";
            CircuitPart re; re.type = PartType::Resistor; re.pos = Vec2(3, 1.5); re.rot = 3; re.value = 6; re.name = "Resistor 6 ohm";
            CircuitPart am; am.type = PartType::Ammeter; am.pos = Vec2(0, 0); am.rot = 2; am.name = "Ammeter";
            int B = s.addPart(b).id, SW = s.addPart(sw).id, BU = s.addPart(bu).id, RE = s.addPart(re).id, AM = s.addPart(am).id;
            s.wires.push_back({B, 1, SW, 0});
            s.wires.push_back({SW, 1, BU, 0});
            s.wires.push_back({BU, 1, RE, 0});
            s.wires.push_back({RE, 1, AM, 0});
            s.wires.push_back({AM, 1, B, 0});
            return s;
        }
        case 19: {
            Scene s = base("RC circuit", "Earth (vacuum)");
            CircuitPart b; b.type = PartType::Battery; b.pos = Vec2(-3, 1.5); b.rot = 1; b.value = 5; b.name = "Battery 5 V";
            CircuitPart re; re.type = PartType::Resistor; re.pos = Vec2(0, 3); re.rot = 0; re.value = 1000; re.name = "R = 1 kohm";
            CircuitPart ca; ca.type = PartType::Capacitor; ca.pos = Vec2(3, 1.5); ca.rot = 1; ca.value = 1e-3; ca.name = "C = 1 mF";
            int B = s.addPart(b).id, RE = s.addPart(re).id, CA = s.addPart(ca).id;
            s.wires.push_back({B, 1, RE, 0});
            s.wires.push_back({RE, 1, CA, 1});
            s.wires.push_back({CA, 0, B, 0});
            return s;
        }
        case 20: {
            Scene s = base("Explosion", "Earth (still air)");
            s.add(makeFloor());
            double y = 0.4005;
            int k = 0;
            for (int row = 0; row < 3; row++)
                for (int col = 0; col < 3 - row; col++) {
                    ObjectDesc c = makeBlock(Vec2(3.0 + col * 0.82 + row * 0.41, y + row * 0.8), 0.8, 0.8, 8.0, rgb(0.80f, 0.62f, 0.38f));
                    c.name = "Crate " + std::to_string(++k);
                    c.muStatic = c.muKinetic = 0.6;
                    c.restitution = 0.05;
                    s.add(c);
                }
            ObjectDesc bomb = makeBall(Vec2(0, 2.0), 0.4, 5.0, rgb(0.85f, 0.15f, 0.15f));
            bomb.name = "Bomb (0.1 kg TNT)";
            bomb.explosive = true; bomb.blastEnergy = 0.1 * kTNT; bomb.fuse = 0.5; bomb.fragments = 14; bomb.fragKinetic = 0.5; bomb.blastShare = 0.2;
            s.add(bomb);
            return s;
        }
        case 21: {
            Scene s = base("Gravity", "Deep space (mutual gravity)");
            const double M = 1e12;
            ObjectDesc planet = makeBall(Vec2(0, 0), 2.0, M, rgb(0.55f, 0.45f, 0.80f));
            planet.name = "Planet (10^12 kg)"; planet.restitution = 0.2;
            s.add(planet);
            double rs[3] = {7, 10, 13}, f[3] = {1.0, 1.0, 0.75};
            Color4 cols[3] = {rgb(0.30f, 0.75f, 0.50f), rgb(0.95f, 0.60f, 0.20f), rgb(0.30f, 0.65f, 0.95f)};
            for (int i = 0; i < 3; i++) {
                ObjectDesc sat = makeBall(Vec2(rs[i], 0), 0.4, 1000.0, cols[i]);
                sat.name = i == 0 ? "Satellite A (r = 7 m)" : i == 1 ? "Satellite B (r = 10 m)" : "Satellite C (r = 13 m, elliptical)";
                sat.vel = Vec2(0, f[i] * std::sqrt(kG * M / rs[i]));
                sat.restitution = 0.2;
                s.add(sat);
            }
            return s;
        }
        case 22: {
            Scene s = base("Pool", "Pool (water below y = 0)");
            ObjectDesc fl = makeFloor(-6, 12, 1.0);
            s.add(fl);
            ObjectDesc wl = makeBlock(Vec2(-8, -2), 0.5, 8, 1); wl.type = BodyType::Static; wl.color = kStatic; wl.name = "Wall";
            ObjectDesc wr = makeBlock(Vec2(8, -2), 0.5, 8, 1); wr.type = BodyType::Static; wr.color = kStatic; wr.name = "Wall";
            s.add(wl); s.add(wr);
            ObjectDesc a = makeBall(Vec2(-4, 3), 0.5, 500, rgb(0.78f, 0.60f, 0.35f)); a.name = "Wood (500 kg per m of length)";
            ObjectDesc b = makeBall(Vec2(0, 3), 0.5, 1000.0 * 1.27, rgb(0.50f, 0.50f, 0.58f)); b.name = "Iron-like (1270 kg)";
            ObjectDesc c = makeBlock(Vec2(4, 3), 1.0, 1.0, 700, rgb(0.95f, 0.50f, 0.25f)); c.name = "Block (700 kg)";
            for (ObjectDesc* o : {&a, &b, &c}) { o->restitution = 0.1; o->dragCd = 0.6; }
            s.add(a); s.add(b); s.add(c);
            return s;
        }
        case 23: {
            Scene s = base("Shapes", "Earth (vacuum)");
            s.add(makeFloor());
            ObjectDesc sec = makeBall(Vec2(-6, 3), 0.5, 4, rgb(0.95f, 0.50f, 0.25f)); sec.shape = ShapeType::Sector; sec.radius = 1.0; sec.sweepDeg = 120; sec.name = "Sector 120 deg";
            ObjectDesc cap = makeBall(Vec2(-3, 3), 0.5, 4, rgb(0.30f, 0.75f, 0.50f)); cap.shape = ShapeType::Capsule; cap.width = 2.0; cap.height = 0.7; cap.name = "Capsule";
            ObjectDesc ell = makeBall(Vec2(0, 3), 0.5, 4, rgb(0.30f, 0.65f, 0.95f)); ell.shape = ShapeType::Ellipse; ell.width = 1.8; ell.height = 1.0; ell.name = "Ellipse";
            ObjectDesc star = makeBall(Vec2(3, 3), 0.5, 4, rgb(0.95f, 0.78f, 0.25f)); star.shape = ShapeType::Star; star.radius = 0.8; star.sides = 5; star.innerRatio = 0.45; star.name = "Star";
            ObjectDesc fh = makeBall(Vec2(6, 3), 0.5, 4, rgb(0.80f, 0.40f, 0.80f)); fh.shape = ShapeType::Freehand; fh.name = "Freehand L";
            fh.points = {{0, 0}, {1.6, 0}, {1.6, 0.5}, {0.5, 0.5}, {0.5, 1.5}, {0, 1.5}};
            for (ObjectDesc* o : {&sec, &cap, &ell, &star, &fh}) { o->restitution = 0.2; o->muStatic = o->muKinetic = 0.5; }
            s.add(sec); s.add(cap); s.add(ell); s.add(star); s.add(fh);
            return s;
        }
        case 25: {
            Scene s = base("Circuit: LED and rectifier", "Earth (vacuum)");
            CircuitPart b; b.type = PartType::Battery; b.pos = Vec2(-6, 1.5); b.rot = 1; b.value = 9; b.value2 = 0.2; b.name = "Battery 9 V";
            CircuitPart re; re.type = PartType::Resistor; re.pos = Vec2(-4, 3); re.rot = 0; re.value = 470; re.name = "Resistor 470 ohm";
            CircuitPart ld; ld.type = PartType::LED; ld.pos = Vec2(-2, 1.5); ld.rot = 3; ld.value = 2.0; ld.value2 = 0.05; ld.name = "LED";
            int B = s.addPart(b).id, RE = s.addPart(re).id, LD = s.addPart(ld).id;
            s.wires.push_back({B, 1, RE, 0}); s.wires.push_back({RE, 1, LD, 0}); s.wires.push_back({LD, 1, B, 0});
            CircuitPart ac; ac.type = PartType::ACSource; ac.pos = Vec2(3, 1.5); ac.rot = 1; ac.value = 8; ac.value2 = 1; ac.name = "AC source 8 V, 1 Hz";
            CircuitPart di; di.type = PartType::Diode; di.pos = Vec2(5.5, 3); di.rot = 0; di.value = 0.7; di.name = "Diode";
            CircuitPart r2; r2.type = PartType::Resistor; r2.pos = Vec2(8, 1.5); r2.rot = 3; r2.value = 100; r2.name = "Resistor 100 ohm";
            int AC = s.addPart(ac).id, DI = s.addPart(di).id, R2 = s.addPart(r2).id;
            s.wires.push_back({AC, 1, DI, 0}); s.wires.push_back({DI, 1, R2, 0}); s.wires.push_back({R2, 1, AC, 0});
            return s;
        }
        case 26: {
            Scene s = base("Magnets", "Space (zero gravity)");
            auto mag = [&](double x, double y, double ang, const char* nm) {
                ObjectDesc m = makeBlock(Vec2(x, y), 1.2, 0.4, 1.0, rgb(0.78f, 0.78f, 0.82f));
                m.name = nm; m.magnet = 20000; m.angle = ang; m.restitution = 0.1;
                return s.add(m).id;
            };
            mag(-8, 4, 0, "Magnet A (N to the right)"); mag(-3, 4, 0, "Magnet B");
            mag(3, 4, 0, "Magnet C"); mag(8, 4, PI, "Magnet D (turned around)");
            mag(-4, -3, 0, "Magnet E");
            ObjectDesc iron = makeBall(Vec2(-1.2, -3), 0.3, 1.0, rgb(0.45f, 0.47f, 0.52f));
            iron.name = "Iron ball"; iron.ferro = true; iron.ferroAlpha = 2e7; iron.restitution = 0.1;
            s.add(iron);
            return s;
        }
        case 27: {
            Scene s = base("Gravity between bodies", "Deep space (mutual gravity)");
            s.env.bigG = kG * 1e4;
            ObjectDesc big = makeBall(Vec2(0, 0), 1.0, 1e7, rgb(0.55f, 0.45f, 0.80f));
            big.name = "10^7 kg ball"; big.restitution = 0.2;
            s.add(big);
            ObjectDesc a = makeBall(Vec2(5, 0), 0.25, 1.0, rgb(0.95f, 0.60f, 0.20f));
            a.name = "1 kg ball"; a.restitution = 0.2;
            s.add(a);
            ObjectDesc b = makeBall(Vec2(-4, 3), 0.25, 1.0, rgb(0.30f, 0.65f, 0.95f));
            b.name = "1 kg ball (2)"; b.restitution = 0.2;
            s.add(b);
            return s;
        }
        case 24: {
            Scene s = base("Relativity", "Space (zero gravity)");
            ObjectDesc b = makeBall(Vec2(0, 0), 0.5, 1.0, rgb(0.30f, 0.65f, 0.95f));
            b.name = "1 kg ball"; b.force = Vec2(1e9, 0); b.restitution = 1;
            s.add(b);
            return s;
        }
    }
}

const std::vector<LiquidInfo>& liquids() {
    static const std::vector<LiquidInfo> L = {
        {"Custom", 1000, 0.001, 120, 160, 200, 120},
        {"Water", 1000, 0.001, 60, 150, 235, 120},
        {"Sea water", 1025, 0.00108, 30, 120, 190, 130},
        {"Milk", 1030, 0.002, 250, 250, 245, 190},
        {"Honey", 1420, 10.0, 235, 160, 20, 190},
        {"Olive oil", 917, 0.081, 190, 190, 40, 160},
        {"Glycerol", 1261, 1.41, 200, 235, 230, 110},
        {"Ethanol", 789, 0.0012, 190, 215, 245, 80},
        {"Gasoline", 740, 0.0006, 230, 210, 120, 100},
        {"Blood", 1060, 0.004, 175, 20, 35, 190},
        {"Mercury", 13534, 0.00155, 190, 195, 205, 230},
        {"Lava", 2600, 100.0, 255, 90, 10, 220},
    };
    return L;
}

}  // namespace phys
