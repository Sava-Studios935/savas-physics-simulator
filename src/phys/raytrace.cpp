#include "raytrace.h"
#include <algorithm>
#include <cmath>

namespace phys {
namespace rt {
namespace {
const double kPi = 3.14159265358979323846;
inline V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.y + b.y}; }
inline V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.y - b.y}; }
inline V2 operator*(V2 a, double s) { return {a.x * s, a.y * s}; }
inline double dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
inline double cross(V2 a, V2 b) { return a.x * b.y - a.y * b.x; }
inline double len(V2 a) { return std::sqrt(dot(a, a)); }
inline V2 unit(V2 a) { double l = len(a); return l > 0 ? a * (1 / l) : V2{1, 0}; }
inline V2 rot(V2 a, double ang) { double c = std::cos(ang), s = std::sin(ang); return {a.x * c - a.y * s, a.x * s + a.y * c}; }
const double EPS = 1e-9;

struct Ray { V2 p, d; double wl, I; int inside; int depth; bool probe; };

struct Hit {
    double t = 1e300;
    int elem = -1;
    V2 normal;          // unit, facing against the incoming ray
    V2 outward;         // outward normal of the surface (glass) - same as normal when entering
    double param = 0;   // position along a segment, -1..1
    int edge = -1;
};

// segment hit: returns t (distance along ray) or <0
bool hitSegment(V2 p, V2 d, V2 a, V2 b, double& t, double& u) {
    V2 e = b - a;
    double den = cross(d, e);
    if (std::fabs(den) < 1e-14) return false;
    V2 ap = a - p;
    t = cross(ap, e) / den;
    u = cross(ap, d) / den;
    return t > EPS && u >= 0 && u <= 1;
}

struct Prim { std::vector<V2> pts; };   // polygon corners (world)
}  // namespace

double refractiveIndex(const Element& e, double nm, bool dispersion) {
    if (!dispersion) return e.n;
    double l = nm / 1000.0;
    // Cauchy: n = n_d + B (1/l^2 - 1/0.589^2); B ~ 0.0042 um^2 for crown glass, scaled so that high-index materials disperse a bit more
    double B = 0.0042 * e.dispersion * (e.n - 1.0) / 0.5;
    return e.n + B * (1.0 / (l * l) - 1.0 / (0.5893 * 0.5893));
}

std::vector<V2> polygonCorners(const Element& e) {
    std::vector<V2> c;
    int n = std::max(3, e.sides);
    for (int i = 0; i < n; i++) {
        double a = kPi / 2 + 2 * kPi * i / n;
        if (n == 4) a += kPi / 4;
        V2 q{std::cos(a) * e.size, std::sin(a) * e.size};
        if (n == 4) q.x *= e.aspect;
        c.push_back(e.pos + rot(q, e.angle));
    }
    return c;
}

