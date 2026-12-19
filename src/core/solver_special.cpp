// Absolute value, radical and linear-system solvers (with step-by-step explanations).
#include "solver.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace {
const char* MINUS = "\xE2\x88\x92";
const char* CHECK = "\xE2\x9C\x93";
const char* CROSS = "\xE2\x9C\x97";
const char* SQRT = "\xE2\x88\x9A";

std::string paren(const std::string& s) { return "(" + s + ")"; }

Poly toPoly(const NodeP& n, const std::string& var) {
    std::vector<Poly> dn;
    RatFunc f = toRatFunc(n, var, &dn);
    if (!dn.empty() || f.d.degree() > 0)
        throw MathError("Variable denominators combined with this kind of expression are not supported yet.");
    return f.n.scaled(Rational(1) / f.d.coeff(0));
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

void addUnique(std::vector<Cand>& v, const Cand& c) {
    for (auto& e : v)
        if (nearlyEqual(e.v, c.v)) return;
    v.push_back(c);
}

// ============================================================ absolute value
void collectAbs(const NodeP& n, std::vector<NodeP>& out, std::set<std::string>& seen) {
    if (n->op == Op::Func && n->name == "abs") {
        if (containsFunc(n->kids[0], "abs")) throw MathError("Nested absolute values are not supported yet.");
        if (seen.insert(printNode(n)).second) out.push_back(n);
        return;
    }
    for (auto& k : n->kids) collectAbs(k, out, seen);
}

NodeP replaceAbs(const NodeP& n, const std::map<std::string, bool>& positive) {
    if (n->op == Op::Func && n->name == "abs") {
        bool pos = positive.at(printNode(n));
        return pos ? n->kids[0] : mkUn(Op::Neg, n->kids[0]);
    }
    if (n->kids.empty()) return n;
    auto m = std::make_shared<Node>(*n);
    for (auto& k : m->kids) k = replaceAbs(k, positive);
    return m;
}
}  // namespace

