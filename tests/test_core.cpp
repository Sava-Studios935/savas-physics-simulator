#include "core/solver.h"
#include <cstdio>
#include <cstring>
#include <string>
static int fails = 0, total = 0;
static void check(const char* in, const char* expectSummaryContains) {
    total++;
    SolveResult r = solveProblem(in);
    std::string s = r.ok ? r.answerSummary : ("ERROR: " + r.error);
    if (s.find(expectSummaryContains) == std::string::npos) {
        fails++;
        std::printf("FAIL  %-34s expected '%s' in '%s'\n", in, expectSummaryContains, s.c_str());
    }
}
static void checkErr(const char* in) {
    total++;
    SolveResult r = solveProblem(in);
    if (r.ok) { fails++; std::printf("FAIL  %-34s expected an error\n", in); }
}
int main() {
    check("3x + 5 = 20", "5");
    check("2(x + 3) - 4(x - 1) = 7", "3/2");
    check("x^2 - 5x + 6 = 0", "2");
    check("x^2 - 5x + 6 = 0", "3");
    check("x^2 + 4x + 13 = 0", "i");
    check("x^3 - 6x^2 + 11x - 6 = 0", "1");
    check("|2x - 3| = 7", "5");
    check("|2x - 3| = 7", "\xE2\x88\x92" "2");
    check("sqrt(2x + 3) = x", "3");
    check("2^x = 8", "3");
    check("log2(x + 3) = 4", "13");
    check("3 - 2x > 7", "\xE2\x88\x92" "2");
    check("x^2 - 4x - 5 <= 0", "5");
    check("(x - 1)/(x + 2) >= 0", "\xE2\x88\x92" "2");
    check("x + y = 10; x - y = 2", "6");
    check("x + y = 10; x - y = 2", "4");
    check("x + 1 = x + 2", "No solution");
    check("2x + 2 = 2(x + 1)", "all real");
    checkErr("sin(x) = 1/2");
    checkErr("x +");
    std::printf("%d checks, %d failures\n", total, fails);
    return fails ? 1 : 0;
}
