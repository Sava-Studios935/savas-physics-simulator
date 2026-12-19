// Problem classification, dispatch, final answers, verification of inequalities.
#include "solver.h"
#include <algorithm>
#include <cmath>
#include <set>

static const char* MINUS = "\xE2\x88\x92";
static const char* CHECK = "\xE2\x9C\x93";

static std::string paren(const std::string& s) { return "(" + s + ")"; }
static std::string relSym(RelOp op) { return relText(op); }

std::string SolveResult::plainText() const {
    std::string out;
    if (!ok) return "Error: " + error;
    out += "Problem: " + original + "\n";
    out += "Type: " + typeLabel + "\n\n";
    int n = 0;
    for (auto& s : steps) {
        if (s.kind == MathStep::Check)
            out += "Verification\n";
        else
            out += "Step " + std::to_string(++n) + ": " + s.title + "\n";
        if (!s.text.empty()) out += "  " + s.text + "\n";
        for (auto& l : s.lines) out += "    " + l + "\n";
        out += "\n";
    }
    out += "Final answer\n";
    for (auto& l : answerLines) out += "  " + l + "\n";
    return out;
}

std::string supportedProblemsText() {
    return "Equations: linear (also with brackets and fractions), quadratic (factoring, quadratic formula, completing the square, "
           "complex roots), polynomials of higher degree (rational roots, biquadratic), rational equations (domain checked), "
           "absolute value, one square root, exponential / logarithmic (simple forms).\n"
           "Inequalities: linear (with sign reversal), quadratic, polynomial and rational (sign chart), absolute value.\n"
           "Systems: linear systems with any number of unknowns, separated by ';' or new lines.\n"
           "Not supported yet: trigonometric equations, several different radicals, equations that mix families.";
}

// ---------------------------------------------------------------- final answers
void finishEquation(Ctx& c, const std::vector<Cand>& accepted, bool all, bool none) {
    SolveResult& r = c.res;
    const std::string x = c.var;
    r.answerLines.clear();
    r.solutions.clear();
    if (all) {
        r.answerLines.push_back("All real numbers  (infinitely many solutions)");
        r.set = IntervalSet::all();
        r.hasSet = true;
        r.answerSummary = x + " \xE2\x88\x88 \xE2\x84\x9D (all real numbers)";
        return;
    }
    std::vector<Cand> real, cplx;
    for (auto& a : accepted) (a.isComplex ? cplx : real).push_back(a);
    if ((real.empty() && cplx.empty()) || (none && accepted.empty())) {
        r.answerLines.push_back("No solution");
        r.set = IntervalSet::empty();
        r.hasSet = true;
        r.answerSummary = "No solution";
        return;
    }
    IntervalSet set;
    std::string line;
    for (size_t i = 0; i < real.size(); i++) {
        line += (i ? "   or   " : "") + x + " = " + real[i].text() + (real[i].exact ? "" : " \xE2\x89\x88");
        if (!real[i].exact) {
            line.erase(line.size() - std::string(" \xE2\x89\x88").size());
            line += " \xE2\x89\x88";
        }
        set = set.unite(IntervalSet::point(real[i].v, real[i].exact ? real[i].text() : ""));
        r.solutions.push_back(real[i].v);
    }
    // For approximate values show the decimal in the line
    if (!real.empty()) {
        // rebuild nicer line
        line.clear();
        for (size_t i = 0; i < real.size(); i++) {
            if (i) line += "   or   ";
            line += x + (real[i].exact ? " = " + real[i].text() : " \xE2\x89\x88 " + real[i].text());
        }
        r.answerLines.push_back(line);
        // decimal approximations for exact irrationals
        std::string dec;
        bool any = false;
        for (size_t i = 0; i < real.size(); i++) {
            if ((real[i].exact && !real[i].q.isRational()) || !real[i].sym.empty()) any = true;
            dec += (i ? ",   " : "") + x + " \xE2\x89\x88 " + fmtDouble(real[i].v, 6);
        }
        if (any) r.answerLines.push_back(dec);
    }
    if (!cplx.empty()) {
        std::string cl;
        for (size_t i = 0; i < cplx.size(); i++) cl += (i ? "   or   " : "") + x + " = " + cplx[i].text();
        r.answerLines.push_back((real.empty() ? "No real solutions. Complex solutions:  " : "Complex solutions:  ") + cl);
        std::string dec;
        bool needApprox = false;
        for (size_t i = 0; i < cplx.size(); i++) {
            if (cplx[i].q.m != -1) needApprox = true;
            double re = cplx[i].q.re(), im = cplx[i].q.im();
            dec += (i ? ",   " : "") + fmtDouble(re, 6) + (im < 0 ? " \xE2\x88\x92 " : " + ") + fmtDouble(std::fabs(im), 6) + "i";
        }
        if (needApprox) r.answerLines.push_back("\xE2\x89\x88  " + dec);
    }
    if (!real.empty()) {
        set.normalize();
        r.set = set;
        r.hasSet = true;
        r.answerLines.push_back("Solution set: {" + [&] {
            std::string s;
            for (size_t i = 0; i < real.size(); i++) s += (i ? ", " : "") + real[i].text();
            return s;
        }() + "}");
    } else {
        r.set = IntervalSet::empty();
        r.hasSet = true;
    }
    std::string sum;
    for (auto& l : r.answerLines) sum += (sum.empty() ? "" : "; ") + l;
    r.answerSummary = sum;
}

