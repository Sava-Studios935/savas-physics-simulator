// Inequality solving: linear (with sign flips) and polynomial/rational via sign charts.
#include "solver.h"
#include <algorithm>
#include <cmath>

static const char* MINUS = "\xE2\x88\x92";
static const char* CHECK = "\xE2\x9C\x93";
static const char* IMPLIES = "\xE2\x87\x92";

static std::string paren(const std::string& s) { return "(" + s + ")"; }
static bool multiTerm(const std::string& s) {
    return s.find(" + ") != std::string::npos || s.find(" \xE2\x88\x92 ") != std::string::npos || s.find('/') != std::string::npos ||
           s.rfind("\xE2\x88\x92", 0) == 0;
}
static std::string mulStr(const std::string& k, const std::string& s) { return k + "\xC2\xB7" + (multiTerm(s) ? paren(s) : s); }

static std::string relSym(RelOp op) { return relText(op); }

// ---------------------------------------------------------------- factored text
std::string polyStrFactored(const Poly& P, const std::string& x) {
    Poly rem;
    auto roots = extractRationalRoots(P, rem);
    Rational constant = P.lead();
    if (rem.degree() >= 1) constant = constant / rem.lead();
    else constant = P.lead();
    std::string facs;
    Rational k = P.lead() / (rem.degree() >= 1 ? rem.lead() : Rational(1));
    // build factors, absorbing denominators of roots into the constant
    for (auto& pr : roots) {
        const Rational& r = pr.first;
        int m = pr.second;
        std::string f;
        if (r.n == 0)
            f = x;
        else if (r.d == 1)
            f = "(" + x + (r.n < 0 ? " + " : " " + std::string(MINUS) + " ") + std::to_string(r.n < 0 ? -r.n : r.n) + ")";
        else {
            f = "(" + std::to_string(r.d) + x + (r.n < 0 ? " + " : " " + std::string(MINUS) + " ") + std::to_string(r.n < 0 ? -r.n : r.n) + ")";
        }
        if (r.d != 1) {
            Rational dd = Rational(r.d).pow(m);
            k = k / dd;
        }
        if (m > 1) {
            if (f[0] == '(')
                f += superscript(m);
            else
                f += superscript(m);
        }
        facs += f;
    }
    if (rem.degree() >= 1) {
        Poly r2 = rem.monic();
        // keep integer coefficients if possible
        Rational sc;
        Poly ri = rem.integerized(&sc);
        int64_t g = ri.contentGcd();
        if (g > 1) ri = ri.scaled(Rational(1, g));
        // rem = (lead/(sc/g...)) * ri ; compute scalar
        Rational ratio = rem.lead() / ri.lead();
        k = k * ratio;
        facs += "(" + ri.str(x) + ")";
        (void)r2;
    }
    std::string pre;
    if (k == Rational(1)) pre = "";
    else if (k == Rational(-1)) pre = MINUS;
    else if (k.d == 1) pre = fmtRat(k);
    else pre = "(" + fmtRat(k) + ")";
    if (facs.empty()) return fmtRat(k);
    return pre + facs;
}

// ---------------------------------------------------------------- helpers
static bool satisfies(int sign, RelOp op) {
    switch (op) {
        case RelOp::Gt: return sign > 0;
        case RelOp::Ge: return sign >= 0;
        case RelOp::Lt: return sign < 0;
        case RelOp::Le: return sign <= 0;
        default: return sign == 0;
    }
}

static std::string signWord(int s) { return s > 0 ? "positive (+)" : (s < 0 ? "negative (\xE2\x88\x92)" : "zero"); }

