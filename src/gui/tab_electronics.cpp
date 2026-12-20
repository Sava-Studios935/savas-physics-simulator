// Electronics Lab: build circuits from batteries, resistors, bulbs, LEDs, capacitors ... and watch the exact
// (modified nodal analysis) solution live. Parts snap together; drag from one dot to another to wire them.
#include "labkit.h"
#include "../phys/circuit.h"
#include "labio.h"
#include "shell.h"
#include "undo.h"
#include "app.h"
#include "glass.h"
#include <cstdlib>
#include <cstring>
#include <set>

namespace ui {
namespace {
using namespace lab;
using phys::CircuitPart;
using phys::CircuitWire;
using phys::PartType;
using phys::PartState;
using phys::Vec2;

constexpr double kGrid = 0.3;          // placement grid (m); terminals of a part are 1.2 m apart
constexpr double kSnapTerm = 0.2;      // a terminal this close to another one is pulled onto it


const char* partKey(PartType t) {
    switch (t) {
        case PartType::Battery: return "part.battery";   case PartType::Resistor: return "part.resistor";
        case PartType::Bulb: return "part.bulb";         case PartType::Switch: return "part.switch";
        case PartType::Capacitor: return "part.capacitor"; case PartType::Ammeter: return "part.ammeter";
        case PartType::Voltmeter: return "part.voltmeter"; case PartType::Diode: return "Diode";
        case PartType::LED: return "LED";                case PartType::Inductor: return "Inductor";
        case PartType::ACSource: return "AC source";     case PartType::Rheostat: return "Rheostat";
        case PartType::Fuse: return "Fuse";              case PartType::CurrentSource: return "Current source";
        case PartType::SparkGap: return "Spark gap";
    }
    return "Part";
}
const char* partUnit(PartType t) {
    switch (t) {
        case PartType::Battery: case PartType::Diode: case PartType::LED: case PartType::ACSource: case PartType::SparkGap: return "V";
        case PartType::Resistor: case PartType::Bulb: case PartType::Rheostat: return "\xCE\xA9";
        case PartType::Capacitor: return "F";
        case PartType::Inductor: return "H";
        case PartType::Fuse: case PartType::CurrentSource: return "A";
        default: return "";
    }
}

// 4.7 kΩ, 250 mV, 12 µA ... : always the SI prefix that keeps the number between 1 and 1000
std::string eng(double v, const char* unit, int sig = 3) {
    if (!std::isfinite(v)) return std::string("? ") + unit;
    double floor_ = !std::strcmp(unit, "A") ? 1e-9 : !std::strcmp(unit, "V") ? 1e-6 : !std::strcmp(unit, "W") ? 1e-12 : 1e-13;   // numerical noise of the solver reads as zero
    if (std::fabs(v) < floor_) return std::string("0 ") + unit;
    static const char* pre[] = {"p", "n", "\xC2\xB5", "m", "", "k", "M", "G"};   // 1e-12 ... 1e9
    double a = std::fabs(v);
    int e = (int)std::floor(std::log10(a) / 3.0);
    e = std::clamp(e, -4, 3);
    char b[48];
    for (int tries = 0; tries < 2; tries++) {
        double m = v / std::pow(1000.0, e);
        std::snprintf(b, sizeof b, "%.*g", sig, m);
        if (std::strchr(b, 'e') && e < 3) { e++; continue; }   // 999.9 -> "1e+03": go one prefix up
        break;
    }
    return std::string(b) + " " + pre[e + 4] + unit;
}
// number with optional SI suffix: "4.7k", "100m", "10u", "2.2M"
bool parseEng(const char* s, double& out) {
    char* end;
    double v = std::strtod(s, &end);
    if (end == s) return false;
    while (*end == ' ') end++;
    unsigned char c = (unsigned char)*end;
    if (c == 0xC2 && (unsigned char)end[1] == 0xB5) c = 'u';
    switch (c) {
        case 'p': v *= 1e-12; break;  case 'n': v *= 1e-9; break;  case 'u': v *= 1e-6; break;  case 'm': v *= 1e-3; break;
        case 'k': case 'K': v *= 1e3; break;  case 'M': v *= 1e6; break;  case 'G': v *= 1e9; break;
        default: break;
    }
    out = v;
    return std::isfinite(v);
}

const double kZero = 0.0, kOne = 1.0, kTenth = 0.1, kFive = 5.0;
struct Clip { std::vector<CircuitPart> parts; std::vector<CircuitWire> wires; };

struct State {
    phys::Scene sc;
    phys::Circuit circ;
    PView view;
    bool viewInit = false, init = false;
    std::set<int> sel;
    int selWire = -1;
    bool placing = false;
    PartType placeType = PartType::Resistor;
    int placeRot = 0;
    enum Drag { None, Move, WireDrag, Band } drag = None;
    Vec2 dragStart;
    std::vector<std::pair<int, Vec2>> dragOrig;
    ImVec2 dragStartPx, bandA;
    bool dragMoved = false, dragShift = false;
    int dragPart = -1;
    std::vector<CircuitWire> touch;   // wires that only exist because two dots touched, recorded when a move starts
    int wirePart = -1, wireTerm = 0;
    bool running = true;
    double speed = 1.0, phase = 0;
    bool showAdv = false, fitPending = true;
    Clip clip;
    int pasteN = 0;
    UndoStack undo;
    std::string warn;
};
State E;

// ------------------------------------------------------------------ model <-> text
std::string modelText() {
    std::string o;
    char b[512];
    std::snprintf(b, sizeof b, "next %d\n", E.sc.nextPartId);
    o += b;
    for (auto& p : E.sc.parts) {
        std::snprintf(b, sizeof b, "part %d %d %.9g %.9g %d %.12g %.12g %d %s\n", p.id, (int)p.type, p.pos.x, p.pos.y, p.rot, p.value, p.value2, p.closed ? 1 : 0, labEnc(p.name).c_str());
        o += b;
    }
    for (auto& w : E.sc.wires) {
        std::snprintf(b, sizeof b, "wire %d %d %d %d\n", w.a, w.termA, w.b, w.termB);
        o += b;
    }
    return o;
}
bool loadModel(const std::string& body, phys::Scene& out) {
    LabText t(body);
    if (!t.get("next")) return false;
    phys::Scene s;
    auto N = [](const std::vector<std::string>& l, size_t i) { return i < l.size() ? std::atof(l[i].c_str()) : 0.0; };
    std::set<int> ids;
    for (auto l : t.all("part")) {
        if (l->size() < 10) return false;
        CircuitPart p;
        p.id = (int)N(*l, 1);
        int ty = (int)N(*l, 2);
        if (ty < 0 || ty > (int)PartType::SparkGap || p.id <= 0 || ids.count(p.id)) return false;
        p.type = (PartType)ty;
        p.pos = Vec2(N(*l, 3), N(*l, 4));
        p.rot = ((int)N(*l, 5)) & 3;
        p.value = N(*l, 6); p.value2 = N(*l, 7);
        p.closed = N(*l, 8) != 0;
        p.name = labDec((*l)[9]);
        if (!std::isfinite(p.pos.x) || !std::isfinite(p.pos.y) || !std::isfinite(p.value) || !std::isfinite(p.value2)) return false;
        if (p.name == " ") p.name.clear();
        ids.insert(p.id);
        s.parts.push_back(p);
        if (s.parts.size() > 600) return false;
    }
    for (auto l : t.all("wire")) {
        if (l->size() < 5) return false;
        CircuitWire w;
        w.a = (int)N(*l, 1); w.termA = (int)N(*l, 2) & 1; w.b = (int)N(*l, 3); w.termB = (int)N(*l, 4) & 1;
        if (!ids.count(w.a) || !ids.count(w.b)) return false;
        s.wires.push_back(w);
    }
    int mx = 0;
    for (auto& p : s.parts) mx = std::max(mx, p.id);
    s.nextPartId = std::max((int)t.num("next", 1, 1), mx + 1);
    out = s;
    return true;
}

// ------------------------------------------------------------------ geometry
ImVec2 partPt(const CircuitPart& p, double u, double v) {
    Vec2 t0 = phys::partTerminal(p, 0), t1 = phys::partTerminal(p, 1);
    Vec2 a = (t1 - t0).unit(), n = a.perp();
    Vec2 w = p.pos + a * u + n * v;
    return E.view.toScreen(w.x, w.y);
}
std::vector<Vec2> wirePath(const CircuitWire& w) {
    const CircuitPart* pa = E.sc.findPart(w.a);
    const CircuitPart* pb = E.sc.findPart(w.b);
    std::vector<Vec2> out;
    if (!pa || !pb) return out;
    Vec2 A = phys::partTerminal(*pa, w.termA), B = phys::partTerminal(*pb, w.termB);
    out.push_back(A);
    if (std::fabs(A.x - B.x) < 1e-6 || std::fabs(A.y - B.y) < 1e-6) { out.push_back(B); return out; }
    if (std::fabs(B.x - A.x) >= std::fabs(B.y - A.y)) {
        double mx = 0.5 * (A.x + B.x);
        out.push_back(Vec2(mx, A.y)); out.push_back(Vec2(mx, B.y));
    } else {
        double my = 0.5 * (A.y + B.y);
        out.push_back(Vec2(A.x, my)); out.push_back(Vec2(B.x, my));
    }
    out.push_back(B);
    return out;
}
bool termConnected(int part, int term) {
    for (auto& w : E.sc.wires) if ((w.a == part && w.termA == term) || (w.b == part && w.termB == term)) return true;
    return false;
}
double wireCurrent(const CircuitWire& w) {
    auto count = [&](int part, int term) {
        int c = 0;
        for (auto& x : E.sc.wires) if ((x.a == part && x.termA == term) || (x.b == part && x.termB == term)) c++;
        return std::max(c, 1);
    };
    auto flowOut = [&](int part, int term) {
        const PartState* ps = E.circ.state(part);
        if (!ps) return 0.0;
        return (term == 1 ? ps->i : -ps->i) / count(part, term);
    };
    if (count(w.a, w.termA) == 1) return flowOut(w.a, w.termA);
    if (count(w.b, w.termB) == 1) return -flowOut(w.b, w.termB);
    return flowOut(w.a, w.termA);
}
bool hitTerminal(Vec2 m, double r, int& part, int& term, int skipPart = -1) {
    double best = r * r;
    bool f = false;
    for (auto& p : E.sc.parts) {
        if (p.id == skipPart) continue;
        for (int t = 0; t < 2; t++) {
            double d2 = (phys::partTerminal(p, t) - m).len2();
            if (d2 < best) { best = d2; part = p.id; term = t; f = true; }
        }
    }
    return f;
}
int hitPart(Vec2 m) {
    for (int i = (int)E.sc.parts.size() - 1; i >= 0; i--) {
        auto& p = E.sc.parts[i];
        Vec2 a = (phys::partTerminal(p, 1) - phys::partTerminal(p, 0)).unit();
        Vec2 d = m - p.pos;
        double u = d.dot(a), v = d.dot(a.perp());
        if (std::fabs(u) < 0.62 && std::fabs(v) < 0.42) return p.id;
    }
    return -1;
}
int hitWire(Vec2 m, double tol) {
    for (int i = (int)E.sc.wires.size() - 1; i >= 0; i--) {
        auto path = wirePath(E.sc.wires[i]);
        for (size_t k = 0; k + 1 < path.size(); k++) {
            Vec2 a = path[k], b = path[k + 1], ab = b - a;
            double l2 = ab.len2();
            if (l2 < 1e-9) continue;
            double t = std::clamp((m - a).dot(ab) / l2, 0.0, 1.0);
            if ((a + ab * t - m).len() < tol) return i;
        }
    }
    return -1;
}
bool wireExists(int a, int ta, int b, int tb) {
    for (auto& w : E.sc.wires)
        if ((w.a == a && w.termA == ta && w.b == b && w.termB == tb) || (w.b == a && w.termB == ta && w.a == b && w.termA == tb)) return true;
    return false;
}
void addWire(int a, int ta, int b, int tb) {
    if (a == b && ta == tb) return;
    if (wireExists(a, ta, b, tb)) return;
    CircuitWire w; w.a = a; w.termA = ta; w.b = b; w.termB = tb;
    E.sc.wires.push_back(w);
}
// terminals that lie on top of each other become connected (parts lying on top of each other are left alone: that would short them)
void autoConnect(const std::vector<int>& ids) {
    for (int id : ids) {
        CircuitPart* p = E.sc.findPart(id);
        if (!p) continue;
        for (int t = 0; t < 2; t++) {
            Vec2 q = phys::partTerminal(*p, t);
            for (auto& o : E.sc.parts) {
                if (o.id == id || (o.pos - p->pos).len() < 0.5) continue;
                for (int u = 0; u < 2; u++)
                    if ((phys::partTerminal(o, u) - q).len() < 0.06) addWire(id, t, o.id, u);
            }
        }
    }
}
// wires of the given parts that are just two touching dots (zero length)
std::vector<CircuitWire> touchingWires(const std::set<int>& ids) {
    std::vector<CircuitWire> out;
    for (auto& w : E.sc.wires) {
        if (!ids.count(w.a) && !ids.count(w.b)) continue;
        const CircuitPart* a = E.sc.findPart(w.a); const CircuitPart* b = E.sc.findPart(w.b);
        if (a && b && (phys::partTerminal(*a, w.termA) - phys::partTerminal(*b, w.termB)).len() < 0.06) out.push_back(w);
    }
    return out;
}
// after a move / rotation: touching connections that were pulled apart disappear instead of turning into long wires
void dropPulledApart(const std::vector<CircuitWire>& before) {
    for (auto& w : before) {
        const CircuitPart* a = E.sc.findPart(w.a); const CircuitPart* b = E.sc.findPart(w.b);
        if (!a || !b || (phys::partTerminal(*a, w.termA) - phys::partTerminal(*b, w.termB)).len() < 0.06) continue;
        for (size_t i = 0; i < E.sc.wires.size(); i++) {
            auto& x = E.sc.wires[i];
            if (x.a == w.a && x.termA == w.termA && x.b == w.b && x.termB == w.termB) { E.sc.wires.erase(E.sc.wires.begin() + i); break; }
        }
    }
}
void rotateParts(const std::set<int>& ids) {
    auto before = touchingWires(ids);
    for (int id : ids) if (CircuitPart* p = E.sc.findPart(id)) p->rot = (p->rot + 1) & 3;
    dropPulledApart(before);
    autoConnect(std::vector<int>(ids.begin(), ids.end()));
}

CircuitPart defaultPart(PartType t, Vec2 pos) {
    CircuitPart p;
    p.type = t; p.pos = pos;
    switch (t) {
        case PartType::Battery: p.value = 9; p.value2 = 0.2; break;
        case PartType::Resistor: p.value = 100; break;
        case PartType::Bulb: p.value = 12; p.value2 = 6; break;
        case PartType::Switch: p.closed = true; break;
        case PartType::Capacitor: p.value = 1e-3; break;
        case PartType::Diode: p.value = 0.7; break;
        case PartType::LED: p.value = 2.0; p.value2 = 0.05; break;
        case PartType::Inductor: p.value = 0.1; break;
        case PartType::ACSource: p.value = 10; p.value2 = 1; break;
        case PartType::Rheostat: p.value = 100; p.value2 = 0.5; break;
        case PartType::Fuse: p.value = 0.5; break;
        case PartType::CurrentSource: p.value = 0.01; break;
        case PartType::SparkGap: p.value = 100; break;
        default: break;
    }
    return p;
}

// pull a part (or a group) so that its terminals land on free grid points / on other terminals
Vec2 snapDelta(const std::vector<int>& moving, Vec2 delta) {
    // grid snap on the first part
    const CircuitPart* first = E.sc.findPart(moving.empty() ? -1 : moving[0]);
    if (!first) return delta;
    Vec2 np = first->pos + delta;
    np.x = std::round(np.x / kGrid) * kGrid; np.y = std::round(np.y / kGrid) * kGrid;
    Vec2 d = np - first->pos;
    // magnet to terminals of parts that stay
    double best = kSnapTerm;
    Vec2 fix(0, 0);
    bool any = false;
    std::set<int> mv(moving.begin(), moving.end());
    for (int id : moving) {
        const CircuitPart* p = E.sc.findPart(id);
        if (!p) continue;
        for (int t = 0; t < 2; t++) {
            Vec2 q = phys::partTerminal(*p, t) + d;
            for (auto& o : E.sc.parts) {
                if (mv.count(o.id)) continue;
                for (int u = 0; u < 2; u++) {
                    Vec2 g = phys::partTerminal(o, u) - q;
                    if (g.len() < best) { best = g.len(); fix = g; any = true; }
                }
            }
        }
    }
    return any ? d + fix : d;
}

// ------------------------------------------------------------------ examples
struct Builder {
    int add(PartType t, double x, double y, int rot, double v = NAN, double v2 = NAN) {
        CircuitPart p = defaultPart(t, Vec2(x, y));
        p.rot = rot;
        if (!std::isnan(v)) p.value = v;
        if (!std::isnan(v2)) p.value2 = v2;
        return E.sc.addPart(p).id;
    }
    void wire(int a, int ta, int b, int tb) { addWire(a, ta, b, tb); }
};
void clearAll() { E.sc = phys::Scene(); E.sel.clear(); E.selWire = -1; E.placing = false; E.fitPending = true; }
void example(int k) {
    clearAll();
    Builder B;
    const double NA = NAN;
    switch (k) {
        case 0: {   // bulb and switch
            int bat = B.add(PartType::Battery, 0, 0, 1, 9, 0.2), sw = B.add(PartType::Switch, 2, 1.8, 0), bu = B.add(PartType::Bulb, 4, 0, 3, 12, 6);
            B.wire(bat, 1, sw, 0); B.wire(sw, 1, bu, 0); B.wire(bu, 1, bat, 0);
            E.sc.findPart(sw)->closed = false;
            break;
        }
        case 1: {   // series: current is the same everywhere, voltages add up
            int bat = B.add(PartType::Battery, 0, 0, 1, 12, 0.1), r1 = B.add(PartType::Resistor, 2.4, 1.8, 0, 100), r2 = B.add(PartType::Resistor, 4.8, 1.8, 0, 200);
            int am = B.add(PartType::Ammeter, 6.6, 0, 3);
            B.wire(bat, 1, r1, 0); B.wire(r1, 1, r2, 0); B.wire(r2, 1, am, 0); B.wire(am, 1, bat, 0);
            break;
        }
        case 2: {   // parallel bulbs
            int bat = B.add(PartType::Battery, 0, 0, 1, 9, 0.2), b1 = B.add(PartType::Bulb, 3, 0, 1, 12, 6), b2 = B.add(PartType::Bulb, 5.4, 0, 1, 12, 6);
            B.wire(bat, 1, b1, 1); B.wire(b1, 1, b2, 1); B.wire(bat, 0, b1, 0); B.wire(b1, 0, b2, 0);
            break;
        }
        case 3: {   // voltage divider
            int bat = B.add(PartType::Battery, 0, 0, 1, 10, 0.05), r1 = B.add(PartType::Resistor, 3, 1.2, 3, 3000), r2 = B.add(PartType::Resistor, 3, -1.2, 3, 2000);
            int vm = B.add(PartType::Voltmeter, 5.4, -1.2, 3);
            B.wire(bat, 1, r1, 0); B.wire(r1, 1, r2, 0); B.wire(r2, 1, bat, 0); B.wire(r2, 0, vm, 0); B.wire(r2, 1, vm, 1);
            break;
        }
        case 4: {   // RC charging
            int bat = B.add(PartType::Battery, 0, 0, 1, 5, 0.05), sw = B.add(PartType::Switch, 1.2, 1.8, 0), r = B.add(PartType::Resistor, 3.6, 1.8, 0, 1000);
            int c = B.add(PartType::Capacitor, 5.4, 0, 3, 1e-3), vm = B.add(PartType::Voltmeter, 7.8, 0, 3);
            E.sc.findPart(sw)->closed = false;
            B.wire(bat, 1, sw, 0); B.wire(sw, 1, r, 0); B.wire(r, 1, c, 0); B.wire(c, 1, bat, 0); B.wire(c, 0, vm, 0); B.wire(c, 1, vm, 1);
            break;
        }
        case 5: {   // LED with its resistor
            int bat = B.add(PartType::Battery, 0, 0, 1, 9, 0.2), r = B.add(PartType::Resistor, 1.8, 1.8, 0, 470), led = B.add(PartType::LED, 4.2, 0, 3, 2.0, 0.05);
            B.wire(bat, 1, r, 0); B.wire(r, 1, led, 0); B.wire(led, 1, bat, 0);
            break;
        }
        case 6: {   // half-wave rectifier
            int ac = B.add(PartType::ACSource, 0, 0, 1, 8, 1), d = B.add(PartType::Diode, 2.4, 1.8, 0), r = B.add(PartType::Resistor, 4.8, 0, 3, 100);
            B.wire(ac, 1, d, 0); B.wire(d, 1, r, 0); B.wire(r, 1, ac, 0);
            break;
        }
        case 7: {   // fuse
            int bat = B.add(PartType::Battery, 0, 0, 1, 9, 0.1), sw = B.add(PartType::Switch, 1.2, 1.8, 0), f = B.add(PartType::Fuse, 3, 1.8, 0, 0.5), r = B.add(PartType::Resistor, 5.4, 0, 3, 10);
            E.sc.findPart(sw)->closed = false;
            B.wire(bat, 1, sw, 0); B.wire(sw, 1, f, 0); B.wire(f, 1, r, 0); B.wire(r, 1, bat, 0);
            break;
        }
        case 8: {   // Marx generator: N capacitor stages charge in parallel off the same 2 kV rail through a resistor
                    // ladder; once every stage is charged, a chain of spark gaps breaks down almost together, stacking
                    // all N stages in series for an instant and pushing the output to roughly N x the charging voltage.
                    // Verified numerically (/tmp/marx_n.cpp) before wiring up: 5 stages at 2000 V charge to a real,
                    // repeatable ~9-9.2 kV spike (ideal 10 kV) with these R/C values, under the GUI's own time step.
            const int N = 5;
            const double Vcharge = 2000, Rc = 1e6, Cstage = 2e-6, Vbreak = 1900, RL = 2e7;
            int bat = B.add(PartType::Battery, 0, 0, 1, Vcharge, 1);
            std::vector<int> topR(N), botR(N), cap(N);
            for (int i = 0; i < N; i++) {
                double y = i * 1.8;
                topR[i] = B.add(PartType::Resistor, 1.8, y + 0.9, 0, Rc);
                botR[i] = B.add(PartType::Resistor, 1.8, y - 0.9, 0, Rc);
                cap[i] = B.add(PartType::Capacitor, 3.6, y, 3, Cstage);
                B.wire(bat, 1, topR[i], 0); B.wire(topR[i], 1, cap[i], 0);
                B.wire(cap[i], 1, botR[i], 0); B.wire(botR[i], 1, bat, 0);
            }
            for (int i = 0; i < N - 1; i++) {
                int g = B.add(PartType::SparkGap, 3.6, i * 1.8 + 0.9, 1, Vbreak);
                B.wire(cap[i], 1, g, 0); B.wire(g, 1, cap[i + 1], 0);
            }
            int rl = B.add(PartType::Resistor, 6, (N - 1) * 0.9, 1, RL), vm = B.add(PartType::Voltmeter, 7.8, (N - 1) * 0.9, 1);
            B.wire(cap[0], 0, rl, 0); B.wire(rl, 1, cap[N - 1], 1);
            B.wire(cap[0], 0, vm, 0); B.wire(vm, 1, cap[N - 1], 1);
            break;
        }
        default: break;
    }
    E.circ.load(E.sc);
}
const char* kExamples[] = {"Bulb and switch", "Resistors in series", "Bulbs in parallel", "Voltage divider", "Charging a capacitor (RC)", "LED with its resistor", "Half-wave rectifier", "A fuse that blows", "Marx generator"};

// ------------------------------------------------------------------ drawing
void drawPart(ImDrawList* dl, const CircuitPart& p, bool ghost = false) {
    const PartState* ps = ghost ? nullptr : E.circ.state(p.id);
    float d = dpiScale;
    ImU32 ink = IM_COL32(50, 56, 72, 255);
    float pxm = (float)E.view.sx;
    float zs = std::clamp(pxm / 60.0f, 0.4f, 1.0f);   // zoomed far out the strokes and dots shrink with the symbols instead of piling up
    float th = 2.6f * d * zs;
    bool selected = E.sel.count(p.id) > 0;
    auto L = [&](double u0, double v0, double u1, double v1, ImU32 c = 0, float t = 0) { dl->AddLine(partPt(p, u0, v0), partPt(p, u1, v1), c ? c : ink, t > 0 ? t : th); };
    if (selected || ghost) {
        ImVec2 poly[4] = {partPt(p, -0.66, 0.4), partPt(p, 0.66, 0.4), partPt(p, 0.66, -0.4), partPt(p, -0.66, -0.4)};
        dl->AddConvexPolyFilled(poly, 4, withAlpha(col::accent, ghost ? 30 : 45));
        dl->AddPolyline(poly, 4, withAlpha(col::accent, ghost ? 140 : 200), ImDrawFlags_Closed, 2.0f);
    }
    std::string above = (p.type == PartType::Switch || p.type == PartType::Ammeter || p.type == PartType::Voltmeter) ? "" : eng(p.value, partUnit(p.type));
    std::string below;
    switch (p.type) {
        case PartType::Resistor: {
            ImVec2 q[4] = {partPt(p, -0.3, 0.12), partPt(p, 0.3, 0.12), partPt(p, 0.3, -0.12), partPt(p, -0.3, -0.12)};
            dl->AddConvexPolyFilled(q, 4, IM_COL32(255, 244, 225, 255));
            dl->AddPolyline(q, 4, ink, ImDrawFlags_Closed, th);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            break;
        }
        case PartType::Battery: {
            L(-0.6, 0, -0.07, 0); L(0.07, 0, 0.6, 0);
            L(-0.07, -0.11, -0.07, 0.11, ink, 4.0f * d);
            L(0.07, -0.24, 0.07, 0.24, ink, 3.0f * d);
            ImVec2 pl = partPt(p, 0.34, 0.2), mi = partPt(p, -0.34, 0.2);
            dl->AddText(fonts.bold, fonts.bold->FontSize, ImVec2(pl.x - 4, pl.y - 8), IM_COL32(210, 60, 60, 255), "+");
            dl->AddText(fonts.bold, fonts.bold->FontSize, ImVec2(mi.x - 4, mi.y - 8), IM_COL32(60, 90, 210, 255), "\xE2\x88\x92");
            break;
        }
        case PartType::Bulb: {
            ImVec2 c = partPt(p, 0, 0);
            float r = 0.3f * pxm;
            double br = (ps && !ps->burned) ? std::min(1.0, ps->brightness) : 0.0;
            if (br > 0.01) for (int k = 3; k >= 1; k--) dl->AddCircleFilled(c, r * (1.0f + 0.55f * k * (float)br), IM_COL32(255, 220, 80, (int)(40 * br)), 40);
            ImU32 fill = (ps && ps->burned) ? IM_COL32(120, 120, 125, 255) : IM_COL32(250, (int)(250 - 10 * br), (int)(245 - 165 * br), 255);
            dl->AddCircleFilled(c, r, fill, 40);
            dl->AddCircle(c, r, ink, 40, th);
            dl->AddLine(partPt(p, -0.21, 0.21), partPt(p, 0.21, -0.21), ink, th * 0.7f);
            dl->AddLine(partPt(p, -0.21, -0.21), partPt(p, 0.21, 0.21), ink, th * 0.7f);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            if (ps && ps->burned) below = TR("circ.burned");
            else if (ps) below = eng(ps->power, "W");
            break;
        }
        case PartType::Switch: {
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            dl->AddCircleFilled(partPt(p, -0.3, 0), 4 * d, ink);
            dl->AddCircleFilled(partPt(p, 0.3, 0), 4 * d, ink);
            if (p.closed) L(-0.3, 0, 0.3, 0, IM_COL32(40, 160, 80, 255), 3.6f * d);
            else L(-0.3, 0, 0.22, 0.26, IM_COL32(210, 80, 60, 255), 3.6f * d);
            above = p.closed ? TR("circ.closed") : TR("circ.open");
            break;
        }
        case PartType::Capacitor: {
            L(-0.6, 0, -0.06, 0); L(0.06, 0, 0.6, 0);
            L(-0.06, -0.24, -0.06, 0.24, ink, 3.6f * d);
            L(0.06, -0.24, 0.06, 0.24, ink, 3.6f * d);
            if (ps) below = eng(-ps->v, "V");
            break;
        }
        case PartType::Ammeter:
        case PartType::Voltmeter: {
            ImVec2 c = partPt(p, 0, 0);
            float r = 0.3f * pxm;
            dl->AddCircleFilled(c, r, IM_COL32(240, 248, 255, 255), 40);
            dl->AddCircle(c, r, ink, 40, th);
            const char* ch = p.type == PartType::Ammeter ? "A" : "V";
            ImVec2 ts = fonts.bold->CalcTextSizeA(fonts.bold->FontSize, FLT_MAX, 0, ch);
            dl->AddText(fonts.bold, fonts.bold->FontSize, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), ink, ch);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            if (ps) below = p.type == PartType::Ammeter ? eng(std::fabs(ps->i), "A", 4) : eng(std::fabs(ps->v), "V", 4);
            break;
        }
        case PartType::Diode: case PartType::LED: {
            bool led = p.type == PartType::LED;
            bool burnt = ps && ps->burned;
            ImU32 lc = p.value < 2.3 ? IM_COL32(255, 70, 50, 255) : p.value < 2.7 ? IM_COL32(60, 210, 90, 255) : IM_COL32(70, 120, 255, 255);
            double br = (led && ps && !burnt) ? std::min(1.5, ps->brightness) : 0.0;
            double gl = std::min(1.0, std::sqrt(br));   // eyes respond roughly like a square root: 1 mA already shows a faint glow
            if (gl > 0.03) {
                ImVec2 c = partPt(p, 0, 0);
                float pulse = 1.0f + 0.04f * std::sin((float)ImGui::GetTime() * 6.0f);
                for (int k = 10; k >= 1; k--) {
                    float f = k / 10.0f;
                    dl->AddCircleFilled(c, (0.18f + 0.95f * f * (0.55f + 0.45f * (float)gl)) * pxm * pulse, withAlpha(lc, (int)((14 + 26 * (1.0f - f)) * gl)), 48);
                }
                dl->AddCircleFilled(c, 0.16f * pxm, withAlpha(IM_COL32(255, 255, 255, 255), (int)(170 * gl)), 32);
            }
            ImVec2 tri[3] = {partPt(p, -0.17, 0.2), partPt(p, -0.17, -0.2), partPt(p, 0.17, 0)};
            dl->AddConvexPolyFilled(tri, 3, burnt ? IM_COL32(120, 120, 125, 255) : led ? withAlpha(lc, (int)(110 + 145 * gl)) : IM_COL32(235, 238, 245, 255));
            dl->AddPolyline(tri, 3, ink, ImDrawFlags_Closed, th);
            L(0.17, -0.22, 0.17, 0.22); L(-0.6, 0, -0.17, 0); L(0.17, 0, 0.6, 0);
            if (led) { L(-0.02, 0.26, 0.1, 0.4, lc, 2.2f * d); L(0.1, 0.22, 0.22, 0.36, lc, 2.2f * d); }
            if (burnt) below = TR("circ.burned");
            else if (ps) below = eng(std::fabs(ps->i), "A");
            break;
        }
        case PartType::Inductor: {
            L(-0.6, 0, -0.36, 0); L(0.36, 0, 0.6, 0);
            for (int k = 0; k < 4; k++) {
                ImVec2 pts[17];
                for (int i = 0; i <= 16; i++) { double a = 3.14159265 - 3.14159265 * i / 16; pts[i] = partPt(p, -0.27 + 0.18 * k + 0.09 + 0.09 * std::cos(a), 0.14 * std::sin(a)); }
                dl->AddPolyline(pts, 17, ink, 0, th);
            }
            if (ps) below = eng(std::fabs(ps->i), "A");
            break;
        }
        case PartType::ACSource: {
            ImVec2 c = partPt(p, 0, 0); float r = 0.3f * pxm;
            dl->AddCircleFilled(c, r, IM_COL32(255, 250, 235, 255), 40); dl->AddCircle(c, r, ink, 40, th);
            ImVec2 pts[25];
            for (int i = 0; i <= 24; i++) pts[i] = partPt(p, -0.2 + 0.4 * i / 24, 0.1 * std::sin(2 * 3.14159265 * i / 24));
            dl->AddPolyline(pts, 25, ink, 0, th * 0.8f);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            above = eng(p.value, "V") + ", " + eng(p.value2, "Hz");
            if (ps) below = eng(ps->i, "A");
            break;
        }
        case PartType::Rheostat: {
            ImVec2 q[4] = {partPt(p, -0.3, 0.1), partPt(p, 0.3, 0.1), partPt(p, 0.3, -0.1), partPt(p, -0.3, -0.1)};
            dl->AddConvexPolyFilled(q, 4, IM_COL32(255, 244, 225, 255));
            dl->AddPolyline(q, 4, ink, ImDrawFlags_Closed, th);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            double w = std::clamp(p.value2, 0.0, 1.0);
            L(-0.34, -0.3, 0.34, 0.3, IM_COL32(210, 80, 60, 255), 2.4f * d);
            dl->AddCircleFilled(partPt(p, -0.3 + 0.6 * w, 0.1), 3.5f * d, IM_COL32(210, 80, 60, 255));
            above = eng(p.value * w, "\xCE\xA9");
            if (ps) below = eng(std::fabs(ps->i), "A");
            break;
        }
        case PartType::Fuse: {
            ImVec2 q[4] = {partPt(p, -0.3, 0.1), partPt(p, 0.3, 0.1), partPt(p, 0.3, -0.1), partPt(p, -0.3, -0.1)};
            dl->AddConvexPolyFilled(q, 4, IM_COL32(240, 240, 235, 255));
            dl->AddPolyline(q, 4, ink, ImDrawFlags_Closed, th);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            if (ps && ps->burned) { L(-0.3, 0, -0.08, 0, IM_COL32(210, 80, 60, 255), 2.0f * d); L(0.08, 0, 0.3, 0, IM_COL32(210, 80, 60, 255), 2.0f * d); below = TR("circ.burned"); }
            else { L(-0.3, 0, 0.3, 0, ink, 1.6f * d); if (ps) below = eng(std::fabs(ps->i), "A"); }
            break;
        }
        case PartType::CurrentSource: {
            ImVec2 c = partPt(p, 0, 0); float r = 0.3f * pxm;
            dl->AddCircleFilled(c, r, IM_COL32(240, 248, 255, 255), 40); dl->AddCircle(c, r, ink, 40, th);
            L(-0.18, 0, 0.18, 0, ink, 2.4f * d); L(0.06, 0.1, 0.18, 0, ink, 2.4f * d); L(0.06, -0.1, 0.18, 0, ink, 2.4f * d);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            if (ps) below = eng(std::fabs(ps->v), "V");
            break;
        }
        case PartType::SparkGap: {
            bool arc = ps && ps->arcing;
            L(-0.6, 0, -0.22, 0); L(0.22, 0, 0.6, 0);
            // two round electrodes facing each other across the gap
            dl->AddCircleFilled(partPt(p, -0.22, 0), 4.5f * d, IM_COL32(90, 95, 105, 255), 20);
            dl->AddCircleFilled(partPt(p, 0.22, 0), 4.5f * d, IM_COL32(90, 95, 105, 255), 20);
            if (arc) {
                // jagged lightning bolt bridging the gap while ionised
                ImU32 bolt = IM_COL32(130, 200, 255, 255);
                double jig = 0.06 * std::sin((float)ImGui::GetTime() * 60.0);
                L(-0.2, 0, -0.05, 0.1 + jig, bolt, 2.4f * d);
                L(-0.05, 0.1 + jig, 0.05, -0.1 - jig, bolt, 2.4f * d);
                L(0.05, -0.1 - jig, 0.2, 0, bolt, 2.4f * d);
                below = TR("circ.arcing");
            } else if (ps) below = eng(std::fabs(ps->v), "V");
            break;
        }
    }
    if (p.type == PartType::Resistor && ps) below = eng(std::fabs(ps->i), "A") + ",  " + eng(std::fabs(ps->v), "V");
    if (p.type == PartType::Battery && ps) below = eng(ps->i, "A");
    // terminals: orange ring = nothing attached yet
    ImGuiIO& io = ImGui::GetIO();
    for (int t = 0; t < 2; t++) {
        Vec2 w = phys::partTerminal(p, t);
        ImVec2 sp = E.view.toScreen(w.x, w.y);
        float dx = io.MousePos.x - sp.x, dy = io.MousePos.y - sp.y;
        bool hot = !ghost && dx * dx + dy * dy < 12 * 12 * d * d;
        bool conn = !ghost && termConnected(p.id, t);
        if (conn) dl->AddCircleFilled(sp, (hot ? 6.5f : 4.0f) * d * zs, hot ? col::accent : ink);
        else {
            dl->AddCircleFilled(sp, (hot ? 7.0f : 5.0f) * d * zs, hot ? col::accent : IM_COL32(255, 255, 255, 255));
            dl->AddCircle(sp, (hot ? 7.0f : 5.0f) * d * zs, ghost ? ink : IM_COL32(235, 130, 20, 255), 0, 2.0f);
        }
    }
    ImFont* f = fonts.small;
    if (pxm < 34.0f) { above.clear(); below.clear(); }   // labels would only overlap each other
    if (!above.empty()) {
        ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, above.c_str());
        ImVec2 q = partPt(p, 0, 0.42);
        dl->AddText(f, f->FontSize, ImVec2(q.x - ts.x * 0.5f, q.y - ts.y), ink, above.c_str());
    }
    if (!below.empty()) {
        ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, below.c_str());
        ImVec2 q = partPt(p, 0, -0.42);
        dl->AddText(f, f->FontSize, ImVec2(q.x - ts.x * 0.5f, q.y + 2), IM_COL32(20, 110, 70, 255), below.c_str());
    }
}

