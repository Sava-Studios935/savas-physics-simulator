// Polynomial equation solving with detailed steps: linear, quadratic (3 methods), higher degree.
#include "solver.h"
#include <algorithm>
#include <cmath>
#include <set>

static const char* MINUS = "\xE2\x88\x92";
static const char* PM = "\xC2\xB1";
static const char* CHECK = "\xE2\x9C\x93";
static const char* IMPLIES = "\xE2\x87\x92";

// ============================================================ utilities
std::string subscriptNum(int i) {
    static const char* sub[10] = {"\xE2\x82\x80", "\xE2\x82\x81", "\xE2\x82\x82", "\xE2\x82\x83", "\xE2\x82\x84",
                                  "\xE2\x82\x85", "\xE2\x82\x86", "\xE2\x82\x87", "\xE2\x82\x88", "\xE2\x82\x89"};
    std::string s = std::to_string(i), out;
    for (char ch : s) out += sub[ch - '0'];
    return out;
}

std::string eqLine(const std::string& l, const std::string& r, const char* op) { return l + " " + op + " " + r; }

std::string roundedApprox(double v) { return fmtDouble(v, 6); }

std::string Cand::text() const {
    if (!sym.empty()) return sym;
    if (exact) return q.str();
    return fmtDouble(v, 6);
}
Cand Cand::fromQuad(const Quad& q) {
    Cand c;
    c.exact = true;
    c.q = q;
    c.v = q.re();
    c.isComplex = !q.isReal();
    return c;
}
Cand Cand::numeric(double v) {
    Cand c;
    c.exact = false;
    c.v = v;
    return c;
}

void Ctx::step(const std::string& title, const std::string& text, std::vector<std::string> lines, MathStep::Kind k) {
    MathStep s;
    s.title = casePrefix.empty() ? title : casePrefix + title;
    s.text = text;
    s.lines = std::move(lines);
    {   // drop consecutive duplicate lines (e.g. when a rewrite changes nothing)
        std::vector<std::string> ded;
        for (auto& l : s.lines)
            if (ded.empty() || ded.back() != l || l.empty()) ded.push_back(l);
        s.lines = ded;
    }
    s.kind = k;
    res.steps.push_back(std::move(s));
}

static std::string paren(const std::string& s) { return "(" + s + ")"; }
static bool isMultiTerm(const std::string& s) {
    return s.find(" + ") != std::string::npos || s.find(" \xE2\x88\x92 ") != std::string::npos ||
           s.find('/') != std::string::npos || s.rfind("\xE2\x88\x92", 0) == 0;
}
static std::string mulStr(const std::string& k, const std::string& s) { return k + "\xC2\xB7" + (isMultiTerm(s) ? paren(s) : s); }
static std::string parenIfNeg(const Rational& r) { return r.sign() < 0 ? paren(fmtRat(r)) : fmtRat(r); }

static std::string coefX(const Rational& k, const std::string& var) {
    // k*var as text ("2x", "x", "3x/4")
    Poly p = Poly::fromCoeffs({Rational(0), k});
    return p.str(var);
}

// ============================================================ rational functions
static void reduceRF(RatFunc& f) {
    if (f.n.isZero()) {
        f.d = Poly(Rational(1));
        return;
    }
    Poly g = Poly::gcd(f.n, f.d);
    if (g.degree() >= 1) {
        Poly q, r;
        f.n.divmod(g, q, r);
        f.n = q;
        f.d.divmod(g, q, r);
        f.d = q;
    }
    Rational k = f.d.lead();
    if (k != Rational(1)) {
        Rational inv = Rational(1) / k;
        f.n = f.n.scaled(inv);
        f.d = f.d.scaled(inv);
    }
}

RatFunc toRatFunc(const NodeP& n, const std::string& var, std::vector<Poly>* denoms) {
    RatFunc r;
    r.d = Poly(Rational(1));
    switch (n->op) {
        case Op::Num:
            r.n = Poly(n->num);
            return r;
        case Op::Var:
            if (n->name != var) throw MathError("Unexpected variable '" + n->name + "'");
            r.n = Poly::X();
            return r;
        case Op::Const: throw MathError("Constants like \xCF\x80 or e are not supported in this solver type");
        case Op::Neg: {
            r = toRatFunc(n->kids[0], var, denoms);
            r.n = -r.n;
            return r;
        }
        case Op::Add:
        case Op::Sub: {
            RatFunc a = toRatFunc(n->kids[0], var, denoms), b = toRatFunc(n->kids[1], var, denoms);
            if (n->op == Op::Sub) b.n = -b.n;
            r.n = a.n * b.d + b.n * a.d;
            r.d = a.d * b.d;
            reduceRF(r);
            return r;
        }
        case Op::Mul: {
            RatFunc a = toRatFunc(n->kids[0], var, denoms), b = toRatFunc(n->kids[1], var, denoms);
            r.n = a.n * b.n;
            r.d = a.d * b.d;
            reduceRF(r);
            return r;
        }
        case Op::Div: {
            RatFunc a = toRatFunc(n->kids[0], var, denoms), b = toRatFunc(n->kids[1], var, denoms);
            if (b.n.isZero()) throw MathError("Division by zero");
            if (denoms && b.n.degree() >= 1) denoms->push_back(b.n);
            r.n = a.n * b.d;
            r.d = a.d * b.n;
            reduceRF(r);
            return r;
        }
        case Op::Pow: {
            const NodeP& e = n->kids[1];
            int64_t k = 0;
            if (e->op == Op::Num && e->num.isInt())
                k = e->num.n;
            else if (e->op == Op::Neg && e->kids[0]->op == Op::Num && e->kids[0]->num.isInt())
                k = -e->kids[0]->num.n;
            else
                throw MathError("Only whole-number exponents are supported here");
            if (k > 40 || k < -40) throw MathError("Exponent too large");
            RatFunc b = toRatFunc(n->kids[0], var, denoms);
            if (k >= 0) {
                r.n = b.n.pow((int)k);
                r.d = b.d.pow((int)k);
            } else {
                if (b.n.isZero()) throw MathError("Division by zero");
                if (denoms && b.n.degree() >= 1) denoms->push_back(b.n);
                r.n = b.d.pow((int)-k);
                r.d = b.n.pow((int)-k);
            }
            reduceRF(r);
            return r;
        }
        case Op::Func: throw MathError("Function " + n->name + " is not allowed in this solver type");
    }
    throw MathError("Cannot interpret expression");
}

