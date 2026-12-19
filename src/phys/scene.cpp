#include "scene.h"
#include "geom.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace phys {

static const double PI = 3.14159265358979323846;

std::vector<Vec2> localPolygon(const ObjectDesc& o) {
    std::vector<Vec2> v;
    switch (o.shape) {
        case ShapeType::Box:
            v = {{-o.width / 2, -o.height / 2}, {o.width / 2, -o.height / 2}, {o.width / 2, o.height / 2}, {-o.width / 2, o.height / 2}};
            break;
        case ShapeType::Triangle:
            v = {{-o.width / 2, -o.height / 3}, {o.width / 2, -o.height / 3}, {0, 2 * o.height / 3}};
            break;
        case ShapeType::RightTriangle: {
            // right angle at the lower-left (or lower-right when flipped); origin at the centroid
            Vec2 c(o.width / 3, o.height / 3);
            if (!o.flip) v = {Vec2(0, 0) - c, Vec2(o.width, 0) - c, Vec2(0, o.height) - c};
            else v = {Vec2(0, 0) - c, Vec2(o.width, 0) - c, Vec2(o.width, o.height) - c};
            if (o.flip) {
                // centroid of the mirrored triangle is at (2w/3, h/3)
                Vec2 c2(2 * o.width / 3, o.height / 3);
                v = {Vec2(0, 0) - c2, Vec2(o.width, 0) - c2, Vec2(o.width, o.height) - c2};
            }
            break;
        }
        case ShapeType::Polygon: {
            int n = std::max(3, std::min(8, o.sides));
            for (int k = 0; k < n; k++) {
                double a = PI / 2 + 2 * PI * k / n;
                v.push_back(Vec2(o.radius * std::cos(a), o.radius * std::sin(a)));
            }
            // rotate so that a flat side faces down (nicer resting pose)
            double off = PI / n;
            for (auto& p : v) p = p.rot(off);
            break;
        }
        case ShapeType::Sector: {
            v = sectorOutline(o.radius, o.sweepDeg * PI / 180.0, 36);
            Vec2 c = polyCentroid(v);
            for (auto& p : v) p = p - c;
            break;
        }
        case ShapeType::Capsule: v = capsuleOutline(std::max(o.width, o.height), std::min(o.width, o.height), 8); break;
        case ShapeType::Ellipse: v = ellipseOutline(o.width / 2, o.height / 2, 32); break;
        case ShapeType::Star: v = starOutline(o.radius, std::min(0.95, std::max(0.1, o.innerRatio)), std::max(3, std::min(12, o.sides))); break;
        case ShapeType::Freehand: {
            v = o.points;
            if (v.size() >= 3) {
                makeCCW(v);
                Vec2 c = polyCentroid(v);
                for (auto& p : v) p = p - c;
            }
            break;
        }
        default: break;
    }
    return v;
}

std::vector<std::vector<Vec2>> collisionPieces(const ObjectDesc& o) {
    std::vector<std::vector<Vec2>> out;
    auto v = localPolygon(o);
    if (v.size() < 3) return out;
    if (isConvex(v) && v.size() <= 32) { out.push_back(v); return out; }
    return convexDecompose(v, 24);
}

void clampSpeed(ObjectDesc& o) {
    const double vmax = kC * (1.0 - 1e-9);
    double sp = o.vel.len();
    if (!(sp < vmax)) o.vel = o.vel * (vmax / std::max(sp, 1e-300));
}

double shapeArea(const ObjectDesc& o) {
    switch (o.shape) {
        case ShapeType::Circle: return PI * o.radius * o.radius;
        case ShapeType::Chain: return 0;
        default: return std::fabs(polyArea(localPolygon(o)));
    }
}

double autoRefArea(const ObjectDesc& o) { return shapeArea(o); }

double momentOfInertia(const ObjectDesc& o) {
    if (o.type == BodyType::Static || o.shape == ShapeType::Chain) return 0;
    if (o.shape == ShapeType::Circle) return inertiaFactor(o.inertia, o.inertiaCustom) * o.mass * o.radius * o.radius;
    auto v = localPolygon(o);
    if (v.size() < 3) return 0;
    double A = polyArea(v);
    if (std::fabs(A) < 1e-12) return 0;
    return o.mass * polyPolarMoment(v) / A;
}