void finishInequality(Ctx& c, const IntervalSet& set) {
    SolveResult& r = c.res;
    r.isInequality = true;
    r.hasSet = true;
    r.set = set;
    r.answerLines.clear();
    if (set.isEmpty()) {
        r.answerLines.push_back("No solution");
        r.answerLines.push_back("Interval notation: \xE2\x88\x85 (empty set)");
        r.answerSummary = "No solution";
        return;
    }
    r.answerLines.push_back(set.inequalityNotation(c.var));
    r.answerLines.push_back("Interval notation: " + set.intervalNotation());
    r.answerSummary = set.inequalityNotation(c.var) + "   " + set.intervalNotation();
}

// ---------------------------------------------------------------- inequality verification
void verifyInequality(Ctx& c, const NodeP& lhs, const NodeP& rhs, RelOp op, const IntervalSet& set,
                      const std::vector<RealRoot>& excluded) {
    std::vector<Rational> pts;
    std::vector<std::string> tags;
    auto interior = [&](const Interval& p) -> Rational {
        if (std::isinf(p.lo) && std::isinf(p.hi)) return Rational(0);
        if (std::isinf(p.lo)) return Rational((int64_t)std::floor(p.hi) - 1);
        if (std::isinf(p.hi)) return Rational((int64_t)std::ceil(p.lo) + 1);
        return simplestRationalBetween(p.lo, p.hi);
    };
    auto isExcl = [&](double v) {
        for (auto& e : excluded)
            if (nearlyEqual(e.v, v)) return true;
        return false;
    };
    IntervalSet comp = set.complement();
    int cnt = 0;
    for (auto& p : set.parts) {
        if (cnt++ >= 3) break;
        if (nearlyEqual(p.lo, p.hi)) {
            pts.push_back(Rational((int64_t)std::llround(p.lo)));
        } else
            pts.push_back(interior(p));
        tags.push_back("inside");
    }
    // endpoints that are simple rationals
    int ec = 0;
    for (auto& p : set.parts) {
        for (int side = 0; side < 2; side++) {
            double v = side == 0 ? p.lo : p.hi;
            bool closed = side == 0 ? p.loClosed : p.hiClosed;
            if (std::isinf(v) || ec >= 2) continue;
            const std::string& t = side == 0 ? p.loText : p.hiText;
            if (t.find("\xE2\x88\x9A") != std::string::npos) continue;
            // is v a simple rational?
            bool ok = false;
            Rational rv;
            for (int64_t q = 1; q <= 100 && !ok; q++) {
                double sc = v * (double)q, rr = std::round(sc);
                if (std::fabs(sc - rr) < 1e-9) {
                    ok = true;
                    rv = Rational((int64_t)rr, q);
                }
            }
            if (!ok || isExcl(v)) continue;
            pts.push_back(rv);
            tags.push_back(closed ? "endpoint, included" : "endpoint, not included");
            ec++;
        }
    }
    cnt = 0;
    for (auto& p : comp.parts) {
        if (cnt++ >= 2) break;
        Rational r = nearlyEqual(p.lo, p.hi) ? Rational((int64_t)std::llround(p.lo)) : interior(p);
        pts.push_back(r);
        tags.push_back("outside");
    }
    std::vector<std::string> lines;
    bool allGood = true;
    for (size_t i = 0; i < pts.size(); i++) {
        const Rational& t = pts[i];
        std::string vtxt = fmtRat(t);
        bool atomic = t.sign() >= 0 && t.d == 1;
        Subst s{c.var, vtxt, atomic};
        bool truth = false, evaluated = false;
        std::string lv, rv;
        try {
            Quad a = evalExact(lhs, c.var, Quad(t)), b = evalExact(rhs, c.var, Quad(t));
            if (a.isReal() && b.isReal()) {
                Quad d = a - b;
                int sg = d.sign();
                truth = (op == RelOp::Gt && sg > 0) || (op == RelOp::Ge && sg >= 0) || (op == RelOp::Lt && sg < 0) || (op == RelOp::Le && sg <= 0);
                lv = a.str();
                rv = b.str();
                evaluated = true;
            }
        } catch (MathError&) {
        }
        if (!evaluated) {
            std::map<std::string, double> vars{{c.var, t.toDouble()}};
            double a = evalNode(lhs, vars), b = evalNode(rhs, vars);
            if (std::isnan(a) || std::isnan(b) || std::isinf(a) || std::isinf(b)) {
                bool exp = set.contains(t.toDouble());
                lines.push_back(c.var + " = " + vtxt + "  (" + tags[i] + "):  the expression is not defined here, so it is not a solution  " + (exp ? "\xE2\x9A\xA0 mismatch" : CHECK));
                continue;
            }
            truth = (op == RelOp::Gt && a > b) || (op == RelOp::Ge && a >= b) || (op == RelOp::Lt && a < b) || (op == RelOp::Le && a <= b);
            lv = "\xE2\x89\x88" + fmtDouble(a, 6);
            rv = "\xE2\x89\x88" + fmtDouble(b, 6);
        }
        bool expected = set.contains(t.toDouble());
        bool good = (truth == expected);
        if (!good) allGood = false;
        lines.push_back(c.var + " = " + vtxt + "  (" + tags[i] + "):  " + lv + " " + relSym(op) + " " + rv + "  is " + (truth ? "TRUE " : "FALSE ") +
                        (good ? CHECK : "\xE2\x9A\xA0 mismatch"));
    }
    (void)allGood;
    MathStep st;
    st.title = "Verification";
    st.text = "Test sample values in the ORIGINAL inequality: values inside the solution set must make it true, values outside must make it false.";
    st.lines = lines;
    st.kind = MathStep::Check;
    c.res.steps.push_back(st);
}

