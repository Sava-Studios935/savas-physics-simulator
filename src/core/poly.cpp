#include "poly.h"
#include <algorithm>
#include <cstdio>
#include <set>

Poly Poly::operator+(const Poly& o) const {
    Poly r;
    size_t n = std::max(c.size(), o.c.size());
    r.c.assign(n, Rational(0));
    for (size_t i = 0; i < c.size(); i++) r.c[i] += c[i];
    for (size_t i = 0; i < o.c.size(); i++) r.c[i] += o.c[i];
    r.trim();
    return r;
}
Poly Poly::operator-(const Poly& o) const { return *this + (-o); }
Poly Poly::operator-() const {
    Poly r = *this;
    for (auto& k : r.c) k = -k;
    return r;
}
Poly Poly::operator*(const Poly& o) const {
    if (isZero() || o.isZero()) return Poly();
    Poly r;
    r.c.assign(c.size() + o.c.size() - 1, Rational(0));
    for (size_t i = 0; i < c.size(); i++)
        for (size_t j = 0; j < o.c.size(); j++) r.c[i + j] += c[i] * o.c[j];
    r.trim();
    return r;
}
Poly Poly::scaled(const Rational& k) const {
    Poly r = *this;
    for (auto& v : r.c) v = v * k;
    r.trim();
    return r;
}
Poly Poly::pow(int e) const {
    Poly r(Rational(1)), base = *this;
    int k = e;
    while (k) {
        if (k & 1) r = r * base;
        k >>= 1;
        if (k) base = base * base;
    }
    return r;
}

void Poly::divmod(const Poly& d, Poly& q, Poly& r) const {
    if (d.isZero()) throw MathError("Division by zero polynomial");
    r = *this;
    q = Poly();
    if (degree() < d.degree()) return;
    q.c.assign(degree() - d.degree() + 1, Rational(0));
    while (!r.isZero() && r.degree() >= d.degree()) {
        int sh = r.degree() - d.degree();
        Rational f = r.lead() / d.lead();
        q.c[sh] = f;
        for (size_t i = 0; i < d.c.size(); i++) r.c[i + sh] -= f * d.c[i];
        r.c.back() = Rational(0);  // exact cancel of leading term
        r.trim();
    }
    q.trim();
}

Poly Poly::monic() const {
    if (isZero()) return *this;
    return scaled(Rational(1) / lead());
}

Poly Poly::gcd(Poly a, Poly b) {
    while (!b.isZero()) {
        Poly q, r;
        a.divmod(b, q, r);
        a = b;
        b = r;
    }
    if (a.isZero()) return Poly(Rational(1));
    return a.monic();
}

Poly Poly::derivative() const {
    Poly r;
    for (size_t i = 1; i < c.size(); i++) r.c.push_back(c[i] * Rational((int64_t)i));
    r.trim();
    return r;
}

Rational Poly::eval(const Rational& x) const {
    Rational r(0);
    for (int i = (int)c.size() - 1; i >= 0; i--) r = r * x + c[i];
    return r;
}
double Poly::evalD(double x) const {
    double r = 0;
    for (int i = (int)c.size() - 1; i >= 0; i--) r = r * x + c[i].toDouble();
    return r;
}
Quad Poly::evalQuad(const Quad& x) const {
    Quad r(0);
    for (int i = (int)c.size() - 1; i >= 0; i--) r = r * x + Quad(c[i]);
    return r;
}

Poly Poly::integerized(Rational* scale) const {
    int64_t L = 1;
    for (auto& k : c) L = ilcm(L, k.d);
    Poly r = scaled(Rational(L));
    if (scale) *scale = Rational(L);
    return r;
}

int64_t Poly::contentGcd() const {
    int64_t g = 0;
    for (auto& k : c) g = igcd(g, k.n);
    return g;
}

static std::string coefTerm(const Rational& absc, const std::string& mono) {
    // absc > 0; returns "3x/4", "x/4", "3x", "x"
    if (mono.empty()) return fmtRat(absc);
    if (absc.d == 1) return (absc.n == 1 ? "" : std::to_string(absc.n)) + mono;
    return (absc.n == 1 ? "" : std::to_string(absc.n)) + mono + "/" + std::to_string(absc.d);
}

