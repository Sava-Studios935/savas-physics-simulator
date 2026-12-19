// Scene description (initial conditions + environment) for the physics sandbox.
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include <cstdint>

namespace phys {

struct Vec2 {
    double x = 0, y = 0;
    Vec2() {}
    Vec2(double x_, double y_) : x(x_), y(y_) {}
    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator-() const { return {-x, -y}; }
    Vec2 operator*(double k) const { return {x * k, y * k}; }
    Vec2 operator/(double k) const { return {x / k, y / k}; }
    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(const Vec2& o) { x -= o.x; y -= o.y; return *this; }
    double dot(const Vec2& o) const { return x * o.x + y * o.y; }
    double cross(const Vec2& o) const { return x * o.y - y * o.x; }
    double len() const { return std::sqrt(x * x + y * y); }
    double len2() const { return x * x + y * y; }
    Vec2 unit() const { double l = len(); return l > 1e-12 ? Vec2(x / l, y / l) : Vec2(0, 0); }
    Vec2 rot(double a) const { double c = std::cos(a), s = std::sin(a); return {c * x - s * y, s * x + c * y}; }
    Vec2 perp() const { return {-y, x}; }  // rotate +90 degrees
};
inline Vec2 operator*(double k, const Vec2& v) { return v * k; }

enum class ShapeType { Circle = 0, Box, Triangle, RightTriangle, Polygon, Chain, Sector, Capsule, Ellipse, Star, Freehand };

// Physical constants (SI)
constexpr double kC = 299792458.0;            // speed of light, m/s
constexpr double kG = 6.67430e-11;            // Newtonian constant of gravitation
constexpr double kTNT = 4.184e6;              // J per kg of TNT
enum class BodyType { Dynamic = 0, Static };
// How the moment of inertia of a circle is computed (a 2D circle is a disk, but a "ball" is a sphere)
enum class InertiaModel { Disk = 0, SolidSphere, HollowSphere, Ring, Custom };

inline double inertiaFactor(InertiaModel m, double custom) {
    switch (m) {
        case InertiaModel::Disk: return 0.5;
        case InertiaModel::SolidSphere: return 0.4;
        case InertiaModel::HollowSphere: return 2.0 / 3.0;
        case InertiaModel::Ring: return 1.0;
        case InertiaModel::Custom: return custom;
    }
    return 0.5;
}

struct Color4 {
    float r = 0.4f, g = 0.6f, b = 0.9f, a = 1.0f;
};

struct ObjectDesc {
    int id = 0;
    std::string name = "Object";
    BodyType type = BodyType::Dynamic;
    ShapeType shape = ShapeType::Circle;

    // geometry
    double radius = 0.5;   // circle radius / regular polygon circumradius
    double width = 1.0;    // box width / triangle base
    double height = 1.0;   // box height / triangle height
    int sides = 5;         // regular polygon
    bool flip = false;     // RightTriangle: mirror (right angle on the other side)
    std::vector<Vec2> points;  // Chain: local points relative to pos; Freehand: closed outline relative to the centre of mass
    double sweepDeg = 90.0;    // Sector: opening angle (degrees)
    double innerRatio = 0.45;  // Star: inner radius / outer radius

    // pose and motion (initial)
    Vec2 pos;
    double angle = 0;      // radians, counter-clockwise
    Vec2 vel;              // m/s
    double angVel = 0;     // rad/s (counter-clockwise positive)

    // material
    double mass = 1.0;     // kg (exact; ignored for static bodies)
    double muStatic = 0.5;
    double muKinetic = 0.4;
    double restitution = 0.2;
    InertiaModel inertia = InertiaModel::SolidSphere;  // circles only
    double inertiaCustom = 0.4;
    bool fixedRotation = false;

    // aerodynamics
    double dragCd = 0.47;     // drag coefficient
    double refArea = 0.0;     // reference area in m^2 (0 = automatic)