bool solveAbsolute(Ctx& c, const Statement& st) {
    const std::string x = c.var;
    std::vector<NodeP> absn;
    std::set<std::string> seen;
    collectAbs(st.lhs, absn, seen);
    collectAbs(st.rhs, absn, seen);
    if (absn.empty()) return false;
    if (absn.size() > 3) throw MathError("At most three different absolute values in one problem are supported.");
    const bool isEq = (st.op == RelOp::Eq || st.op == RelOp::Ne);
    const bool isNe = (st.op == RelOp::Ne);
    c.res.typeLabel = isEq ? "Absolute value equation" : "Absolute value inequality";
    c.res.isInequality = (st.op != RelOp::Eq);
    const int n = (int)absn.size();
    std::vector<Poly> inner;
    std::vector<std::string> innerTxt;
    for (auto& a : absn) {
        inner.push_back(toPoly(a->kids[0], x));
        innerTxt.push_back(printNode(a->kids[0]));
    }
    std::string absList;
    for (int i = 0; i < n; i++) absList += (i ? ", " : "") + std::string("|") + innerTxt[i] + "|";
    c.note("Identify the problem type",
           "The unknown is inside an absolute value (" + absList + "). By definition |A| = A when A \xE2\x89\xA5 0 and |A| = " + MINUS +
               "A when A < 0. So we split the problem into cases; in every case the bars disappear, we solve, and we keep only the answers that fit the case's assumption.");

    IntervalSet total;
    std::vector<Cand> cands;
    bool intervalResult = false;
    std::vector<std::string> skipped;
    std::vector<std::string> summary;
    int caseNo = 0;
    for (int mask = (1 << n) - 1; mask >= 0; mask--) {
        IntervalSet cond = IntervalSet::all();
        std::map<std::string, bool> pos;
        std::string assume, rewrite;
        for (int i = 0; i < n; i++) {
            bool p = (mask >> i) & 1;
            pos[printNode(absn[i])] = p;
            cond = cond.intersect(quietIneq(c, inner[i], Poly(Rational(0)), p ? RelOp::Ge : RelOp::Lt));
            std::string a = innerTxt[i] + (p ? " \xE2\x89\xA5 0" : " < 0");
            assume += (i ? " and " : "") + a;
            rewrite += (i ? ", " : "") + std::string("|") + innerTxt[i] + "| = " + (p ? innerTxt[i] : std::string(MINUS) + (innerTxt[i].find(' ') == std::string::npos ? innerTxt[i] : paren(innerTxt[i])));
        }
        if (cond.isEmpty()) {
            skipped.push_back(assume);
            continue;
        }
        caseNo++;
        c.casePrefix = "Case " + std::to_string(caseNo) + ": ";
        NodeP L2 = replaceAbs(st.lhs, pos), R2 = replaceAbs(st.rhs, pos);
        std::string sl = printNode(L2), sr = printNode(R2);
        c.step("Assume " + assume, "Then " + rewrite + ". This case applies when " + setText(cond, x) + ". The problem becomes:",
               {sl + " " + relText(isEq ? RelOp::Eq : st.op) + " " + sr});
        Poly Pl = toPoly(L2, x), Pr = toPoly(R2, x);
        if (isEq) {
            EqOutcome o = solvePolyEquation(c, Pl, Pr, sl, sr);
            if (o.kind == EqOutcome::Roots) {
                std::vector<std::string> lines;
                for (auto& r : o.roots) {
                    if (r.isComplex) continue;
                    bool ok = containsTol(cond, r.v);
                    lines.push_back(x + " = " + r.text() + (ok ? "  fits the assumption (" + setText(cond, x) + ")  " + CHECK
                                                              : "  does NOT fit the assumption (" + setText(cond, x) + ")  " + CROSS + "  rejected"));
                    if (ok) addUnique(cands, r);
                }
                if (!lines.empty()) c.step("Keep only solutions that fit the case", "", lines, MathStep::Note);
            } else if (o.kind == EqOutcome::All) {
                total = total.unite(cond);
                intervalResult = true;
                c.step("Every value in this case works", "The equation is an identity here, so every " + x + " with " + setText(cond, x) + " is a solution.", {}, MathStep::Note);
            } else {
                c.step("No solution in this case", "", {}, MathStep::Note);
            }
        } else {
            IntervalSet S = solvePolyInequality(c, Pl, Pr, st.op, sl, sr);
            IntervalSet R = S.intersect(cond);
            c.step("Combine with the assumption", "The case's answer must satisfy both the inequality and the assumption.",
                   {setText(S, x) + "   and   " + setText(cond, x) + "   \xE2\x87\x92   " + setText(R, x)}, MathStep::Note);
            total = total.unite(R);
        }
    }
    c.casePrefix.clear();
    if (!skipped.empty()) {
        std::string t;
        for (auto& s : skipped) t += (t.empty() ? "" : "; ") + s;
        c.step("Impossible cases", "These sign combinations can never happen together, so they are skipped: " + t + ".", {}, MathStep::Note);
    }

    if (isEq) {
        if (intervalResult) {
            for (auto& cd : cands) total = total.unite(IntervalSet::point(cd.v, cd.exact ? cd.text() : ""));
            if (isNe) total = total.complement();
            c.step("Combine the cases", "The solution set is the union of the answers from all cases.", {setText(total, x)});
            finishInequality(c, total);
            return true;
        }
        std::vector<Cand> accepted = verifyEquation(c, st.lhs, st.rhs, cands, true);
        if (isNe) {
            IntervalSet s = IntervalSet::all();
            for (auto& a : accepted) s = s.removePoint(a.v);
            finishInequality(c, s);
            return true;
        }
        finishEquation(c, accepted, false, accepted.empty());
        return true;
    }
    total.normalize();
    c.step("Combine the cases", "The solution set is the union of the answers from all cases.", {setText(total, x), "Interval notation: " + (total.isEmpty() ? std::string("\xE2\x88\x85") : total.intervalNotation())});
    verifyInequality(c, st.lhs, st.rhs, st.op, total, {});
    finishInequality(c, total);
    return true;
}

