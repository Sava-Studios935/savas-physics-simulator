#include "phys/formulas.h"
#include <cstdio>
#include <set>
using namespace phys;
int main() {
    std::set<std::string> seen;
    auto out = [&](const char* kind, const std::string& s) { if (s.empty() || !seen.insert(s).second) return; std::printf("%s\t%s\n", kind, s.c_str()); };
    for (auto& c : formulaCategories()) out("cat", c);
    for (auto& f : allFormulas()) { out("title", f.title); out("note", f.note); for (auto& v : f.vars) out("var", v.name); }
    for (auto& c : physicalConstants()) out("const", c.name);
}
