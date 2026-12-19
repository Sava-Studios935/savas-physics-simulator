// Exponential and logarithmic equations / inequalities with step-by-step explanations.
#include "solver.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace {
const char* MINUS = "\xE2\x88\x92";
const char* CHECK = "\xE2\x9C\x93";
const char* CROSS = "\xE2\x9C\x97";
const char* IMPLIES = "\xE2\x87\x92";

using Laur = std::map<int, Rational>;

std::string paren(const std::string& s) { return "(" + s + ")"; }
bool multiTerm(const std::string& s) {
    return s.find(' ') != std::string::npos || s.find('/') != std::string::npos || s.rfind(MINUS, 0) == 0;
}

Poly toPoly(const NodeP& n, const std::string& var) {
    std::vector<Poly> dn;
    RatFunc f = toRatFunc(n, var, &dn);
    if (!dn.empty() || f.d.degree() > 0) throw MathError("Variable denominators are not supported inside exponents / logarithms yet.");
    return f.n.scaled(Rational(1) / f.d.coeff(0));
}

bool constRat(const NodeP& n, Rational& out) {
    std::set<std::string> vs;
    collectVars(n, vs);
    if (!vs.empty()) return false;
    try {
        Quad q = evalExact(n, "", Quad(0));
        if (!q.isRational()) return false;
        out = q.a;
        return true;
    } catch (MathError&) {
        return false;
    }
}

IntervalSet quietIneq(const Ctx& c, const Poly& L, const Poly& R, RelOp op) {
    Ctx q;
    q.var = c.var;
    return solvePolyInequality(q, L, R, op, "", "");
}

std::string setText(const IntervalSet& s, const std::string& x) {
    if (s.isEmpty()) return "no values of " + x;
    return s.inequalityNotation(x);
}

bool containsTol(const IntervalSet& s, double v) {
    if (s.contains(v)) return true;
    for (auto& p : s.parts) {
        if (nearlyEqual(p.lo, v) && p.loClosed) return true;
        if (nearlyEqual(p.hi, v) && p.hiClosed) return true;
    }
    return false;
}

Cand symCand(const std::string& text, double v) {
    Cand c;
    c.exact = true;
    c.q = Quad(0);
    c.v = v;
    c.sym = text;
    return c;
}

IntervalSet rayFromOp(RelOp op, double val, const std::string& text) {
    const double INF = std::numeric_limits<double>::infinity();
    if (op == RelOp::Lt || op == RelOp::Le) return IntervalSet::make(-INF, false, val, op == RelOp::Le, "", text);
    return IntervalSet::make(val, op == RelOp::Ge, INF, false, text, "");
}

// ---------------------------------------------------------------- number helpers
int64_t iroot(int64_t n, int j) {
    if (n <= 0) return -1;
    int64_t c = (int64_t)llroundl(powl((long double)n, 1.0L / j));
    for (int64_t d = -1; d <= 1; d++) {
        int64_t t = c + d;
        if (t < 1) continue;
        __int128 p = 1;
        bool over = false;
        for (int i = 0; i < j; i++) {
            p *= t;
            if (p > n) {
                over = true;
                break;
            }
        }
        if (!over && p == n) return t;
    }
    return -1;
}

// b = g^k with g > 1 rational and |k| maximal.
bool primRoot(const Rational& b, Rational& g, int& k) {
    if (b.sign() <= 0 || b == Rational(1)) return false;
    bool inv = b < Rational(1);
    Rational bb = inv ? Rational(1) / b : b;
    for (int j = 40; j >= 1; j--) {
        int64_t p = iroot(bb.n, j), q = iroot(bb.d, j);
        if (p > 0 && q > 0) {
            g = Rational(p, q);
            k = inv ? -j : j;
            return true;
        }
    }
    return false;
}

// v = g^j for an integer j ?
bool exactPow(const Rational& g, const Rational& v, int& j) {
    if (v.sign() <= 0) return false;
    if (v == Rational(1)) {
        j = 0;
        return true;
    }
    double jd = std::log(v.toDouble()) / std::log(g.toDouble());
    int j0 = (int)std::llround(jd);
    for (int dj = -1; dj <= 1; dj++) {
        try {
            if (g.pow(j0 + dj) == v) {
                j = j0 + dj;
                return true;
            }
        } catch (MathError&) {
        }
    }
    return false;
}

// v = b^m for rational m ?   (b rational > 0, != 1)
bool exactLogRat(const Rational& b, const Rational& v, Rational& m) {
    Rational g;
    int k;
    if (!primRoot(b, g, k)) return false;
    int j;
    if (!exactPow(g, v, j)) return false;
    m = Rational(j, k);
    return true;
}

std::string baseTxt(bool isE, const Rational& b) {
    if (isE) return "e";
    std::string t = fmtRat(b);
    return b.isInt() ? t : paren(t);
}

std::string powText(const std::string& base, const Rational& m) {
    if (m.isInt()) return base + superscript(m.n);
    return base + "^(" + fmtRat(m) + ")";
}

std::string logSym(bool isE, const Rational& b, const std::string& arg) {
    if (isE) return "ln(" + arg + ")";
    if (b.isInt()) return "log" + subscriptNum((int)b.n) + "(" + arg + ")";
    return "log_" + paren(fmtRat(b)) + "(" + arg + ")";
}