// ============================================================ square roots
namespace {
struct UV {
    Poly U, V;
};

void collectSqrt(const NodeP& n, std::vector<NodeP>& out, std::set<std::string>& seen) {
    if (n->op == Op::Func && n->name == "sqrt") {
        if (containsFunc(n->kids[0], "sqrt")) throw MathError("Nested square roots are not supported yet.");
        if (seen.insert(printNode(n)).second) out.push_back(n);
        return;
    }
    for (auto& k : n->kids) collectSqrt(k, out, seen);
}

UV uv(const NodeP& n, const std::string& key, const Poly& A, const std::string& x) {
    if (!containsFunc(n, "sqrt")) return {toPoly(n, x), Poly()};
    switch (n->op) {
        case Op::Func:
            if (printNode(n) == key) return {Poly(), Poly(Rational(1))};
            throw MathError("Unsupported combination of square roots.");
        case Op::Neg: {
            UV a = uv(n->kids[0], key, A, x);
            return {-a.U, -a.V};
        }
        case Op::Add:
        case Op::Sub: {
            UV a = uv(n->kids[0], key, A, x), b = uv(n->kids[1], key, A, x);
            if (n->op == Op::Add) return {a.U + b.U, a.V + b.V};
            return {a.U - b.U, a.V - b.V};
        }
        case Op::Mul: {
            UV a = uv(n->kids[0], key, A, x), b = uv(n->kids[1], key, A, x);
            return {a.U * b.U + a.V * b.V * A, a.U * b.V + a.V * b.U};
        }
        case Op::Div: {
            if (containsFunc(n->kids[1], "sqrt")) throw MathError("A square root in a denominator is not supported yet.");
            Poly d = toPoly(n->kids[1], x);
            if (d.degree() != 0) throw MathError("A square root divided by an expression containing the unknown is not supported yet.");
            UV a = uv(n->kids[0], key, A, x);
            Rational k = Rational(1) / d.coeff(0);
            return {a.U.scaled(k), a.V.scaled(k)};
        }
        case Op::Pow: {
            if (n->kids[1]->op != Op::Num || !n->kids[1]->num.isInt() || n->kids[1]->num.n < 0 || n->kids[1]->num.n > 8)
                throw MathError("Powers of a square root must be small non-negative integers.");
            UV b = uv(n->kids[0], key, A, x);
            UV r{Poly(Rational(1)), Poly()};
            for (int i = 0; i < n->kids[1]->num.n; i++) r = {r.U * b.U + r.V * b.V * A, r.U * b.V + r.V * b.U};
            return r;
        }
        default: throw MathError("Unsupported combination of square roots.");
    }
}

std::string radStr(const Poly& A, const std::string& x) {
    std::string t = A.str(x);
    bool simple = t.find(' ') == std::string::npos;
    return std::string(SQRT) + (simple ? t : "(" + t + ")");
}

// sqrt(A) op sqrt(B)
bool sqrtVsSqrt(Ctx& c, const Statement& st) {
    const std::string x = c.var;
    Poly A = toPoly(st.lhs->kids[0], x), B = toPoly(st.rhs->kids[0], x);
    const bool isEq = (st.op == RelOp::Eq || st.op == RelOp::Ne);
    c.res.typeLabel = isEq ? "Radical equation" : "Radical inequality";
    c.res.isInequality = (st.op != RelOp::Eq);
    c.note("Identify the problem type", "Both sides are square roots. Strategy: the root function is increasing, so \xE2\x88\x9A" "A compared with \xE2\x88\x9A" "B behaves exactly like A compared with B \xE2\x80\x94 as long as both radicands are non-negative.");
    IntervalSet dA = quietIneq(c, A, Poly(Rational(0)), RelOp::Ge), dB = quietIneq(c, B, Poly(Rational(0)), RelOp::Ge);
    IntervalSet D = dA.intersect(dB);
    c.step("Domain", "Both radicands must be \xE2\x89\xA5 0.",
           {A.str(x) + " \xE2\x89\xA5 0   \xE2\x87\x92   " + setText(dA, x), B.str(x) + " \xE2\x89\xA5 0   \xE2\x87\x92   " + setText(dB, x), "Domain: " + setText(D, x)});
    if (isEq) {
        c.step("Remove the square roots", "Square both sides (or compare the radicands).", {eqLine(A.str(x), B.str(x))});
        EqOutcome o = solvePolyEquation(c, A, B, A.str(x), B.str(x));
        if (o.kind == EqOutcome::All) {
            if (st.op == RelOp::Ne) { finishInequality(c, IntervalSet::empty()); return true; }
            c.res.hasSet = true;
            finishInequality(c, D);
            return true;
        }
        std::vector<Cand> surv;
        std::vector<std::string> lines;
        if (o.kind == EqOutcome::Roots)
            for (auto& r : o.roots) {
                if (r.isComplex) continue;
                bool ok = containsTol(D, r.v);
                lines.push_back(x + " = " + r.text() + (ok ? "  is in the domain  " + std::string(CHECK) : "  is outside the domain  " + std::string(CROSS) + "  rejected"));
                if (ok) surv.push_back(r);
            }
        if (!lines.empty()) c.step("Check the domain", "", lines, MathStep::Note);
        auto acc = verifyEquation(c, st.lhs, st.rhs, surv, true);
        if (st.op == RelOp::Ne) {
            IntervalSet s = D;
            for (auto& a : acc) s = s.removePoint(a.v);
            finishInequality(c, s);
            return true;
        }
        finishEquation(c, acc, false, acc.empty());
        return true;
    }
    // inequalities
    bool less = (st.op == RelOp::Lt || st.op == RelOp::Le);
    c.step("Translate the inequality", less ? "\xE2\x88\x9A" "A " + relText(st.op) + " \xE2\x88\x9A" "B  means  A " + relText(st.op) + " B, together with A \xE2\x89\xA5 0 (then B \xE2\x89\xA5 0 follows automatically)."
                                             : "\xE2\x88\x9A" "A " + relText(st.op) + " \xE2\x88\x9A" "B  means  A " + relText(st.op) + " B, together with B \xE2\x89\xA5 0 (then A \xE2\x89\xA5 0 follows automatically).",
           {A.str(x) + " " + relText(st.op) + " " + B.str(x)});
    c.casePrefix = "Compare radicands: ";
    IntervalSet S = solvePolyInequality(c, A, B, st.op, A.str(x), B.str(x));
    c.casePrefix.clear();
    IntervalSet R = S.intersect(less ? dA : dB);
    c.step("Combine with the domain", "", {setText(S, x) + "   and   " + setText(less ? dA : dB, x) + "   \xE2\x87\x92   " + setText(R, x)}, MathStep::Note);
    verifyInequality(c, st.lhs, st.rhs, st.op, R, {});
    finishInequality(c, R);
    return true;
}
}  // namespace

