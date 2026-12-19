#include "quad.h"
#include <vector>

static const char* MINUS = "\xE2\x88\x92";  // U+2212

std::string fmtInt(int64_t v) {
    if (v < 0) return std::string(MINUS) + std::to_string(-v);
    return std::to_string(v);
}

std::string fmtRat(const Rational& r) {
    if (r.d == 1) return fmtInt(r.n);
    std::string s = r.n < 0 ? MINUS : "";
    s += std::to_string(r.n < 0 ? -r.n : r.n) + "/" + std::to_string(r.d);
    return s;
}

std::string superscript(int64_t v) {
    static const char* dig[10] = {"\xE2\x81\xB0", "\xC2\xB9", "\xC2\xB2", "\xC2\xB3", "\xE2\x81\xB4",
                                  "\xE2\x81\xB5", "\xE2\x81\xB6", "\xE2\x81\xB7", "\xE2\x81\xB8", "\xE2\x81\xB9"};
    std::string s;
    if (v < 0) {
        s += "\xE2\x81\xBB";  // superscript minus
        v = -v;
    }
    std::string t = std::to_string(v);
    for (char c : t) s += dig[c - '0'];
    return s;
}

void simplifySqrt(int64_t D, int64_t& k, int64_t& m) {
    k = 1;
    m = D;
    if (D <= 1) return;
    int64_t rest = D;
    for (int64_t p = 2; p <= 1000000 && p * p <= rest; p++) {
        while (rest % (p * p) == 0) {
            rest /= p * p;
            k *= p;
        }
    }
    m = rest;
    int64_t s = (int64_t)std::llround(std::sqrt((double)m));
    for (int64_t c = s - 1; c <= s + 1; c++)
        if (c > 1 && c * c == m) {
            k *= c;
            m = 1;
            break;
        }
}

void Quad::norm() {
    if (b.n == 0) {
        m = 1;
        return;
    }
    if (m == 1) {
        a = a + b;
        b = Rational(0);
        return;
    }
    if (m == 0) {
        b = Rational(0);
        m = 1;
    }
}

Quad Quad::sqrtOf(const Rational& r) {
    if (r.n == 0) return Quad(0);
    // sqrt(p/q) = sqrt(p*q)/q
    i128 pq = (i128)i128abs(r.n) * r.d;
    if (pq > INT64_MAX) throw MathError("Numbers too large for exact arithmetic");
    int64_t k, s;
    simplifySqrt((int64_t)pq, k, s);
    Rational coef(k, r.d);
    if (r.n > 0) {
        if (s == 1) return Quad(coef);
        return Quad(Rational(0), coef, s);
    }
    return Quad(Rational(0), coef, -s);  // i*sqrt(s) = sqrt(-s)
}

int64_t Quad::pickM(const Quad& x, const Quad& y) {
    if (x.b.n == 0) return y.m;
    if (y.b.n == 0) return x.m;
    if (x.m != y.m) throw MathError("Unsupported mix of different radicals");
    return x.m;
}

Quad Quad::operator+(const Quad& o) const {
    int64_t mm = pickM(*this, o);
    return Quad(a + o.a, b + o.b, mm);
}
Quad Quad::operator-(const Quad& o) const {
    int64_t mm = pickM(*this, o);
    return Quad(a - o.a, b - o.b, mm);
}
Quad Quad::operator*(const Quad& o) const {
    int64_t mm = pickM(*this, o);
    Rational mr(mm);
    return Quad(a * o.a + b * o.b * mr, a * o.b + b * o.a, mm);
}
Quad Quad::operator/(const Quad& o) const {
    int64_t mm = pickM(*this, o);
    Rational mr(mm);
    Rational den = o.a * o.a - o.b * o.b * mr;
    if (den.n == 0) throw MathError("Division by zero");
    // (a + b√m)(c - d√m) / (c² - d² m)
    Rational na = a * o.a - b * o.b * mr;
    Rational nb = b * o.a - a * o.b;
    return Quad(na / den, nb / den, mm);
}
bool Quad::operator==(const Quad& o) const {
    if (a != o.a) return false;
    if (b.n == 0 && o.b.n == 0) return true;
    return b == o.b && m == o.m;
}
Quad Quad::pow(int e) const {
    if (e < 0) return Quad(1) / pow(-e);
    Quad r(1), base = *this;
    int k = e;
    while (k) {
        if (k & 1) r = r * base;
        k >>= 1;
        if (k) base = base * base;
    }
    return r;
}

int Quad::sign() const {
    if (!isReal()) throw MathError("Cannot order complex numbers");
    if (b.n == 0) return a.sign();
    int sa = a.sign(), sb = b.sign();
    if (sa == 0) return sb;
    if (sa == sb) return sa;
    // opposite signs: compare a² and b² m
    Rational lhs = a * a, rhs = b * b * Rational(m);
    if (lhs > rhs) return sa;
    if (lhs < rhs) return sb;
    return 0;
}

std::string Quad::str() const {
    if (b.n == 0) return fmtRat(a);
    // common denominator
    int64_t L = ilcm(a.d, b.d);
    int64_t A = (int64_t)((i128)a.n * (L / a.d));
    int64_t B = (int64_t)((i128)b.n * (L / b.d));
    // pull out gcd of A,B,L
    int64_t g = igcd(igcd(A, B), L);
    if (g > 1) {
        A /= g;
        B /= g;
        L /= g;
    }
    std::string radical;
    int64_t absm = m < 0 ? -m : m;
    if (m < 0) {
        radical = (absm == 1) ? "i" : "i\xE2\x88\x9A" + std::to_string(absm);
    } else {
        radical = "\xE2\x88\x9A" + std::to_string(absm);
    }
    int64_t absB = B < 0 ? -B : B;
    std::string bterm = (absB == 1) ? radical : std::to_string(absB) + radical;
    std::string num;
    if (A == 0) {
        num = (B < 0 ? std::string(MINUS) : std::string("")) + bterm;
    } else {
        num = fmtInt(A) + (B < 0 ? std::string(" ") + MINUS + " " : std::string(" + ")) + bterm;
    }
    if (L == 1) return num;
    // Parenthesise numerator if it has two terms
    if (A != 0) return "(" + num + ")/" + std::to_string(L);
    return num + "/" + std::to_string(L);
}