std::vector<RealRoot> excludedRoots(const std::vector<Poly>& denoms) {
    std::vector<RealRoot> out;
    for (auto& d : denoms) {
        auto rr = realRoots(d);
        for (auto& r : rr) {
            bool dup = false;
            for (auto& o : out)
                if (nearlyEqual(o.v, r.v)) dup = true;
            if (!dup) out.push_back(r);
        }
    }
    std::sort(out.begin(), out.end(), [](const RealRoot& a, const RealRoot& b) { return a.v < b.v; });
    return out;
}

// ============================================================ helpers
static bool isPerfectSquareInt(int64_t v, int64_t& root) {
    if (v < 0) return false;
    int64_t s = (int64_t)std::llround(std::sqrt((double)v));
    for (int64_t c = std::max<int64_t>(0, s - 1); c <= s + 1; c++)
        if (c * c == v) {
            root = c;
            return true;
        }
    return false;
}

static std::string multiplicityNote(int m) {
    if (m == 2) return " (double root)";
    if (m == 3) return " (triple root)";
    if (m > 3) return " (multiplicity " + std::to_string(m) + ")";
    return "";
}

// Linear factor text like "(x − 2)" or "(2x − 1)" from alpha*x + beta
static std::string linFactor(const Rational& alpha, const Rational& beta, const std::string& var) {
    Poly p = Poly::fromCoeffs({beta, alpha});
    return paren(p.str(var));
}

// ============================================================ linear equation
static EqOutcome linearFlow(Ctx& c, Poly L, Poly R, const std::string& origL, const std::string& origR) {
    const std::string x = c.var;
    EqOutcome out;
    auto S = [&](const Poly& p) { return p.str(x); };

    // Cancel identical higher-degree terms on both sides.
    int maxd = std::max(L.degree(), R.degree());
    if (maxd > 1) {
        std::string cancelled;
        for (int k = maxd; k >= 2; k--) {
            Rational a = L.coeff(k), b = R.coeff(k);
            if (a.n == 0 && b.n == 0) continue;
            if (a != b) throw MathError("Internal: not linear");
            cancelled += (cancelled.empty() ? "" : ", ") + Poly::fromCoeffs([&] {
                              std::vector<Rational> v(k + 1, Rational(0));
                              v[k] = Rational(1);
                              return v;
                          }()).str(x);
        }
        std::string sL0 = S(L), sR0 = S(R);
        for (int k = maxd; k >= 2; k--) {
            std::vector<Rational> cl = L.c, cr = R.c;
            if ((int)cl.size() > k) cl[k] = Rational(0);
            if ((int)cr.size() > k) cr[k] = Rational(0);
            L = Poly::fromCoeffs(cl);
            R = Poly::fromCoeffs(cr);
        }
        c.step("Cancel the matching terms",
               "The terms with " + cancelled + " are identical on both sides, so subtracting them from both sides leaves a linear equation.",
               {eqLine(sL0, sR0), eqLine(S(L), S(R))});
    }

    // Simplify if the printed original differs from the polynomial normal form.
    {
        std::string sL = S(L), sR = S(R);
        if ((!origL.empty() || !origR.empty()) && (sL != origL || sR != origR) && maxd <= 1)
            c.step("Simplify both sides", "Expand any brackets and combine like terms on each side.", {eqLine(sL, sR)});
    }

    // Clear fractions
    {
        int64_t lcd = 1;
        for (auto& k : L.c) lcd = ilcm(lcd, k.d);
        for (auto& k : R.c) lcd = ilcm(lcd, k.d);
        if (lcd != 1) {
            std::string sL = S(L), sR = S(R);
            std::string k = std::to_string(lcd);
            L = L.scaled(Rational(lcd));
            R = R.scaled(Rational(lcd));
            c.step("Clear the fractions",
                   "The least common denominator is " + k + ". Multiply every term on both sides by " + k + ".",
                   {eqLine(mulStr(k, sL), mulStr(k, sR)), eqLine(S(L), S(R))});
        }
    }

    Rational aL = L.coeff(1), bL = L.coeff(0), aR = R.coeff(1), bR = R.coeff(0);

    if (aL.n == 0 && aR.n == 0) {
        c.step("Compare the two numbers", "Neither side contains " + x + ".", {eqLine(fmtRat(bL), fmtRat(bR))});
        if (bL == bR) {
            c.note("Result", "The statement is always true, so every real number is a solution (identity).");
            out.kind = EqOutcome::All;
        } else {
            c.note("Result", "The statement is false, so the equation has no solution.");
            out.kind = EqOutcome::None;
        }
        return out;
    }

    if (aL.n == 0 && aR.n != 0) {
        std::swap(L, R);
        c.step("Put the variable on the left", "Swap the two sides (equality is symmetric).", {eqLine(S(L), S(R))});
        std::swap(aL, aR);
        std::swap(bL, bR);
    }

    if (aR.n != 0) {
        std::string term = coefX(aR.abs(), x);
        std::string sL = S(L), sR = S(R);
        bool sub = aR.sign() > 0;
        std::string op = sub ? " " + std::string(MINUS) + " " : " + ";
        std::string verb = sub ? "Subtract " : "Add ";
        Poly shift = Poly::fromCoeffs({Rational(0), aR});
        L = L - shift;
        R = R - shift;
        c.step("Collect the " + x + "-terms on the left",
               verb + term + " " + (sub ? "from" : "to") + " both sides so that " + x + " appears only on the left.",
               {eqLine(sL + op + term, sR + op + term), eqLine(S(L), S(R))});
        aL = L.coeff(1);
        bL = L.coeff(0);
        bR = R.coeff(0);
        if (aL.n == 0) {
            c.step("The variable cancels", "All " + x + "-terms disappeared.", {eqLine(fmtRat(bL), fmtRat(bR))});
            if (bL == bR) {
                c.note("Result", "The statement is always true, so every real number is a solution (identity).");
                out.kind = EqOutcome::All;
            } else {
                c.note("Result", "The statement is false, so the equation has no solution.");
                out.kind = EqOutcome::None;
            }
            return out;
        }
    }

    if (bL.n != 0) {
        std::string sL = S(L), sR = S(R);
        bool sub = bL.sign() > 0;
        std::string amt = fmtRat(bL.abs());
        std::string op = sub ? " " + std::string(MINUS) + " " : " + ";
        L = L - Poly(bL);
        R = R - Poly(bL);
        c.step("Isolate the term with " + x, (sub ? "Subtract " : "Add ") + amt + (sub ? " from" : " to") + " both sides.",
               {eqLine(sL + op + amt, sR + op + amt), eqLine(S(L), S(R))});
    }

    Rational a = L.coeff(1), rhs = R.coeff(0);
    if (a != Rational(1)) {
        std::string sL = S(L), sR = S(R);
        Rational val = rhs / a;
        if (a == Rational(-1)) {
            c.step("Make the coefficient positive", "Multiply both sides by " + std::string(MINUS) + "1.",
                   {eqLine(mulStr(paren(std::string(MINUS) + "1"), sL), mulStr(paren(std::string(MINUS) + "1"), sR)),
                    eqLine(x, fmtRat(val))});
        } else {
            std::string d = parenIfNeg(a);
            std::string text = "Divide both sides by " + fmtRat(a) + ".";
            std::vector<std::string> lines = {eqLine(sL + "/" + d, (isMultiTerm(sR) ? paren(sR) : sR) + "/" + d)};
            lines.push_back(eqLine(x, fmtRat(val)));
            c.step("Solve for " + x, text, lines);
        }
        out.roots.push_back(Cand::fromQuad(Quad(val)));
    } else {
        out.roots.push_back(Cand::fromQuad(Quad(rhs)));
    }
    return out;
}