bool solveRadical(Ctx& c, const Statement& st) {
    const std::string x = c.var;
    std::vector<NodeP> roots;
    std::set<std::string> seen;
    collectSqrt(st.lhs, roots, seen);
    collectSqrt(st.rhs, roots, seen);
    if (roots.empty()) return false;
    if (roots.size() == 2 && st.lhs->op == Op::Func && st.lhs->name == "sqrt" && st.rhs->op == Op::Func && st.rhs->name == "sqrt")
        return sqrtVsSqrt(c, st);
    if (roots.size() > 1)
        throw MathError("Problems with two or more different square roots (other than \xE2\x88\x9A" "A = \xE2\x88\x9A" "B) are not supported yet.");
    const bool isEq = (st.op == RelOp::Eq || st.op == RelOp::Ne);
    c.res.typeLabel = isEq ? "Radical equation" : "Radical inequality";
    c.res.isInequality = (st.op != RelOp::Eq);
    NodeP rn = roots[0];
    std::string key = printNode(rn);
    Poly A = toPoly(rn->kids[0], x);
    UV l = uv(st.lhs, key, A, x), r = uv(st.rhs, key, A, x);
    Poly U = l.U - r.U, V = l.V - r.V;
    if (V.isZero()) throw MathError("The square root cancels out of this problem; please simplify it first.");
    if (V.degree() != 0) throw MathError("The square root is multiplied by an expression containing the unknown; this form is not supported yet.");
    Rational v0 = V.coeff(0);
    Poly W = U.scaled(Rational(-1) / v0);
    RelOp op = st.op;
    if (!isEq && v0.sign() < 0) op = flipRel(op);

    c.note("Identify the problem type",
           std::string("The unknown is under a square root. Strategy: isolate the root, then ") +
               (isEq ? "square both sides to remove it. Squaring can create extraneous solutions, so every answer is checked in the original equation."
                     : "replace the inequality by equivalent conditions (the root exists, signs are compatible, and the squared comparison)."));
    // isolate
    {
        std::vector<std::string> lines;
        std::string rootTerm = (v0 == Rational(1) ? "" : (v0 == Rational(-1) ? std::string(MINUS) : fmtRat(v0) + "\xC2\xB7")) + radStr(A, x);
        lines.push_back(rootTerm + " " + relText(st.op) + " " + (-U).str(x));
        if (v0 != Rational(1)) lines.push_back(radStr(A, x) + " " + relText(op) + " " + W.str(x));
        if (v0 == Rational(1) && lines[0] == printNode(st.lhs) + " " + relText(st.op) + " " + printNode(st.rhs)) lines.clear();
        if (!lines.empty()) c.step("Isolate the square root", "Move everything except the root to the other side" + std::string(v0 != Rational(1) ? " and divide by the coefficient of the root" + std::string(v0.sign() < 0 && !isEq ? " (a negative number, so the inequality sign is reversed)" : "") : "") + ".", lines);
    }
    IntervalSet D = quietIneq(c, A, Poly(Rational(0)), RelOp::Ge);
    c.step("Domain", "The expression under a square root cannot be negative.", {A.str(x) + " \xE2\x89\xA5 0   \xE2\x87\x92   " + setText(D, x)});

    if (isEq) {
        if (W.degree() <= 0 && W.coeff(0).sign() < 0) {
            c.step("The right side is negative", "A square root is never negative, but it should equal " + W.str(x) + ", which is negative. Impossible.", {}, MathStep::Warning);
            if (st.op == RelOp::Ne) finishInequality(c, D); else finishEquation(c, {}, false, true);
            return true;
        }
        Poly W2 = W * W;
        {
            std::vector<std::string> lines;
            if (W.degree() >= 1 || W.coeff(0).d != 1) lines.push_back("(" + radStr(A, x) + ")\xC2\xB2 = (" + W.str(x) + ")\xC2\xB2");
            lines.push_back(eqLine(A.str(x), W2.str(x)));
            c.step("Square both sides", "Squaring removes the root: (\xE2\x88\x9A" "A)\xC2\xB2 = A. Warning: squaring can introduce solutions that do not satisfy the original equation, so we must check them.", lines);
        }
        int d = (A - W2).degree();
        c.note("Solve the resulting equation", std::string("Without the root this is a ") + (d <= 1 ? "linear" : d == 2 ? "quadratic" : "polynomial") + " equation.");
        EqOutcome o = solvePolyEquation(c, A, W2, A.str(x), W2.str(x));
        if (o.kind == EqOutcome::All) {
            // sqrt(A)=W holds iff W>=0 (A=W^2 automatically gives A>=0)
            IntervalSet S = quietIneq(c, W, Poly(Rational(0)), RelOp::Ge);
            c.step("Keep the valid values", "A square root is never negative, so we also need " + W.str(x) + " \xE2\x89\xA5 0.", {setText(S, x)});
            if (st.op == RelOp::Ne) S = S.complement().intersect(D);
            finishInequality(c, S);
            return true;
        }
        std::vector<Cand> surv;
        std::vector<std::string> lines;
        if (o.kind == EqOutcome::Roots)
            for (auto& rt : o.roots) {
                if (rt.isComplex) continue;
                bool ok = containsTol(D, rt.v);
                lines.push_back(x + " = " + rt.text() + (ok ? "  is in the domain  " + std::string(CHECK) : "  makes the radicand negative  " + std::string(CROSS) + "  rejected"));
                if (ok) surv.push_back(rt);
            }
        if (!lines.empty()) c.step("Check the domain", "", lines, MathStep::Note);
        auto acc = verifyEquation(c, st.lhs, st.rhs, surv, true);
        if (st.op == RelOp::Ne) {
            IntervalSet s = D;
            for (auto& a : acc) s = s.removePoint(a.v);
            finishInequality(c, s);
            return true;
        }
        finishEquation(c, acc, false, acc.empty());
        return true;
    }

    // ---- inequalities:  sqrt(A) op W
    Poly W2 = W * W;
    Poly zero{Rational(0)};
    std::string Ws = W.str(x);
    IntervalSet result;
    if (op == RelOp::Lt || op == RelOp::Le) {
        bool strict = (op == RelOp::Lt);
        c.step("Translate into conditions",
               "\xE2\x88\x9A" "A " + relText(op) + " W  is true exactly when ALL of these hold: the root exists, W is " + (strict ? "positive" : "non-negative") + " (a root is never negative), and the squared comparison holds.",
               {"(1)  " + A.str(x) + " \xE2\x89\xA5 0", "(2)  " + Ws + (strict ? " > 0" : " \xE2\x89\xA5 0"), "(3)  " + A.str(x) + " " + relText(op) + " " + W2.str(x)});
        IntervalSet S2 = quietIneq(c, W, zero, strict ? RelOp::Gt : RelOp::Ge);
        c.step("Conditions (1) and (2)", "", {"(1)  " + setText(D, x), "(2)  " + setText(S2, x)}, MathStep::Note);
        c.casePrefix = "Condition (3): ";
        IntervalSet S3 = solvePolyInequality(c, A, W2, op, A.str(x), W2.str(x));
        c.casePrefix.clear();
        result = D.intersect(S2).intersect(S3);
        c.step("Intersect all conditions", "All three must hold at the same time.", {setText(D, x) + "   \xE2\x88\xA9   " + setText(S2, x) + "   \xE2\x88\xA9   " + setText(S3, x), "\xE2\x87\x92   " + setText(result, x)}, MathStep::Note);
    } else {
        bool strict = (op == RelOp::Gt);
        c.step("Translate into two scenarios",
               "\xE2\x88\x9A" "A " + relText(op) + " W  can be true in two ways. (I) W is negative: the root (which is \xE2\x89\xA5 0) is automatically bigger, we only need it to exist. (II) W \xE2\x89\xA5 0: both sides are non-negative, so squaring is allowed.",
               {"(I)   " + Ws + " < 0   and   " + A.str(x) + " \xE2\x89\xA5 0", "(II)  " + Ws + " \xE2\x89\xA5 0   and   " + A.str(x) + " " + relText(op) + " " + W2.str(x)});
        IntervalSet S1 = quietIneq(c, W, zero, RelOp::Lt);
        IntervalSet S2 = quietIneq(c, W, zero, RelOp::Ge);
        c.step("Sign conditions on W", "", {Ws + " < 0   \xE2\x87\x92   " + setText(S1, x), Ws + " \xE2\x89\xA5 0   \xE2\x87\x92   " + setText(S2, x)}, MathStep::Note);
        c.casePrefix = "Scenario (II): ";
        IntervalSet S3 = solvePolyInequality(c, A, W2, strict ? RelOp::Gt : RelOp::Ge, A.str(x), W2.str(x));
        c.casePrefix.clear();
        IntervalSet r1 = S1.intersect(D), r2 = S2.intersect(S3);
        result = r1.unite(r2);
        c.step("Combine the scenarios", "(I): " + setText(S1, x) + " \xE2\x88\xA9 domain " + setText(D, x) + "  \xE2\x87\x92  " + setText(r1, x) + ".   (II): " + setText(S2, x) + " \xE2\x88\xA9 " + setText(S3, x) + "  \xE2\x87\x92  " + setText(r2, x) + ".",
               {"Union:  " + setText(result, x)}, MathStep::Note);
    }
    result.normalize();
    verifyInequality(c, st.lhs, st.rhs, st.op, result, {});
    finishInequality(c, result);
    return true;
}