std::string Poly::str(const std::string& var) const {
    if (isZero()) return "0";
    std::string out;
    bool first = true;
    for (int i = degree(); i >= 0; i--) {
        const Rational& k = c[i];
        if (k.n == 0) continue;
        std::string mono;
        if (i >= 1) mono = var + (i > 1 ? superscript(i) : "");
        Rational ak = k.abs();
        std::string term = coefTerm(ak, mono);
        if (first) {
            out += (k.n < 0 ? "\xE2\x88\x92" : "") + term;
            first = false;
        } else {
            out += (k.n < 0 ? " \xE2\x88\x92 " : " + ") + term;
        }
    }
    return out;
}

std::string fmtDouble(double v, int decimals) {
    if (std::isnan(v)) return "NaN";
    if (std::isinf(v)) return v > 0 ? "\xE2\x88\x9E" : "\xE2\x88\x92\xE2\x88\x9E";
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", decimals, v);
    std::string s = buf;
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0") s = "0";
    if (!s.empty() && s[0] == '-') s = "\xE2\x88\x92" + s.substr(1);
    return s;
}

std::string RealRoot::text() const {
    if (exact) return q.str();
    return fmtDouble(v, 6);
}

std::vector<int64_t> divisorsOf(int64_t v, size_t limit) {
    v = v < 0 ? -v : v;
    std::vector<int64_t> r;
    if (v == 0) return r;
    for (int64_t i = 1; i * i <= v; i++) {
        if (v % i == 0) {
            r.push_back(i);
            if (i != v / i) r.push_back(v / i);
        }
        if (r.size() > limit) break;
        if (i > 3000000) break;
    }
    std::sort(r.begin(), r.end());
    return r;
}

std::vector<std::pair<Rational, int>> extractRationalRoots(const Poly& p0, Poly& remaining) {
    std::vector<std::pair<Rational, int>> roots;
    Poly p = p0.integerized();
    int64_t g = p.contentGcd();
    if (g > 1) p = p.scaled(Rational(1, g));
    // root 0
    int zeros = 0;
    while (!p.isZero() && p.c[0].n == 0) {
        p.c.erase(p.c.begin());
        zeros++;
    }
    if (zeros) roots.push_back({Rational(0), zeros});
    bool found = true;
    while (found && p.degree() >= 1) {
        found = false;
        int64_t a0 = p.c[0].n, an = p.c.back().n;
        auto num = divisorsOf(a0);
        auto den = divisorsOf(an);
        std::set<std::pair<int64_t, int64_t>> seen;
        std::vector<Rational> cands;
        for (int64_t pn : num)
            for (int64_t qd : den) {
                if (igcd(pn, qd) != 1) continue;
                cands.push_back(Rational(pn, qd));
                cands.push_back(Rational(-pn, qd));
            }
        std::sort(cands.begin(), cands.end(), [](const Rational& x, const Rational& y) {
            double ax = std::fabs(x.toDouble()), ay = std::fabs(y.toDouble());
            if (ax != ay) return ax < ay;
            return x.toDouble() > y.toDouble();
        });
        for (auto& r : cands) {
            if (p.eval(r).n == 0) {
                int mult = 0;
                Poly lin = Poly::fromCoeffs({-r, Rational(1)});
                while (p.degree() >= 1) {
                    Poly q, rem;
                    p.divmod(lin, q, rem);
                    if (!rem.isZero()) break;
                    p = q;
                    mult++;
                }
                roots.push_back({r, mult});
                found = true;
                break;
            }
        }
    }
    remaining = p;
    return roots;
}

// ---------- numeric real roots ----------
static double cauchyBound(const Poly& p) {
    double an = std::fabs(p.lead().toDouble());
    double m = 0;
    for (int i = 0; i < p.degree(); i++) m = std::max(m, std::fabs(p.c[i].toDouble()) / an);
    return 1 + m;
}