Result trace(const std::vector<Source>& sources, const std::vector<Element>& els, const Options& opt) {
    Result res;
    res.screenBins.assign(els.size(), {});
    res.screenTotal.assign(els.size(), 0.0);
    for (size_t i = 0; i < els.size(); i++) if (els[i].kind == Kind::Screen) res.screenBins[i].assign(48, 0.0);
    std::vector<Prim> polys(els.size());
    for (size_t i = 0; i < els.size(); i++) if (els[i].kind == Kind::Polygon) polys[i].pts = polygonCorners(els[i]);

    std::vector<Ray> stack;
    for (size_t si = 0; si < sources.size(); si++) {
        const Source& s = sources[si];
        int cnt = std::max(1, s.count);
        std::vector<double> wls;
        if (s.white) for (int k = 0; k < 7; k++) wls.push_back(400 + 50.0 * k); else wls.push_back(s.wavelength);
        for (int k = 0; k < cnt; k++) {
            V2 p = s.pos, d{std::cos(s.angle), std::sin(s.angle)};
            double frac = cnt > 1 ? (double)k / (cnt - 1) - 0.5 : 0.0;
            if (s.type == SourceType::Beam) p = s.pos + rot(V2{0, 1}, s.angle) * (frac * s.width);
            else if (s.type == SourceType::Fan) d = rot(d, frac * s.spread);
            else if (s.type == SourceType::Point) d = rot(d, 2 * kPi * k / cnt);
            else if (s.type == SourceType::Ray) { p = s.pos; }
            bool probe = (si == 0) && (k == (cnt - 1) / 2) && s.type != SourceType::Point;
            for (double wl : wls) stack.push_back({p, d, wl, s.intensity / (double)wls.size() * (s.white ? 1.0 : 1.0), -1, 0, probe && (!s.white || wl == 550 || wl == 500)});
        }
    }
    // process rays depth first
    while (!stack.empty()) {
        Ray r = stack.back(); stack.pop_back();
        if (res.segments.size() >= opt.maxSegments) { res.truncated = true; break; }
        // nearest hit
        Hit h;
        for (size_t i = 0; i < els.size(); i++) {
            const Element& e = els[i];
            double t, u;
            V2 ax{std::cos(e.angle), std::sin(e.angle)};
            switch (e.kind) {
                case Kind::Mirror: case Kind::Screen: case Kind::Splitter: case Kind::Lens: {
                    V2 along = e.kind == Kind::Lens ? rot(ax, kPi / 2) : ax;   // lens: element angle is its optical axis
                    V2 a = e.pos - along * (e.size / 2), b = e.pos + along * (e.size / 2);
                    if (hitSegment(r.p, r.d, a, b, t, u) && t < h.t) {
                        h.t = t; h.elem = (int)i; h.param = 2 * u - 1;
                        V2 nrm = unit(V2{-along.y, along.x});
                        if (dot(nrm, r.d) > 0) nrm = nrm * -1;
                        h.normal = nrm; h.outward = nrm;
                    }
                    break;
                }
                case Kind::CurvedMirror: {
                    V2 cen = e.pos + ax * e.R;
                    // ray-circle intersections
                    V2 oc = r.p - cen;
                    double b = dot(oc, r.d), c = dot(oc, oc) - e.R * e.R, disc = b * b - c;
                    if (disc < 0) break;
                    double sq = std::sqrt(disc);
                    for (double tt : {-b - sq, -b + sq}) {
                        if (tt <= EPS || tt >= h.t) continue;
                        V2 q = r.p + r.d * tt;
                        V2 rad = unit(q - cen);                 // from centre to the point
                        V2 vdir = unit(e.pos - cen);            // from the centre to the vertex
                        double ang = std::acos(std::clamp(dot(rad, vdir), -1.0, 1.0));
                        double half = std::asin(std::min(1.0, e.size / (2 * e.R)));
                        if (ang > half) continue;
                        h.t = tt; h.elem = (int)i; h.param = 0;
                        V2 nrm = rad; if (dot(nrm, r.d) > 0) nrm = nrm * -1;
                        h.normal = nrm; h.outward = nrm;
                    }
                    break;
                }
                case Kind::Polygon: {
                    const auto& P = polys[i].pts;
                    int n = (int)P.size();
                    for (int k = 0; k < n; k++) {
                        V2 a = P[k], b = P[(k + 1) % n];
                        if (hitSegment(r.p, r.d, a, b, t, u) && t < h.t) {
                            V2 ed = b - a;
                            V2 out = unit(V2{ed.y, -ed.x});               // counter-clockwise polygon: outward normal
                            h.t = t; h.elem = (int)i; h.edge = k; h.outward = out;
                            h.normal = dot(out, r.d) > 0 ? out * -1 : out;
                        }
                    }
                    break;
                }
                case Kind::Ball: {
                    V2 oc = r.p - e.pos;
                    double b = dot(oc, r.d), c = dot(oc, oc) - e.size * e.size, disc = b * b - c;
                    if (disc < 0) break;
                    double sq = std::sqrt(disc);
                    for (double tt : {-b - sq, -b + sq}) {
                        if (tt <= EPS || tt >= h.t) continue;
                        V2 q = r.p + r.d * tt;
                        V2 out = unit(q - e.pos);
                        h.t = tt; h.elem = (int)i; h.outward = out;
                        h.normal = dot(out, r.d) > 0 ? out * -1 : out;
                    }
                    break;
                }
            }
        }
        if (h.elem < 0) { res.segments.push_back({r.p, r.p + r.d * opt.range, r.wl, r.I}); continue; }
        V2 q = r.p + r.d * h.t;
        res.segments.push_back({r.p, q, r.wl, r.I});
        if (r.depth >= opt.maxDepth) continue;
        const Element& e = els[h.elem];
        double cosI = std::clamp(-dot(r.d, h.normal), 0.0, 1.0);
        double thetaI = std::acos(cosI);
        auto note = [&](const char* what, double thT, double n1, double n2) {
            if (r.probe) res.probe.push_back({h.elem, q, what, thetaI, thT, n1, n2});
        };
        auto reflectDir = [&](V2 d, V2 nrm) { return unit(d - nrm * (2 * dot(d, nrm))); };
        switch (e.kind) {
            case Kind::Mirror: case Kind::CurvedMirror: {
                V2 nd = reflectDir(r.d, h.normal);
                note("reflection", thetaI, 1, 1);
                stack.push_back({q, nd, r.wl, r.I, r.inside, r.depth + 1, r.probe});
                break;
            }
            case Kind::Splitter: {
                V2 nd = reflectDir(r.d, h.normal);
                note("split", thetaI, 1, 1);
                stack.push_back({q, nd, r.wl, r.I * 0.5, r.inside, r.depth + 1, false});
                stack.push_back({q, r.d, r.wl, r.I * 0.5, r.inside, r.depth + 1, r.probe});
                break;
            }
            case Kind::Screen: {
                int k = std::clamp((int)std::floor((h.param * 0.5 + 0.5) * 48), 0, 47);
                res.screenBins[h.elem][k] += r.I;
                res.screenTotal[h.elem] += r.I;
                note("absorbed", 0, 1, 1);
                break;
            }
            case Kind::Lens: {
                // ideal thin lens: optical axis = element direction; the ray slope changes by -h/f (exact for any ray angle)
                V2 ax{std::cos(e.angle), std::sin(e.angle)};
                V2 tr = rot(ax, kPi / 2);
                double hgt = h.param * e.size / 2;
                double a = dot(r.d, ax), b = dot(r.d, tr);
                double sg = a >= 0 ? 1.0 : -1.0;
                V2 axS = ax * sg, trS = tr * sg;
                double slope = (std::fabs(a) > 1e-12 ? (b * sg) / std::fabs(a) : 1e12) - (std::fabs(e.f) > 1e-12 ? hgt * sg / e.f : 0.0);
                V2 nd = unit(axS + trS * slope);
                double thT = std::atan2(std::fabs(dot(nd, tr)), std::fabs(dot(nd, ax)));
                note("lens", thT, 1, 1);
                stack.push_back({q, nd, r.wl, r.I, r.inside, r.depth + 1, r.probe});
                break;
            }
            case Kind::Polygon: case Kind::Ball: {
                bool entering = dot(r.d, h.outward) < 0;
                double nGlass = refractiveIndex(e, r.wl, opt.dispersion);
                double n1, n2;
                if (entering) { n1 = r.inside >= 0 && r.inside != h.elem ? refractiveIndex(els[r.inside], r.wl, opt.dispersion) : 1.0; n2 = nGlass; }
                else { n1 = nGlass; n2 = 1.0; }
                double eta = n1 / n2;
                double k = 1 - eta * eta * (1 - cosI * cosI);
                V2 refl = reflectDir(r.d, h.normal);
                int newInside = entering ? h.elem : -1;
                if (k < 0) {   // total internal reflection
                    note("total internal reflection", thetaI, n1, n2);
                    stack.push_back({q, refl, r.wl, r.I, r.inside, r.depth + 1, r.probe});
                    break;
                }
                double cosT = std::sqrt(k);
                V2 tdir = unit(r.d * eta + h.normal * (eta * cosI - cosT));
                note("refraction", std::acos(std::clamp(cosT, 0.0, 1.0)), n1, n2);
                double R = 0;
                if (opt.fresnel) {
                    double rs = (n1 * cosI - n2 * cosT) / (n1 * cosI + n2 * cosT);
                    double rp = (n1 * cosT - n2 * cosI) / (n1 * cosT + n2 * cosI);
                    R = 0.5 * (rs * rs + rp * rp);
                }
                if (R * r.I >= opt.minIntensity) stack.push_back({q, refl, r.wl, r.I * R, r.inside, r.depth + 1, false});
                stack.push_back({q, tdir, r.wl, r.I * (1 - R), newInside, r.depth + 1, r.probe});
                break;
            }
        }
    }
    return res;
}

}  // namespace rt
}  // namespace phys
