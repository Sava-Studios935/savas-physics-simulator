#include "formulas.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>

namespace phys {
#include "formulas_engine.inc"

// ------------------------------------------------------------------ number formatting
std::string formatNumber(double v, int sig) {
    if (std::isnan(v)) return "undefined";
    if (std::isinf(v)) return v > 0 ? "\xE2\x88\x9E" : "\xE2\x88\x92\xE2\x88\x9E";
    if (v == 0) return "0";
    double a = std::fabs(v);
    char buf[64];
    if (a >= 1e-3 && a < 1e7) {
        int digitsBefore = (int)std::floor(std::log10(a)) + 1;
        int dec = std::max(0, sig - std::max(1, digitsBefore));
        if (digitsBefore <= 0) dec = sig - digitsBefore;
        std::snprintf(buf, sizeof buf, "%.*f", std::min(dec, 12), v);
        std::string s = buf;
        if (s.find('.') != std::string::npos) {
            while (!s.empty() && s.back() == '0') s.pop_back();
            if (!s.empty() && s.back() == '.') s.pop_back();
        }
        if (s.rfind("-", 0) == 0) s = "\xE2\x88\x92" + s.substr(1);
        return s;
    }
    int e = (int)std::floor(std::log10(a));
    double m = v / std::pow(10.0, e);
    if (std::fabs(m) >= 9.9999995) { m /= 10; e++; }
    std::snprintf(buf, sizeof buf, "%.*f", std::max(0, sig - 1), m);
    std::string s = buf;
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (s.rfind("-", 0) == 0) s = "\xE2\x88\x92" + s.substr(1);
    return s + "\xC3\x97" "10" + supDigits(e);
}

// ------------------------------------------------------------------ parsing / printing / solving
static std::string (*g_translator)(const char*) = nullptr;
void setFormulaTranslator(std::string (*fn)(const char*)) { g_translator = fn; }
static std::string TT(const char* k) { return g_translator ? g_translator(k) : std::string(k); }
static std::string TT1(const char* k, const std::string& a0) {
    std::string t = TT(k);
    size_t p = t.find("{0}");
    if (p != std::string::npos) t.replace(p, 3, a0);
    return t;
}

namespace {
struct Parsed {
    FExpr lhs, rhs;
    bool ok = false;
    std::string err;
};

const Parsed& parsedFor(const Formula& f) {
    static std::map<std::string, std::unique_ptr<Parsed>> cache;
    auto it = cache.find(f.id);
    if (it != cache.end()) return *it->second;
    std::unique_ptr<Parsed> p(new Parsed());
    size_t eq = f.expr.find('=');
    if (eq == std::string::npos) {
        p->err = "no '=' in formula";
    } else {
        std::string l = f.expr.substr(0, eq), r = f.expr.substr(eq + 1);
        FParser pl(l, p->lhs, f.vars);
        p->lhs.root = pl.expr();
        FParser pr(r, p->rhs, f.vars);
        p->rhs.root = pr.expr();
        p->err = pl.err.empty() ? pr.err : pl.err;
        p->ok = p->err.empty();
    }
    const Parsed& ref = *p;
    cache[f.id] = std::move(p);
    return ref;
}

std::string fprint(const FExpr& e, int id, const std::vector<std::string>& sub, const std::vector<FVar>& vars, int parent) {
    const FNode& nd = e.n[id];
    auto wrap = [&](bool need, const std::string& s) { return need ? "(" + s + ")" : s; };
    switch (nd.t) {
        case FNode::Num: {
            std::string t = formatNumber(nd.v, 6);
            return t;
        }
        case FNode::Var: return (nd.var < (int)sub.size() && !sub[nd.var].empty()) ? sub[nd.var] : vars[nd.var].sym;
        case FNode::Neg: return wrap(parent > 3, "\xE2\x88\x92" + fprint(e, nd.a, sub, vars, 3));
        case FNode::Add: return wrap(parent > 1, fprint(e, nd.a, sub, vars, 1) + " + " + fprint(e, nd.b, sub, vars, 1));
        case FNode::Sub: return wrap(parent > 1, fprint(e, nd.a, sub, vars, 1) + " \xE2\x88\x92 " + fprint(e, nd.b, sub, vars, 2));
        case FNode::Mul: return wrap(parent > 2, fprint(e, nd.a, sub, vars, 2) + "\xC2\xB7" + fprint(e, nd.b, sub, vars, 2));
        case FNode::Div: return wrap(parent > 2, fprint(e, nd.a, sub, vars, 2) + " / " + fprint(e, nd.b, sub, vars, 3));
        case FNode::Pow: {
            const FNode& ex = e.n[nd.b];
            std::string base = fprint(e, nd.a, sub, vars, 5);
            if (ex.t == FNode::Num && ex.v == std::floor(ex.v) && std::fabs(ex.v) < 10) return base + supDigits((long long)ex.v);
            return base + "^(" + fprint(e, nd.b, sub, vars, 0) + ")";
        }
        case FNode::Call: {
            std::string a = fprint(e, nd.a, sub, vars, 0);
            if (nd.fn == "sqrt") return "\xE2\x88\x9A(" + a + ")";
            std::string name = nd.fn;
            if (name == "sind") name = "sin";
            else if (name == "cosd") name = "cos";
            else if (name == "tand") name = "tan";
            else if (name == "asind") name = "asin";
            else if (name == "acosd") name = "acos";
            else if (name == "atand") name = "atan";
            return name + "(" + a + ")";
        }
    }
    return "?";
}

bool findRoots(const std::function<double(double)>& g, const std::function<double(double)>& scale, std::vector<double>& roots) {
    auto good = [](double v) { return std::isfinite(v); };
    std::vector<double> xs;
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        std::vector<double> side;
        for (int ki = -400; ki <= 480; ki++) side.push_back(sgn * std::pow(10.0, ki * 0.1 + (ki % 2 ? 0.013 : 0)));
        if (sgn < 0) std::reverse(side.begin(), side.end());
        xs.insert(xs.end(), side.begin(), side.end());
        if (sgn < 0) xs.push_back(0);
    }
    double px = xs[0], pv = g(px);
    for (size_t i = 0; i < xs.size(); i++) {
        double x = xs[i], v = g(x);
        if (good(v) && v == 0) roots.push_back(x);
        else if (i > 0 && good(v) && good(pv) && pv != 0 && ((pv < 0) != (v < 0)) && !(px < 0 && x > 0 && false)) {
            double a = px, b = x, fa = pv;
            for (int it = 0; it < 220; it++) {
                double m = 0.5 * (a + b), fm = g(m);
                if (!good(fm)) break;
                if ((fa < 0) == (fm < 0)) { a = m; fa = fm; } else b = m;
                if (std::fabs(b - a) <= 1e-15 * std::fabs(m)) break;
            }
            double r = 0.5 * (a + b);
            // reject sign changes caused by poles (|g| not small at the root)
            if (std::fabs(g(r)) < 1e-6 * (1 + std::fabs(pv) + std::fabs(v)) || std::fabs(g(r)) < 1e-6) roots.push_back(r);
        }
        px = x;
        pv = v;
    }
    if (roots.empty()) {
        // tangential (double) roots: local minima of |g| that reach ~0
        std::vector<double> gv(xs.size());
        for (size_t i = 0; i < xs.size(); i++) gv[i] = std::fabs(g(xs[i]));
        for (size_t i = 1; i + 1 < xs.size(); i++) {
            if (!good(gv[i]) || !good(gv[i - 1]) || !good(gv[i + 1])) continue;
            if (!(gv[i] <= gv[i - 1] && gv[i] <= gv[i + 1])) continue;
            double a = xs[i - 1], b = xs[i + 1];
            for (int it = 0; it < 200; it++) {
                double m1 = a + (b - a) / 3, m2 = b - (b - a) / 3;
                if (std::fabs(g(m1)) < std::fabs(g(m2))) b = m2; else a = m1;
            }
            double r = 0.5 * (a + b);
            if (std::fabs(g(r)) <= 1e-9 * scale(r) + 1e-300) roots.push_back(r);
        }
    }
    return !roots.empty();
}

bool solveValue(const Formula& f, int unknown, std::vector<double> vals, double& out, std::string& err) {
    const Parsed& p = parsedFor(f);
    if (!p.ok) { err = TT("Formula error:") + " " + p.err; return false; }
    auto g = [&](double x) {
        vals[unknown] = x;
        return feval(p.lhs, p.lhs.root, vals.data()) - feval(p.rhs, p.rhs.root, vals.data());
    };
    std::vector<double> roots;
    auto sc = [&](double x) {
        vals[unknown] = x;
        return std::fabs(feval(p.lhs, p.lhs.root, vals.data())) + std::fabs(feval(p.rhs, p.rhs.root, vals.data()));
    };
    findRoots(g, sc, roots);
    if (roots.empty()) {
        err = TT1("No real solution for {0} with these values. Check that the inputs make physical sense (for example no division by zero or square root of a negative number).", TT(f.vars[unknown].name.c_str()));
        return false;
    }
    std::sort(roots.begin(), roots.end());
    double pick = roots[0];
    bool havePos = false;
    for (double r : roots)
        if (r > 0) { if (!havePos || r < pick) pick = r; havePos = true; }
    if (!havePos || !f.vars[unknown].positive) {
        // otherwise the root with the smallest magnitude
        pick = roots[0];
        for (double r : roots)
            if (std::fabs(r) < std::fabs(pick) - 1e-300 || (std::fabs(std::fabs(r) - std::fabs(pick)) < 1e-12 * std::fabs(pick) && r > pick)) pick = r;
        if (f.vars[unknown].positive && havePos) {
            pick = 1e300;
            for (double r : roots) if (r > 0) pick = std::min(pick, r);
        }
    }
    if (std::fabs(pick) < 1e-200) pick = 0;
    out = pick;
    return true;
}
}  // namespace

