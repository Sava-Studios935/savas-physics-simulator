// Step-by-step equation / inequality / system solver.
#pragma once
#include "expr.h"
#include "intervals.h"
#include "poly.h"
#include "quad.h"
#include <string>
#include <vector>

struct MathStep {
    enum Kind { Normal, Note, Check, Warning };
    std::string title;
    std::string text;                // explanation (may be empty)
    std::vector<std::string> lines;  // math lines, one per row
    Kind kind = Normal;
};

struct PlotInfo {
    bool valid = false;
    std::string lhs, rhs;  // expressions of x (ASCII-parsable)
    RelOp op = RelOp::Eq;
    std::string var = "x";
};

struct SolveOptions {
    // Quadratic equations: "auto", "factoring", "formula", "completing"
    std::string method = "auto";
};

struct SolveResult {
    bool ok = false;
    std::string error;
    std::string typeLabel;  // e.g. "Quadratic equation"
    std::string original;   // problem as interpreted
    std::string var = "x";
    std::vector<MathStep> steps;
    std::vector<std::string> answerLines;  // final answer (display)
    std::string answerSummary;             // one line for copy/paste
    bool isInequality = false;
    bool hasSet = false;
    IntervalSet set;                 // solution set (inequalities / all real solution sets)
    std::vector<double> solutions;   // real solutions of equations (for marking on graphs)
    std::vector<std::string> availableMethods;  // non-empty when a method choice makes sense
    PlotInfo plot;

    std::string plainText() const;  // full text of the solution
};

SolveResult solveProblem(const std::string& input, const SolveOptions& opt = SolveOptions());
std::string supportedProblemsText();

// ---------- internals shared by the solver translation units ----------
struct Cand {
    bool exact = false;
    Quad q;
    double v = 0;  // real part (or numeric value)
    bool isComplex = false;
    std::string sym;  // symbolic exact text for non-algebraic values such as log2(5)/3
    std::string text() const;
    static Cand fromQuad(const Quad& q);
    static Cand numeric(double v);
};

struct EqOutcome {
    enum Kind { Roots, All, None } kind = Roots;
    std::vector<Cand> roots;
};

struct Ctx {
    SolveResult res;
    std::string var = "x";
    std::string method = "auto";
    std::string casePrefix;
    void step(const std::string& title, const std::string& text, std::vector<std::string> lines = {},
              MathStep::Kind k = MathStep::Normal);
    void note(const std::string& title, const std::string& text, std::vector<std::string> lines = {}) {
        step(title, text, std::move(lines), MathStep::Note);
    }
};

struct RatFunc {
    Poly n, d;
};
RatFunc toRatFunc(const NodeP& n, const std::string& var, std::vector<Poly>* denoms);
std::vector<RealRoot> excludedRoots(const std::vector<Poly>& denoms);

std::string eqLine(const std::string& l, const std::string& r, const char* op = "=");
std::string polyStrFactored(const Poly& p, const std::string& var);
std::string roundedApprox(double v);
std::string subscriptNum(int i);

// Equation solving for polynomial P(x) = Q(x) with detailed steps.
EqOutcome solvePolyEquation(Ctx& c, const Poly& L, const Poly& R, const std::string& origL, const std::string& origR);
// Inequalities
IntervalSet solveLinearInequality(Ctx& c, const Poly& L, const Poly& R, RelOp op, const std::string& origL,
                                  const std::string& origR, bool showOriginalForms);
IntervalSet solveSignChart(Ctx& c, const Poly& N, const Poly& D, RelOp op, const std::vector<RealRoot>& excluded);
std::vector<Cand> verifyEquation(Ctx& c, const NodeP& lhs, const NodeP& rhs, const std::vector<Cand>& cands, bool showStepWhenEmpty);
void verifyInequality(Ctx& c, const NodeP& lhs, const NodeP& rhs, RelOp op, const IntervalSet& set, const std::vector<RealRoot>& excluded);
void finishEquation(Ctx& c, const std::vector<Cand>& accepted, bool all, bool none);
void finishInequality(Ctx& c, const IntervalSet& set);
IntervalSet solvePolyInequality(Ctx& c, const Poly& L, const Poly& R, RelOp op, const std::string& origL, const std::string& origR);
// Special families
bool solveAbsolute(Ctx& c, const Statement& st);
bool solveRadical(Ctx& c, const Statement& st);
bool solveExpLog(Ctx& c, const Statement& st);
bool solveSystem(Ctx& c, const std::vector<std::string>& statements);