// ============================================================ linear systems
namespace {
struct Lin {
    std::map<std::string, Rational> c;
    Rational k;
    bool constant() const {
        for (auto& p : c)
            if (p.second.n != 0) return false;
        return true;
    }
};

Lin linForm(const NodeP& n) {
    Lin r;
    switch (n->op) {
        case Op::Num: r.k = n->num; return r;
        case Op::Var: r.c[n->name] = Rational(1); return r;
        case Op::Neg: {
            Lin a = linForm(n->kids[0]);
            for (auto& p : a.c) p.second = -p.second;
            a.k = -a.k;
            return a;
        }
        case Op::Add:
        case Op::Sub: {
            Lin a = linForm(n->kids[0]), b = linForm(n->kids[1]);
            for (auto& p : b.c) {
                Rational v = n->op == Op::Add ? p.second : -p.second;
                a.c[p.first] = (a.c.count(p.first) ? a.c[p.first] : Rational(0)) + v;
            }
            a.k = n->op == Op::Add ? a.k + b.k : a.k - b.k;
            return a;
        }
        case Op::Mul: {
            Lin a = linForm(n->kids[0]), b = linForm(n->kids[1]);
            if (b.constant()) std::swap(a, b);
            if (!a.constant()) throw MathError("Not a linear system: two unknowns are multiplied together.");
            for (auto& p : b.c) p.second = p.second * a.k;
            b.k = b.k * a.k;
            return b;
        }
        case Op::Div: {
            Lin a = linForm(n->kids[0]), b = linForm(n->kids[1]);
            if (!b.constant()) throw MathError("Not a linear system: an unknown appears in a denominator.");
            if (b.k.n == 0) throw MathError("Division by zero in the system.");
            for (auto& p : a.c) p.second = p.second / b.k;
            a.k = a.k / b.k;
            return a;
        }
        case Op::Pow: {
            Lin b = linForm(n->kids[0]);
            if (n->kids[1]->op == Op::Num && n->kids[1]->num.isInt()) {
                int64_t e = n->kids[1]->num.n;
                if (e == 1) return b;
                if (e == 0) { Lin one; one.k = Rational(1); return one; }
                if (b.constant() && std::llabs(e) <= 64) { Lin q; q.k = b.k.pow((int)e); return q; }
            }
            throw MathError("Not a linear system: powers of the unknowns appear.");
        }
        default: {
            std::set<std::string> vs;
            collectVars(n, vs);
            if (!vs.empty()) throw MathError("Not a linear system: the unknowns appear inside a function.");
            Quad q = evalExact(n, "", Quad(0));
            if (!q.isRational()) throw MathError("Irrational constants are not supported in systems yet.");
            r.k = q.a;
            return r;
        }
    }
}

std::string coefTerm(const Rational& c, const std::string& v, bool first) {
    Rational a = c.abs();
    std::string s;
    if (!first) s += c.sign() < 0 ? " \xE2\x88\x92 " : " + ";
    else if (c.sign() < 0) s += "\xE2\x88\x92";
    if (a == Rational(1)) return s + v;
    std::string num = a.isInt() ? fmtRat(a) : "(" + fmtRat(a) + ")";
    return s + num + (v.size() == 1 ? "" : "\xC2\xB7") + v;
}

std::string affine(const Rational& k, const std::vector<Rational>& co, const std::vector<std::string>& vars, bool constFirst) {
    std::string s;
    bool first = true;
    if (constFirst && k.n != 0) {
        s += fmtRat(k);
        first = false;
    }
    for (size_t i = 0; i < co.size(); i++) {
        if (co[i].n == 0) continue;
        s += coefTerm(co[i], vars[i], first);
        first = false;
    }
    if (!constFirst && k.n != 0) {
        if (first) s += fmtRat(k);
        else s += (k.sign() < 0 ? " \xE2\x88\x92 " : " + ") + fmtRat(k.abs());
        first = false;
    }
    return first ? "0" : s;
}

using Mat = std::vector<std::vector<Rational>>;

std::vector<std::string> eqLines(const Mat& M, const std::vector<std::string>& vars) {
    std::vector<std::string> out;
    size_t n = vars.size();
    for (size_t i = 0; i < M.size(); i++) {
        std::vector<Rational> co(M[i].begin(), M[i].begin() + n);
        out.push_back("E" + std::to_string(i + 1) + ":   " + affine(Rational(0), co, vars, false) + " = " + fmtRat(M[i][n]));
    }
    return out;
}

std::string rowName(size_t i) { return "E" + std::to_string(i + 1); }

}  // namespace