// ---------------------------------------------------------------- linear inequality
IntervalSet solveLinearInequality(Ctx& c, const Poly& L0, const Poly& R0, RelOp op, const std::string& origL,
                                  const std::string& origR, bool) {
    const std::string x = c.var;
    Poly L = L0, R = R0;
    auto S = [&](const Poly& p) { return p.str(x); };
    auto rel = [&]() { return relSym(op); };
    auto line = [&](const std::string& l, const std::string& r) { return l + " " + rel() + " " + r; };

    int maxd = std::max(L.degree(), R.degree());
    if (maxd > 1) {
        std::string cancelled;
        std::string sL0 = S(L), sR0 = S(R);
        for (int k = maxd; k >= 2; k--) {
            if (L.coeff(k).n == 0 && R.coeff(k).n == 0) continue;
            std::vector<Rational> v(k + 1, Rational(0));
            v[k] = Rational(1);
            cancelled += (cancelled.empty() ? "" : ", ") + Poly::fromCoeffs(v).str(x);
            std::vector<Rational> cl = L.c, cr = R.c;
            cl.resize(std::max<size_t>(cl.size(), k + 1), Rational(0));
            cr.resize(std::max<size_t>(cr.size(), k + 1), Rational(0));
            cl[k] = Rational(0);
            cr[k] = Rational(0);
            L = Poly::fromCoeffs(cl);
            R = Poly::fromCoeffs(cr);
        }
        c.step("Cancel the matching terms", "The terms with " + cancelled + " are identical on both sides, so subtracting them from both sides leaves a linear inequality.",
               {line(sL0, sR0), line(S(L), S(R))});
    }
    {
        std::string sL = S(L), sR = S(R);
        if (!origL.empty() && (sL != origL || sR != origR) && maxd <= 1)
            c.step("Simplify both sides", "Expand any brackets and combine like terms on each side.", {line(sL, sR)});
    }
    {
        int64_t lcd = 1;
        for (auto& k : L.c) lcd = ilcm(lcd, k.d);
        for (auto& k : R.c) lcd = ilcm(lcd, k.d);
        if (lcd != 1) {
            std::string sL = S(L), sR = S(R), k = std::to_string(lcd);
            L = L.scaled(Rational(lcd));
            R = R.scaled(Rational(lcd));
            c.step("Clear the fractions",
                   "The least common denominator is " + k + ". Multiplying both sides by a positive number keeps the inequality sign.",
                   {line(mulStr(k, sL), mulStr(k, sR)), line(S(L), S(R))});
        }
    }
    Rational aL = L.coeff(1), bL = L.coeff(0), aR = R.coeff(1), bR = R.coeff(0);
    auto truth = [&](const Rational& l, const Rational& r) {
        int cmp = l < r ? -1 : (l > r ? 1 : 0);
        return satisfies(cmp, op);
    };
    if (aL.n == 0 && aR.n == 0) {
        c.step("Compare the two numbers", "Neither side contains " + x + ".", {line(fmtRat(bL), fmtRat(bR))});
        bool t = truth(bL, bR);
        c.note("Result", t ? "The statement is true for every value of " + x + ", so all real numbers are solutions."
                           : "The statement is false, so there is no solution.");
        return t ? IntervalSet::all() : IntervalSet::empty();
    }
    if (aL.n == 0 && aR.n != 0) {
        std::swap(L, R);
        op = swapRel(op);
        c.step("Put the variable on the left", "Swap the sides. When the sides of an inequality are swapped, the inequality sign is reversed.", {line(S(L), S(R))});
        std::swap(aL, aR);
        std::swap(bL, bR);
    }
    if (aR.n != 0) {
        std::string term = Poly::fromCoeffs({Rational(0), aR.abs()}).str(x);
        std::string sL = S(L), sR = S(R);
        bool sub = aR.sign() > 0;
        std::string o = sub ? " " + std::string(MINUS) + " " : " + ";
        Poly shift = Poly::fromCoeffs({Rational(0), aR});
        L = L - shift;
        R = R - shift;
        c.step("Collect the " + x + "-terms on the left", std::string(sub ? "Subtract " : "Add ") + term + (sub ? " from" : " to") + " both sides (this does not change the inequality sign).",
               {line(sL + o + term, sR + o + term), line(S(L), S(R))});
        aL = L.coeff(1);
        bL = L.coeff(0);
        bR = R.coeff(0);
        if (aL.n == 0) {
            c.step("The variable cancels", "All " + x + "-terms disappeared.", {line(fmtRat(bL), fmtRat(bR))});
            bool t = truth(bL, bR);
            c.note("Result", t ? "The statement is always true, so all real numbers are solutions." : "The statement is false, so there is no solution.");
            return t ? IntervalSet::all() : IntervalSet::empty();
        }
    }
    if (bL.n != 0) {
        std::string sL = S(L), sR = S(R);
        bool sub = bL.sign() > 0;
        std::string amt = fmtRat(bL.abs());
        std::string o = sub ? " " + std::string(MINUS) + " " : " + ";
        L = L - Poly(bL);
        R = R - Poly(bL);
        c.step("Isolate the term with " + x, std::string(sub ? "Subtract " : "Add ") + amt + (sub ? " from" : " to") + " both sides (the sign stays the same).",
               {line(sL + o + amt, sR + o + amt), line(S(L), S(R))});
    }
    Rational a = L.coeff(1), rhs = R.coeff(0);
    Rational val = rhs / a;
    if (a != Rational(1)) {
        std::string sL = S(L), sR = S(R);
        if (a.sign() < 0) {
            RelOp nop = flipRel(op);
            std::string d = a == Rational(-1) ? paren(std::string(MINUS) + "1") : paren(fmtRat(a));
            c.step("Divide by a negative number: reverse the sign",
                   "Dividing (or multiplying) both sides of an inequality by a NEGATIVE number reverses the inequality sign: " + relSym(op) + " becomes " + relSym(nop) + ".",
                   {line(sL + "/" + d, (multiTerm(sR) ? paren(sR) : sR) + "/" + d).replace(0, 0, "") , x + " " + relSym(nop) + " " + fmtRat(val)});
            // fix the first line: it should show the reversed sign after dividing
            c.res.steps.back().lines[0] = sL + "/" + d + " " + relSym(nop) + " " + (multiTerm(sR) ? paren(sR) : sR) + "/" + d;
            op = nop;
        } else {
            c.step("Solve for " + x, "Divide both sides by " + fmtRat(a) + " (a positive number, so the sign stays the same).",
                   {line(sL + "/" + fmtRat(a), (multiTerm(sR) ? paren(sR) : sR) + "/" + fmtRat(a)), x + " " + relSym(op) + " " + fmtRat(val)});
        }
    }
    double v = val.toDouble();
    std::string txt = fmtRat(val);
    switch (op) {
        case RelOp::Lt: return IntervalSet::make(-INFINITY, false, v, false, "", txt);
        case RelOp::Le: return IntervalSet::make(-INFINITY, false, v, true, "", txt);
        case RelOp::Gt: return IntervalSet::make(v, false, INFINITY, false, txt, "");
        case RelOp::Ge: return IntervalSet::make(v, true, INFINITY, false, txt, "");
        default: return IntervalSet::empty();
    }
}