FormulaResult solveFormula(const Formula& f, int unknown, const std::vector<double>& values) {
    FormulaResult r;
    if (unknown < 0 || unknown >= (int)f.vars.size() || values.size() != f.vars.size()) {
        r.error = "Internal: bad variable index";
        return r;
    }
    const Parsed& p = parsedFor(f);
    if (!p.ok) { r.error = TT("Formula error:") + " " + p.err; return r; }
    double v;
    std::string err;
    if (!solveValue(f, unknown, values, v, err)) {
        r.error = err;
        return r;
    }
    r.ok = true;
    r.value = v;
    // build the step-by-step calculation
    std::vector<std::string> sub(f.vars.size());
    for (size_t k = 0; k < f.vars.size(); k++) {
        if ((int)k == unknown) continue;
        std::string t = formatNumber(values[k], 6);
        const std::string& u = f.vars[k].unit;
        bool needParen = !u.empty() || values[k] < 0;
        sub[k] = needParen ? "(" + t + (u.empty() ? "" : " " + u) + ")" : t;
    }
    std::string eqSym = f.expr;
    std::string L = fprint(p.lhs, p.lhs.root, {}, f.vars, 0), R = fprint(p.rhs, p.rhs.root, {}, f.vars, 0);
    std::string Ls = fprint(p.lhs, p.lhs.root, sub, f.vars, 0), Rs = fprint(p.rhs, p.rhs.root, sub, f.vars, 0);
    const FNode& ln = p.lhs.n[p.lhs.root];
    bool isolated = (ln.t == FNode::Var && ln.var == unknown);
    r.steps.push_back(TT("Formula:") + "   " + L + " = " + R);
    r.steps.push_back(TT("Insert the known values:") + "   " + Ls + " = " + Rs);
    std::string u = f.vars[unknown].unit;
    if (isolated) {
        r.steps.push_back(TT("Calculate:") + "   " + f.vars[unknown].sym + " = " + formatNumber(v, 6) + (u.empty() ? "" : " " + u));
    } else {
        r.steps.push_back(TT1("Solve this equation for {0}:", f.vars[unknown].sym) + "   " + f.vars[unknown].sym + " = " + formatNumber(v, 6) + (u.empty() ? "" : " " + u));
    }
    return r;
}

double formulaCurve(const Formula& f, int yIdx, int xIdx, double x, const std::vector<double>& values) {
    std::vector<double> vals = values;
    vals[xIdx] = x;
    double out;
    std::string err;
    if (!solveValue(f, yIdx, vals, out, err)) return NAN;
    return out;
}

// ------------------------------------------------------------------ data
namespace {
enum : int { C = 1, P = 2 };
FVar V(const char* sym, const char* tex, const char* name, const char* unit, double def, int flags = 0, const char* link = "") {
    FVar v;
    v.sym = sym; v.tex = tex; v.name = name; v.unit = unit; v.def = def;
    v.constant = flags & C; v.positive = flags & P; v.link = link;
    return v;
}
void add(std::vector<Formula>& L, const char* cat, const char* title, const char* tex, const char* expr, const char* note, std::vector<FVar> vars) {
    Formula f;
    f.id = std::string(cat) + "/" + title;
    f.category = cat;
    f.title = title;
    f.tex = tex;
    f.expr = expr;
    f.note = note;
    f.vars = std::move(vars);
    L.push_back(std::move(f));
}
}  // namespace