void drawCircuit(ImDrawList* dl) {
    float d = dpiScale;
    for (size_t wi = 0; wi < E.sc.wires.size(); wi++) {
        auto& w = E.sc.wires[wi];
        auto path = wirePath(w);
        if (path.size() < 2) continue;
        std::vector<ImVec2> sp;
        for (auto& q : path) sp.push_back(E.view.toScreen(q.x, q.y));
        bool sel = (int)wi == E.selWire;
        if (sel) dl->AddPolyline(sp.data(), (int)sp.size(), withAlpha(col::accent, 120), 0, 8.0f * d);
        float zs = std::clamp((float)E.view.sx / 60.0f, 0.4f, 1.0f);
        dl->AddPolyline(sp.data(), (int)sp.size(), IM_COL32(50, 56, 72, 255), 0, 2.6f * d * zs);
        double I = wireCurrent(w);
        if (std::fabs(I) < 1e-9) continue;
        float total = 0;
        std::vector<float> cum{0};
        for (size_t i = 0; i + 1 < sp.size(); i++) {
            total += std::sqrt((sp[i + 1].x - sp[i].x) * (sp[i + 1].x - sp[i].x) + (sp[i + 1].y - sp[i].y) * (sp[i + 1].y - sp[i].y));
            cum.push_back(total);
        }
        if (total < 4) continue;
        float gap = 26.0f * d * zs;
        float off = std::fmod((float)(E.phase * (I > 0 ? 1 : -1)), gap);
        if (off < 0) off += gap;
        // brighter / bigger dots for stronger currents (log scale: from microamps to amps)
        float strength = (float)std::clamp((std::log10(std::fabs(I)) + 6.0) / 6.0, 0.15, 1.0);
        ImU32 dc = IM_COL32(255, 150, 20, (int)(110 + 145 * strength));
        for (float s = off; s < total; s += gap) {
            size_t i = 0;
            while (i + 2 < cum.size() && cum[i + 1] < s) i++;
            float segLen = std::max(cum[i + 1] - cum[i], 1e-3f);
            float t = (s - cum[i]) / segLen;
            ImVec2 q(sp[i].x + (sp[i + 1].x - sp[i].x) * t, sp[i].y + (sp[i + 1].y - sp[i].y) * t);
            dl->AddCircleFilled(q, (2.4f + 1.6f * strength) * d * zs, dc);
        }
    }
    for (auto& p : E.sc.parts) drawPart(dl, p);
}