// ============================================================ verification
// Substitute candidates into the ORIGINAL equation. Returns accepted candidates.
std::vector<Cand> verifyEquation(Ctx& c, const NodeP& lhs, const NodeP& rhs, const std::vector<Cand>& cands,
                                 bool showStepWhenEmpty = false) {
    std::vector<Cand> accepted;
    if (cands.empty() && !showStepWhenEmpty) return accepted;
    std::vector<std::string> lines;
    bool allOk = true;
    for (auto& cd : cands) {
        std::string vtxt = cd.text();
        bool atomic = cd.exact && cd.q.isRational() && cd.q.a.isInt() && cd.q.a.sign() >= 0;
        Subst s{c.var, vtxt, atomic};
        std::string head = c.var + " = " + vtxt + ((cd.exact || !cd.sym.empty()) ? "" : " (approximately)");
        bool done = false;
        if (cd.exact && cd.sym.empty()) {
            try {
                Quad lv = evalExact(lhs, c.var, cd.q);
                Quad rv = evalExact(rhs, c.var, cd.q);
                bool eq = (lv == rv);
                lines.push_back(head + ":");
                std::string ls = printNode(lhs, &s), rs = printNode(rhs, &s);
                lines.push_back("LHS = " + (ls == lv.str() ? ls : ls + " = " + lv.str()));
                lines.push_back("RHS = " + (rs == rv.str() ? rs : rs + " = " + rv.str()));
                lines.push_back(lv.str() + (eq ? " = " : " \xE2\x89\xA0 ") + rv.str() + (eq ? "  " + std::string(CHECK) : "  \xE2\x9C\x97"));
                if (eq)
                    accepted.push_back(cd);
                else
                    allOk = false;
                done = true;
            } catch (MathError& e) {
                std::string m = e.what();
                if (m.find("Division by zero") != std::string::npos) {
                    lines.push_back(head + ": a denominator becomes 0, so this value is not allowed. \xE2\x9C\x97");
                    allOk = false;
                    done = true;
                }
            }
        }
        if (!done) {
            std::map<std::string, double> vars{{c.var, cd.v}};
            double lv = evalNode(lhs, vars), rv = evalNode(rhs, vars);
            bool eq = std::fabs(lv - rv) <= 1e-7 * (1 + std::fabs(lv) + std::fabs(rv));
            lines.push_back(head + ":");
            lines.push_back("LHS \xE2\x89\x88 " + fmtDouble(lv, 6) + ",  RHS \xE2\x89\x88 " + fmtDouble(rv, 6) +
                            (eq ? "  " + std::string(CHECK) : "  \xE2\x9C\x97"));
            if (eq)
                accepted.push_back(cd);
            else
                allOk = false;
        }
    }
    std::string text;
    if (cands.empty())
        text = "There are no candidate solutions to check.";
    else if (allOk)
        text = cands.size() == 1 ? "Substitute the solution into the original equation."
                                 : "Substitute each solution into the original equation.";
    else
        text = "Substitute each candidate into the original equation; invalid ones are rejected.";
    MathStep st;
    st.title = "Verification";
    st.text = text;
    st.lines = lines;
    st.kind = MathStep::Check;
    c.res.steps.push_back(st);
    return accepted;
}

// ============================================================ quadratic
struct QuadSol {
    std::vector<Cand> roots;
};


static std::vector<Cand> quadFactorOut(Ctx& c, int64_t a, int64_t b) {
    // a x^2 + b x = 0
    const std::string x = c.var;
    Poly lin = Poly::fromCoeffs({Rational(b), Rational(a)});
    std::vector<Cand> roots;
    Rational r2 = Rational(-b, a);
    c.step("Factor out " + x, "Both terms contain " + x + ", so factor it out.",
           {eqLine(Poly::fromCoeffs({Rational(0), Rational(b), Rational(a)}).str(x), x + paren(lin.str(x))) + " = 0"});
    c.step("Zero-product property", "A product is zero only if one of its factors is zero.",
           {x + " = 0   or   " + lin.str(x) + " = 0",
            std::string("x = 0   or   ") + x + " = " + fmtRat(r2)});
    roots.push_back(Cand::fromQuad(Quad(0)));
    roots.push_back(Cand::fromQuad(Quad(r2)));
    return roots;
}