// ---------------------------------------------------------------- sign chart
IntervalSet solveSignChart(Ctx& c, const Poly& N, const Poly& D, RelOp op, const std::vector<RealRoot>& excluded) {
    const std::string x = c.var;
    bool rational = D.degree() >= 1 || !excluded.empty();
    std::string fname = rational ? "f(" + x + ")" : "P(" + x + ")";
    std::string expr = rational ? "(" + N.str(x) + ") / (" + D.str(x) + ")" : N.str(x);
    c.step("Write the inequality as a sign question",
           "We need to know where " + fname + " is " + (op == RelOp::Gt ? "positive" : op == RelOp::Ge ? "positive or zero" : op == RelOp::Lt ? "negative" : "negative or zero") + ".",
           {fname + " = " + expr, fname + " " + relSym(op) + " 0"});

    std::vector<RealRoot> nroots = N.isZero() ? std::vector<RealRoot>() : realRoots(N);
    // describe the roots
    std::vector<std::string> lines;
    if (N.degree() >= 1) {
        std::string fac = polyStrFactored(N, x);
        bool allRational = true;
        for (auto& r : nroots)
            if (!r.exact || !r.q.isRational()) allRational = false;
        if (allRational && fac.find('(') != std::string::npos && fac != "(" + N.str(x) + ")") lines.push_back((rational ? "numerator: " : "") + N.str(x) + " = " + fac);
        if (nroots.empty())
            lines.push_back((rational ? "numerator " : "") + N.str(x) + " = 0 has no real solutions");
        else {
            std::string l = (rational ? "numerator = 0  " : N.str(x) + " = 0  ") + std::string(IMPLIES) + "  ";
            for (size_t i = 0; i < nroots.size(); i++) l += (i ? ",  " : "") + x + " = " + nroots[i].text() + (nroots[i].exact || true ? "" : "");
            lines.push_back(l);
            bool anyApprox = false;
            for (auto& r : nroots)
                if (!r.exact) anyApprox = true;
            if (anyApprox) lines.push_back("(irrational roots shown as decimals)");
        }
    } else if (N.degree() == 0) {
        lines.push_back("The numerator is the constant " + fmtRat(N.coeff(0)) + ", so it never changes sign.");
    }
    if (!excluded.empty()) {
        std::string l = "denominator = 0  " + std::string(IMPLIES) + "  ";
        for (size_t i = 0; i < excluded.size(); i++) l += (i ? ",  " : "") + x + " \xE2\x89\xA0 " + excluded[i].text();
        lines.push_back(l + "   (these values are never allowed)");
    }
    c.step("Find the critical points", rational ? "The sign of " + fname + " can only change at a zero of the numerator or at a zero of the denominator." : "The sign of " + fname + " can only change at its zeros, so find them first.", lines);

    // collect critical points
    struct Crit {
        double v;
        std::string text;
        bool excluded;
    };
    std::vector<Crit> crit;
    for (auto& r : nroots) crit.push_back({r.v, r.text(), false});
    for (auto& r : excluded) {
        bool merged = false;
        for (auto& cr : crit)
            if (nearlyEqual(cr.v, r.v)) {
                cr.excluded = true;
                merged = true;
            }
        if (!merged) crit.push_back({r.v, r.text(), true});
    }
    std::sort(crit.begin(), crit.end(), [](const Crit& a, const Crit& b) { return a.v < b.v; });
    // dedupe
    std::vector<Crit> uc;
    for (auto& cr : crit) {
        if (!uc.empty() && nearlyEqual(uc.back().v, cr.v)) {
            uc.back().excluded = uc.back().excluded || cr.excluded;
            continue;
        }
        uc.push_back(cr);
    }
    crit = uc;

    // intervals and test points
    struct Seg {
        double lo, hi;
        std::string loT, hiT;
        Rational test;
        int sign;
        std::string detail;
    };
    std::vector<Seg> segs;
    for (size_t i = 0; i <= crit.size(); i++) {
        Seg s;
        s.lo = i == 0 ? -INFINITY : crit[i - 1].v;
        s.hi = i == crit.size() ? INFINITY : crit[i].v;
        s.loT = i == 0 ? "" : crit[i - 1].text;
        s.hiT = i == crit.size() ? "" : crit[i].text;
        if (std::isinf(s.lo) && std::isinf(s.hi))
            s.test = Rational(0);
        else if (std::isinf(s.lo))
            s.test = Rational((int64_t)std::floor(s.hi) - 1);
        else if (std::isinf(s.hi))
            s.test = Rational((int64_t)std::ceil(s.lo) + 1);
        else
            s.test = simplestRationalBetween(s.lo, s.hi);
        Rational nv = N.eval(s.test), dv = D.eval(s.test);
        s.sign = nv.sign() * dv.sign();
        if (rational)
            s.detail = x + " = " + fmtRat(s.test) + ":  numerator = " + fmtRat(nv) + ",  denominator = " + fmtRat(dv) + "  " + std::string(IMPLIES) + "  " + fname + " is " + signWord(s.sign);
        else
            s.detail = x + " = " + fmtRat(s.test) + ":  P(" + fmtRat(s.test) + ") = " + fmtRat(nv) + "  " + std::string(IMPLIES) + "  " + signWord(s.sign);
        segs.push_back(s);
    }
    {
        std::vector<std::string> l2;
        for (auto& s : segs) {
            std::string iv = "(" + boundText(s.lo, s.loT) + ", " + boundText(s.hi, s.hiT) + ")";
            l2.push_back(iv + "   test " + s.detail);
        }
        c.step("Test one value in each interval",
               crit.empty() ? "There are no critical points, so the sign is the same everywhere. Test any number."
                            : "The critical points split the number line into intervals; " + fname + " has a constant sign on each one. Pick any value inside each interval and find the sign.",
               l2);
    }
    // choose
    IntervalSet result;
    std::vector<std::string> chosen;
    for (auto& s : segs) {
        bool ok = satisfies(s.sign, op);
        std::string iv = "(" + boundText(s.lo, s.loT) + ", " + boundText(s.hi, s.hiT) + ")";
        chosen.push_back(iv + ":  " + fname + " is " + signWord(s.sign) + "  " + (ok ? std::string(CHECK) + " included" : "\xE2\x9C\x97 not included"));
        if (ok) result = result.unite(IntervalSet::make(s.lo, false, s.hi, false, s.loT, s.hiT));
    }
    bool nonStrict = (op == RelOp::Ge || op == RelOp::Le);
    std::string endpointText;
    if (nonStrict) {
        std::vector<std::string> pts;
        for (auto& cr : crit) {
            if (cr.excluded) continue;
            result = result.unite(IntervalSet::point(cr.v, cr.text));
            pts.push_back(cr.text);
        }
        if (!pts.empty())
            chosen.push_back("Because the sign is " + relSym(op) + " (equality allowed), the zeros " + (rational ? "of the numerator " : "") + "are solutions too (closed brackets)" + (rational ? " \xE2\x80\x94 except values that make a denominator 0." : "."));
    } else if (!crit.empty()) {
        chosen.push_back("Because the sign is " + relSym(op) + " (strict), the critical points themselves are NOT solutions (open brackets).");
    }
    for (auto& cr : crit)
        if (cr.excluded) {
            // make sure excluded points are removed
            result = result.removePoint(cr.v);
        }
    c.step("Choose the intervals that satisfy the inequality", "", chosen);
    return result;
}