// ------------------------------------------------------------------ editing
void selectAll() { E.sel.clear(); for (auto& p : E.sc.parts) E.sel.insert(p.id); E.selWire = -1; }
void deleteSelection() {
    if (E.selWire >= 0 && E.selWire < (int)E.sc.wires.size()) { E.sc.wires.erase(E.sc.wires.begin() + E.selWire); E.selWire = -1; return; }
    std::vector<int> ids(E.sel.begin(), E.sel.end());
    for (int id : ids) E.sc.removePart(id);
    E.sel.clear();
}
void rotateSelection() {
    if (E.placing) { E.placeRot = (E.placeRot + 1) & 3; return; }
    rotateParts(E.sel);
}
void copySelection() {
    E.clip = Clip();
    for (auto& p : E.sc.parts) if (E.sel.count(p.id)) E.clip.parts.push_back(p);
    for (auto& w : E.sc.wires) if (E.sel.count(w.a) && E.sel.count(w.b)) E.clip.wires.push_back(w);
    E.pasteN = 0;
}
void pasteClip() {
    if (E.clip.parts.empty()) return;
    E.pasteN++;
    std::map<int, int> remap;
    E.sel.clear(); E.selWire = -1;
    for (auto p : E.clip.parts) {
        int old = p.id;
        p.pos = p.pos + Vec2(0.6, -0.6) * (double)E.pasteN;
        CircuitPart& n = E.sc.addPart(p);
        remap[old] = n.id;
        E.sel.insert(n.id);
    }
    for (auto w : E.clip.wires) { addWire(remap[w.a], w.termA, remap[w.b], w.termB); }
    { std::vector<int> nid; for (auto& kv : remap) nid.push_back(kv.second); autoConnect(nid); }
}
void cutSelection() { copySelection(); deleteSelection(); }