static std::vector<Cand> quadSqrtMethod(Ctx& c, int64_t a, int64_t cc) {
    const std::string x = c.var;
    std::vector<Cand> roots;
    Rational rhs = Rational(-cc, a);  // x^2 = rhs
    std::vector<std::string> l1;
    l1.push_back(eqLine(Poly::fromCoeffs({Rational(cc), Rational(0), Rational(a)}).str(x), "0"));
    c.step("Isolate " + x + superscript(2), "There is no " + x + "-term, so isolate " + x + superscript(2) + ".",
           {eqLine(Poly::fromCoeffs({Rational(0), Rational(0), Rational(a)}).str(x), fmtRat(Rational(-cc))),
            eqLine(x + superscript(2), fmtRat(rhs))});
    if (rhs.n == 0) {
        c.step("Take the square root", "The only number whose square is 0 is 0.", {eqLine(x, "0") + "  (double root)"});
        roots.push_back(Cand::fromQuad(Quad(0)));
        return roots;
    }
    Quad sq = Quad::sqrtOf(rhs);
    std::vector<std::string> lines;
    lines.push_back(x + " = " + PM + (rhs.sign() < 0 ? "\xE2\x88\x9A(" + fmtRat(rhs) + ")" : "\xE2\x88\x9A" + (rhs.d == 1 ? fmtRat(rhs) : "(" + fmtRat(rhs) + ")")));
    std::string text = "Take the square root of both sides; remember both the positive and the negative root.";
    if (rhs.sign() < 0) text += " The number under the root is negative, so the solutions are imaginary.";
    lines.push_back(x + " = " + PM + sq.str().insert(0, sq.isRational() || sq.a.n != 0 ? "" : ""));
    c.step("Take the square root", text, lines);
    roots.push_back(Cand::fromQuad(sq));
    roots.push_back(Cand::fromQuad(-sq));
    return roots;
}

// Factoring by splitting the middle term. Returns true if it succeeded.
static bool quadFactoring(Ctx& c, int64_t a, int64_t b, int64_t cc, std::vector<Cand>& roots) {
    const std::string x = c.var;
    // find p+q=b, p*q=a*c
    i128 ac128 = (i128)a * cc;
    if (ac128 > INT64_MAX || ac128 < -INT64_MAX) return false;
    int64_t ac = (int64_t)ac128;
    int64_t P = 0, Q = 0;
    bool found = false;
    for (int64_t d : divisorsOf(ac)) {
        for (int sgn : {1, -1}) {
            int64_t p = sgn * d;
            if (p == 0) continue;
            int64_t q = ac / p;
            if (p + q == b) {
                P = p;
                Q = q;
                found = true;
                break;
            }
        }
        if (found) break;
    }
    if (!found) return false;
    // order so that the displayed pair is sorted ascending
    if (P < Q) std::swap(P, Q);
    c.step("Find two numbers",
           "Look for two numbers p and q with p\xC2\xB7q = a\xC2\xB7" "c and p + q = b.",
           {"a\xC2\xB7" "c = " + fmtInt(a) + "\xC2\xB7" + parenIfNeg(Rational(cc)) + " = " + fmtInt(ac),
            "b = " + fmtInt(b),
            "p = " + fmtInt(P) + " and q = " + fmtInt(Q) + ", because " + parenIfNeg(Rational(P)) + "\xC2\xB7" +
                parenIfNeg(Rational(Q)) + " = " + fmtInt(ac) + " and " + parenIfNeg(Rational(P)) + " + " +
                parenIfNeg(Rational(Q)) + " = " + fmtInt(b)});
    Rational r1, r2;
    std::string fac1, fac2;
    Poly quadPoly = Poly::fromCoeffs({Rational(cc), Rational(b), Rational(a)});
    if (a == 1) {
        fac1 = linFactor(Rational(1), Rational(P), x);
        fac2 = linFactor(Rational(1), Rational(Q), x);
        c.step("Factor the quadratic", "Because a = 1, the quadratic factors as (" + x + " + p)(" + x + " + q).",
               {eqLine(quadPoly.str(x), fac1 + fac2) + " = 0"});
        r1 = Rational(-P);
        r2 = Rational(-Q);
    } else {
        // a x^2 + p x + q x + c
        Poly split = Poly::fromCoeffs({Rational(cc), Rational(Q), Rational(P), Rational(a)});  // not a real poly; build string manually
        (void)split;
        auto term = [&](int64_t k, const std::string& mono, bool first) {
            std::string s;
            int64_t ak = k < 0 ? -k : k;
            std::string num = (ak == 1 && !mono.empty()) ? "" : std::to_string(ak);
            if (first) s = (k < 0 ? MINUS : "") + num + mono;
            else s = std::string(k < 0 ? " \xE2\x88\x92 " : " + ") + num + mono;
            return s;
        };
        std::string splitStr = term(a, x + superscript(2), true) + term(P, x, false) + term(Q, x, false) + term(cc, "", false);
        c.step("Split the middle term", "Write " + fmtInt(b) + x + " as " + fmtInt(P) + x + " + " + parenIfNeg(Rational(Q)) + x + ".",
               {eqLine(quadPoly.str(x), splitStr) + " = 0"});
        int64_t g1 = igcd(a, P);
        int64_t ap = a / g1, pp = P / g1;
        // second group: Q x + cc = g2 (ap x + pp)
        int64_t g2 = Q / ap;
        std::string inner = paren(Poly::fromCoeffs({Rational(pp), Rational(ap)}).str(x));
        std::string g1x = (g1 == 1 ? "" : std::to_string(g1)) + x;
        std::string line1 = g1x + inner + std::string(g2 < 0 ? " \xE2\x88\x92 " : " + ") + std::to_string(g2 < 0 ? -g2 : g2) + inner;
        if (g2 == 1 || g2 == -1) line1 = g1x + inner + std::string(g2 < 0 ? " \xE2\x88\x92 " : " + ") + inner;
        fac1 = linFactor(Rational(g1), Rational(g2), x);
        fac2 = inner;
        c.step("Factor by grouping", "Factor each pair of terms, then factor out the common bracket.",
               {"(" + term(a, x + superscript(2), true) + term(P, x, false) + ") + (" +
                    term(Q, x, true) + term(cc, "", false) + ") = 0",
                eqLine(std::string(), "").substr(0, 0) + line1 + " = 0",
                fac1 + fac2 + " = 0"});
        r1 = Rational(-g2, g1);
        r2 = Rational(-pp, ap);
    }
    // zero product
    std::vector<std::string> lines;
    auto solveFactor = [&](const std::string& fac, const Poly& lin, const Rational& r) {
        Rational al = lin.coeff(1), be = lin.coeff(0);
        std::string s = lin.str(x) + " = 0";
        if (al != Rational(1)) {
            s += "  " + std::string(IMPLIES) + "  " + coefX(al, x) + " = " + fmtRat(-be) + "  " + IMPLIES + "  " + x + " = " + fmtRat(r);
        } else {
            s += "  " + std::string(IMPLIES) + "  " + x + " = " + fmtRat(r);
        }
        (void)fac;
        return s;
    };
    Poly f1, f2;
    if (a == 1) {
        f1 = Poly::fromCoeffs({Rational(P), Rational(1)});
        f2 = Poly::fromCoeffs({Rational(Q), Rational(1)});
    } else {
        int64_t g1 = igcd(a, P);
        int64_t ap = a / g1, pp = P / g1;
        int64_t g2 = Q / ap;
        f1 = Poly::fromCoeffs({Rational(g2), Rational(g1)});
        f2 = Poly::fromCoeffs({Rational(pp), Rational(ap)});
    }
    if (r1 == r2) {
        lines.push_back(solveFactor(fac1, f1, r1) + "   (the same factor twice: double root)");
        roots.push_back(Cand::fromQuad(Quad(r1)));
    } else {
        lines.push_back(solveFactor(fac1, f1, r1));
        lines.push_back(solveFactor(fac2, f2, r2));
        Rational lo = r1 < r2 ? r1 : r2, hi = r1 < r2 ? r2 : r1;
        roots.push_back(Cand::fromQuad(Quad(lo)));
        roots.push_back(Cand::fromQuad(Quad(hi)));
    }
    c.step("Zero-product property", "A product is zero only if at least one factor is zero, so set each factor equal to 0.", lines);
    return true;
}