// ------------------------------------------------------------------ file format
static std::string num(double v) {
    char b[64];
    std::snprintf(b, sizeof b, "%.17g", v);
    return b;
}

static const char* shapeName(ShapeType s) {
    switch (s) {
        case ShapeType::Circle: return "circle";
        case ShapeType::Box: return "box";
        case ShapeType::Triangle: return "triangle";
        case ShapeType::RightTriangle: return "righttriangle";
        case ShapeType::Polygon: return "polygon";
        case ShapeType::Chain: return "chain";
        case ShapeType::Sector: return "sector";
        case ShapeType::Capsule: return "capsule";
        case ShapeType::Ellipse: return "ellipse";
        case ShapeType::Star: return "star";
        case ShapeType::Freehand: return "freehand";
    }
    return "circle";
}
static ShapeType shapeFrom(const std::string& s) {
    if (s == "box") return ShapeType::Box;
    if (s == "triangle") return ShapeType::Triangle;
    if (s == "righttriangle") return ShapeType::RightTriangle;
    if (s == "polygon") return ShapeType::Polygon;
    if (s == "chain") return ShapeType::Chain;
    if (s == "sector") return ShapeType::Sector;
    if (s == "capsule") return ShapeType::Capsule;
    if (s == "ellipse") return ShapeType::Ellipse;
    if (s == "star") return ShapeType::Star;
    if (s == "freehand") return ShapeType::Freehand;
    return ShapeType::Circle;
}

std::string sceneToText(const Scene& s) {
    std::ostringstream o;
    o << "sps-scene 2\n";
    auto q = [](const std::string& t) {
        std::string r = "\"";
        for (char c : t) {
            if (c == '"' || c == '\\') r += '\\';
            r += c;
        }
        return r + "\"";
    };
    o << "name=" << q(s.name) << "\n";
    const Environment& e = s.env;
    o << "env preset=" << q(e.presetName) << " g=" << num(e.g) << " gdir=" << num(e.gDirDeg) << " rho=" << num(e.airDensity)
      << " lin=" << num(e.linearDrag) << " windx=" << num(e.wind.x) << " windy=" << num(e.wind.y) << " fscale=" << num(e.frictionScale)
      << " rscale=" << num(e.restitutionScale) << " ex=" << num(e.electricField.x) << " ey=" << num(e.electricField.y) << " bz=" << num(e.bField)
      << " coulomb=" << (e.coulomb ? 1 : 0) << " k=" << num(e.coulombK) << " dt=" << num(e.timeStep) << " mg=" << (e.mutualGravity ? 1 : 0)
      << " bigG=" << num(e.bigG) << " fluid=" << num(e.fluidDensity) << " flevel=" << num(e.fluidLevel) << " fvisc=" << num(e.fluidViscosity) << " fkind=" << e.fluidKind << "\n";
    for (const ObjectDesc& d : s.objects) {
        o << "object id=" << d.id << " name=" << q(d.name) << " type=" << (d.type == BodyType::Static ? "static" : "dynamic")
          << " shape=" << shapeName(d.shape) << " radius=" << num(d.radius) << " width=" << num(d.width) << " height=" << num(d.height)
          << " sides=" << d.sides << " flip=" << (d.flip ? 1 : 0) << " x=" << num(d.pos.x) << " y=" << num(d.pos.y)
          << " angle=" << num(d.angle) << " vx=" << num(d.vel.x) << " vy=" << num(d.vel.y) << " w=" << num(d.angVel)
          << " mass=" << num(d.mass) << " mus=" << num(d.muStatic) << " muk=" << num(d.muKinetic) << " rest=" << num(d.restitution)
          << " inertia=" << (int)d.inertia << " ik=" << num(d.inertiaCustom) << " fixrot=" << (d.fixedRotation ? 1 : 0)
          << " cd=" << num(d.dragCd) << " area=" << num(d.refArea) << " charge=" << num(d.charge) << " magnet=" << num(d.magnet) << " ferro=" << (d.ferro ? 1 : 0) << " falpha=" << num(d.ferroAlpha) << " fx=" << num(d.force.x)
          << " fy=" << num(d.force.y) << " torque=" << num(d.torque) << " cr=" << num(d.color.r) << " cg=" << num(d.color.g)
          << " cb=" << num(d.color.b) << " ca=" << num(d.color.a) << " sweep=" << num(d.sweepDeg) << " inner=" << num(d.innerRatio)
          << " expl=" << (d.explosive ? 1 : 0) << " be=" << num(d.blastEnergy) << " fuse=" << num(d.fuse) << " frags=" << d.fragments
          << " fk=" << num(d.fragKinetic) << " bs=" << num(d.blastShare);
        if (!d.points.empty()) {
            o << " points=\"";
            for (size_t i = 0; i < d.points.size(); i++) o << (i ? ";" : "") << num(d.points[i].x) << "," << num(d.points[i].y);
            o << "\"";
        }
        o << "\n";
    }
    for (const JointDesc& j : s.joints) {
        o << "joint id=" << j.id << " type=" << (int)j.type << " a=" << j.a << " b=" << j.b << " ax=" << num(j.anchorA.x) << " ay=" << num(j.anchorA.y)
          << " bx=" << num(j.anchorB.x) << " by=" << num(j.anchorB.y) << " len=" << num(j.length) << " k=" << num(j.stiffness) << " c=" << num(j.damping)
          << " gax=" << num(j.groundA.x) << " gay=" << num(j.groundA.y) << " gbx=" << num(j.groundB.x) << " gby=" << num(j.groundB.y)
          << " ratio=" << num(j.ratio) << " motor=" << (j.motor ? 1 : 0) << " ms=" << num(j.motorSpeed) << " mt=" << num(j.motorTorque)
          << " limit=" << (j.limit ? 1 : 0) << " lo=" << num(j.lowerDeg) << " hi=" << num(j.upperDeg) << " axx=" << num(j.axis.x) << " axy=" << num(j.axis.y) << "\n";
    }
    for (const CircuitPart& p : s.parts)
        o << "part id=" << p.id << " type=" << (int)p.type << " x=" << num(p.pos.x) << " y=" << num(p.pos.y) << " rot=" << p.rot << " val=" << num(p.value)
          << " val2=" << num(p.value2) << " closed=" << (p.closed ? 1 : 0) << " name=" << q(p.name) << "\n";
    for (const CircuitWire& w : s.wires) o << "wire a=" << w.a << " ta=" << w.termA << " b=" << w.b << " tb=" << w.termB << "\n";
    return o.str();
}