// import circuits stored in older sandbox scenes
void importParts(const std::vector<CircuitPart>& ps, const std::vector<CircuitWire>& ws) {
    if (ps.empty()) return;
    double yOff = 0;
    if (!E.sc.parts.empty()) {
        double mn = 1e9;
        for (auto& p : E.sc.parts) mn = std::min(mn, p.pos.y);
        double mx = -1e9;
        for (auto& p : ps) mx = std::max(mx, p.pos.y);
        yOff = mn - 3.0 - mx;
    }
    std::map<int, int> remap;
    for (auto p : ps) {
        int old = p.id;
        p.pos.y += yOff;
        remap[old] = E.sc.addPart(p).id;
    }
    for (auto& w : ws) if (remap.count(w.a) && remap.count(w.b)) addWire(remap[w.a], w.termA, remap[w.b], w.termB);
    E.circ.load(E.sc);
    E.undo.reset(modelText());
}

// ------------------------------------------------------------------ side panel
// text field that understands "4.7k", "100m", "10u"; shows the value with the best SI prefix while not being edited
bool valueField(const char* label, double* v, const char* unit, double mn, double mx) {
    ImGui::TextUnformatted(TR(label));
    ImGui::PushID(label);
    static ImGuiID editing = 0;
    static char buf[40];
    ImGuiID id = ImGui::GetID("##v");
    if (editing != id) { std::string s = eng(*v, ""); s.erase(s.find_last_not_of(' ') + 1); std::snprintf(buf, sizeof buf, "%s", s.c_str()); }
    ImGui::SetNextItemWidth(-FLT_MIN - S(34));
    bool changed = false;
    ImGui::InputText("##v", buf, sizeof buf, ImGuiInputTextFlags_AutoSelectAll);
    if (ImGui::IsItemActive()) editing = id;
    if (ImGui::IsItemDeactivated() && editing == id) {
        editing = 0;
        double nv;
        if (parseEng(buf, nv)) { nv = std::clamp(nv, mn, mx); if (nv != *v) { *v = nv; changed = true; } }
    }
    ImGui::SameLine();
    ImGui::TextUnformatted(unit);
    ImGui::PopID();
    return changed;
}