static std::vector<Cand> quadFormula(Ctx& c, int64_t a, int64_t b, int64_t cc) {
    const std::string x = c.var;
    std::vector<Cand> roots;
    Rational A(a), B(b), C(cc);
    Rational D = B * B - Rational(4) * A * C;
    c.step("Compute the discriminant",
           "The discriminant is D = b\xC2\xB2 \xE2\x88\x92 4ac. Its sign tells how many real solutions exist.",
           {"D = " + parenIfNeg(B) + superscript(2) + " " + MINUS + " 4\xC2\xB7" + parenIfNeg(A) + "\xC2\xB7" + parenIfNeg(C),
            "D = " + fmtRat(B * B) + " " + MINUS + " " + parenIfNeg(Rational(4) * A * C),
            "D = " + fmtRat(D)});
    std::string kind = D.sign() > 0 ? "D > 0: two different real solutions."
                       : D.sign() == 0 ? "D = 0: exactly one real solution (a repeated root)."
                                       : "D < 0: no real solutions; the two solutions are complex conjugates.";
    c.note("Interpret the discriminant", kind);

    Quad sq = Quad::sqrtOf(D);
    // sqrt simplification step
    std::vector<std::string> sl;
    int64_t Dn = D.n;  // D is an integer when a,b,c integers
    if (D.sign() != 0) {
        int64_t absD = Dn < 0 ? -Dn : Dn;
        int64_t k, m;
        simplifySqrt(absD, k, m);
        std::string rad = D.sign() < 0 ? "\xE2\x88\x9A(" + fmtRat(D) + ")" : "\xE2\x88\x9A" + std::to_string(absD);
        if (m == 1 && D.sign() > 0) {
            sl.push_back(rad + " = " + std::to_string(k));
        } else if (D.sign() < 0) {
            // sqrt(-n) = i*sqrt(n)
            std::string base = rad + " = i\xE2\x88\x9A" + std::to_string(absD);
            if (m == 1)
                base += " = " + std::to_string(k) + "i";
            else if (k > 1)
                base += " = i\xE2\x88\x9A(" + std::to_string(k * k) + "\xC2\xB7" + std::to_string(m) + ") = " + std::to_string(k) + "i\xE2\x88\x9A" + std::to_string(m);
            else
                base += "   (cannot be simplified further)";
            sl.push_back(base);
        } else if (k > 1) {
            sl.push_back(rad + " = \xE2\x88\x9A(" + std::to_string(k * k) + "\xC2\xB7" + std::to_string(m) + ") = " + std::to_string(k) + "\xE2\x88\x9A" + std::to_string(m));
        } else {
            sl.push_back(rad + "   (cannot be simplified further)");
        }
    }
    // apply the formula
    std::vector<std::string> fl;
    fl.push_back(x + " = (\xE2\x88\x92" "b " + std::string(PM) + " \xE2\x88\x9A" "D) / (2a)");
    std::string sqD = D.sign() == 0 ? "0" : (D.sign() > 0 ? (sq.isRational() ? fmtRat(sq.a) : "\xE2\x88\x9A" + fmtRat(D)) : "\xE2\x88\x9A(" + fmtRat(D) + ")");
    fl.push_back(x + " = (" + MINUS + parenIfNeg(B) + " " + PM + " " + (D.sign() < 0 ? "\xE2\x88\x9A(" + fmtRat(D) + ")" : (D.sign() == 0 ? "0" : "\xE2\x88\x9A" + fmtRat(D))) + ") / (2\xC2\xB7" + parenIfNeg(A) + ")");
    if (D.sign() >= 0 && sq.isRational())
        fl.push_back(x + " = (" + fmtRat(-B) + " " + PM + " " + fmtRat(sq.a) + ") / " + fmtRat(Rational(2) * A));
    (void)sqD;
    c.step("Apply the quadratic formula", "Substitute a, b and the discriminant into the formula.", fl);
    if (!sl.empty() && !(D.sign() > 0 && sq.isRational() && false))
        c.step("Simplify the square root", "Pull out perfect-square factors from under the root.", sl);

    Quad twoA(Rational(2) * A);
    if (D.sign() == 0) {
        Quad r = Quad(-B) / twoA;
        c.step("Calculate the solution", "With D = 0 the " + std::string(PM) + " part vanishes.",
               {x + " = " + fmtRat(-B) + " / " + fmtRat(Rational(2) * A) + " = " + r.str() + "   (double root)"});
        roots.push_back(Cand::fromQuad(r));
        return roots;
    }
    Quad r1 = (Quad(-B) + sq) / twoA;
    Quad r2 = (Quad(-B) - sq) / twoA;
    std::vector<std::string> ll;
    if (sq.isRational()) {
        ll.push_back(x + subscriptNum(1) + " = (" + fmtRat(-B) + " + " + fmtRat(sq.a) + ") / " + fmtRat(Rational(2) * A) + " = " + r1.str());
        ll.push_back(x + subscriptNum(2) + " = (" + fmtRat(-B) + " " + MINUS + " " + fmtRat(sq.a) + ") / " + fmtRat(Rational(2) * A) + " = " + r2.str());
    } else {
        ll.push_back(x + " = " + (r1.str().size() > 0 ? "(" + std::string("") : "") .substr(0, 0) + x + subscriptNum(1) + " = " + r1.str());
        ll.back() = x + subscriptNum(1) + " = " + r1.str();
        ll.push_back(x + subscriptNum(2) + " = " + r2.str());
        if (D.sign() > 0) {
            ll.push_back(x + subscriptNum(1) + " \xE2\x89\x88 " + fmtDouble(r1.re(), 6) + ",   " + x + subscriptNum(2) + " \xE2\x89\x88 " + fmtDouble(r2.re(), 6));
        } else if (sq.m != -1) {
            auto cplx = [](const Quad& q) {
                double re = q.re(), im = q.im();
                return fmtDouble(re, 6) + (im < 0 ? " \xE2\x88\x92 " : " + ") + fmtDouble(std::fabs(im), 6) + "i";
            };
            ll.push_back(x + subscriptNum(1) + " \xE2\x89\x88 " + cplx(r1) + ",   " + x + subscriptNum(2) + " \xE2\x89\x88 " + cplx(r2));
        }
    }
    c.step("Calculate both solutions", D.sign() > 0 ? "Evaluate with + and with \xE2\x88\x92 to get the two solutions." : "The solutions are complex conjugates.", ll);
    roots.push_back(Cand::fromQuad(r1));
    roots.push_back(Cand::fromQuad(r2));
    return roots;
}