static void numericRootsRec(const Poly& p, std::vector<double>& out) {
    // Real roots of p (assumed square-free), via roots of derivative as breakpoints.
    int deg = p.degree();
    if (deg < 1) return;
    double B = cauchyBound(p) + 1;
    if (deg == 1) {
        out.push_back(-p.c[0].toDouble() / p.c[1].toDouble());
        return;
    }
    std::vector<double> crit;
    numericRootsRec(p.derivative(), crit);
    std::sort(crit.begin(), crit.end());
    std::vector<double> pts;
    pts.push_back(-B);
    for (double c : crit) pts.push_back(c);
    pts.push_back(B);
    for (size_t i = 0; i + 1 < pts.size(); i++) {
        double lo = pts[i], hi = pts[i + 1];
        double flo = p.evalD(lo), fhi = p.evalD(hi);
        if (flo == 0) {
            if (out.empty() || std::fabs(out.back() - lo) > 1e-9) out.push_back(lo);
            continue;
        }
        if (fhi == 0) continue;  // picked up next interval
        if ((flo < 0) == (fhi < 0)) continue;
        for (int it = 0; it < 200; it++) {
            double mid = 0.5 * (lo + hi);
            double fm = p.evalD(mid);
            if (fm == 0) {
                lo = hi = mid;
                break;
            }
            if ((fm < 0) == (flo < 0)) {
                lo = mid;
                flo = fm;
            } else
                hi = mid;
        }
        double r = 0.5 * (lo + hi);
        // Newton polish
        Poly d = p.derivative();
        for (int it = 0; it < 4; it++) {
            double dv = d.evalD(r);
            if (dv == 0) break;
            double nr = r - p.evalD(r) / dv;
            if (std::fabs(nr - r) < 1e-15 * (1 + std::fabs(r))) {
                r = nr;
                break;
            }
            r = nr;
        }
        out.push_back(r);
    }
}

std::vector<RealRoot> realRoots(const Poly& p0) {
    std::vector<RealRoot> res;
    if (p0.degree() < 1) return res;
    Poly rem;
    auto rr = extractRationalRoots(p0, rem);
    for (auto& pr : rr) {
        RealRoot r;
        r.v = pr.first.toDouble();
        r.exact = true;
        r.q = Quad(pr.first);
        r.mult = pr.second;
        res.push_back(r);
    }
    if (rem.degree() == 2) {
        Rational a = rem.c[2], b = rem.c[1], c = rem.c[0];
        Rational D = b * b - Rational(4) * a * c;
        if (D.sign() > 0) {
            Quad sq = Quad::sqrtOf(D);
            Quad twoA(a * Rational(2));
            Quad r1 = (Quad(-b) + sq) / twoA;
            Quad r2 = (Quad(-b) - sq) / twoA;
            RealRoot x1, x2;
            x1.v = r1.re();
            x1.exact = true;
            x1.q = r1;
            x2.v = r2.re();
            x2.exact = true;
            x2.q = r2;
            res.push_back(x1);
            res.push_back(x2);
        } else if (D.sign() == 0) {
            RealRoot x;
            x.v = (-b / (a * Rational(2))).toDouble();
            x.exact = true;
            x.q = Quad(-b / (a * Rational(2)));
            x.mult = 2;
            res.push_back(x);
        }
    } else if (rem.degree() >= 3) {
        Poly g = Poly::gcd(rem, rem.derivative());
        Poly sf = rem, q, r;
        if (g.degree() >= 1) rem.divmod(g, sf, r);
        std::vector<double> nums;
        numericRootsRec(sf, nums);
        for (double v : nums) {
            RealRoot x;
            x.v = v;
            x.exact = false;
            res.push_back(x);
        }
    } else if (rem.degree() == 1) {
        RealRoot x;
        Rational r = -rem.c[0] / rem.c[1];
        x.v = r.toDouble();
        x.exact = true;
        x.q = Quad(r);
        res.push_back(x);
    }
    std::sort(res.begin(), res.end(), [](const RealRoot& a, const RealRoot& b) { return a.v < b.v; });
    return res;
}
