// Exact rational arithmetic with overflow detection.
#pragma once
#include <cstdint>
#include <cmath>
#include <stdexcept>
#include <string>

struct MathError : std::runtime_error {
    explicit MathError(const std::string& m) : std::runtime_error(m) {}
};

using i128 = __int128;

inline i128 i128abs(i128 v) { return v < 0 ? -v : v; }
inline i128 i128gcd(i128 a, i128 b) {
    a = i128abs(a);
    b = i128abs(b);
    while (b) {
        i128 t = a % b;
        a = b;
        b = t;
    }
    return a;
}

inline int64_t igcd(int64_t a, int64_t b) { return (int64_t)i128gcd(a, b); }
inline int64_t ilcm(int64_t a, int64_t b) {
    if (a == 0 || b == 0) return 0;
    i128 r = i128abs((i128)a / igcd(a, b) * b);
    if (r > INT64_MAX) throw MathError("Numbers too large for exact arithmetic");
    return (int64_t)r;
}

class Rational {
public:
    int64_t n = 0, d = 1;

    Rational() {}
    Rational(int v) : n(v), d(1) {}
    Rational(int64_t v) : n(v), d(1) {}
    Rational(int64_t num, int64_t den) { assign(num, den); }

    static Rational make(i128 num, i128 den) {
        Rational r;
        r.assign(num, den);
        return r;
    }

    bool isInt() const { return d == 1; }
    bool isZero() const { return n == 0; }
    int sign() const { return n > 0 ? 1 : (n < 0 ? -1 : 0); }
    double toDouble() const { return (double)n / (double)d; }
    Rational abs() const { return n < 0 ? Rational::make(-(i128)n, d) : *this; }
    Rational operator-() const { return Rational::make(-(i128)n, d); }

    Rational operator+(const Rational& o) const { return make((i128)n * o.d + (i128)o.n * d, (i128)d * o.d); }
    Rational operator-(const Rational& o) const { return make((i128)n * o.d - (i128)o.n * d, (i128)d * o.d); }
    Rational operator*(const Rational& o) const { return make((i128)n * o.n, (i128)d * o.d); }
    Rational operator/(const Rational& o) const {
        if (o.n == 0) throw MathError("Division by zero");
        return make((i128)n * o.d, (i128)d * o.n);
    }
    Rational& operator+=(const Rational& o) { return *this = *this + o; }
    Rational& operator-=(const Rational& o) { return *this = *this - o; }
    Rational& operator*=(const Rational& o) { return *this = *this * o; }
    Rational& operator/=(const Rational& o) { return *this = *this / o; }

    bool operator==(const Rational& o) const { return n == o.n && d == o.d; }
    bool operator!=(const Rational& o) const { return !(*this == o); }
    bool operator<(const Rational& o) const { return (i128)n * o.d < (i128)o.n * d; }
    bool operator>(const Rational& o) const { return o < *this; }
    bool operator<=(const Rational& o) const { return !(o < *this); }
    bool operator>=(const Rational& o) const { return !(*this < o); }

    Rational pow(int e) const {
        if (e == 0) return Rational(1);
        if (e < 0) {
            if (n == 0) throw MathError("Division by zero");
            return Rational::make(d, n).pow(-e);
        }
        Rational result(1), base = *this;
        int k = e;
        while (k) {
            if (k & 1) result = result * base;
            k >>= 1;
            if (k) base = base * base;
        }
        return result;
    }

    // Plain ASCII-ish text: "3", "-3/2".
    std::string plain() const {
        if (d == 1) return std::to_string(n);
        return std::to_string(n) + "/" + std::to_string(d);
    }

private:
    void assign(i128 num, i128 den) {
        if (den == 0) throw MathError("Division by zero");
        if (den < 0) {
            num = -num;
            den = -den;
        }
        i128 g = i128gcd(num, den);
        if (g > 1) {
            num /= g;
            den /= g;
        }
        if (num > INT64_MAX || num < -INT64_MAX || den > INT64_MAX)
            throw MathError("Numbers too large for exact arithmetic");
        n = (int64_t)num;
        d = (int64_t)den;
    }
};

// A simple rational strictly between lo and hi (lo < hi): prefers 0, then small integers,
// then a Stern-Brocot mediant.
inline Rational simplestRationalBetween(double lo, double hi) {
    if (lo < 0 && hi > 0) return Rational(0);
    if (lo >= 0) {
        double k = std::floor(lo) + 1;
        if (k < hi) return Rational((int64_t)k);
    } else {  // hi <= 0
        double k = std::ceil(hi) - 1;
        if (k > lo) return Rational((int64_t)k);
    }
    int64_t a = (int64_t)std::floor(lo);
    int64_t ln = a, ld = 1, hn = a + 1, hd = 1;
    for (int it = 0; it < 200; it++) {
        int64_t mn = ln + hn, md = ld + hd;
        double v = (double)mn / (double)md;
        if (v > lo && v < hi) return Rational(mn, md);
        if (v <= lo) { ln = mn; ld = md; } else { hn = mn; hd = md; }
    }
    return Rational((int64_t)std::llround((lo + hi) / 2 * 1000), 1000);
}