// ---------------------------------------------------------------- feature scan
namespace {
struct Features {
    bool abs = false, sqrt = false, expo = false, logf = false, trig = false, other = false, varExp = false, fracPow = false, consts = false;
};

bool constRational(const NodeP& n, Rational& out) {
    switch (n->op) {
        case Op::Num: out = n->num; return true;
        case Op::Neg: {
            Rational a;
            if (!constRational(n->kids[0], a)) return false;
            out = -a;
            return true;
        }
        case Op::Add:
        case Op::Sub:
        case Op::Mul:
        case Op::Div: {
            Rational a, b;
            if (!constRational(n->kids[0], a) || !constRational(n->kids[1], b)) return false;
            if (n->op == Op::Add) out = a + b;
            if (n->op == Op::Sub) out = a - b;
            if (n->op == Op::Mul) out = a * b;
            if (n->op == Op::Div) {
                if (b.n == 0) return false;
                out = a / b;
            }
            return true;
        }
        default: return false;
    }
}

void scan(const NodeP& n, const std::string& var, Features& f) {
    if (n->op == Op::Func) {
        const std::string& nm = n->name;
        if (nm == "abs") f.abs = true;
        else if (nm == "sqrt") f.sqrt = true;
        else if (nm == "exp") f.expo = true;
        else if (nm == "ln" || nm == "log" || nm == "log2" || nm == "log10") f.logf = true;
        else if (nm == "sin" || nm == "cos" || nm == "tan" || nm == "asin" || nm == "acos" || nm == "atan" || nm == "sinh" || nm == "cosh" || nm == "tanh" || nm == "cot" || nm == "sec" || nm == "csc") f.trig = true;
        else f.other = true;
    }
    if (n->op == Op::Const) f.consts = true;
    if (n->op == Op::Pow) {
        if (containsVar(n->kids[1], var)) f.varExp = true;
        else {
            Rational e;
            if (constRational(n->kids[1], e) && !e.isInt()) f.fracPow = true;
        }
    }
    for (auto& k : n->kids) scan(k, var, f);
}

// Replace x^(1/2) by sqrt(x) so the radical solver recognises it.
NodeP rewriteHalfPowers(const NodeP& n) {
    std::vector<NodeP> kids;
    bool changed = false;
    for (auto& k : n->kids) {
        NodeP nk = rewriteHalfPowers(k);
        if (nk != k) changed = true;
        kids.push_back(nk);
    }
    if (n->op == Op::Pow) {
        Rational e;
        if (constRational(kids[1], e) && e.n == 1 && e.d == 2) return mkFunc("sqrt", {kids[0]});
    }
    if (!changed) return n;
    auto m = std::make_shared<Node>(*n);
    m->kids = kids;
    return m;
}
}  // namespace