// "nice" rational near a double
bool niceRational(double v, Rational& out) {
    for (int64_t q = 1; q <= 1000; q++) {
        double sc = v * (double)q, rr = std::round(sc);
        if (std::fabs(sc - rr) < 1e-9 * std::max(1.0, std::fabs(sc))) {
            out = Rational((int64_t)rr, q);
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- numeric polynomial helpers (double coefficients)
double hornerD(const std::vector<double>& c, double x) {
    double r = 0;
    for (int i = (int)c.size() - 1; i >= 0; i--) r = r * x + c[i];
    return r;
}
std::vector<double> realRootsD(std::vector<double> c) {
    while (c.size() > 1 && std::fabs(c.back()) < 1e-13) c.pop_back();
    int n = (int)c.size() - 1;
    if (n <= 0) return {};
    if (n == 1) return {-c[0] / c[1]};
    std::vector<double> d(n);
    for (int i = 1; i <= n; i++) d[i - 1] = i * c[i];
    std::vector<double> crit = realRootsD(d);
    std::sort(crit.begin(), crit.end());
    double B = 1;
    for (int i = 0; i < n; i++) B = std::max(B, 1 + std::fabs(c[i] / c[n]));
    std::vector<double> pts{-B};
    for (double q : crit) pts.push_back(q);
    pts.push_back(B);
    std::vector<double> roots;
    for (size_t i = 0; i + 1 < pts.size(); i++) {
        double a = pts[i], b = pts[i + 1], fa = hornerD(c, a), fb = hornerD(c, b);
        if (std::fabs(fa) < 1e-12) { if (roots.empty() || std::fabs(roots.back() - a) > 1e-9) roots.push_back(a); continue; }
        if (fa * fb < 0) {
            for (int it = 0; it < 200; it++) {
                double m = 0.5 * (a + b), fm = hornerD(c, m);
                if (fa * fm <= 0) { b = m; fb = fm; } else { a = m; fa = fm; }
            }
            roots.push_back(0.5 * (a + b));
        }
    }
    if (std::fabs(hornerD(c, pts.back())) < 1e-12 && (roots.empty() || std::fabs(roots.back() - pts.back()) > 1e-9)) roots.push_back(pts.back());
    return roots;
}
IntervalSet signSetD(const std::vector<double>& c, RelOp op) {
    const double INF = std::numeric_limits<double>::infinity();
    std::vector<double> r = realRootsD(c);
    std::sort(r.begin(), r.end());
    std::vector<double> edges{-INF};
    for (double v : r) edges.push_back(v);
    edges.push_back(INF);
    IntervalSet S;
    for (size_t i = 0; i + 1 < edges.size(); i++) {
        double a = edges[i], b = edges[i + 1], m;
        if (std::isinf(a) && std::isinf(b)) m = 0;
        else if (std::isinf(a)) m = b - 1;
        else if (std::isinf(b)) m = a + 1;
        else m = 0.5 * (a + b);
        double v = hornerD(c, m);
        bool ok = (op == RelOp::Gt || op == RelOp::Ge) ? v > 0 : v < 0;
        if (ok) S = S.unite(IntervalSet::make(a, false, b, false));
    }
    if (op == RelOp::Ge || op == RelOp::Le)
        for (double v : r) S = S.unite(IntervalSet::point(v));
    S.normalize();
    return S;
}
std::vector<double> diffCoeffs(const Poly& P, const Poly& Q, double T) {
    int n = std::max(P.degree(), Q.degree()) + 1;
    std::vector<double> c(std::max(n, 1), 0.0);
    for (int i = 0; i < n; i++) c[i] = P.coeff(i).toDouble() - T * Q.coeff(i).toDouble();
    return c;
}

// ============================================================ exponential: structure
struct ExpInfo {
    bool isE = false;
    Rational b;
    NodeP expo;
};

bool asExp(const NodeP& n, const std::string& x, ExpInfo& out) {
    if (n->op == Op::Func && n->name == "exp" && containsVar(n->kids[0], x)) {
        out.isE = true;
        out.expo = n->kids[0];
        return true;
    }
    if (n->op == Op::Pow && containsVar(n->kids[1], x)) {
        if (containsVar(n->kids[0], x)) throw MathError("The unknown appears in both the base and the exponent; this is not supported.");
        const NodeP& b = n->kids[0];
        if (b->op == Op::Const && b->name == "e") {
            out.isE = true;
        } else {
            Rational r;
            if (!constRat(b, r)) throw MathError("The base of a power must be a positive rational number (or e).");
            if (r.sign() <= 0) throw MathError("The base of an exponential must be positive.");
            if (r == Rational(1)) throw MathError("The base 1 is a constant function (1 to any power is 1); nothing to solve.");
            out.b = r;
            out.isE = false;
        }
        out.expo = n->kids[1];
        return true;
    }
    return false;
}

bool scanExp(const NodeP& n, const std::string& x) {
    ExpInfo e;
    if (asExp(n, x, e)) return true;
    for (auto& k : n->kids)
        if (scanExp(k, x)) return true;
    return false;
}

struct Peel {
    Rational a, b;
};

// n = a*E + b with a single exponential term E
bool peel(const NodeP& n, const std::string& x, NodeP& E, Peel& out) {
    if (!containsVar(n, x)) {
        Rational r;
        if (!constRat(n, r)) return false;
        out = {Rational(0), r};
        return true;
    }
    ExpInfo ei;
    if (asExp(n, x, ei)) {
        if (E && printNode(E) != printNode(n)) return false;
        E = n;
        out = {Rational(1), Rational(0)};
        return true;
    }
    switch (n->op) {
        case Op::Neg: {
            Peel p;
            if (!peel(n->kids[0], x, E, p)) return false;
            out = {-p.a, -p.b};
            return true;
        }
        case Op::Add:
        case Op::Sub: {
            Peel p, q;
            if (!peel(n->kids[0], x, E, p) || !peel(n->kids[1], x, E, q)) return false;
            out = n->op == Op::Add ? Peel{p.a + q.a, p.b + q.b} : Peel{p.a - q.a, p.b - q.b};
            return true;
        }
        case Op::Mul: {
            Rational r;
            Peel p;
            if (constRat(n->kids[0], r)) {
                if (!peel(n->kids[1], x, E, p)) return false;
            } else if (constRat(n->kids[1], r)) {
                if (!peel(n->kids[0], x, E, p)) return false;
            } else
                return false;
            out = {r * p.a, r * p.b};
            return true;
        }
        case Op::Div: {
            Rational r;
            if (!constRat(n->kids[1], r) || r.n == 0) return false;
            Peel p;
            if (!peel(n->kids[0], x, E, p)) return false;
            out = {p.a / r, p.b / r};
            return true;
        }
        default: return false;
    }
}

Cand xFromLog(const Rational& alpha, const Rational& beta, const std::string& Lsym, double Lval) {
    // alpha*x + beta = L   =>   x = (L - beta)/alpha
    std::string num = Lsym;
    if (beta.n != 0) num = Lsym + (beta.sign() > 0 ? " \xE2\x88\x92 " : " + ") + fmtRat(beta.abs());
    std::string t;
    if (alpha == Rational(1)) t = num;
    else {
        std::string den = alpha.isInt() && alpha.sign() > 0 ? fmtRat(alpha) : paren(fmtRat(alpha));
        t = (beta.n != 0 ? paren(num) : num) + "/" + den;
    }
    double v = (Lval - beta.toDouble()) / alpha.toDouble();
    return symCand(t, v);
}

// ---------------------------------------------------------------- single exponential term
bool expSingle(Ctx& c, const Statement& st, const NodeP& E, const Peel& pl, const Peel& pr) {
    const std::string x = c.var;
    const bool isEq = (st.op == RelOp::Eq || st.op == RelOp::Ne);
    ExpInfo ei;
    asExp(E, x, ei);
    Poly ep = toPoly(ei.expo, x);
    Rational a = pl.a - pr.a, d = pr.b - pl.b;
    c.res.typeLabel = isEq ? "Exponential equation" : "Exponential inequality";
    c.res.isInequality = (st.op != RelOp::Eq);
    c.note("Identify the problem type",
           "The unknown is in an exponent. Strategy: isolate the power, then either write both sides as powers of the same base (and compare exponents) or take a logarithm of both sides.");
    std::string Es = printNode(E);
    if (a.n == 0) {
        bool truth = (st.op == RelOp::Eq && d.n == 0) || (st.op == RelOp::Ne && d.n != 0) || (st.op == RelOp::Lt && Rational(0) < d) ||
                     (st.op == RelOp::Le && Rational(0) <= d) || (st.op == RelOp::Gt && Rational(0) > d) || (st.op == RelOp::Ge && Rational(0) >= d);
        c.step("The power cancels", "After collecting terms the power disappears and the statement reduces to 0 " + relText(st.op) + " " + fmtRat(d) + ".", {});
        if (isEq && st.op == RelOp::Eq) finishEquation(c, {}, truth, !truth);
        else finishInequality(c, truth ? IntervalSet::all() : IntervalSet::empty());
        return true;
    }
    RelOp op = st.op;
    if (!isEq && a.sign() < 0) op = flipRel(op);
    Rational v = d / a;
    {
        std::vector<std::string> lines;
        std::string coef = a == Rational(1) ? "" : (a == Rational(-1) ? std::string(MINUS) : (a.isInt() ? fmtRat(a) : paren(fmtRat(a))) + "\xC2\xB7");
        std::string l1 = coef + Es + " " + relText(st.op) + " " + fmtRat(d);
        if (l1 != c.res.original) lines.push_back(l1);
        if (a != Rational(1)) lines.push_back(Es + " " + relText(op) + " " + fmtRat(v));
        if (!lines.empty())
            c.step("Isolate the power", std::string("Move all terms without the unknown to the other side") + (a != Rational(1) ? " and divide by the coefficient of the power" : "") +
                                            (a.sign() < 0 && !isEq ? " (a negative number, so the inequality sign is reversed)" : "") + ".",
                   lines);
    }
    const std::string bt = baseTxt(ei.isE, ei.b);
    const bool baseGT1 = ei.isE || ei.b > Rational(1);
    // positivity
    if (v.sign() <= 0) {
        bool always = (op == RelOp::Gt || op == RelOp::Ge || op == RelOp::Ne);
        c.step("A power with a positive base is always positive",
               bt + " raised to any real power is greater than 0, so it can never be " + (isEq && st.op == RelOp::Eq ? "equal to" : "compared this way to") + " " + fmtRat(v) + ".",
               {Es + " > 0   always"}, MathStep::Warning);
        if (st.op == RelOp::Eq) { finishEquation(c, {}, false, true); return true; }
        if (st.op == RelOp::Ne) { finishInequality(c, IntervalSet::all()); return true; }
        if (v.n == 0 && op == RelOp::Ge) always = true;
        if (v.n == 0 && op == RelOp::Le) always = false;
        finishInequality(c, always ? IntervalSet::all() : IntervalSet::empty());
        return true;
    }
    Rational m;
    bool exact = false;
    if (ei.isE) {
        if (v == Rational(1)) {
            m = Rational(0);
            exact = true;
        }
    } else
        exact = exactLogRat(ei.b, v, m);

    if (exact) {
        c.step("Write the number as a power of the same base", fmtRat(v) + " = " + powText(bt, m) + ", so both sides are powers of " + bt + ".",
               {Es + " " + relText(isEq ? (st.op == RelOp::Ne ? RelOp::Eq : RelOp::Eq) : op) + " " + powText(bt, m)});
        RelOp eo = isEq ? RelOp::Eq : (baseGT1 ? op : flipRel(op));
        c.step(isEq ? "Equal powers with the same base have equal exponents" : "Compare the exponents",
               isEq ? "If b^u = b^w (b > 0, b \xE2\x89\xA0 1) then u = w."
                    : (baseGT1 ? "The base is greater than 1, so the power function is increasing: the inequality sign stays."
                               : "The base is between 0 and 1, so the power function is decreasing: the inequality sign is reversed."),
               {ep.str(x) + " " + relText(eo) + " " + fmtRat(m)});
        if (isEq) {
            EqOutcome o = solvePolyEquation(c, ep, Poly(m), ep.str(x), fmtRat(m));
            if (o.kind == EqOutcome::All) { finishEquation(c, {}, true, false); return true; }
            std::vector<Cand> real;
            for (auto& r : o.roots)
                if (!r.isComplex) real.push_back(r);
            auto acc = verifyEquation(c, st.lhs, st.rhs, real, true);
            if (st.op == RelOp::Ne) {
                IntervalSet s = IntervalSet::all();
                for (auto& q : acc) s = s.removePoint(q.v);
                finishInequality(c, s);
                return true;
            }
            finishEquation(c, acc, false, acc.empty());
            return true;
        }
        IntervalSet S = solvePolyInequality(c, ep, Poly(m), eo, ep.str(x), fmtRat(m));
        verifyInequality(c, st.lhs, st.rhs, st.op, S, {});
        finishInequality(c, S);
        return true;
    }
    // logarithm needed
    if (ep.degree() != 1) throw MathError("The exponent is not linear and the right side is not a simple power of the base; this needs numerical methods.");
    double Lval = std::log(v.toDouble()) / (ei.isE ? 1.0 : std::log(ei.b.toDouble()));
    std::string Lsym = logSym(ei.isE, ei.b, fmtRat(v));
    c.step("Take the logarithm of both sides",
           std::string("The number ") + fmtRat(v) + " is not a rational power of " + bt + ", so use the logarithm: if " + bt + "^u = " + fmtRat(v) + " then u = " + Lsym + " \xE2\x89\x88 " + fmtDouble(Lval, 6) + ".",
           {ep.str(x) + " " + relText(isEq ? RelOp::Eq : (baseGT1 ? op : flipRel(op))) + " " + Lsym});
    Rational alpha = ep.coeff(1), beta = ep.coeff(0);
    Cand xc = xFromLog(alpha, beta, Lsym, Lval);
    if (isEq) {
        c.step("Solve for " + x, "Subtract the constant term" + std::string(alpha == Rational(1) ? "" : " and divide by " + fmtRat(alpha)) + ".", {x + " = " + xc.sym, x + " \xE2\x89\x88 " + fmtDouble(xc.v, 6)});
        auto acc = verifyEquation(c, st.lhs, st.rhs, {xc}, true);
        if (st.op == RelOp::Ne) {
            IntervalSet s = IntervalSet::all();
            for (auto& q : acc) s = s.removePoint(q.v);
            finishInequality(c, s);
            return true;
        }
        finishEquation(c, acc, false, acc.empty());
        return true;
    }
    RelOp eo = baseGT1 ? op : flipRel(op);
    RelOp fo = alpha.sign() < 0 ? flipRel(eo) : eo;
    c.step("Solve for " + x,
           std::string("Subtract the constant term") + (alpha == Rational(1) ? "." : " and divide by " + fmtRat(alpha) + (alpha.sign() < 0 ? " (negative: the inequality sign is reversed)." : " (positive: the sign stays).")),
           {x + " " + relText(fo) + " " + xc.sym, x + " " + relText(fo) + " " + fmtDouble(xc.v, 6) + " (approximately)"});
    IntervalSet S = rayFromOp(fo, xc.v, xc.sym);
    verifyInequality(c, st.lhs, st.rhs, st.op, S, {});
    finishInequality(c, S);
    return true;
}

// ---------------------------------------------------------------- several exponentials: substitution t = g^(x/m)
struct TermSpec {
    Rational coef;
    int power = 0;
    NodeP node;
};

void gatherExp(const NodeP& n, const std::string& x, std::vector<NodeP>& out, std::set<std::string>& seen) {
    ExpInfo e;
    if (asExp(n, x, e)) {
        if (seen.insert(printNode(n)).second) out.push_back(n);
        return;
    }
    for (auto& k : n->kids) gatherExp(k, x, out, seen);
}

Laur lclean(Laur a) {
    for (auto it = a.begin(); it != a.end();) {
        if (it->second.n == 0) it = a.erase(it);
        else ++it;
    }
    return a;
}
Laur ladd(const Laur& a, const Laur& b, int sgn) {
    Laur r = a;
    for (auto& p : b) r[p.first] = (r.count(p.first) ? r[p.first] : Rational(0)) + (sgn > 0 ? p.second : -p.second);
    return lclean(r);
}
Laur lmul(const Laur& a, const Laur& b) {
    Laur r;
    for (auto& p : a)
        for (auto& q : b) r[p.first + q.first] = (r.count(p.first + q.first) ? r[p.first + q.first] : Rational(0)) + p.second * q.second;
    return lclean(r);
}

Laur toLaurent(const NodeP& n, const std::string& x, const std::map<std::string, TermSpec>& tm) {
    auto it = tm.find(printNode(n));
    if (it != tm.end() && n->op != Op::Num) return Laur{{it->second.power, it->second.coef}};
    if (!containsVar(n, x)) {
        Rational r;
        if (!constRat(n, r)) throw MathError("Constants such as \xCF\x80 or irrational numbers are not supported here yet.");
        return lclean(Laur{{0, r}});
    }
    switch (n->op) {
        case Op::Neg: return ladd(Laur(), toLaurent(n->kids[0], x, tm), -1);
        case Op::Add: return ladd(toLaurent(n->kids[0], x, tm), toLaurent(n->kids[1], x, tm), 1);
        case Op::Sub: return ladd(toLaurent(n->kids[0], x, tm), toLaurent(n->kids[1], x, tm), -1);
        case Op::Mul: return lmul(toLaurent(n->kids[0], x, tm), toLaurent(n->kids[1], x, tm));
        case Op::Div: {
            Laur d = toLaurent(n->kids[1], x, tm);
            if (d.size() != 1) throw MathError("A sum of powers in a denominator is not supported yet.");
            Laur inv{{-d.begin()->first, Rational(1) / d.begin()->second}};
            return lmul(toLaurent(n->kids[0], x, tm), inv);
        }
        case Op::Pow: {
            Rational e;
            if (!constRat(n->kids[1], e) || !e.isInt() || e.n < -8 || e.n > 8) throw MathError("Unsupported power in an exponential equation.");
            Laur b = toLaurent(n->kids[0], x, tm);
            if (e.n < 0) {
                if (b.size() != 1) throw MathError("A sum of powers in a denominator is not supported yet.");
                b = Laur{{-b.begin()->first, Rational(1) / b.begin()->second}};
            }
            Laur r{{0, Rational(1)}};
            for (int i = 0; i < std::llabs(e.n); i++) r = lmul(r, b);
            return r;
        }
        default: throw MathError("The unknown appears outside the exponents (like in 2^x = x + 3). Equations that mix x and 2^x cannot be solved by algebra \xE2\x80\x94 use the Grapher to find the intersections.");
    }
}

std::string tPolyDisplay(const Laur& l) {
    Poly p;
    std::vector<Rational> co;
    int mx = l.empty() ? 0 : l.rbegin()->first;
    int mn = l.empty() ? 0 : l.begin()->first;
    co.assign(mx - mn + 1, Rational(0));
    for (auto& q : l) co[q.first - mn] = q.second;
    return Poly::fromCoeffs(co).str("t");
}

bool expSubstitution(Ctx& c, const Statement& st) {
    const std::string x = c.var;
    const bool isEq = (st.op == RelOp::Eq || st.op == RelOp::Ne);
    c.res.typeLabel = isEq ? "Exponential equation" : "Exponential inequality";
    c.res.isInequality = (st.op != RelOp::Eq);
    std::vector<NodeP> terms;
    std::set<std::string> seen;
    gatherExp(st.lhs, x, terms, seen);
    gatherExp(st.rhs, x, terms, seen);
    if (terms.empty()) return false;
    bool haveE = false, haveR = false;
    Rational g;
    struct Raw {
        NodeP node;
        Rational ka, kb;
    };
    std::vector<Raw> raws;
    for (auto& t : terms) {
        ExpInfo ei;
        asExp(t, x, ei);
        Poly ep = toPoly(ei.expo, x);
        if (ep.degree() != 1) throw MathError("Only exponents that are linear in the unknown (like 2x + 1) are supported when several powers appear.");
        if (ei.isE) {
            haveE = true;
            if (ep.coeff(0).n != 0) throw MathError("Powers of e with a constant shift in the exponent (like e^(x+1)) are not supported when several powers appear; rewrite e^(x+1) = e\xC2\xB7" "e^x.");
            raws.push_back({t, ep.coeff(1), Rational(0)});
        } else {
            Rational gg;
            int k;
            if (!primRoot(ei.b, gg, k)) throw MathError("Unsupported base.");
            if (haveR && gg != g) throw MathError("The powers have bases that are not powers of one common number (like 2 and 3). Such equations cannot be solved by algebra \xE2\x80\x94 use the Grapher.");
            g = gg;
            haveR = true;
            raws.push_back({t, ep.coeff(1) * Rational(k), ep.coeff(0) * Rational(k)});
        }
    }
    if (haveE && haveR) throw MathError("Powers of e cannot be combined with powers of other bases here.");
    int64_t mm = 1;
    for (auto& r : raws) mm = ilcm(mm, r.ka.d);
    std::map<std::string, TermSpec> tm;
    std::vector<std::string> termLines;
    const std::string gTxt = haveE ? "e" : baseTxt(false, g);
    for (auto& r : raws) {
        TermSpec ts;
        ts.node = r.node;
        Rational pw = r.ka * Rational(mm);
        ts.power = (int)pw.n;
        if (haveE) ts.coef = Rational(1);
        else {
            if (!r.kb.isInt()) throw MathError("A fractional shift in the exponent leads to irrational coefficients; not supported when several powers appear.");
            ts.coef = g.pow((int)r.kb.n);
        }
        tm[printNode(r.node)] = ts;
        termLines.push_back(printNode(r.node) + " = " + (ts.coef == Rational(1) ? "" : fmtRat(ts.coef) + "\xC2\xB7") + "t" + (ts.power == 1 ? "" : superscript(ts.power)));
    }
    Laur L = toLaurent(st.lhs, x, tm), R = toLaurent(st.rhs, x, tm);
    Laur D = ladd(L, R, -1);
    c.note("Identify the problem type",
           "The unknown is in exponents of the same base, so every power can be written with one new unknown t. This turns the problem into an ordinary polynomial problem in t, which we solve and then convert back.");
    std::string tdef = "t = " + gTxt + (mm == 1 ? "^" + x : "^(" + x + "/" + std::to_string(mm) + ")");
    c.step("Substitute t = " + gTxt + (mm == 1 ? "^" + x : "^(" + x + "/" + std::to_string(mm) + ")"),
           "Rewrite each power using the laws of exponents (b^(u+v) = b^u\xC2\xB7" "b^v and (b^u)^k = b^(uk)). Note that t is always positive.", termLines);
    if (D.empty()) {
        bool truth = (st.op == RelOp::Eq || st.op == RelOp::Le || st.op == RelOp::Ge);
        c.step("Everything cancels", "Both sides are identical after substitution.", {});
        if (isEq && st.op == RelOp::Eq) finishEquation(c, {}, truth, !truth);
        else finishInequality(c, truth ? IntervalSet::all() : IntervalSet::empty());
        return true;
    }
    int shift = -D.begin()->first;
    std::vector<Rational> co(D.rbegin()->first + shift + 1, Rational(0));
    for (auto& q : D) co[q.first + shift] = q.second;
    Poly P = Poly::fromCoeffs(co);
    {
        std::vector<std::string> lines;
        lines.push_back(tPolyDisplay(D) + " " + relText(st.op) + " 0");
        if (shift > 0) lines.push_back(P.str("t") + " " + relText(st.op) + " 0");
        c.step("Equation in t",
               std::string("Move everything to the left side.") + (shift > 0 ? " Negative powers of t are removed by multiplying with t" + superscript(shift) + ", which is positive, so nothing changes." : ""),
               lines);
    }
    const double gv = haveE ? std::exp(1.0) : g.toDouble();
    auto toX = [&](const Quad& q, bool exactQ, double tv, std::string& text, bool& isExactRational, Rational& xr) -> Cand {
        // x = mm * log_g(t)
        if (exactQ && q.isRational()) {
            Rational mR;
            bool ok = false;
            if (haveE) {
                if (q.a == Rational(1)) { mR = Rational(0); ok = true; }
            } else {
                int j;
                if (exactPow(g, q.a, j)) { mR = Rational(j); ok = true; }
            }
            if (ok) {
                xr = mR * Rational(mm);
                isExactRational = true;
                return Cand::fromQuad(Quad(xr));
            }
        }
        isExactRational = false;
        double xv = (double)mm * std::log(tv) / std::log(gv);
        if (exactQ) {
            std::string arg = q.str();
            text = (mm == 1 ? "" : std::to_string(mm) + "\xC2\xB7") + logSym(haveE, g, arg);
            return symCand(text, xv);
        }
        return Cand::numeric(xv);
    };

    std::string savedVar = c.var;
    if (isEq) {
        c.var = "t";
        EqOutcome o = solvePolyEquation(c, P, Poly(Rational(0)), P.str("t"), "0");
        c.var = savedVar;
        if (o.kind == EqOutcome::All) { finishEquation(c, {}, true, false); return true; }
        std::vector<Cand> xs;
        std::vector<std::string> lines;
        if (o.kind == EqOutcome::Roots)
            for (auto& r : o.roots) {
                if (r.isComplex) continue;
                if (r.v <= 1e-12) {
                    lines.push_back("t = " + r.text() + "   is not allowed (t = " + gTxt + (mm == 1 ? "^" + x : "^(" + x + "/" + std::to_string(mm) + ")") + " is always positive)  " + CROSS);
                    continue;
                }
                std::string txt;
                bool isRat;
                Rational xr;
                Cand xc = toX(r.q, r.exact, r.v, txt, isRat, xr);
                if (isRat) lines.push_back("t = " + r.text() + "   " + IMPLIES + "   " + tdef.substr(4) + " = " + r.text() + "   " + IMPLIES + "   " + x + " = " + fmtRat(xr));
                else lines.push_back("t = " + r.text() + "   " + IMPLIES + "   " + tdef.substr(4) + " = " + r.text() + "   " + IMPLIES + "   " + x + " = " + xc.text() + " \xE2\x89\x88 " + fmtDouble(xc.v, 6));
                xs.push_back(xc);
            }
        c.step("Go back to " + x, "Replace t by " + tdef.substr(4) + ". A power with a positive base is always positive, so negative or zero values of t are rejected.", lines);
        auto acc = verifyEquation(c, st.lhs, st.rhs, xs, true);
        if (st.op == RelOp::Ne) {
            IntervalSet s = IntervalSet::all();
            for (auto& q : acc) s = s.removePoint(q.v);
            finishInequality(c, s);
            return true;
        }
        finishEquation(c, acc, false, acc.empty());
        return true;
    }
    // inequality in t
    c.var = "t";
    IntervalSet St = solvePolyInequality(c, P, Poly(Rational(0)), st.op, P.str("t"), "0");
    c.var = savedVar;
    const double INF = std::numeric_limits<double>::infinity();
    IntervalSet pos = IntervalSet::make(0, false, INF, false);
    IntervalSet Sp = St.intersect(pos);
    c.step("Keep only t > 0", "Since t = " + tdef.substr(4) + " is always positive, only positive values of t are allowed.", {setText(St, "t") + "   \xE2\x88\xA9   t > 0   " + IMPLIES + "   " + setText(Sp, "t")}, MathStep::Note);
    IntervalSet out;
    std::vector<std::string> lines;
    for (auto& p : Sp.parts) {
        double lo = -INF, hi = INF;
        std::string lt, ht;
        bool lc = false, hc = false;
        auto mapEnd = [&](double tv, const std::string& ttxt, std::string& txt) -> double {
            Rational r;
            if (niceRational(tv, r)) {
                std::string dummy;
                bool isRat;
                Rational xr;
                Cand xc = toX(Quad(r), true, tv, dummy, isRat, xr);
                if (isRat) {
                    txt = fmtRat(xr);
                    return xr.toDouble();
                }
                txt = xc.sym;
                return xc.v;
            }
            double xv = (double)mm * std::log(tv) / std::log(gv);
            if (!ttxt.empty()) txt = (mm == 1 ? "" : std::to_string(mm) + "\xC2\xB7") + logSym(haveE, g, ttxt);
            return xv;
        };
        if (p.lo > 1e-12) {
            lo = mapEnd(p.lo, p.loText, lt);
            lc = p.loClosed;
        }
        if (!p.hiInf()) {
            hi = mapEnd(p.hi, p.hiText, ht);
            hc = p.hiClosed;
        }
        out = out.unite(IntervalSet::make(lo, lc, hi, hc, lt, ht));
    }
    out.normalize();
    c.step("Go back to " + x, "The function t = " + tdef.substr(4) + " is increasing, so each interval for t turns into an interval for " + x + " by applying " + (haveE ? "ln" : "log base " + gTxt) + (mm == 1 ? "" : " and multiplying by " + std::to_string(mm)) + " to the endpoints.",
           {setText(out, x), "Interval notation: " + (out.isEmpty() ? std::string("\xE2\x88\x85") : out.intervalNotation())});
    verifyInequality(c, st.lhs, st.rhs, st.op, out, {});
    finishInequality(c, out);
    return true;
}

bool solveExps(Ctx& c, const Statement& st) {
    const std::string x = c.var;
    NodeP E;
    Peel pl, pr;
    bool single = false;
    try {
        single = peel(st.lhs, x, E, pl) && peel(st.rhs, x, E, pr) && E;
    } catch (MathError&) {
        throw;
    }
    if (single) return expSingle(c, st, E, pl, pr);
    return expSubstitution(c, st);
}

// ============================================================ logarithms
struct LogTerm {
    Rational coef;
    NodeP arg;
};

bool peelLogs(const NodeP& n, const std::string& x, const Rational& mult, std::vector<LogTerm>& terms, Rational& K, std::string& baseId) {
    if (!containsVar(n, x)) {
        Rational r;
        if (!constRat(n, r)) return false;
        K += mult * r;
        return true;
    }
    switch (n->op) {
        case Op::Func: {
            std::string id;
            if (n->name == "ln") id = "e";
            else if (n->name == "log" || n->name == "log10") id = "10";
            else if (n->name == "log2") id = "2";
            else return false;
            if (!baseId.empty() && baseId != id) throw MathError("Logarithms with different bases in one equation are not supported yet (convert to one base first).");
            baseId = id;
            terms.push_back({mult, n->kids[0]});
            return true;
        }
        case Op::Neg: return peelLogs(n->kids[0], x, -mult, terms, K, baseId);
        case Op::Add: return peelLogs(n->kids[0], x, mult, terms, K, baseId) && peelLogs(n->kids[1], x, mult, terms, K, baseId);
        case Op::Sub: return peelLogs(n->kids[0], x, mult, terms, K, baseId) && peelLogs(n->kids[1], x, -mult, terms, K, baseId);
        case Op::Mul: {
            Rational r;
            if (constRat(n->kids[0], r)) return peelLogs(n->kids[1], x, mult * r, terms, K, baseId);
            if (constRat(n->kids[1], r)) return peelLogs(n->kids[0], x, mult * r, terms, K, baseId);
            return false;
        }
        case Op::Div: {
            Rational r;
            if (!constRat(n->kids[1], r) || r.n == 0) return false;
            return peelLogs(n->kids[0], x, mult / r, terms, K, baseId);
        }
        default: return false;
    }
}

std::string factorText(const Poly& f, int64_t s, const std::string& x, bool wrapSingle) {
    std::string t = f.str(x);
    if (s == 1) return (wrapSingle && multiTerm(t)) ? paren(t) : t;
    return (multiTerm(t) ? paren(t) : t) + superscript(s);
}

bool solveLogs(Ctx& c, const Statement& st) {
    const std::string x = c.var;
    const bool isEq = (st.op == RelOp::Eq || st.op == RelOp::Ne);
    c.res.typeLabel = isEq ? "Logarithmic equation" : "Logarithmic inequality";
    c.res.isInequality = (st.op != RelOp::Eq);
    std::vector<LogTerm> raw;
    Rational K(0);
    std::string baseId;
    bool ok = peelLogs(st.lhs, x, Rational(1), raw, K, baseId) && peelLogs(st.rhs, x, Rational(-1), raw, K, baseId);
    if (!ok || raw.empty())
        throw MathError("This logarithmic form is not supported. The unknown may only appear inside logarithms of polynomials, e.g.  log2(x) + log2(x-2) = 3  or  ln(x+1) = ln(2x-3).");
    // merge equal arguments
    std::vector<std::pair<Poly, Rational>> terms;
    for (auto& t : raw) {
        Poly f = toPoly(t.arg, x);
        bool merged = false;
        for (auto& e : terms)
            if (e.first == f) {
                e.second += t.coef;
                merged = true;
            }
        if (!merged) terms.push_back({f, t.coef});
    }
    terms.erase(std::remove_if(terms.begin(), terms.end(), [](const std::pair<Poly, Rational>& e) { return e.second.n == 0; }), terms.end());
    // K here = (lhs constants) - (rhs constants): equation is  sum coef*log + K = 0 ... (rhs was added with -mult)
    // clear fractions
    int64_t lcd = K.d;
    for (auto& e : terms) lcd = ilcm(lcd, e.second.d);
    bool isE = baseId == "e";
    Rational bR = baseId == "10" ? Rational(10) : (baseId == "2" ? Rational(2) : Rational(0));
    std::string bt = isE ? "e" : fmtRat(bR);
    auto Lg = [&](const std::string& a) { return logSym(isE, bR, a); };

    c.note("Identify the problem type",
           "The unknown is inside logarithms (base " + bt + "). Strategy: state the domain (every logarithm needs a positive argument), combine the logarithms with the log rules, convert to a power, solve, and discard answers that violate the domain.");
    // domain
    IntervalSet D = IntervalSet::all();
    {
        std::vector<std::string> lines;
        for (auto& e : terms) {
            IntervalSet s = quietIneq(c, e.first, Poly(Rational(0)), RelOp::Gt);
            D = D.intersect(s);
            lines.push_back(e.first.str(x) + " > 0   " + IMPLIES + "   " + setText(s, x));
        }
        lines.push_back("Domain: " + setText(D, x));
        c.step("Domain", "The argument of a logarithm must be positive.", lines);
    }
    if (lcd != 1) {
        for (auto& e : terms) e.second = e.second * Rational(lcd);
        K = K * Rational(lcd);
    }
    // equation: sum coef*log(f) + K (op) 0   ->   log(P) - log(Q) (op) r with r = -K
    Poly P(Rational(1)), Q(Rational(1));
    std::string Ptxt, Qtxt;
    for (auto& e : terms) {
        int64_t s = e.second.n;
        Poly f = e.first;
        if (s > 0) {
            P = P * f.pow((int)s);
            Ptxt += (Ptxt.empty() ? "" : "\xC2\xB7") + factorText(f, s, x, true);
        } else {
            Q = Q * f.pow((int)-s);
            Qtxt += (Qtxt.empty() ? "" : "\xC2\xB7") + factorText(f, -s, x, true);
        }
    }
    Rational r = -K;
    auto unwrap = [&](std::string& t, int count) {
        if (count == 1 && t.size() > 2 && t.front() == '(' && t.back() == ')') t = t.substr(1, t.size() - 2);
    };
    {
        int np = 0, nq = 0;
        for (auto& e : terms) (e.second.n > 0 ? np : nq)++;
        unwrap(Ptxt, np);
        unwrap(Qtxt, nq);
    }
    if (Ptxt.empty()) Ptxt = "1";
    if (Qtxt.empty()) Qtxt = "1";
    const bool hasQ = (Qtxt != "1");
    const bool hasP = (Ptxt != "1");
    if (!hasP && !hasQ) throw MathError("The logarithms cancel out of this problem.");
    {
        std::vector<std::string> lines;
        auto wrap = [&](const std::string& t) { return (t.find(' ') != std::string::npos && !(t.front() == '(' && t.back() == ')')) ? paren(t) : t; };
        std::string lhsT = hasQ ? (hasP ? Lg(wrap(Ptxt) + " / " + wrap(Qtxt)) : Lg("1 / " + wrap(Qtxt))) : Lg(Ptxt);
        std::string note = "Use  log(A) + log(B) = log(AB),  log(A) \xE2\x88\x92 log(B) = log(A/B)  and  k\xC2\xB7log(A) = log(A^k).";
        if (lcd != 1) note += " First all coefficients were multiplied by " + std::to_string(lcd) + " to clear fractions.";
        lines.push_back(lhsT + " " + relText(st.op) + " " + fmtRat(r));
        bool trivial = (terms.size() == 1 && !hasQ && lcd == 1 && terms[0].second == Rational(1));
        if (!trivial) c.step("Combine the logarithms", note, lines);
    }
    // target value T = b^r
    bool Tsym = false;
    Rational T;
    std::string Tsymtxt;
    double Tval = 0;
    if (isE) {
        if (r.n == 0) {
            T = Rational(1);
        } else {
            Tsym = true;
            Tsymtxt = r == Rational(1) ? "e" : (r.isInt() ? "e" + superscript(r.n) : "e^(" + fmtRat(r) + ")");
            Tval = std::exp(r.toDouble());
        }
    } else {
        if (r.isInt() && std::llabs(r.n) <= 40) T = bR.pow((int)r.n);
        else {
            Rational mm;
            // b^r rational?  try primitive root
            Rational g;
            int k;
            if (primRoot(bR, g, k)) {
                Rational e = r * Rational(k);
                if (e.isInt() && std::llabs(e.n) <= 60) {
                    T = g.pow((int)e.n);
                } else
                    throw MathError("The value " + bt + "^" + fmtRat(r) + " is irrational; this combination is not supported.");
            } else
                throw MathError("The value " + bt + "^" + fmtRat(r) + " is irrational; this combination is not supported.");
        }
    }
    if (!Tsym) Tval = T.toDouble();
    std::string Ttxt = Tsym ? Tsymtxt : fmtRat(T);

    if (isEq) {
        std::vector<Cand> cands;
        if (Tsym && (hasQ || P.degree() != 1)) {
            // irrational constant e^r with a non-linear polynomial: numerical roots
            c.step("Rewrite as a power", "log_b(A) = r means A = b^r. Here b^r = " + Ttxt + " \xE2\x89\x88 " + fmtDouble(Tval, 6) + " is irrational, so the polynomial equation is solved numerically.",
                   {hasQ ? Ptxt + " = " + Ttxt + "\xC2\xB7(" + Qtxt + ")" : P.str(x) + " = " + Ttxt, P.str(x) + (hasQ ? " \xE2\x88\x92 " + Ttxt + "\xC2\xB7(" + Q.str(x) + ")" : " \xE2\x88\x92 " + Ttxt) + " = 0"});
            std::vector<std::string> rl;
            for (double rv : realRootsD(diffCoeffs(P, Q, Tval))) {
                cands.push_back(Cand::numeric(rv));
                rl.push_back(x + " \xE2\x89\x88 " + fmtDouble(rv, 6));
            }
            c.step("Find the roots numerically", rl.empty() ? "The polynomial has no real roots." : "Real roots of the polynomial (approximate):", rl);
        } else if (Tsym) {
            c.step("Rewrite as a power", "log_b(A) = r means A = b^r.", {P.str(x) + " = " + Ttxt});
            Rational al = P.coeff(1), be = P.coeff(0);
            // al x + be = T
            std::string num = Ttxt + (be.n != 0 ? (be.sign() > 0 ? " \xE2\x88\x92 " : " + ") + fmtRat(be.abs()) : "");
            std::string t = al == Rational(1) ? num : (be.n != 0 ? paren(num) : num) + "/" + (al.isInt() && al.sign() > 0 ? fmtRat(al) : paren(fmtRat(al)));
            double v = (Tval - be.toDouble()) / al.toDouble();
            c.step("Solve for " + x, "", {x + " = " + t, x + " \xE2\x89\x88 " + fmtDouble(v, 6)});
            cands.push_back(symCand(t, v));
        } else {
            Poly rhs = Q * Poly(T);
            c.step("Rewrite as a power", std::string(hasQ ? "log_b(A/B) = r means A/B = b^r, i.e. A = b^r\xC2\xB7" "B." : "log_b(A) = r means A = b^r."),
                   {hasQ || r.n != 0 ? (hasQ ? Ptxt + " = " + (T == Rational(1) ? "" : fmtRat(T) + "\xC2\xB7") + (Qtxt.find(' ') != std::string::npos && Qtxt.front() != '(' ? paren(Qtxt) : Qtxt) : Ptxt + " = " + powText(isE ? "e" : bt, r)) : Ptxt + " = " + Qtxt,
                    eqLine(P.str(x), rhs.str(x))});
            EqOutcome o = solvePolyEquation(c, P, rhs, P.str(x), rhs.str(x));
            if (o.kind == EqOutcome::All) {
                c.res.hasSet = true;
                finishInequality(c, D);
                return true;
            }
            if (o.kind == EqOutcome::Roots)
                for (auto& rt : o.roots)
                    if (!rt.isComplex) cands.push_back(rt);
        }
        // domain check
        std::vector<Cand> surv;
        std::vector<std::string> lines;
        for (auto& cd : cands) {
            bool good = containsTol(D, cd.v);
            if (good) {
                // strict positivity of every argument
                for (auto& e : terms) {
                    double v = e.first.evalD(cd.v);
                    if (v <= 1e-12) good = false;
                }
            }
            lines.push_back(x + " = " + cd.text() + (good ? "  gives positive arguments  " + std::string(CHECK) : "  makes an argument of a logarithm zero or negative  " + std::string(CROSS) + "  rejected"));
            if (good) surv.push_back(cd);
        }
        if (!lines.empty()) c.step("Check the domain", "Every logarithm needs a positive argument.", lines, MathStep::Note);
        auto acc = verifyEquation(c, st.lhs, st.rhs, surv, true);
        if (st.op == RelOp::Ne) {
            IntervalSet s = D;
            for (auto& q : acc) s = s.removePoint(q.v);
            finishInequality(c, s);
            return true;
        }
        finishEquation(c, acc, false, acc.empty());
        return true;
    }
    // ---- inequalities (base > 1)
    IntervalSet S;
    if (!hasQ) {
        if (Tsym && P.degree() != 1) {
            c.step("Rewrite as a power", "The base is greater than 1, so the logarithm is increasing: log_b(A) " + relText(st.op) + " r  \xE2\x87\x94  A " + relText(st.op) + " b^r, where b^r = " + Ttxt + " \xE2\x89\x88 " + fmtDouble(Tval, 6) + " (irrational, so endpoints are approximate).",
                   {P.str(x) + " " + relText(st.op) + " " + Ttxt});
            S = signSetD(diffCoeffs(P, Poly(Rational(1)), Tval), st.op);
        } else if (Tsym) {
            Rational al = P.coeff(1), be = P.coeff(0);
            RelOp fo = al.sign() < 0 ? flipRel(st.op) : st.op;
            std::string num = Ttxt + (be.n != 0 ? (be.sign() > 0 ? " \xE2\x88\x92 " : " + ") + fmtRat(be.abs()) : "");
            std::string t = al == Rational(1) ? num : (be.n != 0 ? paren(num) : num) + "/" + (al.isInt() && al.sign() > 0 ? fmtRat(al) : paren(fmtRat(al)));
            double v = (Tval - be.toDouble()) / al.toDouble();
            c.step("Rewrite as a power", "The base is greater than 1, so the logarithm is increasing: log_b(A) " + relText(st.op) + " r  \xE2\x87\x94  A " + relText(st.op) + " b^r.",
                   {P.str(x) + " " + relText(st.op) + " " + Ttxt, x + " " + relText(fo) + " " + t + "   (\xE2\x89\x88 " + fmtDouble(v, 6) + ")"});
            S = rayFromOp(fo, v, t);
        } else {
            c.step("Rewrite as a power", "The base is greater than 1, so the logarithm is increasing: log_b(A) " + relText(st.op) + " r  \xE2\x87\x94  A " + relText(st.op) + " b^r (the domain is handled separately).",
                   {P.str(x) + " " + relText(st.op) + " " + fmtRat(T)});
            S = solvePolyInequality(c, P, Poly(T), st.op, P.str(x), fmtRat(T));
        }
    } else if (r.n == 0) {
        c.step("Compare the arguments", "The base is greater than 1, so log_b(A) " + relText(st.op) + " log_b(B)  \xE2\x87\x94  A " + relText(st.op) + " B (for A, B > 0).", {P.str(x) + " " + relText(st.op) + " " + Q.str(x)});
        S = solvePolyInequality(c, P, Q, st.op, P.str(x), Q.str(x));
    } else
        throw MathError("This logarithmic inequality (a quotient compared with a non-zero number) is not supported yet.");
    IntervalSet R = S.intersect(D);
    R.normalize();
    c.step("Combine with the domain", "", {setText(S, x) + "   \xE2\x88\xA9   " + setText(D, x) + "   " + IMPLIES + "   " + setText(R, x)}, MathStep::Note);
    verifyInequality(c, st.lhs, st.rhs, st.op, R, {});
    finishInequality(c, R);
    return true;
}
}  // namespace

bool solveExpLog(Ctx& c, const Statement& st) {
    const std::string x = c.var;
    auto hasLog = [&](const NodeP& n) { return containsFunc(n, "ln") || containsFunc(n, "log") || containsFunc(n, "log2") || containsFunc(n, "log10"); };
    bool logs = hasLog(st.lhs) || hasLog(st.rhs);
    bool exps = scanExp(st.lhs, x) || scanExp(st.rhs, x);
    if (logs && exps) throw MathError("Problems that combine logarithms and exponentials are not supported yet.");
    if (logs) return solveLogs(c, st);
    return solveExps(c, st);
}