    // electricity
    double charge = 0.0;      // coulombs
    // magnetism
    double magnet = 0.0;      // magnetic dipole moment (A*m^2) along the body's local +x axis (north pole); 0 = not a magnet
    bool ferro = false;       // soft iron: attracted by magnets (induced dipole, F = alpha/2 grad |B|^2)
    double ferroAlpha = 2e6; // A*m^2/T, strength of the induced dipole

    // explosive charge: the body bursts into fragments when the fuse (seconds after start) runs out
    bool explosive = false;
    double blastEnergy = kTNT;     // J of chemical energy released
    double fuse = -1.0;            // s; negative = never (manual detonation sets it)
    int fragments = 12;
    double fragKinetic = 0.5;      // share of the energy that becomes kinetic energy of the fragments
    double blastShare = 0.2;       // share that becomes a pressure wave pushing nearby bodies (rest = heat, light, sound)

    // user-applied constant force / torque (world frame)
    Vec2 force;               // N
    double torque = 0.0;      // N*m

    Color4 color;
};

struct LiquidInfo {
    const char* name;
    double density;      // kg/m^3
    double viscosity;    // Pa*s
    unsigned char r, g, b, a;
};
const std::vector<LiquidInfo>& liquids();   // index 0 = custom

struct Environment {
    std::string presetName = "Earth";
    double g = 9.81;             // m/s^2
    double gDirDeg = -90.0;      // direction of gravity (deg, -90 = straight down)
    double airDensity = 0.0;     // kg/m^3 (1.225 = sea level air)
    double linearDrag = 0.0;     // N*s/m (Stokes-type, added to quadratic air drag)
    Vec2 wind;                   // m/s, velocity of the air (world frame)
    double frictionScale = 1.0;      // multiplies all friction coefficients
    double restitutionScale = 1.0;   // multiplies all restitution coefficients
    Vec2 electricField;          // V/m uniform electric field
    double bField = 0.0;         // T, uniform magnetic field pointing out of the screen (Lorentz force q v x B on charges)
    bool coulomb = true;         // point charges interact with each other
    double coulombK = 8.9875517923e9;  // N*m^2/C^2
    double timeStep = 1.0 / 240.0;
    bool mutualGravity = false;   // every body attracts every other body: F = G m1 m2 / r^2
    double bigG = kG;             // gravitational constant used for the mutual attraction
    double fluidDensity = 0.0;    // kg/m^3 of the liquid below fluidLevel (buoyancy + drag)
    double fluidLevel = 0.0;      // y of the liquid surface (m)
    double fluidViscosity = 0.001; // dynamic viscosity in Pa*s (water 0.001, honey ~10): Stokes drag + spin damping
    int fluidKind = 1;            // index into liquids() (0 = custom); only changes the drawing colour and the defaults
    Vec2 gravityVec() const {
        double a = gDirDeg * 3.14159265358979323846 / 180.0;
        return {g * std::cos(a), g * std::sin(a)};
    }
};

enum class JointType { Pivot = 0, Rod, Rope, Spring, Pulley, Weld, Slider };
struct JointDesc {
    int id = 0;
    JointType type = JointType::Pivot;
    int a = -1, b = -1;        // object ids, -1 = the world (fixed background)
    Vec2 anchorA, anchorB;     // local to the object; world coordinates when the id is -1
    double length = 0;         // Rod/Rope/Spring rest length (0 = distance of the anchors at the start)
    double stiffness = 200.0;  // N/m (Spring)
    double damping = 2.0;      // N*s/m (Spring)
    Vec2 groundA, groundB;     // Pulley: fixed pulley centres (world)
    double ratio = 1.0;        // Pulley ratio
    bool motor = false;        // Pivot: constant-speed motor
    double motorSpeed = 0;     // rad/s
    double motorTorque = 100;  // N*m max
    bool limit = false;        // Pivot: angle limits
    double lowerDeg = -45, upperDeg = 45;
    Vec2 axis = Vec2(1, 0);    // Slider axis (world)
};

enum class PartType { Battery = 0, Resistor, Bulb, Switch, Capacitor, Ammeter, Voltmeter, Diode, LED, Inductor, ACSource, Rheostat, Fuse, CurrentSource, SparkGap };
struct CircuitPart {
    int id = 0;
    PartType type = PartType::Resistor;
    Vec2 pos;                  // centre (world)
    int rot = 0;               // 0..3 quarter turns
    double value = 10;         // V, ohm, ohm (bulb), -, F, diode: forward voltage, LED: forward voltage, H, V amplitude, max ohm, A rating, A, spark gap: breakdown voltage
    double value2 = 0;         // battery internal resistance, bulb rated W, LED max current, AC frequency, rheostat wiper 0..1
    bool closed = true;        // switch state
    std::string name;
};
struct CircuitWire { int a = 0, termA = 0, b = 0, termB = 0; };  // part ids and terminals (0 / 1)

struct Scene {
    Environment env;
    std::vector<ObjectDesc> objects;
    std::vector<JointDesc> joints;
    std::vector<CircuitPart> parts;
    std::vector<CircuitWire> wires;
    int nextId = 1;
    int nextJointId = 1;
    int nextPartId = 1;
    std::string name = "Untitled";