// ---------------------------------------------------------------- polynomial / rational family
static Poly asPoly(const RatFunc& f) {
    if (f.d.degree() > 0) throw MathError("Internal: unexpected denominator");
    return f.n.scaled(Rational(1) / f.d.coeff(0));
}

static std::string degreeLabel(int d, const char* what) {
    std::string w = what;
    if (d <= 1) return "Linear " + w;
    if (d == 2) return "Quadratic " + w;
    return "Polynomial " + w + " (degree " + std::to_string(d) + ")";
}

static void polynomialFamily(Ctx& c, const Statement& st) {
    const std::string x = c.var;
    std::vector<Poly> denoms;
    RatFunc fl = toRatFunc(st.lhs, x, &denoms), fr = toRatFunc(st.rhs, x, &denoms);
    bool varDen = !denoms.empty();
    std::string origL = printNode(st.lhs), origR = printNode(st.rhs);
    bool isEq = (st.op == RelOp::Eq || st.op == RelOp::Ne);
    std::vector<RealRoot> excluded = excludedRoots(denoms);

    auto restrictionStep = [&]() {
        std::vector<std::string> lines;
        for (auto& d : denoms) {
            auto rr = realRoots(d);
            std::string l = d.str(x) + " \xE2\x89\xA0 0";
            if (rr.empty())
                l += "   (this expression is never 0, so it gives no restriction)";
            else {
                l += "   " + std::string("\xE2\x87\x92") + "   ";
                for (size_t i = 0; i < rr.size(); i++) l += (i ? ",  " : "") + x + " \xE2\x89\xA0 " + rr[i].text();
            }
            lines.push_back(l);
        }
        c.step("Find the values that are not allowed", "A denominator can never be 0, so some values of " + x + " must be excluded from the start.", lines);
    };

    if (isEq) {
        std::vector<Cand> cands;
        EqOutcome o;
        if (!varDen) {
            Poly Pl = asPoly(fl), Pr = asPoly(fr);
            int d = (Pl - Pr).degree();
            c.res.typeLabel = degreeLabel(d, "equation");
            std::string t = d <= 1 ? "After simplifying, the highest power of " + x + " is 1, so this is a linear equation: the goal is to isolate " + x + "."
                          : d == 2 ? "After moving everything to one side, the highest power of " + x + " is 2, so this is a quadratic equation (a" + x + "\xC2\xB2 + b" + x + " + c = 0)."
                                   : "After moving everything to one side, the highest power of " + x + " is " + std::to_string(d) + ", so this is a polynomial equation of degree " + std::to_string(d) + ".";
            c.note("Identify the problem type", t);
            o = solvePolyEquation(c, Pl, Pr, origL, origR);
        } else {
            c.res.typeLabel = "Rational equation";
            c.note("Identify the problem type", "The variable appears in a denominator, so this is a rational equation. Restrictions on " + x + " must be tracked, and extraneous solutions removed.");
            restrictionStep();
            Poly g = Poly::gcd(fl.d, fr.d);
            Poly LCD, rem;
            (fl.d * fr.d).divmod(g, LCD, rem);
            Poly mL, mR;
            LCD.divmod(fl.d, mL, rem);
            LCD.divmod(fr.d, mR, rem);
            Poly P = fl.n * mL, Q = fr.n * mR;
            std::string sP = P.str(x), sQ = Q.str(x);
            if (LCD.degree() >= 1) {
                std::string lcdS = "(" + LCD.str(x) + ")";
                c.step("Multiply both sides by the common denominator",
                       "The least common denominator is " + LCD.str(x) + ". Multiplying both sides by it clears all denominators (allowed, because it is non-zero on the domain).",
                       {eqLine(lcdS + "\xC2\xB7(" + origL + ")", lcdS + "\xC2\xB7(" + origR + ")"), eqLine(sP, sQ)});
            } else {
                c.step("Cancel the common factors", "After cancelling common factors no denominator is left.", {eqLine(sP, sQ)});
            }
            int d = (P - Q).degree();
            std::string sub = d <= 1 ? "linear" : d == 2 ? "quadratic" : "degree " + std::to_string(d);
            c.note("Solve the resulting equation", "Without denominators this is a " + sub + " equation.");
            o = solvePolyEquation(c, P, Q, sP, sQ);
        }
        if (o.kind != EqOutcome::Roots) {
            if (varDen && o.kind == EqOutcome::All) {
                // identity but with restrictions
                IntervalSet s = IntervalSet::all();
                for (auto& e : excluded) s = s.removePoint(e.v);
                c.res.hasSet = true;
                c.res.set = s;
                c.res.answerLines = {"All real numbers except " + [&] {
                    std::string t;
                    for (size_t i = 0; i < excluded.size(); i++) t += (i ? ", " : "") + x + " = " + excluded[i].text();
                    return t;
                }()};
                c.res.answerLines.push_back("Interval notation: " + s.intervalNotation());
                c.res.answerSummary = c.res.answerLines[0];
                return;
            }
            finishEquation(c, {}, o.kind == EqOutcome::All, o.kind == EqOutcome::None);
            return;
        }
        // reject candidates in the excluded set
        std::vector<Cand> survivors;
        std::vector<std::string> rej;
        for (auto& cd : o.roots) {
            bool bad = false;
            for (auto& e : excluded)
                if (!cd.isComplex && nearlyEqual(e.v, cd.v)) bad = true;
            if (bad)
                rej.push_back(x + " = " + cd.text() + " makes a denominator 0, so it is rejected (extraneous).");
            else
                survivors.push_back(cd);
        }
        if (varDen) {
            std::vector<std::string> lines = rej;
            if (rej.empty()) lines.push_back("None of the solutions equals a restricted value.");
            c.step("Check the solutions against the restrictions", "", lines, rej.empty() ? MathStep::Note : MathStep::Warning);
        }
        auto accepted = verifyEquation(c, st.lhs, st.rhs, survivors, true);
        if (st.op == RelOp::Ne) {
            IntervalSet s = IntervalSet::all();
            for (auto& a : accepted)
                if (!a.isComplex) s = s.removePoint(a.v);
            for (auto& e : excluded) s = s.removePoint(e.v);
            finishInequality(c, s);
            return;
        }
        finishEquation(c, accepted, false, accepted.empty());
        return;
    }

    // ----- inequalities
    c.res.isInequality = true;
    if (!varDen) {
        Poly Pl = asPoly(fl), Pr = asPoly(fr);
        int d = (Pl - Pr).degree();
        c.res.typeLabel = degreeLabel(d, "inequality");
        if (d <= 1) {
            c.note("Identify the problem type", "After simplifying, the highest power of " + x + " is 1: a linear inequality. Solve it like an equation, with one important rule: multiplying or dividing by a NEGATIVE number reverses the inequality sign.");
            IntervalSet s = solveLinearInequality(c, Pl, Pr, st.op, origL, origR, true);
            verifyInequality(c, st.lhs, st.rhs, st.op, s, {});
            finishInequality(c, s);
            return;
        }
        c.note("Identify the problem type", "The highest power of " + x + " is " + std::to_string(d) + ", so this is a " + (d == 2 ? "quadratic" : "polynomial") + " inequality. Strategy: move everything to one side, find where the expression is zero, then test the sign on each interval.");
        Poly E = Pl - Pr;
        std::string sL = Pl.str(x), sR = Pr.str(x);
        if (!Pr.isZero() || sL != origL) {
            std::vector<std::string> lines;
            if (!Pr.isZero()) lines.push_back(sL + " " + MINUS + " " + (sR.find(" + ") == std::string::npos && sR.find(" \xE2\x88\x92 ") == std::string::npos && sR.rfind("\xE2\x88\x92", 0) != 0 ? sR : paren(sR)) + " " + relSym(st.op) + " 0");
            lines.push_back(E.str(x) + " " + relSym(st.op) + " 0");
            c.step("Move everything to one side", "Subtract the right side from both sides (the sign stays the same) so we can compare with 0.", lines);
        }
        Rational sc;
        Poly N = E.integerized(&sc);
        if (sc != Rational(1)) c.step("Clear the fractions", "Multiply by the positive number " + fmtRat(sc) + " (the sign does not change).", {N.str(x) + " " + relSym(st.op) + " 0"});
        int64_t g = N.contentGcd();
        if (g > 1) {
            N = N.scaled(Rational(1, g));
            c.step("Divide out the common factor", "Divide by the positive number " + std::to_string(g) + ".", {N.str(x) + " " + relSym(st.op) + " 0"});
        }
        IntervalSet s = solveSignChart(c, N, Poly(Rational(1)), st.op, {});
        verifyInequality(c, st.lhs, st.rhs, st.op, s, {});
        finishInequality(c, s);
        return;
    }
    // rational inequality
    c.res.typeLabel = "Rational inequality";
    c.note("Identify the problem type", "The variable appears in a denominator. Strategy: move everything to one side, combine into one fraction, then find where numerator and denominator change sign.");
    restrictionStep();
    Poly N = fl.n * fr.d - fr.n * fl.d;
    Poly D = fl.d * fr.d;
    {
        std::vector<std::string> lines;
        lines.push_back(origL + " " + MINUS + " " + (st.rhs->op == Op::Num ? origR : paren(origR)) + " " + relSym(st.op) + " 0");
        lines.push_back("(" + N.str(x) + ") / (" + D.str(x) + ") " + relSym(st.op) + " 0");
        c.step("Combine into a single fraction", "Subtract the right side, then put everything over a common denominator.", lines);
    }
    IntervalSet s = solveSignChart(c, N, D, st.op, excluded);
    verifyInequality(c, st.lhs, st.rhs, st.op, s, excluded);
    finishInequality(c, s);
}