// icon of a part: the usual schematic symbol drawn with a few lines (size = width of the symbol in pixels)
void drawPartIcon(ImDrawList* dl, PartType t, ImVec2 c, float size, ImU32 col) {
    float s = size * 0.5f, th = std::max(2.0f, size * 0.07f);
    auto P = [&](float u, float v) { return ImVec2(c.x + u * s, c.y - v * s); };
    auto L = [&](float u0, float v0, float u1, float v1, float k = 1.0f) { dl->AddLine(P(u0, v0), P(u1, v1), col, th * k); };
    auto Circ = [&](float r) { dl->AddCircle(P(0, 0), r * s, col, 40, th); };
    auto leads = [&](float a) { L(-1, 0, -a, 0); L(a, 0, 1, 0); };
    auto letter = [&](const char* ch) {
        ImFont* f = fonts.bold; float fs = s * 0.85f;
        ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0, ch);
        dl->AddText(f, fs, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), col, ch);
    };
    switch (t) {
        case PartType::Battery: L(-1, 0, -0.18f, 0); L(0.18f, 0, 1, 0); L(-0.18f, 0.55f, -0.18f, -0.55f); L(0.18f, 0.28f, 0.18f, -0.28f, 2.4f); break;
        case PartType::Resistor: leads(0.5f); dl->AddRect(P(-0.5f, 0.25f), P(0.5f, -0.25f), col, 2, 0, th); break;
        case PartType::Bulb: leads(0.5f); Circ(0.5f); L(-0.35f, 0.35f, 0.35f, -0.35f); L(-0.35f, -0.35f, 0.35f, 0.35f); break;
        case PartType::Switch:
            L(-1, 0, -0.5f, 0); L(0.5f, 0, 1, 0); L(-0.5f, 0, 0.42f, 0.5f);
            dl->AddCircleFilled(P(-0.5f, 0), th * 1.3f, col); dl->AddCircleFilled(P(0.5f, 0), th * 1.3f, col); break;
        case PartType::LED: case PartType::Diode:
            leads(0.35f); dl->AddTriangle(P(-0.35f, 0.4f), P(-0.35f, -0.4f), P(0.35f, 0), col, th); L(0.35f, 0.4f, 0.35f, -0.4f);
            if (t == PartType::LED) for (int k = 0; k < 2; k++) { float u = -0.15f + 0.3f * k; L(u, 0.55f, u + 0.28f, 0.88f, 0.8f); L(u + 0.28f, 0.88f, u + 0.12f, 0.84f, 0.8f); L(u + 0.28f, 0.88f, u + 0.24f, 0.72f, 0.8f); }
            break;
        case PartType::Ammeter: leads(0.55f); Circ(0.55f); letter("A"); break;
        case PartType::Voltmeter: leads(0.55f); Circ(0.55f); letter("V"); break;
        case PartType::Capacitor: L(-1, 0, -0.12f, 0); L(0.12f, 0, 1, 0); L(-0.12f, 0.5f, -0.12f, -0.5f, 1.3f); L(0.12f, 0.5f, 0.12f, -0.5f, 1.3f); break;
        case PartType::Inductor:
            leads(0.8f);
            for (int k = 0; k < 4; k++) { dl->PathArcTo(P(-0.6f + 0.4f * k, 0), 0.2f * s, 3.14159265f, 2 * 3.14159265f, 12); dl->PathStroke(col, 0, th); }
            break;
        case PartType::ACSource: {
            leads(0.55f); Circ(0.55f);
            ImVec2 pts[17];
            for (int k = 0; k <= 16; k++) { float u = -0.35f + 0.7f * k / 16.0f; pts[k] = P(u, 0.2f * std::sin(u / 0.35f * 3.14159265f)); }
            dl->AddPolyline(pts, 17, col, 0, th); break;
        }
        case PartType::Rheostat:
            leads(0.5f); dl->AddRect(P(-0.5f, 0.25f), P(0.5f, -0.25f), col, 2, 0, th);
            L(-0.4f, -0.6f, 0.4f, 0.65f, 0.9f); L(0.4f, 0.65f, 0.2f, 0.6f, 0.9f); L(0.4f, 0.65f, 0.38f, 0.45f, 0.9f); break;
        case PartType::Fuse: leads(0.5f); dl->AddRect(P(-0.5f, 0.2f), P(0.5f, -0.2f), col, 2, 0, th); L(-0.5f, 0, 0.5f, 0, 0.7f); break;
        case PartType::CurrentSource:
            leads(0.55f); Circ(0.55f); L(-0.3f, 0, 0.3f, 0); L(0.3f, 0, 0.1f, 0.15f); L(0.3f, 0, 0.1f, -0.15f); break;
        case PartType::SparkGap:
            L(-1, 0, -0.22f, 0); L(0.22f, 0, 1, 0);
            dl->AddCircleFilled(P(-0.22f, 0), 0.16f * s, col, 16); dl->AddCircleFilled(P(0.22f, 0), 0.16f * s, col, 16);
            L(-0.18f, 0, -0.04f, 0.3f, 0.9f); L(-0.04f, 0.3f, 0.06f, -0.22f, 0.9f); L(0.06f, -0.22f, 0.2f, 0, 0.9f); break;
        default: Circ(0.5f); break;
    }
}
unsigned partTint(PartType t) {
    switch (t) {
        case PartType::Battery: case PartType::ACSource: case PartType::CurrentSource: return 0xE8741A;   // sources
        case PartType::Resistor: case PartType::Rheostat: case PartType::Fuse: return 0x2F7FD6;           // resistive
        case PartType::Capacitor: case PartType::Inductor: return 0x12A39B;                                // storage
        case PartType::Diode: case PartType::LED: return 0xD6336C;                                         // semiconductors
        case PartType::Bulb: return 0xD99A00;
        case PartType::Switch: return 0x2E9E4F;
        case PartType::SparkGap: return 0x5C6370;
        default: return 0x7A55D6;                                                                            // meters
    }
}
// rounded glass tile with the part's symbol and its name (same look as the Sandbox "Add" tiles)
bool partButton(PartType t, int i, float w) {
    float h = w * 0.92f;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushID(100 + i);
    bool clicked = ImGui::InvisibleButton("##t", ImVec2(w, h));
    bool hov = ImGui::IsItemHovered();
    ImGuiID id = ImGui::GetItemID();
    ImGui::PopID();
    bool act = E.placing && E.placeType == t;
    float ht = animTo(id, hov ? 1.0f : 0.0f), at = animTo(id + 7, act ? 1.0f : 0.0f, 12.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float lift = ht * 2.0f * dpiScale;
    ImVec2 a(p.x, p.y - lift), b(p.x + w, p.y + h - lift);
    unsigned rgb = partTint(t);
    ImU32 colr = IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, 255);
    drawGlass(dl, a, b, 7 * dpiScale, colr, std::max(ht, at), ImGui::IsItemActive() ? 1.0f : 0.0f, 1.0f, false);
    ImVec2 gc(a.x + w * 0.5f, a.y + h * 0.40f);
    if (at > 0.01f) dl->AddCircleFilled(gc, w * 0.36f, withAlpha(colr, (int)(50 * at)));
    drawPartIcon(dl, t, gc, w * 0.58f, withAlpha(colr, 240));
    const char* label = TR(partKey(t));
    ImFont* f = fonts.small;
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, label);
    dl->PushClipRect(ImVec2(a.x + 2, a.y), ImVec2(b.x - 2, b.y), true);
    dl->AddText(f, f->FontSize, ImVec2(a.x + (w - std::min(ts.x, w - 4)) * 0.5f, a.y + h * 0.74f), col::text, label);
    dl->PopClipRect();
    if (clicked) { if (act) E.placing = false; else { E.placing = true; E.placeType = t; E.sel.clear(); E.selWire = -1; } }
    return clicked;
}