bool solveSystem(Ctx& c, const std::vector<std::string>& statements) {
    std::vector<Statement> sts;
    for (auto& s : statements) {
        Statement st = parseStatement(s);
        if (!st.hasRelation || st.op != RelOp::Eq) throw MathError("Systems are supported for equations only (each line must contain '=').");
        sts.push_back(st);
    }
    std::set<std::string> vs;
    for (auto& s : sts) {
        collectVars(s.lhs, vs);
        collectVars(s.rhs, vs);
    }
    if (vs.empty()) throw MathError("The system contains no unknowns.");
    std::vector<std::string> vars(vs.begin(), vs.end());
    const size_t n = vars.size(), m = sts.size();
    if (n > 6 || m > 8) throw MathError("Systems with more than 6 unknowns or 8 equations are not supported.");

    Mat M;
    std::string original;
    for (size_t i = 0; i < m; i++) {
        Lin a = linForm(sts[i].lhs), b = linForm(sts[i].rhs);
        std::vector<Rational> row(n + 1, Rational(0));
        for (size_t j = 0; j < n; j++) {
            Rational ca = a.c.count(vars[j]) ? a.c[vars[j]] : Rational(0), cb = b.c.count(vars[j]) ? b.c[vars[j]] : Rational(0);
            row[j] = ca - cb;
        }
        row[n] = b.k - a.k;
        M.push_back(row);
        original += (i ? ";  " : "") + printNode(sts[i].lhs) + " = " + printNode(sts[i].rhs);
    }
    c.res.original = original;
    c.res.var = vars[0];
    c.res.typeLabel = "System of linear equations (" + std::to_string(m) + " equation" + (m > 1 ? "s" : "") + ", " + std::to_string(n) + " unknown" + (n > 1 ? "s" : "") + ")";
    c.step("Original system", "", [&] {
        std::vector<std::string> l;
        for (size_t i = 0; i < m; i++) l.push_back("E" + std::to_string(i + 1) + ":   " + printNode(sts[i].lhs) + " = " + printNode(sts[i].rhs));
        return l;
    }());
    c.note("Identify the problem type",
           "Every equation is linear in the unknowns. We use Gaussian elimination: add multiples of one equation to another so that unknowns disappear one by one, until each equation shows a single unknown.");
    c.step("Standard form", "Write every equation as (coefficients \xC2\xB7 unknowns) = constant.", eqLines(M, vars));

    std::vector<int> pivotRowOfCol(n, -1);
    size_t r = 0;
    for (size_t col = 0; col < n && r < m; col++) {
        size_t p = r;
        while (p < m && M[p][col].n == 0) p++;
        if (p == m) continue;
        if (p != r) {
            std::swap(M[p], M[r]);
            c.step("Swap equations", "Equation " + rowName(r) + " needs a non-zero coefficient of " + vars[col] + ", so swap " + rowName(r) + " \xE2\x86\x94 " + rowName(p) + ".", eqLines(M, vars));
        }
        Rational piv = M[r][col];
        if (piv != Rational(1)) {
            Rational f = Rational(1) / piv;
            for (auto& v : M[r]) v = v * f;
            c.step("Make the coefficient of " + vars[col] + " equal to 1 in " + rowName(r),
                   rowName(r) + " \xE2\x86\x92 " + (f.isInt() ? fmtRat(f) : "(" + fmtRat(f) + ")") + "\xC2\xB7" + rowName(r) + "   (divide by " + fmtRat(piv) + ")", eqLines(M, vars));
        }
        std::vector<std::string> ops;
        bool any = false;
        for (size_t i = 0; i < m; i++) {
            if (i == r || M[i][col].n == 0) continue;
            Rational f = M[i][col];
            for (size_t j = 0; j <= n; j++) M[i][j] = M[i][j] - f * M[r][j];
            any = true;
            ops.push_back(rowName(i) + " \xE2\x86\x92 " + rowName(i) + (f.sign() > 0 ? " \xE2\x88\x92 " : " + ") + (f.abs() == Rational(1) ? "" : (f.abs().isInt() ? fmtRat(f.abs()) : "(" + fmtRat(f.abs()) + ")") + "\xC2\xB7") + rowName(r));
        }
        if (any) {
            std::string t;
            for (auto& o : ops) t += (t.empty() ? "" : ";   ") + o;
            std::vector<std::string> lines = ops;
            lines.push_back("");
            for (auto& l : eqLines(M, vars)) lines.push_back(l);
            c.step("Eliminate " + vars[col] + " from the other equations", "Subtract a suitable multiple of " + rowName(r) + " so that " + vars[col] + " disappears elsewhere.", lines);
        }
        pivotRowOfCol[col] = (int)r;
        r++;
    }

    // inconsistent?
    for (size_t i = 0; i < m; i++) {
        bool zero = true;
        for (size_t j = 0; j < n; j++)
            if (M[i][j].n != 0) zero = false;
        if (zero && M[i][n].n != 0) {
            c.step("Contradiction", "Equation " + rowName(i) + " now reads 0 = " + fmtRat(M[i][n]) + ", which is impossible. The equations contradict each other.",
                   {"0 = " + fmtRat(M[i][n]) + "   " + CROSS}, MathStep::Warning);
            c.res.answerLines = {"No solution (the system is inconsistent)"};
            c.res.answerSummary = "No solution";
            return true;
        }
    }
    size_t rank = 0;
    for (size_t col = 0; col < n; col++)
        if (pivotRowOfCol[col] >= 0) rank++;
    if (rank == n) {
        std::vector<std::string> lines, ans;
        std::map<std::string, Quad> val;
        std::string sum;
        for (size_t col = 0; col < n; col++) {
            Rational v = M[pivotRowOfCol[col]][n];
            lines.push_back(vars[col] + " = " + fmtRat(v));
            ans.push_back(vars[col] + " = " + fmtRat(v));
            val[vars[col]] = Quad(v);
            sum += (col ? ", " : "") + vars[col] + " = " + fmtRat(v);
        }
        c.step("Read off the solution", "Each equation now contains a single unknown.", lines);
        // verification
        std::vector<Subst> chain(n);
        for (size_t i = 0; i < n; i++) {
            Rational v = val[vars[i]].a;
            chain[i] = Subst{vars[i], fmtRat(v), v.sign() >= 0 && v.isInt(), i + 1 < n ? &chain[i + 1] : nullptr};
        }
        std::vector<std::string> vl;
        for (size_t i = 0; i < m; i++) {
            Quad lv = evalExactMap(sts[i].lhs, val), rv = evalExactMap(sts[i].rhs, val);
            std::string ls = printNode(sts[i].lhs, &chain[0]), rs = printNode(sts[i].rhs, &chain[0]);
            bool ok = (lv == rv);
            vl.push_back("E" + std::to_string(i + 1) + ":   " + ls + " = " + rs + "   \xE2\x87\x92   " + lv.str() + " " + (ok ? "=" : "\xE2\x89\xA0") + " " + rv.str() + "   " + (ok ? CHECK : CROSS));
        }
        MathStep vs;
        vs.title = "Verification";
        vs.text = "Substitute the solution into every ORIGINAL equation.";
        vs.lines = vl;
        vs.kind = MathStep::Check;
        c.res.steps.push_back(vs);
        c.res.answerLines = ans;
        c.res.answerSummary = sum;
        return true;
    }
    // infinitely many solutions
    std::vector<std::string> freeV;
    std::vector<size_t> freeIdx;
    for (size_t col = 0; col < n; col++)
        if (pivotRowOfCol[col] < 0) {
            freeV.push_back(vars[col]);
            freeIdx.push_back(col);
        }
    std::string fl;
    for (size_t i = 0; i < freeV.size(); i++) fl += (i ? ", " : "") + freeV[i];
    std::vector<std::string> lines, ans;
    for (size_t col = 0; col < n; col++) {
        if (pivotRowOfCol[col] < 0) continue;
        int pr = pivotRowOfCol[col];
        std::vector<Rational> co;
        for (size_t fi : freeIdx) co.push_back(-M[pr][fi]);
        std::string e = vars[col] + " = " + affine(M[pr][n], co, freeV, true);
        lines.push_back(e);
        ans.push_back(e);
    }
    lines.push_back(fl + (freeV.size() > 1 ? " are free (they can be any real numbers)" : " is free (it can be any real number)"));
    c.step("Free unknowns", "There are fewer independent equations than unknowns, so some unknowns can be chosen freely, and the others depend on them.", lines);
    ans.push_back(fl + (freeV.size() > 1 ? " can be any real numbers" : " can be any real number"));
    c.res.answerLines = ans;
    c.res.answerLines.insert(c.res.answerLines.begin(), "Infinitely many solutions:");
    c.res.answerSummary = "Infinitely many solutions";
    return true;
}