// Polynomial inequality L(x) op R(x) with steps (used inside case analyses by the special solvers).
IntervalSet solvePolyInequality(Ctx& c, const Poly& Pl, const Poly& Pr, RelOp op, const std::string& origL, const std::string& origR) {
    const std::string x = c.var;
    int d = (Pl - Pr).degree();
    if (d <= 1) return solveLinearInequality(c, Pl, Pr, op, origL, origR, false);
    Poly E = Pl - Pr;
    std::string sL = Pl.str(x), sR = Pr.str(x);
    if (!Pr.isZero()) {
        std::vector<std::string> lines;
        lines.push_back(sL + " " + MINUS + " " + (sR.find(" + ") == std::string::npos && sR.find(" \xE2\x88\x92 ") == std::string::npos && sR.rfind("\xE2\x88\x92", 0) != 0 ? sR : paren(sR)) + " " + relSym(op) + " 0");
        lines.push_back(E.str(x) + " " + relSym(op) + " 0");
        c.step("Move everything to one side", "Subtract the right side from both sides so we can compare with 0.", lines);
    }
    Rational sc;
    Poly N = E.integerized(&sc);
    if (sc != Rational(1)) c.step("Clear the fractions", "Multiply by the positive number " + fmtRat(sc) + " (the sign does not change).", {N.str(x) + " " + relSym(op) + " 0"});
    int64_t g = N.contentGcd();
    if (g > 1) {
        N = N.scaled(Rational(1, g));
        c.step("Divide out the common factor", "Divide by the positive number " + std::to_string(g) + ".", {N.str(x) + " " + relSym(op) + " 0"});
    }
    return solveSignChart(c, N, Poly(Rational(1)), op, {});
}

