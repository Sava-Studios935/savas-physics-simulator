// Univariate polynomials with exact rational coefficients, plus real-root finding.
#pragma once
#include "rational.h"
#include "quad.h"
#include <vector>
#include <string>

struct Poly {
    std::vector<Rational> c;  // c[i] = coefficient of x^i; trimmed (no trailing zeros)

    Poly() {}
    explicit Poly(const Rational& k) {
        if (k.n != 0) c.push_back(k);
    }
    static Poly X() {
        Poly p;
        p.c = {Rational(0), Rational(1)};
        return p;
    }
    static Poly fromCoeffs(std::vector<Rational> v) {
        Poly p;
        p.c = std::move(v);
        p.trim();
        return p;
    }

    void trim() {
        while (!c.empty() && c.back().n == 0) c.pop_back();
    }
    bool isZero() const { return c.empty(); }
    int degree() const { return c.empty() ? -1 : (int)c.size() - 1; }
    Rational lead() const { return c.empty() ? Rational(0) : c.back(); }
    Rational coeff(int i) const { return (i >= 0 && i < (int)c.size()) ? c[i] : Rational(0); }
    bool isConstant() const { return c.size() <= 1; }

    Poly operator+(const Poly& o) const;
    Poly operator-(const Poly& o) const;
    Poly operator-() const;
    Poly operator*(const Poly& o) const;
    Poly scaled(const Rational& k) const;
    Poly pow(int e) const;
    bool operator==(const Poly& o) const { return c == o.c; }
    bool operator!=(const Poly& o) const { return !(c == o.c); }

    // Polynomial division: *this = q*d + r.
    void divmod(const Poly& d, Poly& q, Poly& r) const;
    static Poly gcd(Poly a, Poly b);  // monic gcd (or constant 1)
    Poly derivative() const;
    Poly monic() const;

    Rational eval(const Rational& x) const;
    double evalD(double x) const;
    Quad evalQuad(const Quad& x) const;

    // Multiply by LCD of coefficients; returns integer-coefficient polynomial; `scale` = factor used.
    Poly integerized(Rational* scale = nullptr) const;
    // gcd of integer coefficients (poly must be integerized)
    int64_t contentGcd() const;

    std::string str(const std::string& var = "x") const;
};

// A real root (exact if q is known).
struct RealRoot {
    double v = 0;
    bool exact = false;  // exact representation available in q
    Quad q;
    int mult = 1;
    std::string text() const;  // exact text if exact, else decimal
};

// Decimal formatting: up to `digits` significant decimals, trailing zeros trimmed.
std::string fmtDouble(double v, int decimals = 6);

// Rational roots of an integer-coefficient poly via the Rational Root Theorem.
// Returns (root, multiplicity) pairs and the remaining cofactor.
std::vector<std::pair<Rational, int>> extractRationalRoots(const Poly& p, Poly& remaining);

// All real roots, exact where possible (rational, quadratic surds), numeric otherwise.
std::vector<RealRoot> realRoots(const Poly& p);

// Divisors helper
std::vector<int64_t> divisorsOf(int64_t v, size_t limit = 5000);