void inspector() {
    if (E.sel.size() > 1) {
        ImGui::Text("%d %s", (int)E.sel.size(), TR("parts selected"));
        return;
    }
    if (E.sel.empty()) { note("Click a part to edit it. Click a switch to open or close it."); return; }
    CircuitPart* p = E.sc.findPart(*E.sel.begin());
    if (!p) return;
    ImGui::PushID(p->id + 9000);
    ImGui::PushFont(fonts.bold); ImGui::TextUnformatted(TR(partKey(p->type))); ImGui::PopFont();
    bool reload = false;
    switch (p->type) {
        case PartType::Battery:
            valueField("Voltage", &p->value, "V", 0, 1e6);
            { const double pv[] = {1.5, 3, 5, 9, 12}; for (int i = 0; i < 5; i++) { ImGui::PushID(i); if (i) ImGui::SameLine(); if (ImGui::SmallButton(eng(pv[i], "V", 2).c_str())) p->value = pv[i]; ImGui::PopID(); } }
            break;
        case PartType::Resistor: valueField("Resistance", &p->value, "\xCE\xA9", 1e-6, 1e12); break;
        case PartType::Bulb: valueField("Resistance", &p->value, "\xCE\xA9", 0.01, 1e9); break;
        case PartType::Switch: ImGui::Checkbox(TR("part.closed"), &p->closed); break;
        case PartType::Capacitor: valueField("Capacitance", &p->value, "F", 1e-12, 1e3); break;
        case PartType::Diode: valueField("Forward voltage", &p->value, "V", 0.1, 10); break;
        case PartType::LED: {
            valueField("Forward voltage", &p->value, "V", 0.5, 10);
            const char* cn[] = {"Red", "Green", "Blue"}; const double cv[] = {1.8, 2.2, 3.0};
            for (int i = 0; i < 3; i++) { ImGui::PushID(i); if (i) ImGui::SameLine(); if (ImGui::SmallButton(TR(cn[i]))) p->value = cv[i]; ImGui::PopID(); }
            break;
        }
        case PartType::Inductor: valueField("Inductance", &p->value, "H", 1e-9, 1e4); break;
        case PartType::ACSource:
            valueField("Amplitude", &p->value, "V", 0, 1e6);
            valueField("Frequency", &p->value2, "Hz", 0.01, 200);
            ImGui::Text("%s = %s", TR("RMS value"), eng(p->value / std::sqrt(2.0), "V").c_str());
            break;
        case PartType::Rheostat:
            valueField("Maximum resistance", &p->value, "\xCE\xA9", 0.01, 1e9);
            ImGui::TextUnformatted(TR("Wiper position (0-1)"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::SliderScalar("##w", ImGuiDataType_Double, &p->value2, &kZero, &kOne, "%.2f");
            break;
        case PartType::Fuse: valueField("Fuse rating", &p->value, "A", 1e-4, 1e4); break;
        case PartType::CurrentSource: valueField("Current", &p->value, "A", -1e4, 1e4); break;
        case PartType::SparkGap: valueField("Breakdown voltage", &p->value, "V", 1, 1e6); break;
        default: break;
    }
    // advanced values stay out of the way
    bool hasAdv = p->type == PartType::Battery || p->type == PartType::Bulb || p->type == PartType::LED || p->type == PartType::Capacitor || p->type == PartType::Inductor;
    if (hasAdv && ImGui::TreeNode(TR("More settings"))) {
        switch (p->type) {
            case PartType::Battery: valueField("Internal resistance", &p->value2, "\xCE\xA9", 0, 1e4); break;
            case PartType::Bulb: valueField("Rated power", &p->value2, "W", 0.001, 1e5); break;
            case PartType::LED: valueField("Maximum current", &p->value2, "A", 1e-4, 10); break;
            case PartType::Capacitor: if (valueField("Initial voltage", &p->value2, "V", -1e6, 1e6)) reload = true; break;
            case PartType::Inductor: if (valueField("Initial current", &p->value2, "A", -1e4, 1e4)) reload = true; break;
            default: break;
        }
        ImGui::TreePop();
    }
    if (reload) E.circ.load(E.sc);
    if (const PartState* ps = E.circ.state(p->id)) {
        ImGui::SeparatorText(TR("part.now"));
        bool srcPart = p->type == PartType::Battery || p->type == PartType::ACSource || p->type == PartType::CurrentSource;
        double uShow = srcPart ? ps->v : -ps->v;   // internally v = V(terminal 1) - V(terminal 0); for loads show the drop in the direction of the current
        ImGui::Text("%s = %s", TR("part.u"), eng(uShow, "V", 4).c_str());
        if (p->type != PartType::Voltmeter) ImGui::Text("%s = %s", TR("part.i"), eng(ps->i, "A", 4).c_str());
        if (p->type == PartType::Resistor || p->type == PartType::Bulb || p->type == PartType::Battery || p->type == PartType::Diode || p->type == PartType::LED || p->type == PartType::Rheostat || p->type == PartType::ACSource || p->type == PartType::SparkGap)
            ImGui::Text("%s = %s", TR("part.p"), eng(ps->power, "W", 4).c_str());
        if (p->type == PartType::Inductor) ImGui::Text("%s = %s", TR("part.e"), eng(ps->energy, "J", 4).c_str());
        if (p->type == PartType::Capacitor) ImGui::Text("%s = %s,  %s = %s", TR("part.q"), eng(-ps->charge, "C", 4).c_str(), TR("part.e"), eng(ps->energy, "J", 4).c_str());
    }
    ImGui::PopID();
}

// settings of the selected part live in their own floating card on the board, away from the parts palette
void propsPanel(const PView& v) {
    bool one = E.sel.size() == 1 && E.sc.findPart(*E.sel.begin());
    if (!one && E.sel.size() < 2) return;
    float w = 270 * dpiScale;
    ImGui::SetCursorScreenPos(ImVec2(v.b.x - w - 12 * dpiScale, v.a.y + 12 * dpiScale));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 14 * dpiScale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12 * dpiScale, 10 * dpiScale));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(255, 253, 249, 244));
    ImGui::BeginChild("##props", ImVec2(w, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    SectionTitle(TR("Selected"));
    inspector();
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}

void checkCircuit() {
    E.warn.clear();
    int open = 0;
    for (auto& p : E.sc.parts) for (int t = 0; t < 2; t++) if (!termConnected(p.id, t)) open++;
    bool hasSource = false;
    for (auto& p : E.sc.parts) {
        if (p.type == PartType::Battery || p.type == PartType::ACSource || p.type == PartType::CurrentSource) hasSource = true;
        if (const PartState* ps = E.circ.state(p.id))
            if ((p.type == PartType::Battery || p.type == PartType::ACSource) && std::fabs(ps->i) > 30) E.warn = "Short circuit: the battery delivers an enormous current. Add a resistance.";
            else if (E.warn.empty() && p.type == PartType::CurrentSource && std::fabs(ps->v) > 1e5) E.warn = "The current source has no closed path for its current: the voltage across it grows without limit.";
    }
    if (E.warn.empty() && !E.sc.parts.empty() && !hasSource) E.warn = "There is no battery or other source in the circuit.";
    if (E.warn.empty() && open > 0 && !E.sc.parts.empty()) E.warn = "Parts with an orange ring are not connected. Drag from the ring to another dot to wire them, or move the part so that the dots touch.";
}

void panel() {
    SectionTitle(TR("Electronics Lab"));
    note("Pick a part and click on the board. Dots that touch connect by themselves; to wire two dots drag from one to the other. Right-click a wire to remove it.");
    ImGui::Spacing();
    float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
    if (PillButton(E.running ? Icon::Pause : Icon::Play, E.running ? TR("Pause") : TR("Run"), false, ImVec2(half, 0))) E.running = !E.running;
    ImGui::SameLine();
    if (PillButton(Icon::Reset, TR("Reset"), false, ImVec2(half, 0))) E.circ.load(E.sc);
    if (PillButton(Icon::Fit, TR("Fit view"), false, ImVec2(-1, 0))) E.fitPending = true;
    ImGui::TextUnformatted(TR("Speed"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderScalar("##spd", ImGuiDataType_Double, &E.speed, &kTenth, &kFive, "%.1fx", ImGuiSliderFlags_Logarithmic);
    ImGui::Spacing();
    SectionTitle(TR("Parts"));
    {
        static const PartType kAll[] = {PartType::Battery, PartType::ACSource, PartType::CurrentSource, PartType::Resistor, PartType::Rheostat, PartType::Fuse, PartType::Capacitor,
                                        PartType::Inductor, PartType::Diode, PartType::LED, PartType::Bulb, PartType::Switch, PartType::SparkGap, PartType::Ammeter, PartType::Voltmeter};
        float sp = ImGui::GetStyle().ItemSpacing.x;
        float tw = (ImGui::GetContentRegionAvail().x - sp * 3) / 4;
        for (int i = 0; i < 15; i++) { if (i % 4) ImGui::SameLine(0, sp); partButton(kAll[i], i, tw); }
    }
    ImGui::Spacing();
    {
        note("Shift+click or drag a box to select several parts. Ctrl+C / V / X, Ctrl+Z / Y, Del, R (rotate), Ctrl+A (also in the Edit menu). Space pauses / resumes.");
    }
    ImGui::Spacing();
    SectionTitle(TR("Examples"));
    for (int i = 0; i < 9; i++) {
        ImGui::PushID(1000 + i);
        if (ListButton(Icon::Circuit, TR(kExamples[i]))) example(i);
        ImGui::PopID();
        ImGui::Spacing();
    }
    if (ListButton(Icon::Trash, TR("Clear all"))) clearAll();
    ImGui::Spacing();
    SectionTitle(TR("Circuit"));
    double ps = E.circ.totalSourcePower(), pl = E.circ.totalLoadPower();
    row("Power from sources", eng(ps, "W"));
    row("Power in resistors and bulbs", eng(pl, "W"));
    row("Time", eng(E.circ.time(), "s"));
    checkCircuit();
    if (!E.warn.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(200, 90, 20, 255));
        ImGui::TextWrapped("%s", TR(E.warn.c_str()));
        ImGui::PopStyleColor();
    }
    ImGui::Spacing();
    note("Honest note: ideal wires, DC and slow AC (up to about 50 Hz). Bulbs, LEDs and diodes use simple textbook models.");
}

// ------------------------------------------------------------------ canvas
// pick radius of a dot in world units: never more than a quarter of a part, so the body of a small symbol stays clickable
double termR(double px, const PView& v) { return std::min(px * dpiScale / v.sx, 0.3); }
void canvas(PView& v, bool hov) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGuiIO& io = ImGui::GetIO();
    E.view.a = v.a; E.view.b = v.b;
    if (!E.viewInit || E.fitPending) {
        E.viewInit = true; E.fitPending = false;
        double x0 = -3, x1 = 3, y0 = -2, y1 = 2;
        if (!E.sc.parts.empty()) {
            x0 = y0 = 1e9; x1 = y1 = -1e9;
            for (auto& p : E.sc.parts) { x0 = std::min(x0, p.pos.x - 0.9); x1 = std::max(x1, p.pos.x + 0.9); y0 = std::min(y0, p.pos.y - 0.9); y1 = std::max(y1, p.pos.y + 0.9); }
        }
        double w = std::max(x1 - x0, 4.0) + 2, h = std::max(y1 - y0, 3.0) + 2;
        double sc = std::min({(v.b.x - v.a.x) / w, (v.b.y - v.a.y) / h, 90.0 * dpiScale});
        E.view.cx = 0.5 * (x0 + x1); E.view.cy = 0.5 * (y0 + y1); E.view.sx = E.view.sy = std::max(sc, 20.0);
    }
    const PView before = E.view;
    bool pan = plotInteract(E.view, hov, true, false);
    {
        double lo = 14.0 * dpiScale, hi = 420.0 * dpiScale;
        double want = E.view.sx, got = std::clamp(want, lo, hi);
        E.view.sx = E.view.sy = got;
        if (got != want) {
            // The wheel zoomed past the limit: plotInteract already re-centred the view for the scale it
            // asked for, so keep the point under the cursor fixed for the scale we actually allow.
            // (Without this the board slides away from the cursor each time the limit is hit.)
            double mx = hov ? io.MousePos.x : 0.5 * (E.view.a.x + E.view.b.x);
            double my = hov ? io.MousePos.y : 0.5 * (E.view.a.y + E.view.b.y);
            double ax = before.wx(mx), ay = before.wy(my);
            E.view.cx += ax - E.view.wx(mx);
            E.view.cy += ay - E.view.wy(my);
        }
    }
    (void)pan;
    v = E.view;
    dl->AddRectFilled(v.a, v.b, IM_COL32(250, 247, 240, 255));
    dl->PushClipRect(v.a, v.b, true);
    // dotted board. The draw list uses 16-bit indices (max ~65k vertices per list), so the dot count must stay
    // bounded: zoomed far out, dots are thinned (every 2nd, 4th... one) and drawn as 4-vertex squares, with a hard cap.
    {
        double gs = 0.6;
        float px = (float)(gs * v.sx);
        if (px > 4) {
            int thin = 1;
            while (px * thin < 14.0f * dpiScale) thin *= 2;
            double g2 = gs * thin;
            double x0 = std::ceil(v.xmin() / g2) * g2, y0 = std::ceil(v.ymin() / g2) * g2;
            double nx = (v.xmax() - x0) / g2 + 1, ny = (v.ymax() - y0) / g2 + 1;
            if (nx > 0 && ny > 0 && nx * ny <= 6000) {
                float hr = 1.3f * dpiScale;
                for (double x = x0; x <= v.xmax(); x += g2)
                    for (double y = y0; y <= v.ymax(); y += g2) {
                        ImVec2 c = v.toScreen(x, y);
                        dl->AddRectFilled(ImVec2(c.x - hr, c.y - hr), ImVec2(c.x + hr, c.y + hr), IM_COL32(190, 170, 140, 150));
                    }
            }
        }
    }
    drawCircuit(dl);
    Vec2 m(v.wx(io.MousePos.x), v.wy(io.MousePos.y));
    bool overUi = !hov;

    // ---- placing a new part
    if (E.placing && hov) {
        CircuitPart g = defaultPart(E.placeType, m);
        g.rot = E.placeRot;
        g.id = -1;
        Vec2 np(std::round(m.x / kGrid) * kGrid, std::round(m.y / kGrid) * kGrid);
        g.pos = np;
        double best = kSnapTerm;
        Vec2 fix(0, 0); bool any = false;
        for (int t = 0; t < 2; t++) {
            Vec2 q = phys::partTerminal(g, t);
            for (auto& o : E.sc.parts) for (int u = 0; u < 2; u++) {
                Vec2 gg = phys::partTerminal(o, u) - q;
                if (gg.len() < best) { best = gg.len(); fix = gg; any = true; }
            }
        }
        if (any) g.pos = g.pos + fix;
        drawPart(dl, g, true);
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            CircuitPart& n = E.sc.addPart(g);
            int id = n.id;
            autoConnect({id});
            E.sel.clear(); E.sel.insert(id);
        }
        if (ImGui::IsMouseReleased(ImGuiMouseButton_Right) && !ImGui::IsMouseDragging(ImGuiMouseButton_Right, 4)) E.placing = false;
        dl->PopClipRect();
        label(dl, ImVec2(v.a.x + S(10), v.b.y - S(26)), TR("Click to place, R rotates, Esc or right-click stops. Dots that touch are connected automatically."), IM_COL32(120, 110, 95, 255));
        return;
    }

    // ---- selecting / moving / wiring
    int hp = -1, ht = 0;
    bool onTerm = hov && E.drag == State::None && hitTerminal(m, termR(12.0, v), hp, ht);
    if (hov && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        E.drag = State::None; E.dragMoved = false;
        E.dragStartPx = io.MousePos; E.dragStart = m;
        E.dragShift = io.KeyShift || io.KeyCtrl;
        int part, term;
        if (hitTerminal(m, termR(12.0, v), part, term)) {
            E.drag = State::WireDrag; E.wirePart = part; E.wireTerm = term;
        } else if (int h = hitPart(m); h >= 0) {
            E.selWire = -1;
            if (E.dragShift) { if (E.sel.count(h)) E.sel.erase(h); else E.sel.insert(h); }
            else if (!E.sel.count(h)) { E.sel.clear(); E.sel.insert(h); }
            E.dragPart = h;
            if (E.sel.count(h)) {
                E.drag = State::Move;
                E.dragOrig.clear();
                for (int id : E.sel) if (CircuitPart* p = E.sc.findPart(id)) E.dragOrig.push_back({id, p->pos});
                E.touch = touchingWires(E.sel);
            }
        } else if (int w = hitWire(m, 7.0 * dpiScale / v.sx); w >= 0) {
            E.selWire = w; E.sel.clear();
        } else {
            if (!E.dragShift) { E.sel.clear(); E.selWire = -1; }
            E.drag = State::Band; E.bandA = io.MousePos;
        }
    }
    if (E.drag != State::None) {
        float moved = std::hypot(io.MousePos.x - E.dragStartPx.x, io.MousePos.y - E.dragStartPx.y);
        if (moved > 4 * dpiScale) E.dragMoved = true;
        if (E.drag == State::Move && E.dragMoved && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            std::vector<int> ids;
            for (auto& o : E.dragOrig) ids.push_back(o.first);
            // put the group back at its origin, compute the snapped offset, apply
            for (auto& o : E.dragOrig) if (CircuitPart* p = E.sc.findPart(o.first)) p->pos = o.second;
            Vec2 dlt = snapDelta(ids, m - E.dragStart);
            for (auto& o : E.dragOrig) if (CircuitPart* p = E.sc.findPart(o.first)) p->pos = o.second + dlt;
        }
        if (E.drag == State::WireDrag && E.dragMoved && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            if (const CircuitPart* pp = E.sc.findPart(E.wirePart)) {
                Vec2 w = phys::partTerminal(*pp, E.wireTerm);
                ImVec2 a = v.toScreen(w.x, w.y), b = io.MousePos;
                int tp, tt;
                if (hitTerminal(m, termR(14.0, v), tp, tt) && tp != E.wirePart) {
                    const CircuitPart* q = E.sc.findPart(tp);
                    Vec2 tw = phys::partTerminal(*q, tt);
                    b = v.toScreen(tw.x, tw.y);
                    dl->AddCircle(b, 10 * dpiScale, IM_COL32(40, 170, 90, 255), 24, 3.0f);
                }
                dl->AddLine(a, b, withAlpha(col::accent, 220), 3.0f * dpiScale);
            }
        }
        if (E.drag == State::Band && ImGui::IsMouseDown(ImGuiMouseButton_Left) && E.dragMoved) {
            dl->AddRectFilled(E.bandA, io.MousePos, withAlpha(col::accent, 30));
            dl->AddRect(E.bandA, io.MousePos, withAlpha(col::accent, 200));
        }
        if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            if (E.drag == State::Move) {
                if (!E.dragMoved) {
                    CircuitPart* cp = E.sc.findPart(E.dragPart);
                    if (cp && cp->type == PartType::Switch && !E.dragShift && E.sel.size() == 1) cp->closed = !cp->closed;
                } else {
                    std::vector<int> ids;
                    for (auto& o : E.dragOrig) ids.push_back(o.first);
                    dropPulledApart(E.touch);
                    autoConnect(ids);
                }
            } else if (E.drag == State::WireDrag && E.dragMoved) {
                int tp, tt;
                if (hitTerminal(m, termR(14.0, v), tp, tt) && tp != E.wirePart) addWire(E.wirePart, E.wireTerm, tp, tt);
            } else if (E.drag == State::WireDrag && !E.dragMoved) {
                if (CircuitPart* cp = E.sc.findPart(E.wirePart)) { E.sel.clear(); E.sel.insert(cp->id); }
            } else if (E.drag == State::Band) {
                if (E.dragMoved) {
                    ImVec2 a(std::min(E.bandA.x, io.MousePos.x), std::min(E.bandA.y, io.MousePos.y)), b(std::max(E.bandA.x, io.MousePos.x), std::max(E.bandA.y, io.MousePos.y));
                    for (auto& p : E.sc.parts) {
                        ImVec2 c = v.toScreen(p.pos.x, p.pos.y);
                        if (c.x >= a.x && c.x <= b.x && c.y >= a.y && c.y <= b.y) E.sel.insert(p.id);
                    }
                }
            }
            E.drag = State::None;
        }
    }
    // right click: remove a wire, rotate a part
    if (hov && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && !ImGui::IsMouseDragging(ImGuiMouseButton_Right, 4)) {
        int part, term;
        if (!hitTerminal(m, termR(12.0, v), part, term)) {
            int w = hitWire(m, 8.0 * dpiScale / v.sx);
            if (w >= 0) { E.sc.wires.erase(E.sc.wires.begin() + w); E.selWire = -1; }
            else if (int h = hitPart(m); h >= 0) { rotateParts(std::set<int>{h}); }
        } else {   // right-click on a dot: detach everything wired to it
            for (size_t i = E.sc.wires.size(); i-- > 0;) {
                auto& w = E.sc.wires[i];
                if ((w.a == part && w.termA == term) || (w.b == part && w.termB == term)) E.sc.wires.erase(E.sc.wires.begin() + i);
            }
        }
    }
    (void)onTerm; (void)overUi;
    dl->PopClipRect();
    label(dl, ImVec2(v.a.x + S(10), v.b.y - S(26)), TR("Drag from a dot to another dot to wire. Drag parts to move them. Right-click: remove a wire / rotate a part. Wheel = zoom, middle drag = pan."), IM_COL32(120, 110, 95, 255));
}