// ---------------------------------------------------------------- numbers only
static void numericStatement(Ctx& c, const Statement& st) {
    c.res.typeLabel = "Numerical statement";
    std::string lv, rv;
    int cmp = 0;
    try {
        Quad a = evalExact(st.lhs, "", Quad(0)), b = evalExact(st.rhs, "", Quad(0));
        lv = a.str();
        rv = b.str();
        cmp = (a - b).sign();
    } catch (MathError&) {
        std::map<std::string, double> v;
        double a = evalNode(st.lhs, v), b = evalNode(st.rhs, v);
        lv = fmtDouble(a, 8);
        rv = fmtDouble(b, 8);
        cmp = std::fabs(a - b) < 1e-12 ? 0 : (a < b ? -1 : 1);
    }
    bool t = (st.op == RelOp::Eq && cmp == 0) || (st.op == RelOp::Ne && cmp != 0) || (st.op == RelOp::Lt && cmp < 0) ||
             (st.op == RelOp::Le && cmp <= 0) || (st.op == RelOp::Gt && cmp > 0) || (st.op == RelOp::Ge && cmp >= 0);
    c.note("Identify the problem type", "There is no variable, so this is simply a statement that is either true or false.");
    c.step("Evaluate both sides", "", {"left side = " + lv, "right side = " + rv, lv + " " + relSym(st.op) + " " + rv + "   is   " + (t ? "TRUE" : "FALSE")});
    c.res.answerLines = {t ? "True" : "False"};
    c.res.answerSummary = c.res.answerLines[0];
}

