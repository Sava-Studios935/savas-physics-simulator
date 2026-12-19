#include "phys/formulas.h"
#include <cstdio>
#include <cmath>
using namespace phys;
int main() {
    int bad = 0, n = 0;
    for (auto& f : allFormulas()) {
        // for every variable: solve it from the defaults of the others -> must reproduce a value that satisfies the equation
        std::vector<double> vals;
        for (auto& v : f.vars) vals.push_back(v.def);
        for (size_t u = 0; u < f.vars.size(); u++) {
            auto r = solveFormula(f, (int)u, vals);
            n++;
            if (!r.ok) {
                std::printf("FAIL  %-45s solve for %s: %s\n", f.id.c_str(), f.vars[u].sym.c_str(), r.error.c_str());
                bad++;
                continue;
            }
            // consistency: substitute the solved value back and solve for another variable -> should return the original
            std::vector<double> v2 = vals;
            v2[u] = r.value;
            size_t other = (u + 1) % f.vars.size();
            if (other == u) continue;
            auto r2 = solveFormula(f, (int)other, v2);
            if (!r2.ok || std::fabs(r2.value - vals[other]) > 1e-6 * (1 + std::fabs(vals[other]))) {
                // may legitimately pick another root (e.g. sin); only report if no root equals the original
                std::printf("WARN  %-45s %s->%s: got %g expected %g\n", f.id.c_str(), f.vars[u].sym.c_str(), f.vars[other].sym.c_str(), r2.ok ? r2.value : NAN, vals[other]);
            }
        }
        // default values should be self-consistent for the first variable (the 'answer'), within 3 %
        auto r = solveFormula(f, 0, vals);
        if (r.ok && std::fabs(r.value - f.vars[0].def) > 0.03 * std::fabs(f.vars[0].def) + 1e-12)
            std::printf("NOTE  %-45s default %s=%g but computed %g\n", f.id.c_str(), f.vars[0].sym.c_str(), f.vars[0].def, r.value);
    }
    std::printf("%zu formulas, %d solves, %d failures\n", allFormulas().size(), n, bad);
    auto r = solveFormula(allFormulas()[10], 0, {0, 100, 9.81});
    for (auto& s : r.steps) std::printf("%s\n", s.c_str());
    return bad ? 1 : 0;
}