static bool tokenize(const std::string& line, std::vector<std::pair<std::string, std::string>>& kv, std::string& head) {
    size_t i = 0, n = line.size();
    bool first = true;
    while (i < n) {
        while (i < n && line[i] == ' ') i++;
        if (i >= n) break;
        size_t j = i;
        while (j < n && line[j] != ' ' && line[j] != '=') j++;
        std::string key = line.substr(i, j - i);
        if (j >= n || line[j] == ' ') {
            if (first) head = key;
            first = false;
            i = j;
            continue;
        }
        first = false;
        j++;  // '='
        std::string val;
        if (j < n && line[j] == '"') {
            j++;
            while (j < n && line[j] != '"') {
                if (line[j] == '\\' && j + 1 < n) j++;
                val += line[j++];
            }
            j++;
        } else {
            size_t k = j;
            while (k < n && line[k] != ' ') k++;
            val = line.substr(j, k - j);
            j = k;
        }
        kv.push_back({key, val});
        i = j;
    }
    return true;
}

bool sceneFromText(Scene& s, const std::string& text, std::string* err) {
    Scene out;
    std::istringstream in(text);
    std::string line;
    bool header = false;
    int maxId = 0, maxJoint = 0, maxPart = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::pair<std::string, std::string>> kv;
        std::string head;
        tokenize(line, kv, head);
        if (head == "sps-scene" || head == "fizlab-scene") {
            header = true;
            continue;
        }
        if (!header) {
            if (err) *err = "Not a Sava's Physics Simulator file";
            return false;
        }
        auto D = [&](const std::string& v) { return std::atof(v.c_str()); };
        if (head.empty() && !kv.empty() && kv[0].first == "name") {
            out.name = kv[0].second;
            continue;
        }
        if (head == "env") {
            Environment& e = out.env;
            for (auto& p : kv) {
                if (p.first == "preset") e.presetName = p.second;
                else if (p.first == "g") e.g = D(p.second);
                else if (p.first == "gdir") e.gDirDeg = D(p.second);
                else if (p.first == "rho") e.airDensity = D(p.second);
                else if (p.first == "lin") e.linearDrag = D(p.second);
                else if (p.first == "windx") e.wind.x = D(p.second);
                else if (p.first == "windy") e.wind.y = D(p.second);
                else if (p.first == "fscale") e.frictionScale = D(p.second);
                else if (p.first == "rscale") e.restitutionScale = D(p.second);
                else if (p.first == "ex") e.electricField.x = D(p.second);
                else if (p.first == "ey") e.electricField.y = D(p.second);
                else if (p.first == "bz") e.bField = D(p.second);
                else if (p.first == "coulomb") e.coulomb = D(p.second) != 0;
                else if (p.first == "k") e.coulombK = D(p.second);
                else if (p.first == "dt") e.timeStep = D(p.second);
                else if (p.first == "mg") e.mutualGravity = D(p.second) != 0;
                else if (p.first == "bigG") e.bigG = D(p.second);
                else if (p.first == "fluid") e.fluidDensity = D(p.second);
                else if (p.first == "flevel") e.fluidLevel = D(p.second);
                else if (p.first == "fvisc") e.fluidViscosity = D(p.second);
                else if (p.first == "fkind") e.fluidKind = (int)D(p.second);
            }
        } else if (head == "object") {
            ObjectDesc d;
            for (auto& p : kv) {
                const std::string& k = p.first;
                const std::string& v = p.second;
                if (k == "id") d.id = std::atoi(v.c_str());
                else if (k == "name") d.name = v;
                else if (k == "type") d.type = v == "static" ? BodyType::Static : BodyType::Dynamic;
                else if (k == "shape") d.shape = shapeFrom(v);
                else if (k == "radius") d.radius = D(v);
                else if (k == "width") d.width = D(v);
                else if (k == "height") d.height = D(v);
                else if (k == "sides") d.sides = std::atoi(v.c_str());
                else if (k == "flip") d.flip = D(v) != 0;
                else if (k == "x") d.pos.x = D(v);
                else if (k == "y") d.pos.y = D(v);
                else if (k == "angle") d.angle = D(v);
                else if (k == "vx") d.vel.x = D(v);
                else if (k == "vy") d.vel.y = D(v);
                else if (k == "w") d.angVel = D(v);
                else if (k == "mass") d.mass = D(v);
                else if (k == "mus") d.muStatic = D(v);
                else if (k == "muk") d.muKinetic = D(v);
                else if (k == "rest") d.restitution = D(v);
                else if (k == "inertia") d.inertia = (InertiaModel)std::atoi(v.c_str());
                else if (k == "ik") d.inertiaCustom = D(v);
                else if (k == "fixrot") d.fixedRotation = D(v) != 0;
                else if (k == "cd") d.dragCd = D(v);
                else if (k == "area") d.refArea = D(v);
                else if (k == "charge") d.charge = D(v);
                else if (k == "magnet") d.magnet = D(v);
                else if (k == "ferro") d.ferro = D(v) != 0;
                else if (k == "falpha") d.ferroAlpha = D(v);
                else if (k == "fx") d.force.x = D(v);
                else if (k == "fy") d.force.y = D(v);
                else if (k == "torque") d.torque = D(v);
                else if (k == "cr") d.color.r = (float)D(v);
                else if (k == "cg") d.color.g = (float)D(v);
                else if (k == "cb") d.color.b = (float)D(v);
                else if (k == "ca") d.color.a = (float)D(v);
                else if (k == "sweep") d.sweepDeg = D(v);
                else if (k == "inner") d.innerRatio = D(v);
                else if (k == "expl") d.explosive = D(v) != 0;
                else if (k == "be") d.blastEnergy = D(v);
                else if (k == "fuse") d.fuse = D(v);
                else if (k == "frags") d.fragments = std::atoi(v.c_str());
                else if (k == "fk") d.fragKinetic = D(v);
                else if (k == "bs") d.blastShare = D(v);
                else if (k == "points") {
                    std::istringstream ps(v);
                    std::string item;
                    while (std::getline(ps, item, ';')) {
                        size_t c = item.find(',');
                        if (c != std::string::npos) d.points.push_back(Vec2(std::atof(item.substr(0, c).c_str()), std::atof(item.substr(c + 1).c_str())));
                    }
                }
            }
            if (d.id <= 0) d.id = ++maxId;
            maxId = std::max(maxId, d.id);
            clampSpeed(d);
            out.objects.push_back(d);
        } else if (head == "joint") {
            JointDesc j;
            for (auto& p : kv) {
                const std::string& k = p.first;
                const std::string& v = p.second;
                if (k == "id") j.id = std::atoi(v.c_str());
                else if (k == "type") j.type = (JointType)std::atoi(v.c_str());
                else if (k == "a") j.a = std::atoi(v.c_str());
                else if (k == "b") j.b = std::atoi(v.c_str());
                else if (k == "ax") j.anchorA.x = D(v);
                else if (k == "ay") j.anchorA.y = D(v);
                else if (k == "bx") j.anchorB.x = D(v);
                else if (k == "by") j.anchorB.y = D(v);
                else if (k == "len") j.length = D(v);
                else if (k == "k") j.stiffness = D(v);
                else if (k == "c") j.damping = D(v);
                else if (k == "gax") j.groundA.x = D(v);
                else if (k == "gay") j.groundA.y = D(v);
                else if (k == "gbx") j.groundB.x = D(v);
                else if (k == "gby") j.groundB.y = D(v);
                else if (k == "ratio") j.ratio = D(v);
                else if (k == "motor") j.motor = D(v) != 0;
                else if (k == "ms") j.motorSpeed = D(v);
                else if (k == "mt") j.motorTorque = D(v);
                else if (k == "limit") j.limit = D(v) != 0;
                else if (k == "lo") j.lowerDeg = D(v);
                else if (k == "hi") j.upperDeg = D(v);
                else if (k == "axx") j.axis.x = D(v);
                else if (k == "axy") j.axis.y = D(v);
            }
            if (j.id <= 0) j.id = ++maxJoint;
            maxJoint = std::max(maxJoint, j.id);
            out.joints.push_back(j);
        } else if (head == "part") {
            CircuitPart pt;
            for (auto& p : kv) {
                const std::string& k = p.first;
                const std::string& v = p.second;
                if (k == "id") pt.id = std::atoi(v.c_str());
                else if (k == "type") pt.type = (PartType)std::atoi(v.c_str());
                else if (k == "x") pt.pos.x = D(v);
                else if (k == "y") pt.pos.y = D(v);
                else if (k == "rot") pt.rot = std::atoi(v.c_str()) & 3;
                else if (k == "val") pt.value = D(v);
                else if (k == "val2") pt.value2 = D(v);
                else if (k == "closed") pt.closed = D(v) != 0;
                else if (k == "name") pt.name = v;
            }
            if (pt.id <= 0) pt.id = ++maxPart;
            maxPart = std::max(maxPart, pt.id);
            out.parts.push_back(pt);
        } else if (head == "wire") {
            CircuitWire w;
            for (auto& p : kv) {
                if (p.first == "a") w.a = std::atoi(p.second.c_str());
                else if (p.first == "ta") w.termA = std::atoi(p.second.c_str());
                else if (p.first == "b") w.b = std::atoi(p.second.c_str());
                else if (p.first == "tb") w.termB = std::atoi(p.second.c_str());
            }
            out.wires.push_back(w);
        }
    }
    if (!header) {
        if (err) *err = "Not a Sava's Physics Simulator file";
        return false;
    }
    out.nextId = maxId + 1;
    out.nextJointId = maxJoint + 1;
    out.nextPartId = maxPart + 1;
    s = out;
    return true;
}

bool saveScene(const Scene& s, const std::string& path, std::string* err) {
    std::ofstream f(path, std::ios::binary);
    if (!f) {
        if (err) *err = "Cannot write " + path;
        return false;
    }
    f << sceneToText(s);
    return true;
}
bool loadScene(Scene& s, const std::string& path, std::string* err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        if (err) *err = "Cannot open " + path;
        return false;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    return sceneFromText(s, ss.str(), err);
}

}  // namespace phys