// ---------------------------------------------------------------- plain calculator: "6 + 4", "sqrt(16)*3"
static void calculator(Ctx& c, const Statement& st) {
    c.res.typeLabel = "Calculation";
    std::string shown = printNode(st.lhs), exact, approx;
    double d = 0;
    bool haveExact = false;
    try {
        Quad a = evalExact(st.lhs, "", Quad(0));
        exact = a.str();
        haveExact = true;
    } catch (MathError&) {
    }
    {
        std::map<std::string, double> none;
        d = evalNode(st.lhs, none);
        approx = fmtDouble(d, 10);
    }
    if (!std::isfinite(d)) throw MathError("The result is not a finite number (division by zero or an undefined operation).");
    c.res.original = shown;
    c.step("Expression", "", {shown});
    std::vector<std::string> lines;
    std::string value = haveExact ? exact : approx;
    if (!(haveExact && exact == shown && exact != approx)) lines.push_back(shown + " = " + value);
    if (haveExact && exact != approx) lines.push_back(shown + " " + std::string("\xE2\x89\x88") + " " + approx);
    c.step("Evaluate", "Follow the order of operations: brackets, powers and roots, then multiplication and division, then addition and subtraction.", lines);
    c.res.answerLines = lines;
    c.res.answerSummary = lines[0];
}