static std::vector<Formula> buildFormulas() {
    std::vector<Formula> L;
    const char* K = "Kinematics";
    add(L, K, "Velocity after time t", "v = v_0 + a\\,t", "v = v0 + a*t", "Constant acceleration: the velocity changes by a every second.",
        {V("v", "v", "final velocity", "m/s", 20), V("v0", "v_0", "initial velocity", "m/s", 0, 0, "speed"), V("a", "a", "acceleration", "m/s\xC2\xB2", 9.81, 0, "accel"), V("t", "t", "time", "s", 2.04, P)});
    add(L, K, "Displacement (constant acceleration)", "s = v_0 t + \\frac{1}{2} a t^{2}", "s = v0*t + 0.5*a*t^2", "Distance travelled with constant acceleration.",
        {V("s", "s", "displacement", "m", 20), V("v0", "v_0", "initial velocity", "m/s", 0, 0, "speed"), V("a", "a", "acceleration", "m/s\xC2\xB2", 9.81, 0, "accel"), V("t", "t", "time", "s", 2.02, P)});
    add(L, K, "Velocity without time", "v^{2} = v_0^{2} + 2 a s", "v^2 = v0^2 + 2*a*s", "Link between speed, acceleration and distance (no time needed).",
        {V("v", "v", "final velocity", "m/s", 10, P), V("v0", "v_0", "initial velocity", "m/s", 3, 0, "speed"), V("a", "a", "acceleration", "m/s\xC2\xB2", 9.81, 0, "accel"), V("s", "s", "displacement", "m", 4.638)});
    add(L, K, "Average velocity", "s = \\frac{v + v_0}{2}\\, t", "s = (v + v0)/2*t", "With constant acceleration the average velocity is the mean of start and end velocity.",
        {V("s", "s", "displacement", "m", 10), V("v", "v", "final velocity", "m/s", 10), V("v0", "v_0", "initial velocity", "m/s", 0), V("t", "t", "time", "s", 2, P)});
    add(L, K, "Uniform motion", "s = v\\, t", "s = v*t", "Constant velocity: distance = speed \xC3\x97 time.",
        {V("s", "s", "distance", "m", 100), V("v", "v", "velocity", "m/s", 10, 0, "speed"), V("t", "t", "time", "s", 10, P)});
    add(L, K, "Free fall: distance", "h = \\frac{1}{2} g t^{2}", "h = 0.5*g*t^2", "Dropped from rest, ignoring air resistance.",
        {V("h", "h", "height fallen", "m", 19.6), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("t", "t", "time", "s", 2, P)});
    add(L, K, "Free fall: impact speed", "v = \\sqrt{2 g h}", "v = sqrt(2*g*h)", "Speed after falling a height h from rest (energy conservation).",
        {V("v", "v", "speed", "m/s", 19.8, P), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("h", "h", "height", "m", 20, P, "height")});
    add(L, K, "Projectile: range", "R = \\frac{v_0^{2}\\sin(2\\theta)}{g}", "R = v0^2*sind(2*theta)/g", "Horizontal range on level ground without air resistance.",
        {V("R", "R", "range", "m", 63.7), V("v0", "v_0", "launch speed", "m/s", 25, P, "speed"), V("theta", "\\theta", "launch angle", "\xC2\xB0", 45, P), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g")});
    add(L, K, "Projectile: maximum height", "H = \\frac{v_0^{2}\\sin^{2}\\theta}{2 g}", "H = v0^2*sind(theta)^2/(2*g)", "Highest point of a projectile.",
        {V("H", "H", "maximum height", "m", 15.9), V("v0", "v_0", "launch speed", "m/s", 25, P, "speed"), V("theta", "\\theta", "launch angle", "\xC2\xB0", 45, P), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g")});
    add(L, K, "Projectile: time of flight", "T = \\frac{2 v_0 \\sin\\theta}{g}", "T = 2*v0*sind(theta)/g", "Time in the air on level ground.",
        {V("T", "T", "flight time", "s", 3.6), V("v0", "v_0", "launch speed", "m/s", 25, P, "speed"), V("theta", "\\theta", "launch angle", "\xC2\xB0", 45, P), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g")});

    const char* D = "Forces & dynamics";
    add(L, D, "Newton's second law", "F = m\\,a", "F = m*a", "Net force = mass \xC3\x97 acceleration.",
        {V("F", "F", "net force", "N", 981, 0, "Fnet"), V("m", "m", "mass", "kg", 100, P, "mass"), V("a", "a", "acceleration", "m/s\xC2\xB2", 9.81, 0, "accel")});
    add(L, D, "Weight", "W = m\\,g", "W = m*g", "The gravitational force on a mass.",
        {V("W", "W", "weight", "N", 981), V("m", "m", "mass", "kg", 100, P, "mass"), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g")});
    add(L, D, "Momentum", "p = m\\,v", "p = m*v", "Momentum is conserved when no external force acts.",
        {V("p", "p", "momentum", "kg\xC2\xB7m/s", 1000, 0, "momentum"), V("m", "m", "mass", "kg", 100, P, "mass"), V("v", "v", "velocity", "m/s", 10, 0, "speed")});
    add(L, D, "Impulse\xE2\x80\x93momentum theorem", "F\\,\\Delta t = m\\,\\Delta v", "F*dt = m*dv", "A force acting for a time changes the momentum.",
        {V("F", "F", "average force", "N", 500), V("dt", "\\Delta t", "contact time", "s", 0.2, P), V("m", "m", "mass", "kg", 10, P, "mass"), V("dv", "\\Delta v", "change of velocity", "m/s", 10)});
    add(L, D, "Friction force", "f = \\mu\\,N", "f = mu*N", "Maximum static or kinetic friction, depending on \xCE\xBC.",
        {V("f", "f", "friction force", "N", 400), V("mu", "\\mu", "friction coefficient", "", 0.5, P), V("N", "N", "normal force", "N", 800, P, "N")});
    add(L, D, "Normal force on an incline", "N = m g \\cos\\theta", "N = m*g*cosd(theta)", "Component of the weight perpendicular to the slope.",
        {V("N", "N", "normal force", "N", 693.7), V("m", "m", "mass", "kg", 100, P, "mass"), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("theta", "\\theta", "slope angle", "\xC2\xB0", 45, P, "slope")});
    add(L, D, "Weight component along a slope", "F_{\\parallel} = m g \\sin\\theta", "Fpar = m*g*sind(theta)", "The part of the weight that pulls the body down the slope.",
        {V("Fpar", "F_{\\parallel}", "force along slope", "N", 693.7), V("m", "m", "mass", "kg", 100, P, "mass"), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("theta", "\\theta", "slope angle", "\xC2\xB0", 45, P, "slope")});
    add(L, D, "Sliding down an incline", "a = g\\,(\\sin\\theta - \\mu_k \\cos\\theta)", "a = g*(sind(theta) - mu*cosd(theta))", "Acceleration of a block sliding on a slope with kinetic friction.",
        {V("a", "a", "acceleration", "m/s\xC2\xB2", 5.55), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("theta", "\\theta", "slope angle", "\xC2\xB0", 45, P, "slope"), V("mu", "\\mu_k", "kinetic friction coefficient", "", 0.2, P, "mu")});
    add(L, D, "Rolling down an incline", "a = \\frac{g \\sin\\theta}{1 + k}", "a = g*sind(theta)/(1 + k)", "No slipping; k = I/(m r\xC2\xB2): 0.4 solid sphere, 0.5 disk, 1 hoop.",
        {V("a", "a", "acceleration", "m/s\xC2\xB2", 4.95), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("theta", "\\theta", "slope angle", "\xC2\xB0", 45, P, "slope"), V("k", "k", "inertia factor I/(m r\xC2\xB2)", "", 0.4, P)});
    add(L, D, "Friction needed to roll without slipping", "f = \\frac{k}{1 + k}\\, m g \\sin\\theta", "f = k/(1 + k)*m*g*sind(theta)", "Static friction force on a rolling ball on a slope.",
        {V("f", "f", "static friction force", "N", 198.2), V("k", "k", "inertia factor I/(m r\xC2\xB2)", "", 0.4, P), V("m", "m", "mass", "kg", 100, P, "mass"), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("theta", "\\theta", "slope angle", "\xC2\xB0", 45, P, "slope")});
    add(L, D, "Air resistance (drag)", "F_d = \\frac{1}{2}\\,\\rho\\, C_d\\, A\\, v^{2}", "Fd = 0.5*rho*Cd*A*v^2", "Quadratic drag; \xCF\x81 = 1.225 kg/m\xC2\xB3 for air at sea level.",
        {V("Fd", "F_d", "drag force", "N", 90.3927), V("rho", "\\rho", "fluid density", "kg/m\xC2\xB3", 1.225, 0, "rho"), V("Cd", "C_d", "drag coefficient", "", 0.47, P), V("A", "A", "reference area", "m\xC2\xB2", 0.785, P, "area"), V("v", "v", "speed", "m/s", 20, P, "speed")});
    add(L, D, "Terminal velocity", "v_t = \\sqrt{\\frac{2 m g}{\\rho\\, C_d\\, A}}", "vt = sqrt(2*m*g/(rho*Cd*A))", "Steady fall speed where drag equals weight.",
        {V("vt", "v_t", "terminal velocity", "m/s", 20.8, P), V("m", "m", "mass", "kg", 10, P, "mass"), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("rho", "\\rho", "air density", "kg/m\xC2\xB3", 1.225, P, "rho"), V("Cd", "C_d", "drag coefficient", "", 0.47, P), V("A", "A", "reference area", "m\xC2\xB2", 0.785, P, "area")});
    add(L, D, "Hooke's law (spring)", "F = k\\,x", "F = k*x", "Force of a spring stretched or compressed by x.",
        {V("F", "F", "spring force", "N", 50), V("k", "k", "spring constant", "N/m", 200, P), V("x", "x", "extension", "m", 0.25)});
    add(L, D, "Centripetal force", "F_c = \\frac{m v^{2}}{r}", "Fc = m*v^2/r", "The inward force needed for circular motion.",
        {V("Fc", "F_c", "centripetal force", "N", 500), V("m", "m", "mass", "kg", 10, P, "mass"), V("v", "v", "speed", "m/s", 10, P, "speed"), V("r", "r", "radius", "m", 2, P, "radius")});
    add(L, D, "Centripetal acceleration", "a_c = \\frac{v^{2}}{r} = \\omega^{2} r", "ac = v^2/r", "Acceleration toward the centre of the circle.",
        {V("ac", "a_c", "centripetal acceleration", "m/s\xC2\xB2", 50), V("v", "v", "speed", "m/s", 10, P, "speed"), V("r", "r", "radius", "m", 2, P, "radius")});
    add(L, D, "Law of gravitation", "F = G\\frac{m_1 m_2}{r^{2}}", "F = G*m1*m2/r^2", "Attraction between two masses.",
        {V("F", "F", "gravitational force", "N", 0.0016685), V("G", "G", "gravitational constant", "N\xC2\xB7m\xC2\xB2/kg\xC2\xB2", 6.674e-11, C), V("m1", "m_1", "mass 1", "kg", 1000, P), V("m2", "m_2", "mass 2", "kg", 1000, P), V("r", "r", "distance", "m", 0.2, P)});
    add(L, D, "Surface gravity", "g = \\frac{G M}{r^{2}}", "g = G*M/r^2", "Gravitational acceleration at the surface of a planet.",
        {V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.82), V("G", "G", "gravitational constant", "N\xC2\xB7m\xC2\xB2/kg\xC2\xB2", 6.674e-11, C), V("M", "M", "planet mass", "kg", 5.972e24, P), V("r", "r", "planet radius", "m", 6.371e6, P)});
    add(L, D, "Orbital speed", "v = \\sqrt{\\frac{G M}{r}}", "v = sqrt(G*M/r)", "Speed of a circular orbit.",
        {V("v", "v", "orbital speed", "m/s", 7900, P), V("G", "G", "gravitational constant", "N\xC2\xB7m\xC2\xB2/kg\xC2\xB2", 6.674e-11, C), V("M", "M", "central mass", "kg", 5.972e24, P), V("r", "r", "orbit radius", "m", 6.371e6, P)});
    add(L, D, "Escape speed", "v_{esc} = \\sqrt{\\frac{2 G M}{r}}", "vesc = sqrt(2*G*M/r)", "Minimum launch speed to leave the planet for good.",
        {V("vesc", "v_{esc}", "escape speed", "m/s", 11186, P), V("G", "G", "gravitational constant", "N\xC2\xB7m\xC2\xB2/kg\xC2\xB2", 6.674e-11, C), V("M", "M", "planet mass", "kg", 5.972e24, P), V("r", "r", "planet radius", "m", 6.371e6, P)});
    add(L, D, "Kepler's third law", "T^{2} = \\frac{4\\pi^{2} r^{3}}{G M}", "T^2 = 4*pi^2*r^3/(G*M)", "Orbital period squared grows with the cube of the orbit radius.",
        {V("T", "T", "orbital period", "s", 5060, P), V("G", "G", "gravitational constant", "N\xC2\xB7m\xC2\xB2/kg\xC2\xB2", 6.674e-11, C), V("M", "M", "central mass", "kg", 5.972e24, P), V("r", "r", "orbit radius", "m", 6.371e6, P)});

    const char* E = "Energy & work";
    add(L, E, "Kinetic energy", "E_k = \\frac{1}{2} m v^{2}", "Ek = 0.5*m*v^2", "Energy of motion.",
        {V("Ek", "E_k", "kinetic energy", "J", 5000, 0, "ke"), V("m", "m", "mass", "kg", 100, P, "mass"), V("v", "v", "speed", "m/s", 10, P, "speed")});
    add(L, E, "Gravitational potential energy", "E_p = m\\,g\\,h", "Ep = m*g*h", "Energy stored by height in a gravitational field.",
        {V("Ep", "E_p", "potential energy", "J", 9810, 0, "pe"), V("m", "m", "mass", "kg", 100, P, "mass"), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("h", "h", "height", "m", 10, 0, "height")});
    add(L, E, "Elastic potential energy", "E_s = \\frac{1}{2} k x^{2}", "Es = 0.5*k*x^2", "Energy stored in a stretched spring.",
        {V("Es", "E_s", "spring energy", "J", 6.25), V("k", "k", "spring constant", "N/m", 200, P), V("x", "x", "extension", "m", 0.25)});
    add(L, E, "Work", "W = F\\,d\\,\\cos\\theta", "W = F*d*cosd(theta)", "Work done by a constant force; \xCE\xB8 is the angle between force and displacement.",
        {V("W", "W", "work", "J", 500), V("F", "F", "force", "N", 100), V("d", "d", "displacement", "m", 5), V("theta", "\\theta", "angle", "\xC2\xB0", 0)});
    add(L, E, "Work\xE2\x80\x93" "energy theorem", "W_{net} = \\frac{1}{2} m v^{2} - \\frac{1}{2} m v_0^{2}", "W = 0.5*m*v^2 - 0.5*m*v0^2", "Net work equals the change of kinetic energy.",
        {V("W", "W_{net}", "net work", "J", 5000), V("m", "m", "mass", "kg", 100, P, "mass"), V("v", "v", "final speed", "m/s", 10, P), V("v0", "v_0", "initial speed", "m/s", 0, P, "speed")});
    add(L, E, "Power", "P = \\frac{W}{t}", "P = W/t", "Rate of doing work.",
        {V("P", "P", "power", "W", 100), V("W", "W", "work", "J", 500), V("t", "t", "time", "s", 5, P)});
    add(L, E, "Power and velocity", "P = F\\,v", "P = F*v", "Power delivered by a force on a body moving at speed v.",
        {V("P", "P", "power", "W", 5000), V("F", "F", "force", "N", 500), V("v", "v", "speed", "m/s", 10, 0, "speed")});
    add(L, E, "Mechanical energy", "E = \\frac{1}{2} m v^{2} + m g h", "E = 0.5*m*v^2 + m*g*h", "Constant when only gravity and springs act.",
        {V("E", "E", "total mechanical energy", "J", 14810), V("m", "m", "mass", "kg", 100, P, "mass"), V("v", "v", "speed", "m/s", 10, P, "speed"), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("h", "h", "height", "m", 10, 0, "height")});
    add(L, E, "Efficiency", "\\eta = \\frac{P_{out}}{P_{in}}", "eta = Pout/Pin", "Fraction of the input power that becomes useful output.",
        {V("eta", "\\eta", "efficiency", "", 0.35, P), V("Pout", "P_{out}", "output power", "W", 350), V("Pin", "P_{in}", "input power", "W", 1000, P)});

    const char* R = "Rotation";
    add(L, R, "Torque", "\\tau = r\\,F\\sin\\theta", "tau = r*F*sind(theta)", "Turning effect of a force at distance r from the axis.",
        {V("tau", "\\tau", "torque", "N\xC2\xB7m", 50), V("r", "r", "lever arm", "m", 0.5, P), V("F", "F", "force", "N", 100), V("theta", "\\theta", "angle between r and F", "\xC2\xB0", 90)});
    add(L, R, "Rotational Newton's law", "\\tau = I\\,\\alpha", "tau = I*alpha", "Torque = moment of inertia \xC3\x97 angular acceleration.",
        {V("tau", "\\tau", "torque", "N\xC2\xB7m", 50), V("I", "I", "moment of inertia", "kg\xC2\xB7m\xC2\xB2", 2, P), V("alpha", "\\alpha", "angular acceleration", "rad/s\xC2\xB2", 25)});
    add(L, R, "Moment of inertia", "I = k\\,m\\,r^{2}", "I = k*m*r^2", "k = 1/2 disk, 2/5 solid sphere, 2/3 hollow sphere, 1 hoop.",
        {V("I", "I", "moment of inertia", "kg\xC2\xB7m\xC2\xB2", 40), V("k", "k", "shape factor", "", 0.4, P), V("m", "m", "mass", "kg", 100, P, "mass"), V("r", "r", "radius", "m", 1, P, "radius")});
    add(L, R, "Angular momentum", "L = I\\,\\omega", "L = I*omega", "Conserved when no external torque acts.",
        {V("L", "L", "angular momentum", "kg\xC2\xB7m\xC2\xB2/s", 100), V("I", "I", "moment of inertia", "kg\xC2\xB7m\xC2\xB2", 20, P), V("omega", "\\omega", "angular velocity", "rad/s", 5)});
    add(L, R, "Rotational kinetic energy", "E_r = \\frac{1}{2} I\\,\\omega^{2}", "Er = 0.5*I*omega^2", "Energy of spinning.",
        {V("Er", "E_r", "rotational energy", "J", 250), V("I", "I", "moment of inertia", "kg\xC2\xB7m\xC2\xB2", 20, P), V("omega", "\\omega", "angular velocity", "rad/s", 5)});
    add(L, R, "Rolling without slipping", "v = \\omega\\, r", "v = omega*r", "Link between the speed of the centre and the spin.",
        {V("v", "v", "speed of centre", "m/s", 10, 0, "speed"), V("omega", "\\omega", "angular velocity", "rad/s", 10), V("r", "r", "radius", "m", 1, P, "radius")});
    add(L, R, "Angular frequency", "\\omega = 2\\pi f", "omega = 2*pi*f", "Revolutions per second to radians per second.",
        {V("omega", "\\omega", "angular velocity", "rad/s", 6.283), V("f", "f", "frequency", "Hz", 1, P)});

    const char* O = "Oscillations & waves";
    add(L, O, "Spring\xE2\x80\x93mass period", "T = 2\\pi\\sqrt{\\frac{m}{k}}", "T = 2*pi*sqrt(m/k)", "Period of a mass on a spring.",
        {V("T", "T", "period", "s", 0.444, P), V("m", "m", "mass", "kg", 1, P, "mass"), V("k", "k", "spring constant", "N/m", 200, P)});
    add(L, O, "Pendulum period", "T = 2\\pi\\sqrt{\\frac{L}{g}}", "T = 2*pi*sqrt(L/g)", "Small-angle period of a simple pendulum.",
        {V("T", "T", "period", "s", 2.006, P), V("L", "L", "length", "m", 1, P), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g")});
    add(L, O, "Simple harmonic motion: energy", "E = \\frac{1}{2} k A^{2}", "E = 0.5*k*A^2", "Total energy of a spring oscillator with amplitude A.",
        {V("E", "E", "total energy", "J", 6.25), V("k", "k", "spring constant", "N/m", 200, P), V("A", "A", "amplitude", "m", 0.25, P)});
    add(L, O, "Wave speed", "v = f\\,\\lambda", "v = f*lambda", "Speed = frequency \xC3\x97 wavelength.",
        {V("v", "v", "wave speed", "m/s", 343), V("f", "f", "frequency", "Hz", 440, P), V("lambda", "\\lambda", "wavelength", "m", 0.78, P)});
    add(L, O, "Frequency and period", "f = \\frac{1}{T}", "f = 1/T", "Cycles per second.",
        {V("f", "f", "frequency", "Hz", 50), V("T", "T", "period", "s", 0.02, P)});
    add(L, O, "Wave on a string", "v = \\sqrt{\\frac{F_T}{\\mu}}", "v = sqrt(FT/mu)", "Speed of a transverse wave; \xCE\xBC is the mass per unit length.",
        {V("v", "v", "wave speed", "m/s", 100, P), V("FT", "F_T", "tension", "N", 100, P), V("mu", "\\mu", "mass per length", "kg/m", 0.01, P)});
    add(L, O, "Doppler effect (source approaching)", "f' = f\\,\\frac{v}{v - v_s}", "fp = f*v/(v - vs)", "Observed frequency when the source moves toward you.",
        {V("fp", "f'", "observed frequency", "Hz", 480), V("f", "f", "source frequency", "Hz", 440, P), V("v", "v", "speed of sound", "m/s", 343, P), V("vs", "v_s", "source speed", "m/s", 28.5)});
    add(L, O, "Sound intensity level", "\\beta = 10\\,\\log_{10}\\frac{I}{I_0}", "beta = 10*log10(I/I0)", "Decibels; I\xE2\x82\x80 = 10\xE2\x81\xBB\xC2\xB9\xC2\xB2 W/m\xC2\xB2 is the hearing threshold.",
        {V("beta", "\\beta", "level", "dB", 60), V("I", "I", "intensity", "W/m\xC2\xB2", 1e-6, P), V("I0", "I_0", "reference intensity", "W/m\xC2\xB2", 1e-12, C)});
    add(L, O, "Snell's law", "n_1 \\sin\\theta_1 = n_2 \\sin\\theta_2", "n1*sind(t1) = n2*sind(t2)", "Refraction at the boundary between two media.",
        {V("n1", "n_1", "index 1", "", 1, P), V("t1", "\\theta_1", "angle 1", "\xC2\xB0", 45, P), V("n2", "n_2", "index 2", "", 1.5, P), V("t2", "\\theta_2", "angle 2", "\xC2\xB0", 28.1, P)});

    const char* F = "Fluids & heat";
    add(L, F, "Density", "\\rho = \\frac{m}{V}", "rho = m/V", "Mass per volume.",
        {V("rho", "\\rho", "density", "kg/m\xC2\xB3", 1000, P), V("m", "m", "mass", "kg", 1000, P, "mass"), V("V", "V", "volume", "m\xC2\xB3", 1, P)});
    add(L, F, "Pressure", "P = \\frac{F}{A}", "P = F/A", "Force per area.",
        {V("P", "P", "pressure", "Pa", 100000, P), V("F", "F", "force", "N", 1000), V("A", "A", "area", "m\xC2\xB2", 0.01, P)});
    add(L, F, "Hydrostatic pressure", "P = \\rho\\, g\\, h", "P = rho*g*h", "Pressure due to a column of fluid.",
        {V("P", "P", "pressure", "Pa", 98100), V("rho", "\\rho", "density", "kg/m\xC2\xB3", 1000, P), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("h", "h", "depth", "m", 10, P)});
    add(L, F, "Buoyant force (Archimedes)", "F_b = \\rho\\, g\\, V", "Fb = rho*g*V", "Weight of the displaced fluid.",
        {V("Fb", "F_b", "buoyant force", "N", 9810), V("rho", "\\rho", "fluid density", "kg/m\xC2\xB3", 1000, P), V("g", "g", "gravitational acceleration", "m/s\xC2\xB2", 9.81, C, "g"), V("V", "V", "displaced volume", "m\xC2\xB3", 1, P)});
    add(L, F, "Continuity equation", "A_1 v_1 = A_2 v_2", "A1*v1 = A2*v2", "Incompressible flow: narrow pipe, fast flow.",
        {V("A1", "A_1", "area 1", "m\xC2\xB2", 0.02, P), V("v1", "v_1", "speed 1", "m/s", 2, P), V("A2", "A_2", "area 2", "m\xC2\xB2", 0.005, P), V("v2", "v_2", "speed 2", "m/s", 8, P)});
    add(L, F, "Heat to change temperature", "Q = m\\,c\\,\\Delta T", "Q = m*c*dT", "Heat needed to warm a body; water: c = 4186 J/(kg\xC2\xB7K).",
        {V("Q", "Q", "heat", "J", 418600), V("m", "m", "mass", "kg", 1, P, "mass"), V("c", "c", "specific heat", "J/(kg\xC2\xB7K)", 4186, P), V("dT", "\\Delta T", "temperature change", "K", 100)});
    add(L, F, "Ideal gas law", "P\\,V = n\\,R\\,T", "P*V = n*R*T", "State of an ideal gas.",
        {V("P", "P", "pressure", "Pa", 101325, P), V("V", "V", "volume", "m\xC2\xB3", 0.0224, P), V("n", "n", "amount", "mol", 1, P), V("R", "R", "gas constant", "J/(mol\xC2\xB7K)", 8.314462618, C), V("T", "T", "temperature", "K", 273.15, P)});
    add(L, F, "Carnot efficiency", "\\eta = 1 - \\frac{T_c}{T_h}", "eta = 1 - Tc/Th", "Maximum efficiency of any heat engine.",
        {V("eta", "\\eta", "efficiency", "", 0.5, P), V("Tc", "T_c", "cold reservoir", "K", 300, P), V("Th", "T_h", "hot reservoir", "K", 600, P)});
    add(L, F, "Radiated power (Stefan\xE2\x80\x93" "Boltzmann)", "P = \\varepsilon\\,\\sigma\\, A\\, T^{4}", "P = eps*sigma*A*T^4", "Thermal radiation of a hot surface.",
        {V("P", "P", "radiated power", "W", 459), V("eps", "\\varepsilon", "emissivity", "", 1, P), V("sigma", "\\sigma", "Stefan\xE2\x80\x93" "Boltzmann constant", "W/(m\xC2\xB2\xC2\xB7K\xE2\x81\xB4)", 5.670374419e-8, C), V("A", "A", "area", "m\xC2\xB2", 1, P), V("T", "T", "temperature", "K", 300, P)});

    const char* EM = "Electricity & magnetism";
    add(L, EM, "Coulomb's law", "F = k_e\\frac{q_1 q_2}{r^{2}}", "F = ke*q1*q2/r^2", "Force between two point charges (positive = repulsion).",
        {V("F", "F", "force", "N", 0.224689), V("ke", "k_e", "Coulomb constant", "N\xC2\xB7m\xC2\xB2/C\xC2\xB2", 8.9875517923e9, C), V("q1", "q_1", "charge 1", "C", 1e-6, 0, "charge"), V("q2", "q_2", "charge 2", "C", 1e-6), V("r", "r", "distance", "m", 0.2, P)});
    add(L, EM, "Electric field of a point charge", "E = k_e\\frac{q}{r^{2}}", "E = ke*q/r^2", "Field strength at distance r.",
        {V("E", "E", "field strength", "V/m", 225000), V("ke", "k_e", "Coulomb constant", "N\xC2\xB7m\xC2\xB2/C\xC2\xB2", 8.9875517923e9, C), V("q", "q", "charge", "C", 1e-6, 0, "charge"), V("r", "r", "distance", "m", 0.2, P)});
    add(L, EM, "Force on a charge in a field", "F = q\\,E", "F = q*E", "Electric force on a charge.",
        {V("F", "F", "force", "N", 0.1), V("q", "q", "charge", "C", 1e-6, 0, "charge"), V("E", "E", "field strength", "V/m", 100000)});
    add(L, EM, "Electric potential of a point charge", "V = k_e\\frac{q}{r}", "V = ke*q/r", "Potential energy per unit charge.",
        {V("V", "V", "potential", "V", 45000), V("ke", "k_e", "Coulomb constant", "N\xC2\xB7m\xC2\xB2/C\xC2\xB2", 8.9875517923e9, C), V("q", "q", "charge", "C", 1e-6, 0, "charge"), V("r", "r", "distance", "m", 0.2, P)});
    add(L, EM, "Ohm's law", "V = I\\,R", "V = I*R", "Voltage across a resistor.",
        {V("V", "V", "voltage", "V", 12), V("I", "I", "current", "A", 2), V("R", "R", "resistance", "\xCE\xA9", 6, P)});
    add(L, EM, "Electric power", "P = I\\,V", "P = I*V", "Power of an electric device.",
        {V("P", "P", "power", "W", 24), V("I", "I", "current", "A", 2), V("V", "V", "voltage", "V", 12)});
    add(L, EM, "Resistors in parallel", "\\frac{1}{R} = \\frac{1}{R_1} + \\frac{1}{R_2}", "1/R = 1/R1 + 1/R2", "The total resistance is smaller than either resistor.",
        {V("R", "R", "total resistance", "\xCE\xA9", 2.4, P), V("R1", "R_1", "resistor 1", "\xCE\xA9", 4, P), V("R2", "R_2", "resistor 2", "\xCE\xA9", 6, P)});
    add(L, EM, "Capacitor", "Q = C\\,V", "Q = C*V", "Charge stored on a capacitor.",
        {V("Q", "Q", "charge", "C", 0.0001), V("C", "C", "capacitance", "F", 1e-5, P), V("V", "V", "voltage", "V", 10)});
    add(L, EM, "Energy stored in a capacitor", "E = \\frac{1}{2} C V^{2}", "E = 0.5*C*V^2", "Electric energy stored.",
        {V("E", "E", "energy", "J", 0.0005), V("C", "C", "capacitance", "F", 1e-5, P), V("V", "V", "voltage", "V", 10)});
    add(L, EM, "Magnetic force on a moving charge", "F = q\\,v\\,B\\sin\\theta", "F = q*v*B*sind(theta)", "Lorentz force (magnetic part).",
        {V("F", "F", "force", "N", 8.01e-16), V("q", "q", "charge", "C", 1.602e-19, 0, "charge"), V("v", "v", "speed", "m/s", 1e6, P, "speed"), V("B", "B", "magnetic field", "T", 0.005), V("theta", "\\theta", "angle between v and B", "\xC2\xB0", 90)});
    add(L, EM, "Magnetic field of a straight wire", "B = \\frac{\\mu_0 I}{2\\pi r}", "B = mu0*I/(2*pi*r)", "Field around a long current-carrying wire.",
        {V("B", "B", "magnetic field", "T", 4e-6), V("mu0", "\\mu_0", "permeability of free space", "T\xC2\xB7m/A", 1.25663706212e-6, C), V("I", "I", "current", "A", 10), V("r", "r", "distance", "m", 0.5, P)});

    const char* M = "Modern physics";
    add(L, M, "Mass\xE2\x80\x93" "energy equivalence", "E = m\\,c^{2}", "E = m*c^2", "Rest energy of a mass. 1 kg corresponds to about 9\xC3\x97" "10\xC2\xB9\xE2\x81\xB6 J.",
        {V("E", "E", "energy", "J", 8.98755e16), V("m", "m", "mass", "kg", 1, P, "mass"), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, M, "Mass converted when fuel burns", "\\Delta m = \\frac{m_f\\, q}{c^{2}}", "dm = mf*q/c^2", "Chemical burning releases energy q per kg of fuel; the system loses a tiny mass \xCE\x94m = Q/c\xC2\xB2 (gasoline q \xE2\x89\x88 4.6\xC3\x97" "10\xE2\x81\xB7 J/kg; hydrogen 1.4\xC3\x97" "10\xE2\x81\xB8; H\xE2\x86\x92He fusion 6.4\xC3\x97" "10\xC2\xB9\xE2\x81\xB4).",
        {V("dm", "\\Delta m", "mass converted to energy", "kg", 5.1e-10), V("mf", "m_f", "mass of fuel burned", "kg", 1, P, "mass"), V("q", "q", "energy per kg of fuel", "J/kg", 4.6e7, P), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, M, "Photon energy", "E = h\\,f = \\frac{h c}{\\lambda}", "E = h*f", "Energy of one photon.",
        {V("E", "E", "photon energy", "J", 3.3e-19), V("h", "h", "Planck constant", "J\xC2\xB7s", 6.62607015e-34, C), V("f", "f", "frequency", "Hz", 5e14, P)});
    add(L, M, "de Broglie wavelength", "\\lambda = \\frac{h}{m\\,v}", "lambda = h/(m*v)", "Matter behaves like a wave.",
        {V("lambda", "\\lambda", "wavelength", "m", 7.27e-10, P), V("h", "h", "Planck constant", "J\xC2\xB7s", 6.62607015e-34, C), V("m", "m", "mass", "kg", 9.109e-31, P), V("v", "v", "speed", "m/s", 1e6, P, "speed")});
    add(L, M, "Time dilation", "\\Delta t = \\frac{\\Delta t_0}{\\sqrt{1 - v^{2}/c^{2}}}", "dt = dt0/sqrt(1 - v^2/c^2)", "Moving clocks run slow.",
        {V("dt", "\\Delta t", "time in the lab frame", "s", 1.667, P), V("dt0", "\\Delta t_0", "proper time", "s", 1, P), V("v", "v", "speed", "m/s", 2.4e8, P, "speed"), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, M, "Length contraction", "L = L_0\\sqrt{1 - \\frac{v^{2}}{c^{2}}}", "L = L0*sqrt(1 - v^2/c^2)", "Moving objects are shorter along the motion.",
        {V("L", "L", "length in the lab frame", "m", 0.6, P), V("L0", "L_0", "proper length", "m", 1, P), V("v", "v", "speed", "m/s", 2.4e8, P, "speed"), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, M, "Relativistic kinetic energy", "K = (\\gamma - 1)\\,m c^{2},\\quad \\gamma = \\frac{1}{\\sqrt{1 - v^{2}/c^{2}}}", "K = (1/sqrt(1 - v^2/c^2) - 1)*m*c^2", "Reduces to \xC2\xBDmv\xC2\xB2 at low speed.",
        {V("K", "K", "kinetic energy", "J", 6.01018e16), V("m", "m", "mass", "kg", 1, P, "mass"), V("v", "v", "speed", "m/s", 2.4e8, P, "speed"), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, M, "Energy\xE2\x80\x93momentum relation", "E^{2} = (p c)^{2} + (m c^{2})^{2}", "E^2 = (p*c)^2 + (m*c^2)^2", "Total relativistic energy.",
        {V("E", "E", "total energy", "J", 1e-13, P), V("p", "p", "momentum", "kg\xC2\xB7m/s", 3e-22), V("m", "m", "mass", "kg", 9.109e-31, P), V("c", "c", "speed of light", "m/s", 299792458, C)});
    add(L, M, "Radioactive decay", "N = N_0\\, e^{-\\lambda t}", "N = N0*exp(-lambda*t)", "Number of undecayed nuclei after time t.",
        {V("N", "N", "nuclei left", "", 3.68e5, P), V("N0", "N_0", "initial number", "", 1e6, P), V("lambda", "\\lambda", "decay constant", "1/s", 0.1, P), V("t", "t", "time", "s", 10, P)});
    add(L, M, "Half-life", "N = N_0\\left(\\frac{1}{2}\\right)^{t/T_{1/2}}", "N = N0*0.5^(t/T)", "Half of the nuclei decay in every half-life.",
        {V("N", "N", "nuclei left", "", 2.5e5, P), V("N0", "N_0", "initial number", "", 1e6, P), V("t", "t", "time", "s", 20, P), V("T", "T_{1/2}", "half-life", "s", 10, P)});
#include "formulas_extra.inc"
    return L;
}

const std::vector<Formula>& allFormulas() {
    static std::vector<Formula> L = buildFormulas();
    return L;
}

std::vector<std::string> formulaCategories() {
    std::vector<std::string> cats;
    for (auto& f : allFormulas())
        if (std::find(cats.begin(), cats.end(), f.category) == cats.end()) cats.push_back(f.category);
    return cats;
}

const std::vector<Constant>& physicalConstants() {
    static std::vector<Constant> C = {
        // ---- fundamental
        {"c", "speed of light", "m/s", 299792458, "Fundamental"},
        {"h", "Planck constant", "J\xC2\xB7s", 6.62607015e-34, "Fundamental"},
        {"\\hbar", "reduced Planck constant", "J\xC2\xB7s", 1.054571817e-34, "Fundamental"},
        {"G", "gravitational constant", "N\xC2\xB7m\xC2\xB2/kg\xC2\xB2", 6.67430e-11, "Fundamental"},
        {"\\alpha", "fine-structure constant", "", 7.2973525693e-3, "Fundamental"},
        // ---- electromagnetism
        {"k_e", "Coulomb constant", "N\xC2\xB7m\xC2\xB2/C\xC2\xB2", 8.9875517923e9, "Electromagnetism"},
        {"\\varepsilon_0", "vacuum permittivity", "F/m", 8.8541878128e-12, "Electromagnetism"},
        {"\\mu_0", "vacuum permeability", "T\xC2\xB7m/A", 1.25663706212e-6, "Electromagnetism"},
        {"e", "elementary charge", "C", 1.602176634e-19, "Electromagnetism"},
        {"Z_0", "impedance of free space", "\xCE\xA9", 376.730313668, "Electromagnetism"},
        // ---- atoms and nuclei
        {"m_e", "electron mass", "kg", 9.1093837015e-31, "Atoms and nuclei"},
        {"m_p", "proton mass", "kg", 1.67262192369e-27, "Atoms and nuclei"},
        {"m_n", "neutron mass", "kg", 1.67492749804e-27, "Atoms and nuclei"},
        {"u", "atomic mass unit", "kg", 1.66053906660e-27, "Atoms and nuclei"},
        {"a_0", "Bohr radius", "m", 5.29177210903e-11, "Atoms and nuclei"},
        {"R_\\infty", "Rydberg constant", "1/m", 1.0973731568160e7, "Atoms and nuclei"},
        {"1\\,\\mathrm{eV}", "electron-volt", "J", 1.602176634e-19, "Atoms and nuclei"},
        {"u c^{2}", "energy equivalent of the atomic mass unit", "MeV", 931.49410242, "Atoms and nuclei"},
        // ---- heat and gases
        {"k_B", "Boltzmann constant", "J/K", 1.380649e-23, "Heat and gases"},
        {"N_A", "Avogadro constant", "1/mol", 6.02214076e23, "Heat and gases"},
        {"R", "gas constant", "J/(mol\xC2\xB7K)", 8.314462618, "Heat and gases"},
        {"\\sigma", "Stefan\xE2\x80\x93" "Boltzmann constant", "W/(m\xC2\xB2\xC2\xB7K\xE2\x81\xB4)", 5.670374419e-8, "Heat and gases"},
        {"b", "Wien displacement constant", "m\xC2\xB7K", 2.897771955e-3, "Heat and gases"},
        {"T_0", "freezing point of water (0 \xC2\xB0" "C)", "K", 273.15, "Heat and gases"},
        {"P_{atm}", "standard atmosphere", "Pa", 101325, "Heat and gases"},
        // ---- Earth and space
        {"g", "standard gravity", "m/s\xC2\xB2", 9.80665, "Earth and space"},
        {"R_E", "Earth radius (mean)", "m", 6.371e6, "Earth and space"},
        {"M_E", "Earth mass", "kg", 5.9722e24, "Earth and space"},
        {"M_{Moon}", "Moon mass", "kg", 7.342e22, "Earth and space"},
        {"d_{Moon}", "Earth\xE2\x80\x93Moon distance (mean)", "m", 3.844e8, "Earth and space"},
        {"M_{Sun}", "Sun mass", "kg", 1.98847e30, "Earth and space"},
        {"R_{Sun}", "Sun radius", "m", 6.957e8, "Earth and space"},
        {"AU", "astronomical unit", "m", 1.495978707e11, "Earth and space"},
        {"ly", "light-year", "m", 9.4607304726e15, "Earth and space"},
        // ---- everyday materials
        {"\\rho_{air}", "air density (sea level, 15 \xC2\xB0" "C)", "kg/m\xC2\xB3", 1.225, "Everyday materials"},
        {"\\rho_{water}", "water density", "kg/m\xC2\xB3", 1000, "Everyday materials"},
        {"c_{water}", "specific heat of water", "J/(kg\xC2\xB7K)", 4186, "Everyday materials"},
        {"L_f", "latent heat of fusion of ice", "J/kg", 3.34e5, "Everyday materials"},
        {"L_v", "latent heat of vaporisation of water", "J/kg", 2.26e6, "Everyday materials"},
        {"v_{sound}", "speed of sound in air (20 \xC2\xB0" "C)", "m/s", 343, "Everyday materials"},
    };
    return C;
}

}  // namespace phys