    ObjectDesc& add(const ObjectDesc& o) {
        ObjectDesc c = o;
        c.id = nextId++;
        objects.push_back(c);
        return objects.back();
    }
    ObjectDesc* find(int id) {
        for (auto& o : objects)
            if (o.id == id) return &o;
        return nullptr;
    }
    const ObjectDesc* find(int id) const {
        for (auto& o : objects)
            if (o.id == id) return &o;
        return nullptr;
    }
    void remove(int id) {
        for (size_t i = 0; i < objects.size(); i++)
            if (objects[i].id == id) {
                objects.erase(objects.begin() + i);
                break;
            }
        for (size_t i = joints.size(); i-- > 0;)
            if (joints[i].a == id || joints[i].b == id) joints.erase(joints.begin() + i);
    }
    JointDesc& addJoint(const JointDesc& j) {
        JointDesc c = j;
        c.id = nextJointId++;
        joints.push_back(c);
        return joints.back();
    }
    JointDesc* findJoint(int id) {
        for (auto& j : joints)
            if (j.id == id) return &j;
        return nullptr;
    }
    CircuitPart& addPart(const CircuitPart& p) {
        CircuitPart c = p;
        c.id = nextPartId++;
        parts.push_back(c);
        return parts.back();
    }
    CircuitPart* findPart(int id) {
        for (auto& p : parts)
            if (p.id == id) return &p;
        return nullptr;
    }
    void removePart(int id) {
        for (size_t i = 0; i < parts.size(); i++)
            if (parts[i].id == id) { parts.erase(parts.begin() + i); break; }
        for (size_t i = wires.size(); i-- > 0;)
            if (wires[i].a == id || wires[i].b == id) wires.erase(wires.begin() + i);
    }
};

// ---- geometry helpers shared by the simulation and the renderer
// Polygon vertices (local, CCW) around the centre of mass for polygon-like shapes.
std::vector<Vec2> localPolygon(const ObjectDesc& o);   // outline (CCW) relative to the centre of mass; may be concave
// Convex pieces used for collision (polygon-like shapes), relative to the centre of mass
std::vector<std::vector<Vec2>> collisionPieces(const ObjectDesc& o);
void clampSpeed(ObjectDesc& o);   // keeps |v| strictly below the speed of light
double shapeArea(const ObjectDesc& o);       // m^2
double autoRefArea(const ObjectDesc& o);     // frontal area used by the drag model
double momentOfInertia(const ObjectDesc& o); // kg*m^2 about the centre of mass

// ---- scene file (simple text format)
bool saveScene(const Scene& s, const std::string& path, std::string* err = nullptr);
bool loadScene(Scene& s, const std::string& path, std::string* err = nullptr);
std::string sceneToText(const Scene& s);
bool sceneFromText(Scene& s, const std::string& text, std::string* err = nullptr);

}  // namespace phys