// ---------------------------------------------------------------- entry point
static void solveImpl(Ctx& c, const std::string& input, const SolveOptions& opt) {
    auto stmts = splitStatements(input);
    if (stmts.empty()) throw MathError("Type an equation or inequality, for example   x + 2 = 8   or   x^2 - 5x + 6 >= 0");
    if (stmts.size() > 1) {
        c.res.typeLabel = "System of linear equations";
        if (!solveSystem(c, stmts)) throw MathError("This system is not supported");
        return;
    }
    Statement st = parseStatement(stmts[0]);
    bool implicitZero = false;
    if (!st.hasRelation) {
        std::set<std::string> v0;
        collectVars(st.lhs, v0);
        if (v0.empty()) {
            st.lhs = rewriteHalfPowers(st.lhs);
            calculator(c, st);
            c.res.ok = true;
            return;
        }
    }
    if (!st.hasRelation) {
        st.hasRelation = true;
        st.op = RelOp::Eq;
        st.rhs = mkNum(Rational(0), "0");
        implicitZero = true;
    }
    st.lhs = rewriteHalfPowers(st.lhs);
    st.rhs = rewriteHalfPowers(st.rhs);

    c.res.original = printNode(st.lhs) + " " + relSym(st.op) + " " + printNode(st.rhs);
    std::set<std::string> vars;
    collectVars(st.lhs, vars);
    collectVars(st.rhs, vars);
    bool isIneq = !(st.op == RelOp::Eq);
    c.step(isIneq ? "Original inequality" : "Original equation",
           implicitZero ? "No comparison symbol was given, so the expression is treated as '= 0' (its zeros are found)." : "", {c.res.original});

    if (vars.empty()) {
        numericStatement(c, st);
        c.res.ok = true;
        return;
    }
    if (vars.size() > 1) {
        std::string list;
        for (auto& v : vars) list += (list.empty() ? "" : ", ") + v;
        if (st.op == RelOp::Eq && !implicitZero) {
            // one linear equation in several unknowns: treat as an (underdetermined) system
            c.res.steps.clear();
            try {
                c.res.typeLabel = "System of linear equations";
                solveSystem(c, {stmts[0]});
                c.res.ok = true;
                return;
            } catch (MathError&) {
                c.res.steps.clear();
                c.res.typeLabel.clear();
            }
        }
        throw MathError("The input contains several variables (" + list + "). Enter one equation per unknown separated by ';' (for a system), or replace all but one variable by numbers.");
    }
    c.var = *vars.begin();
    if (opt.method == "factoring" || opt.method == "formula" || opt.method == "completing") c.method = opt.method;
    else c.method = "auto";
    c.res.var = c.var;

    Features f;
    scan(st.lhs, c.var, f);
    scan(st.rhs, c.var, f);
    if (f.trig) throw MathError("Trigonometric equations are not supported yet. Use the Grapher to see where the two sides intersect.");
    if (f.other) throw MathError("This function (floor, ceil, min, max, ...) is not supported by the solver. Use the Grapher to explore it.");
    if (f.fracPow) throw MathError("Fractional exponents other than 1/2 (square root) are not supported yet.");
    int families = (f.abs ? 1 : 0) + (f.sqrt ? 1 : 0) + ((f.expo || f.logf || f.varExp) ? 1 : 0);
    if (families > 1) throw MathError("Equations that combine absolute values, radicals and exponentials/logarithms are not supported yet.");

    bool handled = false;
    if (f.abs) handled = solveAbsolute(c, st);
    else if (f.sqrt) handled = solveRadical(c, st);
    else if (f.expo || f.logf || f.varExp) handled = solveExpLog(c, st);
    else {
        polynomialFamily(c, st);
        handled = true;
    }
    if (!handled) throw MathError("Could not interpret this problem. See the list of supported problem types.");
    c.res.ok = true;
    c.res.plot.valid = true;
    c.res.plot.lhs = printNode(st.lhs);
    c.res.plot.rhs = printNode(st.rhs);
    c.res.plot.op = st.op;
    c.res.plot.var = c.var;
}

SolveResult solveProblem(const std::string& input, const SolveOptions& opt) {
    Ctx c;
    try {
        solveImpl(c, input, opt);
        c.res.ok = true;
    } catch (MathError& e) {
        c.res.ok = false;
        c.res.error = e.what();
    } catch (std::exception& e) {
        c.res.ok = false;
        c.res.error = std::string("Unexpected error: ") + e.what();
    }
    return c.res;
}