void keys(bool focusOk) {
    ImGuiIO& io = ImGui::GetIO();
    if (!focusOk || io.WantTextInput || tutorialActive()) return;
    bool ctrl = io.KeyCtrl;
    if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z) && !io.KeyShift) { std::string s; if (E.undo.undo(s)) { loadModel(s, E.sc); E.sel.clear(); E.selWire = -1; } }
    else if ((ctrl && ImGui::IsKeyPressed(ImGuiKey_Y)) || (ctrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z))) { std::string s; if (E.undo.redo(s)) { loadModel(s, E.sc); E.sel.clear(); E.selWire = -1; } }
    else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_C)) copySelection();
    else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_X)) cutSelection();
    else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_V)) pasteClip();
    else if (ctrl && ImGui::IsKeyPressed(ImGuiKey_A)) selectAll();
    else if (!ctrl && (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace))) deleteSelection();
    else if (!ctrl && ImGui::IsKeyPressed(ImGuiKey_R)) rotateSelection();
    else if (!ctrl && ImGui::IsKeyPressed(ImGuiKey_Space, false)) E.running = !E.running;
    else if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { if (E.placing) E.placing = false; else { E.sel.clear(); E.selWire = -1; } }
}

void ensureInit() {
    if (E.init) return;
    E.init = true;
    const char* ex = std::getenv("FIZLAB_ELEX");   // developer hook: FIZLAB_ELEX=<example>[,<part index to select>]
    int k = ex ? std::atoi(ex) : 0;
    example(k);
    if (ex && std::strchr(ex, ',')) { size_t i = (size_t)std::atoi(std::strchr(ex, ',') + 1); if (i < E.sc.parts.size()) E.sel.insert(E.sc.parts[i].id); }
    E.undo.reset(modelText());
}

}  // namespace