static std::vector<Cand> quadCompleting(Ctx& c, int64_t a, int64_t b, int64_t cc) {
    const std::string x = c.var;
    std::vector<Cand> roots;
    Rational A(a), B(b), C(cc);
    Rational p = B / A, q = C / A;
    if (a != 1)
        c.step("Divide by the leading coefficient", "Divide every term by a = " + fmtInt(a) + " so that the " + x + superscript(2) + "-coefficient is 1.",
               {eqLine(Poly::fromCoeffs({C / A, B / A, Rational(1)}).str(x), "0")});
    c.step("Move the constant to the right side", "Subtract " + fmtRat(q) + " from both sides." + std::string(q.sign() < 0 ? "" : ""),
           {eqLine(Poly::fromCoeffs({Rational(0), p, Rational(1)}).str(x), fmtRat(-q))});
    Rational h = p / Rational(2);
    Rational rhs = -q + h * h;
    c.step("Complete the square", "Add (b/2)\xC2\xB2 = " + parenIfNeg(h) + superscript(2) + " = " + fmtRat(h * h) + " to both sides.",
           {eqLine(Poly::fromCoeffs({h * h, p, Rational(1)}).str(x), fmtRat(-q) + " + " + fmtRat(h * h)),
            eqLine(Poly::fromCoeffs({h, Rational(1)}).str(x).insert(0, "(").append(")" + superscript(2)), fmtRat(rhs))});
    if (rhs.n == 0) {
        c.step("Take the square root", "The square root of 0 is 0.",
               {eqLine(Poly::fromCoeffs({h, Rational(1)}).str(x), "0"), eqLine(x, fmtRat(-h)) + "   (double root)"});
        roots.push_back(Cand::fromQuad(Quad(-h)));
        return roots;
    }
    Quad sq = Quad::sqrtOf(rhs);
    std::string pmLine = Poly::fromCoeffs({h, Rational(1)}).str(x) + " = " + PM + sq.str();
    if (sq.isRational() || sq.m < 0 || true) {
        c.step("Take the square root of both sides", rhs.sign() < 0 ? "The right side is negative, so the roots are imaginary." : "Remember both the positive and the negative square root.",
               {pmLine});
    }
    Quad r1 = Quad(-h) + sq, r2 = Quad(-h) - sq;
    c.step("Solve for " + x, "Subtract " + fmtRat(h) + " from both sides.",
           {x + " = " + fmtRat(-h) + " " + PM + " " + sq.str(), x + subscriptNum(1) + " = " + r1.str() + ",   " + x + subscriptNum(2) + " = " + r2.str()});
    roots.push_back(Cand::fromQuad(r1));
    roots.push_back(Cand::fromQuad(r2));
    return roots;
}

// Solve a x^2 + b x + c = 0 (integers) with chosen method, emitting steps.
static std::vector<Cand> quadraticCore(Ctx& c, int64_t a, int64_t b, int64_t cc, const std::string& method) {
    const std::string x = c.var;
    c.note("Identify the coefficients", "Compare with the standard form a" + x + superscript(2) + " + b" + x + " + c = 0.",
           {"a = " + fmtInt(a) + ",   b = " + fmtInt(b) + ",   c = " + fmtInt(cc)});
    Rational D = Rational(b) * Rational(b) - Rational(4) * Rational(a) * Rational(cc);
    int64_t sr = 0;
    bool factorable = D.sign() >= 0 && isPerfectSquareInt(D.n, sr);
    std::string m = method;
    if (m == "auto") {
        if (cc == 0)
            m = "factoring";
        else if (b == 0)
            m = "sqrt";
        else if (factorable)
            m = "factoring";
        else
            m = "formula";
    }
    if (m == "factoring") {
        if (cc == 0) return quadFactorOut(c, a, b);
        if (b == 0) {
            return quadSqrtMethod(c, a, cc);
        }
        std::vector<Cand> roots;
        if (factorable && quadFactoring(c, a, b, cc, roots)) return roots;
        c.note("Factoring is not possible", "This quadratic does not factor into integer brackets (its discriminant is not a perfect square), so the quadratic formula is used instead.");
        return quadFormula(c, a, b, cc);
    }
    if (m == "sqrt") return quadSqrtMethod(c, a, cc);
    if (m == "completing") return quadCompleting(c, a, b, cc);
    return quadFormula(c, a, b, cc);
}

