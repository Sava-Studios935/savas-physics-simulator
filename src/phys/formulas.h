// Physics formula library: typeset-ready formulas with variables, units and a numeric solver.
#pragma once
#include <string>
#include <vector>

namespace phys {

struct FVar {
    std::string sym;    // identifier used in the expression, e.g. "v0"
    std::string tex;    // typeset label, e.g. "v_0"
    std::string name;   // "initial velocity"
    std::string unit;   // "m/s"  (angles in degrees: "\xC2\xB0")
    double def = 1;     // default value
    bool constant = false;   // a physical constant (editable but shown as constant)
    bool positive = false;   // when solving for this variable, prefer the positive root
    std::string link;        // sandbox link key ("mass", "speed", "height", "g", ...)
};

struct Formula {
    std::string id;
    std::string category;
    std::string title;
    std::string tex;     // typeset form
    std::string expr;    // equation in calculator syntax, exactly one '='
    std::string note;    // short explanation
    std::vector<FVar> vars;
};

const std::vector<Formula>& allFormulas();
std::vector<std::string> formulaCategories();

struct Constant {
    std::string tex, name, unit;
    double value;
    std::string group;   // heading in the Formula Lab list (English key)
};
const std::vector<Constant>& physicalConstants();

struct FormulaResult {
    bool ok = false;
    std::string error;
    double value = 0;               // value of the unknown
    std::vector<std::string> steps;  // human-readable calculation
};

// Solve the formula for variable index `unknown` given values for all variables (the unknown's entry is ignored).
FormulaResult solveFormula(const Formula& f, int unknown, const std::vector<double>& values);
// Evaluate y = value of variable `yIdx` when variable `xIdx` takes the value x (others fixed). Returns NaN if no solution.
double formulaCurve(const Formula& f, int yIdx, int xIdx, double x, const std::vector<double>& values);

// Optional translator for the texts produced by solveFormula (set by the GUI; null = English).
void setFormulaTranslator(std::string (*fn)(const char* englishKey));

// Number formatting for results: 4-6 significant digits, scientific notation for very large/small numbers.
std::string formatNumber(double v, int sig = 6);

}  // namespace phys