// ------------------------------------------------------------------ lab hooks
std::string electronicsSnapshot() {
    ensureInit();
    std::string o = modelText();
    o += labLine("efl", {E.running ? 1.0 : 0.0, E.speed});
    return o;
}
bool electronicsRestore(const std::string& body) {
    phys::Scene s;
    if (!loadModel(body, s)) return false;
    LabText t(body);
    E.init = true;
    E.sc = s;
    E.sel.clear(); E.selWire = -1; E.placing = false; E.drag = State::None;
    E.running = t.num("efl", 1, 1) != 0;
    E.speed = std::clamp(t.num("efl", 1, 2), 0.1, 5.0);
    E.circ.load(E.sc);
    E.undo.reset(modelText());
    E.fitPending = true;
    return true;
}
void electronicsImport(const std::vector<phys::CircuitPart>& ps, const std::vector<phys::CircuitWire>& ws) { ensureInit(); importParts(ps, ws); }
void electronicsLoadExample(int k) { ensureInit(); example(k); E.undo.reset(modelText()); }
// ------------------------------------------------------------------ developer self test (FIZLAB_ELFUZZ=<report file>)
std::string electronicsFuzz() {
    ensureInit();
    std::string rep;
    int bad = 0;
    auto fail = [&](const std::string& m) { if (bad++ < 40) rep += "FAIL: " + m + "\n"; };
    unsigned rs = std::getenv("FIZLAB_ELSEED") ? (unsigned)std::atoi(std::getenv("FIZLAB_ELSEED")) : 12345u;
    auto rnd = [&]() { rs = rs * 1664525u + 1013904223u; return (rs >> 8) & 0xFFFFFF; };
    auto ri = [&](int n) { return (int)(rnd() % (unsigned)n); };
    auto rd = [&](double a, double b) { return a + (b - a) * (rnd() / 16777216.0); };
    auto invariants = [&](const char* where) {
        std::set<int> ids; int mx = 0;
        for (auto& p : E.sc.parts) { if (!ids.insert(p.id).second) fail(std::string(where) + ": duplicate id"); mx = std::max(mx, p.id); if (!std::isfinite(p.pos.x) || !std::isfinite(p.value) || !std::isfinite(p.value2)) fail(std::string(where) + ": non-finite part"); }
        if (E.sc.nextPartId <= mx) fail(std::string(where) + ": nextPartId too small");
        for (size_t i = 0; i < E.sc.wires.size(); i++) {
            auto& w = E.sc.wires[i];
            if (!ids.count(w.a) || !ids.count(w.b)) fail(std::string(where) + ": wire to missing part");
            if (w.termA < 0 || w.termA > 1 || w.termB < 0 || w.termB > 1) fail(std::string(where) + ": bad terminal");
            if (w.a == w.b && w.termA == w.termB) fail(std::string(where) + ": self wire");
            for (size_t j = i + 1; j < E.sc.wires.size(); j++) { auto& x = E.sc.wires[j]; if ((w.a == x.a && w.termA == x.termA && w.b == x.b && w.termB == x.termB) || (w.a == x.b && w.termA == x.termB && w.b == x.a && w.termB == x.termA)) fail(std::string(where) + ": duplicate wire"); }
        }
        for (int id : E.sel) if (!ids.count(id)) fail(std::string(where) + ": selection holds a deleted part");
        std::string a = modelText();
        phys::Scene t;
        if (!loadModel(a, t)) fail(std::string(where) + ": own model text rejected");
        else { phys::Scene keep = E.sc; E.sc = t; std::string b = modelText(); E.sc = keep; if (a != b) fail(std::string(where) + ": model round trip differs"); }
    };
    auto simulate = [&](const char* where, int steps) {
        E.circ.updateParams(E.sc);
        bool shortish = false; for (auto& p : E.sc.parts) if ((p.type == PartType::Battery && p.value2 < 1e-3) || p.type == PartType::ACSource) shortish = true;   // ideal sources can be shorted on purpose
        bool hasCS = false; for (auto& p : E.sc.parts) if (p.type == PartType::CurrentSource) hasCS = true;   // an ideal current source can force any voltage
        for (int i = 0; i < steps; i++) E.circ.step(1.0 / 240.0);
        for (auto& p : E.sc.parts) {
            const PartState* ps = E.circ.state(p.id);
            if (!ps) { fail(std::string(where) + ": no state for part " + std::to_string(p.id)); continue; }
            if (!std::isfinite(ps->v) || !std::isfinite(ps->i) || !std::isfinite(ps->power) || !std::isfinite(ps->charge) || !std::isfinite(ps->energy) || !std::isfinite(ps->brightness)) fail(std::string(where) + ": non-finite state, type " + std::to_string((int)p.type));
            else if (shortish) {}
            else if ((!hasCS && std::fabs(ps->v) > 1e9) || std::fabs(ps->v) > 1e17 || (!hasCS && std::fabs(ps->i) > 1e9)) { static bool dumped = false; fail(std::string(where) + ": absurd state v=" + std::to_string(ps->v) + " i=" + std::to_string(ps->i) + " type " + std::to_string((int)p.type)); if (!dumped) { dumped = true; rep += modelText(); } }
        }
    };
    char b[160];
    // ---- analytic checks of the examples
    auto stateOf = [&](int idx) -> const PartState* { return idx < (int)E.sc.parts.size() ? E.circ.state(E.sc.parts[idx].id) : nullptr; };
    auto near = [&](double a, double c, double tol) { return std::fabs(a - c) <= tol * std::max(1e-12, std::fabs(c)); };
    example(1); simulate("ex1", 30);
    if (auto* a = stateOf(3)) { double ex = 12.0 / 300.1; if (!near(std::fabs(a->i), ex, 0.01)) fail("series current " + std::to_string(a->i) + " expected " + std::to_string(ex)); }
    example(3); simulate("ex3", 30);
    if (auto* a = stateOf(2)) { double ex = 10.0 * 2000 / (5000.05) ; if (!near(std::fabs(a->v), ex, 0.01)) fail("divider voltmeter " + std::to_string(a->v) + " expected " + std::to_string(ex)); }
    example(4); E.sc.findPart(E.sc.parts[1].id)->closed = true; simulate("ex4", 240 * 12);
    if (auto* c = stateOf(3)) { if (!near(std::fabs(c->v), 5.0, 0.02)) fail("RC charged voltage " + std::to_string(c->v)); if (-c->charge < 0) fail("capacitor sign: charge " + std::to_string(c->charge)); }
    example(5); simulate("ex5", 120);
    if (auto* l = stateOf(2)) { if (!(std::fabs(l->i) > 0.010 && std::fabs(l->i) < 0.020)) fail("LED current " + std::to_string(l->i)); if (l->burned) fail("LED burned in its own example"); }
    example(7); E.sc.findPart(E.sc.parts[1].id)->closed = true; simulate("ex7", 240);
    if (auto* f = stateOf(2)) if (!f->burned) fail("fuse did not blow (I would be 0.9 A vs 0.5 A rating)");
    example(2); simulate("ex2", 60);
    { auto* a = stateOf(1); auto* c = stateOf(2); if (a && c && !near(a->i, c->i, 1e-6)) fail("parallel bulbs differ"); }
    // ---- LED polarity: reversed LED must not conduct
    {
        clearAll();
        Builder B;
        int bat = B.add(PartType::Battery, 0, 0, 1, 9, 0.2), r = B.add(PartType::Resistor, 1.8, 1.8, 0, 470), led = B.add(PartType::LED, 4.2, 0, 3, 2.0, 0.05);
        B.wire(bat, 1, r, 0); B.wire(r, 1, led, 1); B.wire(led, 0, bat, 0);
        simulate("revled", 120);
        const PartState* l = E.circ.state(led);
        if (l && std::fabs(l->i) > 1e-6) fail("reversed LED conducts " + std::to_string(l->i));
    }
    // ---- paused step must not disturb capacitor current noise
    example(4); E.sc.findPart(E.sc.parts[1].id)->closed = true; simulate("pause", 240 * 12);
    {
        const PartState* c = stateOf(3);
        double ib = c ? c->i : 0;
        for (int i = 0; i < 100; i++) E.circ.step(1e-9);
        const PartState* c2 = stateOf(3);
        if (c2 && std::fabs(c2->i) > 1e-6 && std::fabs(ib) < 1e-6) fail("paused step makes a noisy capacitor current " + std::to_string(c2->i));
    }
    // ---- random editing
    clearAll(); E.undo.reset(modelText());
    std::vector<std::string> hist;
    int ops[16] = {0};
    for (int it = 0; it < 6000; it++) {
        int op = ri(16);
        ops[op]++;
        switch (op) {
            case 0: case 1: case 2: {   // place
                PartType t = (PartType)ri((int)PartType::SparkGap + 1);
                CircuitPart p = defaultPart(t, Vec2(std::round(rd(-6, 6) / kGrid) * kGrid, std::round(rd(-4, 4) / kGrid) * kGrid));
                p.rot = ri(4);
                int id = E.sc.addPart(p).id;
                autoConnect({id});
                E.sel.clear(); E.sel.insert(id);
                break;
            }
            case 3: case 4: {   // wire
                if (E.sc.parts.size() < 2) break;
                addWire(E.sc.parts[ri((int)E.sc.parts.size())].id, ri(2), E.sc.parts[ri((int)E.sc.parts.size())].id, ri(2));
                break;
            }
            case 5: if (!E.sc.parts.empty()) { E.sel.clear(); E.sel.insert(E.sc.parts[ri((int)E.sc.parts.size())].id); deleteSelection(); } break;
            case 6: if (!E.sc.wires.empty()) { E.selWire = ri((int)E.sc.wires.size()); deleteSelection(); } break;
            case 7: rotateSelection(); break;
            case 8: copySelection(); pasteClip(); break;
            case 9: selectAll(); if (ri(2)) cutSelection(); break;
            case 10: if (ri(4) == 0) example(ri(9)); break;
            case 11: for (int k = 0; k < 1 + ri(3); k++) electronicsEdit(EditCmd::Undo, true); break;
            case 12: for (int k = 0; k < 1 + ri(3); k++) electronicsEdit(EditCmd::Redo, true); break;
            case 13: {   // random value edits, including extreme ones the fields allow
                if (E.sc.parts.empty()) break;
                CircuitPart& p = E.sc.parts[ri((int)E.sc.parts.size())];
                static const double ex[] = {1e-6, 0.01, 0.1, 1, 10, 1e3, 1e4, 1e6, 1e9};
                p.value = ex[ri(9)]; if (p.type == PartType::Battery || p.type == PartType::ACSource) p.value = std::min(p.value, 1e6); if (p.type == PartType::CurrentSource) p.value = std::min(p.value, 1e4) * (ri(2) ? 1 : -1); if (p.type == PartType::Capacitor) p.value = std::min(p.value, 1e3); if (p.type == PartType::Inductor) p.value = std::max(1e-9, std::min(p.value, 1e4)); if (p.type == PartType::Battery && ri(2)) p.value2 = 0; if (p.type == PartType::Diode || p.type == PartType::LED) p.value = std::clamp(p.value, 0.5, 10.0); if (p.type == PartType::Fuse) p.value = std::clamp(p.value, 1e-4, 1e4); if (p.type == PartType::Bulb || p.type == PartType::Rheostat) p.value = std::clamp(p.value, 0.01, 1e9);
                if (p.type == PartType::ACSource) { p.value2 = ri(2) ? 0.01 : 200; p.value = std::min(p.value, 1e6); }
                if (p.type == PartType::Switch) p.closed = !p.closed;
                break;
            }
            case 14: { std::vector<int> ids(E.sel.begin(), E.sel.end()); if (!ids.empty()) { auto tw = touchingWires(E.sel); Vec2 d = snapDelta(ids, Vec2(rd(-2, 2), rd(-2, 2))); for (int id : ids) if (auto* p = E.sc.findPart(id)) p->pos = p->pos + d; dropPulledApart(tw); autoConnect(ids); for (auto& w : tw) { const CircuitPart* a = E.sc.findPart(w.a); const CircuitPart* c = E.sc.findPart(w.b); if (a && c && (phys::partTerminal(*a, w.termA) - phys::partTerminal(*c, w.termB)).len() > 0.06 && wireExists(w.a, w.termA, w.b, w.termB)) fail("pulled-apart touching wire survived"); } } break; }
            case 15: { E.sel.clear(); if (!E.sc.parts.empty()) E.sel.insert(E.sc.parts[0].id); break; }
        }
        if (E.sc.parts.size() > 60) { clearAll(); }
        E.undo.commit(modelText());
        std::snprintf(b, sizeof b, "op%d@%d", op, it);
        invariants(b);
        if (it % 3 == 0) simulate(b, 6);
        // undo then redo returns to the same model
        if (it % 50 == 0) {
            std::string t0 = modelText();
            bool u = electronicsEdit(EditCmd::Undo, true);
            if (u) { electronicsEdit(EditCmd::Redo, true); if (modelText() != t0) fail(std::string("undo/redo mismatch at ") + std::to_string(it)); }
        }
        if (bad > 30) break;
    }
    rep += "ops:"; for (int i = 0; i < 16; i++) rep += " " + std::to_string(ops[i]); rep += "\n";
    // ---- garbage input
    for (const char* g : {"", "next\n", "next 5\npart 1 99 0 0 0 1 1 0 x\n", "next 5\npart 1 0 0 0 0 1 1 0 x\nwire 1 0 7 0\n", "next 2\npart 1 0 0 0 0 1 1 0 x\npart 1 0 0 0 0 1 1 0 x\n"}) {
        phys::Scene t; bool ok = loadModel(g, t);
        std::string gs = g;
        bool shouldFail = gs.find("99") != std::string::npos || gs.find("wire") != std::string::npos || gs.find("part 1 0 0 0 0 1 1 0 x\npart 1") != std::string::npos || gs.empty();
        if (ok == shouldFail) fail("garbage model handled wrongly: '" + gs.substr(0, 20) + "'");
    }
    rep += bad ? "RESULT: " + std::to_string(bad) + " problems\n" : "RESULT: all checks passed\n";
    return rep;
}

bool electronicsEdit(EditCmd c, bool run) {
    ensureInit();
    bool hasSel = !E.sel.empty() || E.selWire >= 0;
    switch (c) {
        case EditCmd::Undo: if (run) { std::string s; if (E.undo.undo(s)) { loadModel(s, E.sc); E.sel.clear(); E.selWire = -1; } } return E.undo.canUndo();
        case EditCmd::Redo: if (run) { std::string s; if (E.undo.redo(s)) { loadModel(s, E.sc); E.sel.clear(); E.selWire = -1; } } return E.undo.canRedo();
        case EditCmd::Cut: if (run) cutSelection(); return !E.sel.empty();
        case EditCmd::Copy: if (run) copySelection(); return !E.sel.empty();
        case EditCmd::Paste: if (run) pasteClip(); return !E.clip.parts.empty();
        case EditCmd::Delete: if (run) deleteSelection(); return hasSel;
        case EditCmd::SelectAll: if (run) selectAll(); return !E.sc.parts.empty();
    }
    return false;
}
bool electronicsUndo() { std::string s; if (E.undo.undo(s)) { loadModel(s, E.sc); E.sel.clear(); return true; } return false; }

void tabElectronics() {
    ensureInit();
    ImGuiIO& io = ImGui::GetIO();
    // live circuit
    E.circ.updateParams(E.sc);
    double dt = std::min((double)io.DeltaTime, 0.05) * E.speed;
    if (E.running) {
        int n = std::max(1, (int)std::ceil(dt * 240.0));
        for (int i = 0; i < n; i++) E.circ.step(dt / n);
        E.phase += 70.0 * dpiScale * std::min((double)io.DeltaTime, 0.05) * E.speed;
    } else E.circ.step(1e-9);

    beginLeft(0.30f, 330, 430);
    panel();
    endLeft();

    PView v;
    bool hov = beginCanvas(v, IM_COL32(250, 247, 240, 255));
    bool focus = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows) || hov;
    keys(focus);
    canvas(v, hov);
    propsPanel(v);
    endCanvas();

    // one undo step per finished gesture
    if (!io.MouseDown[0] && !ImGui::IsAnyItemActive()) E.undo.commit(modelText());
}

}  // namespace ui
