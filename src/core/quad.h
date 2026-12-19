// Exact numbers of the form a + b*sqrt(m), m a squarefree integer (m < 0 gives complex numbers).
#pragma once
#include "rational.h"
#include <string>
#include <cmath>

// Text helpers (use real minus sign U+2212 and Unicode superscripts)
std::string fmtInt(int64_t v);
std::string fmtRat(const Rational& r);               // "−3/2"
std::string superscript(int64_t v);                  // "²", "¹⁰", "⁻¹"

// Decompose D (> 0) as k^2 * m with m squarefree (as far as trial division allows).
void simplifySqrt(int64_t D, int64_t& k, int64_t& m);

struct Quad {
    Rational a, b;
    int64_t m = 1;

    Quad() {}
    Quad(const Rational& r) : a(r) {}
    Quad(int v) : a(v) {}
    Quad(const Rational& a_, const Rational& b_, int64_t m_) : a(a_), b(b_), m(m_) { norm(); }

    static Quad sqrtOf(const Rational& r);  // principal square root, exact (may be complex)

    bool isRational() const { return b.n == 0; }
    bool isReal() const { return b.n == 0 || m > 0; }
    double re() const { return m > 0 || b.n == 0 ? a.toDouble() + (b.n == 0 ? 0 : b.toDouble() * std::sqrt((double)m)) : a.toDouble(); }
    double im() const { return (b.n != 0 && m < 0) ? b.toDouble() * std::sqrt((double)(-m)) : 0.0; }
    double toDouble() const { return re(); }

    int sign() const;  // real only; exact

    Quad operator-() const { return Quad(-a, -b, m); }
    Quad operator+(const Quad& o) const;
    Quad operator-(const Quad& o) const;
    Quad operator*(const Quad& o) const;
    Quad operator/(const Quad& o) const;
    bool operator==(const Quad& o) const;
    bool operator!=(const Quad& o) const { return !(*this == o); }
    Quad pow(int e) const;

    std::string str() const;  // e.g. "(5 + √13)/2", "(−3 + i√23)/4", "7/2"

private:
    void norm();
    static int64_t pickM(const Quad& x, const Quad& y);
};