static EqOutcome quadraticFlow(Ctx& c, Poly L, Poly R, const std::string& origL, const std::string& origR) {
    const std::string x = c.var;
    auto S = [&](const Poly& p) { return p.str(x); };
    EqOutcome out;
    c.res.availableMethods = {"Automatic", "Factoring", "Quadratic formula", "Completing the square"};
    std::string sL = S(L), sR = S(R);
    bool alreadyStandard = R.isZero() && sL == origL && (origR == "0");
    if (!alreadyStandard) {
        if ((sL != origL || sR != origR) && !origL.empty())
            c.step("Simplify both sides", "Expand brackets and combine like terms.", {eqLine(sL, sR)});
        if (!R.isZero()) {
            Poly E = L - R;
            std::string rtxt = (R.degree() <= 0 && R.coeff(0).sign() > 0) ? sR : paren(sR);
            c.step("Move everything to one side", "Subtract the right side from both sides so that the equation equals 0.",
                   {eqLine(sL + " " + MINUS + " " + rtxt, "0"), eqLine(S(E), "0")});
            L = E;
            R = Poly();
        }
    }
    // clear fractions
    int64_t lcd = 1;
    for (auto& k : L.c) lcd = ilcm(lcd, k.d);
    if (lcd != 1) {
        std::string before = S(L);
        L = L.scaled(Rational(lcd));
        c.step("Clear the fractions", "Multiply every term by the LCD, " + std::to_string(lcd) + ".",
               {eqLine(mulStr(std::to_string(lcd), before), "0"), eqLine(S(L), "0")});
    }
    // common factor
    int64_t g = L.contentGcd();
    if (g > 1) {
        std::string before = S(L);
        L = L.scaled(Rational(1, g));
        c.step("Divide out the common factor", "Every coefficient is divisible by " + std::to_string(g) + ", so divide both sides by " + std::to_string(g) + ".",
               {eqLine(before + " / " + std::to_string(g), "0 / " + std::to_string(g)), eqLine(S(L), "0")});
    }
    if (L.lead().sign() < 0) {
        std::string before = S(L);
        L = L.scaled(Rational(-1));
        c.step("Make the leading coefficient positive", "Multiply both sides by " + std::string(MINUS) + "1.",
               {eqLine(mulStr(paren(std::string(MINUS) + "1"), before), "0"), eqLine(S(L), "0")});
    }
    out.roots = quadraticCore(c, (int64_t)L.coeff(2).n, (int64_t)L.coeff(1).n, (int64_t)L.coeff(0).n, c.method);
    return out;
}

// ============================================================ higher degree
static std::string poly0(const Poly& p, const std::string& x) { return eqLine(p.str(x), "0"); }

