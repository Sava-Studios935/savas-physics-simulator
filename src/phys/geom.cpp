#include "geom.h"
#include <algorithm>
#include <cmath>
#include <list>

namespace phys {
static const double PI = 3.14159265358979323846;

double polyArea(const Poly& p) {
    double a = 0;
    for (size_t i = 0, n = p.size(); i < n; i++) a += p[i].cross(p[(i + 1) % n]);
    return 0.5 * a;
}
Vec2 polyCentroid(const Poly& p) {
    double a = 0;
    Vec2 c;
    for (size_t i = 0, n = p.size(); i < n; i++) {
        double cr = p[i].cross(p[(i + 1) % n]);
        a += cr;
        c += (p[i] + p[(i + 1) % n]) * cr;
    }
    if (std::fabs(a) < 1e-300) return p.empty() ? Vec2() : p[0];
    return c / (3.0 * a);
}
double polyPolarMoment(const Poly& p) {
    double J = 0;
    for (size_t i = 0, n = p.size(); i < n; i++) {
        const Vec2 &a = p[i], &b = p[(i + 1) % n];
        double cr = a.cross(b);
        J += cr * (a.x * a.x + a.x * b.x + b.x * b.x + a.y * a.y + a.y * b.y + b.y * b.y);
    }
    return J / 12.0;
}
void makeCCW(Poly& p) {
    if (polyArea(p) < 0) std::reverse(p.begin(), p.end());
}
bool isConvex(const Poly& p) {
    size_t n = p.size();
    if (n < 3) return false;
    for (size_t i = 0; i < n; i++) {
        Vec2 a = p[(i + 1) % n] - p[i], b = p[(i + 2) % n] - p[(i + 1) % n];
        if (a.cross(b) < -1e-12) return false;
    }
    return true;
}
static bool segInter(Vec2 a, Vec2 b, Vec2 c, Vec2 d) {
    auto o = [](Vec2 p, Vec2 q, Vec2 r) { return (q - p).cross(r - p); };
    double d1 = o(c, d, a), d2 = o(c, d, b), d3 = o(a, b, c), d4 = o(a, b, d);
    return ((d1 > 0) != (d2 > 0)) && ((d3 > 0) != (d4 > 0)) && std::fabs(d1) > 1e-12 && std::fabs(d2) > 1e-12 && std::fabs(d3) > 1e-12 && std::fabs(d4) > 1e-12;
}
bool isSimple(const Poly& p) {
    size_t n = p.size();
    if (n < 3) return false;
    for (size_t i = 0; i < n; i++)
        for (size_t j = i + 2; j < n; j++) {
            if (i == 0 && j == n - 1) continue;
            if (segInter(p[i], p[(i + 1) % n], p[j], p[(j + 1) % n])) return false;
        }
    return true;
}
Poly convexHull(Poly pts) {
    std::sort(pts.begin(), pts.end(), [](const Vec2& a, const Vec2& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    size_t n = pts.size();
    if (n < 3) return pts;
    Poly h(2 * n);
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        while (k >= 2 && (h[k - 1] - h[k - 2]).cross(pts[i] - h[k - 2]) <= 0) k--;
        h[k++] = pts[i];
    }
    for (size_t i = n - 1, t = k + 1; i > 0; i--) {
        while (k >= t && (h[k - 1] - h[k - 2]).cross(pts[i - 1] - h[k - 2]) <= 0) k--;
        h[k++] = pts[i - 1];
    }
    h.resize(k - 1);
    return h;
}

std::vector<std::array<int, 3>> triangulate(const Poly& p) {
    std::vector<std::array<int, 3>> tris;
    int n = (int)p.size();
    if (n < 3) return tris;
    std::vector<int> idx(n);
    for (int i = 0; i < n; i++) idx[i] = i;
    int guard = 0;
    while (idx.size() > 3 && guard++ < 10000) {
        bool cut = false;
        int m = (int)idx.size();
        for (int i = 0; i < m; i++) {
            int ia = idx[(i + m - 1) % m], ib = idx[i], ic = idx[(i + 1) % m];
            Vec2 a = p[ia], b = p[ib], c = p[ic];
            if ((b - a).cross(c - b) <= 1e-12) continue;  // reflex or flat
            bool ok = true;
            for (int j = 0; j < m && ok; j++) {
                int k = idx[j];
                if (k == ia || k == ib || k == ic) continue;
                Vec2 q = p[k];
                if ((b - a).cross(q - a) >= -1e-12 && (c - b).cross(q - b) >= -1e-12 && (a - c).cross(q - c) >= -1e-12) ok = false;
            }
            if (!ok) continue;
            tris.push_back({ia, ib, ic});
            idx.erase(idx.begin() + i);
            cut = true;
            break;
        }
        if (!cut) {
            // remove a flat vertex if any, otherwise fail
            bool removed = false;
            int mm = (int)idx.size();
            for (int i = 0; i < mm; i++) {
                Vec2 a = p[idx[(i + mm - 1) % mm]], b = p[idx[i]], c = p[idx[(i + 1) % mm]];
                if (std::fabs((b - a).cross(c - b)) <= 1e-12) { idx.erase(idx.begin() + i); removed = true; break; }
            }
            if (!removed) return {};
        }
    }
    if (idx.size() == 3) tris.push_back({idx[0], idx[1], idx[2]});
    return tris;
}

static bool mergePieces(const Poly& v, std::vector<int>& A, const std::vector<int>& B, int maxVerts) {
    int na = (int)A.size(), nb = (int)B.size();
    for (int i = 0; i < na; i++) {
        int a0 = A[i], a1 = A[(i + 1) % na];
        for (int j = 0; j < nb; j++) {
            if (B[j] == a1 && B[(j + 1) % nb] == a0) {
                std::vector<int> M;
                for (int k = 0; k < na; k++) M.push_back(A[(i + 1 + k) % na]);   // starts at a1 ... ends at a0
                // M = a1 .. a0 (around A); append B from after a0-position: B goes a1->a0 on the shared edge reversed
                // B order: ..., a1(at j), a0(at j+1) ...  walk B from j+2 up to j-1
                std::vector<int> N = M;
                for (int k = 2; k < nb; k++) N.push_back(B[(j + k) % nb]);
                if ((int)N.size() > maxVerts) return false;
                Poly pts;
                for (int q : N) pts.push_back(v[q]);
                // convexity (allow collinear)
                size_t n = pts.size();
                for (size_t q = 0; q < n; q++) {
                    Vec2 u = pts[(q + 1) % n] - pts[q], w = pts[(q + 2) % n] - pts[(q + 1) % n];
                    if (u.cross(w) < -1e-10) return false;
                }
                A = N;
                return true;
            }
        }
    }
    return false;
}

std::vector<Poly> convexDecompose(const Poly& ccw, int maxVerts) {
    std::vector<Poly> out;
    if (isConvex(ccw) && (int)ccw.size() <= maxVerts) { out.push_back(ccw); return out; }
    auto tris = triangulate(ccw);
    if (tris.empty()) {
        Poly h = convexHull(ccw);
        if (h.size() >= 3) out.push_back(h);
        return out;
    }
    std::vector<std::vector<int>> pieces;
    for (auto& t : tris) pieces.push_back({t[0], t[1], t[2]});
    bool changed = true;
    while (changed) {
        changed = false;
        for (size_t i = 0; i < pieces.size() && !changed; i++)
            for (size_t j = 0; j < pieces.size() && !changed; j++) {
                if (i == j) continue;
                if (mergePieces(ccw, pieces[i], pieces[j], maxVerts)) {
                    pieces.erase(pieces.begin() + j);
                    changed = true;
                }
            }
    }
    for (auto& pc : pieces) {
        Poly q;
        for (int k : pc) q.push_back(ccw[k]);
        if (std::fabs(polyArea(q)) > 1e-9) out.push_back(q);
    }
    return out;
}

Poly clipY(const Poly& poly, double level, bool keepBelow) {
    Poly out;
    size_t n = poly.size();
    auto inside = [&](const Vec2& p) { return keepBelow ? p.y <= level : p.y >= level; };
    for (size_t i = 0; i < n; i++) {
        Vec2 a = poly[i], b = poly[(i + 1) % n];
        bool ia = inside(a), ib = inside(b);
        if (ia) out.push_back(a);
        if (ia != ib) {
            double t = (level - a.y) / (b.y - a.y);
            out.push_back(Vec2(a.x + t * (b.x - a.x), level));
        }
    }
    return out;
}

Poly ellipseOutline(double a, double b, int n) {
    Poly p;
    for (int i = 0; i < n; i++) {
        double t = 2 * PI * i / n;
        p.push_back(Vec2(a * std::cos(t), b * std::sin(t)));
    }
    return p;
}
Poly sectorOutline(double R, double sweep, int n) {
    Poly p;
    p.push_back(Vec2(0, 0));
    for (int i = 0; i <= n; i++) {
        double t = -sweep / 2 + sweep * i / n;
        p.push_back(Vec2(R * std::cos(t), R * std::sin(t)));
    }
    makeCCW(p);
    return p;
}
Poly starOutline(double R, double ratio, int k) {
    Poly p;
    for (int i = 0; i < 2 * k; i++) {
        double t = PI / 2 + PI * i / k;
        double r = (i % 2 == 0) ? R : R * ratio;
        p.push_back(Vec2(r * std::cos(t), r * std::sin(t)));
    }
    return p;
}
Poly capsuleOutline(double length, double dia, int nCap) {
    double r = dia / 2, h = std::max(0.0, length / 2 - r);
    Poly p;
    for (int i = 0; i <= nCap; i++) {
        double t = -PI / 2 + PI * i / nCap;
        p.push_back(Vec2(h + r * std::cos(t), r * std::sin(t)));
    }
    for (int i = 0; i <= nCap; i++) {
        double t = PI / 2 + PI * i / nCap;
        p.push_back(Vec2(-h + r * std::cos(t), r * std::sin(t)));
    }
    return p;
}

}  // namespace phys