static EqOutcome polynomialFlow(Ctx& c, Poly L, Poly R, const std::string& origL, const std::string& origR) {
    const std::string x = c.var;
    EqOutcome out;
    std::string sL = L.str(x), sR = R.str(x);
    Poly E = L - R;
    if (!R.isZero() || sL != origL) {
        if (sL != origL || sR != origR) c.step("Simplify both sides", "Expand brackets and combine like terms.", {eqLine(sL, sR)});
        if (!R.isZero())
            c.step("Move everything to one side", "Subtract the right side from both sides.", {poly0(E, x)});
    }
    Rational scale;
    Poly P = E.integerized(&scale);
    if (scale != Rational(1))
        c.step("Clear the fractions", "Multiply by the LCD, " + fmtRat(scale) + ".", {poly0(P, x)});
    int64_t g = P.contentGcd();
    if (g > 1) {
        P = P.scaled(Rational(1, g));
        c.step("Divide out the common factor", "Divide by " + std::to_string(g) + ".", {poly0(P, x)});
    }
    if (P.lead().sign() < 0) {
        P = P.scaled(Rational(-1));
        c.step("Make the leading coefficient positive", "Multiply both sides by " + std::string(MINUS) + "1.", {poly0(P, x)});
    }

    std::vector<Cand> roots;
    int zeroMult = 0;
    if (P.coeff(0).n == 0) {
        while (P.coeff(0).n == 0 && !P.isZero()) {
            P.c.erase(P.c.begin());
            zeroMult++;
        }
        std::string xk = zeroMult == 1 ? x : x + superscript(zeroMult);
        c.step("Factor out " + xk, "Every term contains " + xk + ".", {eqLine(xk + paren(P.str(x)), "0"), x + " = 0" + multiplicityNote(zeroMult) + "   or   " + P.str(x) + " = 0"});
        roots.push_back(Cand::fromQuad(Quad(0)));
    }

    // Biquadratic: a x^4 + b x^2 + c
    if (P.degree() == 4 && P.coeff(1).n == 0 && P.coeff(3).n == 0) {
        c.step("Substitute u = " + x + superscript(2), "The polynomial only contains even powers, so it is a quadratic in u = " + x + superscript(2) + ".",
               {eqLine(Poly::fromCoeffs({P.coeff(0), P.coeff(2), P.coeff(4)}).str("u"), "0")});
        std::string savedVar = c.var;
        c.var = "u";
        std::string savedPrefix = c.casePrefix;
        auto uroots = quadraticCore(c, (int64_t)P.coeff(4).n, (int64_t)P.coeff(2).n, (int64_t)P.coeff(0).n, "auto");
        c.var = savedVar;
        c.casePrefix = savedPrefix;
        std::vector<std::string> lines;
        for (auto& u : uroots) {
            lines.push_back("u = " + u.text() + "   " + IMPLIES + "   " + x + superscript(2) + " = " + u.text());
            if (u.exact && u.q.isRational()) {
                Rational uv = u.q.a;
                if (uv.n == 0) {
                    lines.push_back("   " + x + " = 0");
                    roots.push_back(Cand::fromQuad(Quad(0)));
                } else {
                    Quad s = Quad::sqrtOf(uv);
                    lines.push_back("   " + x + " = " + PM + (s.isRational() ? s.str() : "\xE2\x88\x9A" + fmtRat(uv)) + (uv.sign() < 0 ? "  (imaginary)" : "") + (s.isRational() ? std::string() : std::string(" = ") + PM + s.str()));
                    roots.push_back(Cand::fromQuad(s));
                    roots.push_back(Cand::fromQuad(-s));
                }
            } else if (u.exact && u.q.isReal()) {
                double uv = u.q.re();
                if (uv >= 0) {
                    lines.push_back("   " + x + " = " + PM + "\xE2\x88\x9A(" + u.text() + ") \xE2\x89\x88 " + PM + fmtDouble(std::sqrt(uv), 6));
                    roots.push_back(Cand::numeric(std::sqrt(uv)));
                    roots.push_back(Cand::numeric(-std::sqrt(uv)));
                } else {
                    lines.push_back("   " + x + " is imaginary (u is negative)");
                }
            } else {
                lines.push_back("   (complex u: the resulting " + x + "-values are complex)");
            }
        }
        c.step("Go back to " + x, "Replace u by " + x + superscript(2) + " and take square roots.", lines);
        out.roots = roots;
        return out;
    }

    // Rational root theorem loop
    Poly cur = P;
    int rounds = 0;
    while (cur.degree() >= 3 && rounds < 8) {
        rounds++;
        int64_t a0 = cur.coeff(0).n, an = cur.lead().n;
        auto num = divisorsOf(a0), den = divisorsOf(an);
        std::vector<Rational> cands;
        for (int64_t pn : num)
            for (int64_t qd : den) {
                if (igcd(pn, qd) != 1) continue;
                cands.push_back(Rational(pn, qd));
                cands.push_back(Rational(-pn, qd));
            }
        std::sort(cands.begin(), cands.end(), [](const Rational& p, const Rational& q) {
            double ap = std::fabs(p.toDouble()), aq = std::fabs(q.toDouble());
            if (ap != aq) return ap < aq;
            return p.toDouble() > q.toDouble();
        });
        std::vector<std::string> lines;
        {
            std::string lst;
            size_t shown = 0;
            for (auto& r : cands) {
                if (shown++ >= 16) {
                    lst += ", \xE2\x80\xA6";
                    break;
                }
                lst += (lst.empty() ? "" : ", ") + fmtRat(r);
            }
            lines.push_back("p divides " + fmtInt(a0) + ", q divides " + fmtInt(an) + "   " + IMPLIES + "   candidates " + PM + "p/q:");
            lines.push_back(lst);
        }
        std::string tests;
        bool found = false;
        Rational root;
        for (auto& r : cands) {
            Rational v = cur.eval(r);
            tests += (tests.empty() ? "" : ",  ") + x + " = " + fmtRat(r) + " " + IMPLIES + " P = " + fmtRat(v);
            if (v.n == 0) {
                found = true;
                root = r;
                break;
            }
            if (tests.size() > 400) {
                tests += ", \xE2\x80\xA6";
            }
        }
        c.step("Rational root theorem", "Any rational root p/q of " + cur.str(x) + " = 0 must have p dividing the constant term and q dividing the leading coefficient.", lines);
        if (!found) {
            c.note("Test the candidates", "None of the candidates is a root.", {tests.size() > 600 ? tests.substr(0, 600) + " \xE2\x80\xA6" : tests});
            break;
        }
        Poly lin = Poly::fromCoeffs({-root, Rational(1)});
        int mult = 0;
        Poly q;
        while (cur.degree() >= 3) {
            Poly qq, rem;
            cur.divmod(lin, qq, rem);
            if (!rem.isZero()) break;
            q = qq;
            cur = qq;
            mult++;
            if (mult == 1) break;  // divide one factor at a time for clearer steps
        }
        c.step("Found a root: " + x + " = " + fmtRat(root), "Testing the candidates in order: " + (tests.size() > 500 ? tests.substr(tests.size() - 120) : tests) + ". The remainder is 0, so (" + x + (root.sign() <= 0 ? " + " : " " + std::string(MINUS) + " ") + fmtRat(root.abs()) + ") is a factor. Dividing it out (synthetic division):",
               {eqLine(P.str(x) == cur.str(x) ? std::string() : std::string(), "").substr(0, 0) + "quotient: " + cur.str(x)});
        roots.push_back(Cand::fromQuad(Quad(root)));
    }
    if (cur.degree() == 2) {
        c.step("Solve the remaining quadratic", "What is left is a quadratic equation: " + cur.str(x) + " = 0.", {poly0(cur, x)});
        auto qr = quadraticCore(c, (int64_t)cur.coeff(2).n, (int64_t)cur.coeff(1).n, (int64_t)cur.coeff(0).n, "auto");
        for (auto& r : qr) roots.push_back(r);
    } else if (cur.degree() == 1) {
        Rational r = -cur.coeff(0) / cur.coeff(1);
        c.step("Solve the remaining linear factor", "", {eqLine(cur.str(x), "0"), eqLine(x, fmtRat(r))});
        roots.push_back(Cand::fromQuad(Quad(r)));
    } else if (cur.degree() >= 3) {
        auto rr = realRoots(cur);
        std::vector<std::string> lines;
        for (auto& r : rr) {
            lines.push_back(x + " \xE2\x89\x88 " + fmtDouble(r.v, 6));
            roots.push_back(Cand::numeric(r.v));
        }
        if (rr.empty()) lines.push_back("no real roots");
        c.note("Numerical roots", "The remaining factor " + cur.str(x) + " has degree " + std::to_string(cur.degree()) +
                                      " and no rational roots, so it cannot be factored nicely. Its real roots are approximated numerically (marked \xE2\x89\x88).",
               lines);
    }
    // dedupe
    std::vector<Cand> uniq;
    for (auto& r : roots) {
        bool dup = false;
        for (auto& u : uniq)
            if (nearlyEqual(u.v, r.v) && (u.isComplex == r.isComplex) && (!u.isComplex || nearlyEqual(u.q.im(), r.q.im()))) dup = true;
        if (!dup) uniq.push_back(r);
    }
    std::sort(uniq.begin(), uniq.end(), [](const Cand& a, const Cand& b) {
        if (a.isComplex != b.isComplex) return !a.isComplex;
        return a.v < b.v;
    });
    out.roots = uniq;
    return out;
}

// ============================================================ dispatcher
EqOutcome solvePolyEquation(Ctx& c, const Poly& L, const Poly& R, const std::string& origL, const std::string& origR) {
    Poly E = L - R;
    int d = E.degree();
    if (d <= 1) {
        c.res.typeLabel = c.res.typeLabel.empty() ? "Linear equation" : c.res.typeLabel;
        return linearFlow(c, L, R, origL, origR);
    }
    if (d == 2) return quadraticFlow(c, L, R, origL, origR);
    return polynomialFlow(c, L, R, origL, origR);
}
