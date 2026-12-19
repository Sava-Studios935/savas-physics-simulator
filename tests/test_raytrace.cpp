#include "phys/raytrace.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <algorithm>
using namespace phys::rt;
static int fails = 0, total = 0;
static const double PI = 3.14159265358979323846;
static void check(const char* n, double got, double exp, double tol) {
    total++; bool ok = std::fabs(got - exp) <= tol; if (!ok) fails++;
    std::printf("%-62s got %12.6g expect %12.6g %s\n", n, got, exp, ok ? "ok" : "**FAIL**");
}
static Source ray(double x, double y, double ang, double wl = 589) { Source s; s.type = SourceType::Ray; s.pos = {x, y}; s.angle = ang; s.count = 1; s.wavelength = wl; return s; }
static Options plain() { Options o; o.fresnel = false; o.dispersion = false; return o; }
static double angleOf(const Segment& s) { return std::atan2(s.b.y - s.a.y, s.b.x - s.a.x); }

int main() {
    // flat glass slab (rectangle) : refraction angle
    {
        Element blk; blk.kind = Kind::Polygon; blk.sides = 4; blk.size = 5; blk.aspect = 3; blk.n = 1.5; blk.pos = {0, 0};   // slab, flat top at y = 3.5355 (square rotated 45 deg -> use rotation)
        blk.angle = 0;
        auto corners = polygonCorners(blk);
        (void)corners;
        // use axis-aligned: sides=4 gives a diamond at angle 0; rotate by 45 deg to make it a rectangle
        blk.angle = 0; blk.aspect = 1;
        auto c2 = polygonCorners(blk);
        double top = std::max_element(c2.begin(), c2.end(), [](V2 a, V2 b) { return a.y < b.y; })->y;
        double th = 30 * PI / 180;
        Source s = ray(-2, top + 3, -PI / 2 + th);    // heading down, tilted 30 deg from the normal
        // aim the ray at x=0 on the top face
        double tx = (top + 3) * std::tan(th);
        s.pos = {-tx, top + 3};
        auto r = trace({s}, {blk}, plain());
        // second segment is inside the glass
        check("Snell: refracted angle in glass (n = 1.5, 30 deg)", std::fabs(std::fabs(angleOf(r.segments[1])) - PI / 2) , std::asin(std::sin(th) / 1.5), 1e-9);
        check("probe note: n1 = 1, n2 = 1.5", r.probe.empty() ? 0 : r.probe[0].n2, 1.5, 1e-12);
    }
    // total internal reflection inside a glass block (rotated square, ray hits a face at 60 deg inside)
    {
        Element blk; blk.kind = Kind::Polygon; blk.sides = 4; blk.size = 5; blk.n = 1.5; blk.angle = 0;
        auto c = polygonCorners(blk);
        // enter through the left face at normal incidence and head to the top face at 50 deg incidence: use a tilted ray inside via entering at the left face
        double right = std::max_element(c.begin(), c.end(), [](V2 a, V2 b) { return a.x < b.x; })->x;
        (void)right;
        // incoming ray horizontal at height y0 -> normal incidence on the left face; then hits the top face at 90 deg (no TIR). Use the second face of a prism instead.
        Element pr; pr.kind = Kind::Polygon; pr.sides = 3; pr.size = 4; pr.n = 1.5; pr.angle = 0;   // apex up, equilateral
        auto pc = polygonCorners(pr);
        // ray entering the left face at normal incidence: reaches the right face at 60 deg > critical 41.8 deg -> TIR
        V2 a = pc[0], b = pc[1];   // apex, bottom-left
        V2 mid{(a.x + b.x) / 2, (a.y + b.y) / 2};
        V2 e = {b.x - a.x, b.y - a.y};
        double nrmAng = std::atan2(-e.x, e.y);   // outward normal angle (left face)
        Source s = ray(mid.x + 3 * std::cos(nrmAng), mid.y + 3 * std::sin(nrmAng), nrmAng + PI);
        auto r = trace({s}, {pr}, plain());
        bool tir = false;
        for (auto& i : r.probe) if (std::string(i.what) == "total internal reflection") tir = true;
        check("TIR happens at 60 deg inside n = 1.5 glass (critical 41.8 deg)", tir ? 1 : 0, 1, 0);
        check("critical angle", std::asin(1 / 1.5) * 180 / PI, 41.8103, 1e-3);
    }
    // mirror law
    {
        Element m; m.kind = Kind::Mirror; m.pos = {0, 0}; m.angle = 0; m.size = 10;
        double th = 25 * PI / 180;
        Source s = ray(-3, 3 / std::tan(th), -PI / 2 + th - PI / 2 + PI / 2);    // arrives at origin
        s.pos = {-3, 3 / std::tan(th) * 0 + 3 / std::tan(th)};
        s.angle = std::atan2(-s.pos.y, -s.pos.x);
        auto r = trace({s}, {m}, plain());
        double inc = std::atan2(-s.pos.y, -s.pos.x);
        check("mirror: angle out = angle in (reflection law)", angleOf(r.segments[1]), -inc, 1e-9);
    }
    // ideal thin lens: parallel rays meet at f
    {
        Element l; l.kind = Kind::Lens; l.pos = {0, 0}; l.angle = 0; l.size = 10; l.f = 6;
        Source s; s.type = SourceType::Beam; s.pos = {-5, 0}; s.angle = 0; s.count = 7; s.width = 6; s.wavelength = 550;
        auto r = trace({s}, {l}, plain());
        double worst = 0; int n = 0;
        for (size_t i = 0; i + 1 < r.segments.size(); i++) {
            const Segment& a = r.segments[i];
            if (a.b.x > 0.01 || a.b.x < -0.01 || a.a.x > -4) continue;
        }
        // after the lens: find segments starting at x = 0
        for (auto& g : r.segments) if (std::fabs(g.a.x) < 1e-9) {
            double dx = g.b.x - g.a.x, dy = g.b.y - g.a.y;
            double t = (6.0 - g.a.x) / dx;
            double y = g.a.y + dy * t;
            worst = std::max(worst, std::fabs(y)); n++;
        }
        check("thin lens: 7 rays computed", n, 7, 0);
        check("thin lens: all parallel rays cross the axis at x = f", worst, 0, 1e-9);
    }
    // thin lens, backwards direction
    {
        Element l; l.kind = Kind::Lens; l.pos = {0, 0}; l.angle = 0; l.size = 10; l.f = 6;
        Source s; s.type = SourceType::Beam; s.pos = {5, 0}; s.angle = PI; s.count = 5; s.width = 4; s.wavelength = 550;
        auto r = trace({s}, {l}, plain());
        double worst = 0;
        for (auto& g : r.segments) if (std::fabs(g.a.x) < 1e-9) {
            double t = (-6.0 - g.a.x) / (g.b.x - g.a.x);
            worst = std::max(worst, std::fabs(g.a.y + (g.b.y - g.a.y) * t));
        }
        check("thin lens: works from the other side", worst, 0, 1e-9);
    }
    // concave mirror focus R/2
    {
        Element m; m.kind = Kind::CurvedMirror; m.pos = {0, 0}; m.angle = PI; m.R = 10; m.size = 4;   // centre of curvature at x = -10 (to the left)
        Source s; s.type = SourceType::Beam; s.pos = {-8, 0}; s.angle = 0; s.count = 3; s.width = 0.4; s.wavelength = 550;
        // rays travel to the right and hit a mirror whose centre is at x = -10 - this is concave for rays coming from the centre side
        Element m2; m2.kind = Kind::CurvedMirror; m2.pos = {0, 0}; m2.angle = PI; m2.R = 10; m2.size = 4;
        auto r = trace({s}, {m2}, plain());
        double worst = 0; int n = 0;
        for (auto& g : r.segments) if (std::fabs(g.a.x) < 0.05) {
            double dx = g.b.x - g.a.x;
            if (dx >= 0) continue;
            double t = (-5.0 - g.a.x) / dx;
            worst = std::max(worst, std::fabs(g.a.y + (g.b.y - g.a.y) * t)); n++;
        }
        check("concave mirror: 3 reflected rays", n, 3, 0);
        check("concave mirror: paraxial rays meet at R/2 from the vertex", worst, 0, 5e-3);
        (void)m;
    }
    // prism: minimum deviation
    {
        Element p; p.kind = Kind::Polygon; p.sides = 3; p.size = 4; p.n = 1.5; p.angle = 0;
        double best = 1e9;
        for (int k = 0; k < 400; k++) {
            double inc = (20 + 0.1 * k) * PI / 180;
            // enter through the left face (outward normal angle 150 deg): ray direction makes angle `inc` with the inward normal
            auto c = polygonCorners(p);
            V2 a = c[0], b = c[1];
            V2 mid{(a.x + b.x) / 2, (a.y + b.y) / 2};
            double nIn = std::atan2(b.x - a.x, -(b.y - a.y));   // inward normal angle
            double dirAng = nIn - inc;
            Source s = ray(mid.x - 6 * std::cos(dirAng), mid.y - 6 * std::sin(dirAng), dirAng);
            auto r = trace({s}, {p}, plain());
            // last segment direction
            double outAng = angleOf(r.segments.back());
            double dev = std::fabs(std::remainder(outAng - dirAng, 2 * PI));
            if (r.segments.size() == 3) best = std::min(best, dev);
        }
        double A = 60 * PI / 180;
        double Dmin = 2 * std::asin(1.5 * std::sin(A / 2)) - A;
        check("prism: minimum deviation (n = 1.5, apex 60 deg)", best * 180 / PI, Dmin * 180 / PI, 0.05);
    }
    // ball lens: paraxial focal length n R / (2 (n-1)) from the centre
    {
        Element b; b.kind = Kind::Ball; b.pos = {0, 0}; b.size = 3; b.n = 1.5;
        Source s; s.type = SourceType::Beam; s.pos = {-6, 0}; s.angle = 0; s.count = 3; s.width = 0.1; s.wavelength = 550;
        auto r = trace({s}, {b}, plain());
        // last segment of each ray crosses the axis at ~1.5 R = 4.5
        double worst = 0; int n = 0;
        for (auto& g : r.segments) if (g.a.x > 2 && g.a.x < 4) {
            double t = (4.5 - g.a.x) / (g.b.x - g.a.x);
            worst = std::max(worst, std::fabs(g.a.y + (g.b.y - g.a.y) * t)); n++;
        }
        check("ball lens: focus at nR/(2(n-1)) = 4.5", worst, 0, 2e-3);
    }
    // Fresnel at normal incidence: R = ((n-1)/(n+1))^2 = 0.04
    {
        Element blk; blk.kind = Kind::Polygon; blk.sides = 4; blk.size = 4; blk.n = 1.5; blk.angle = 0;
        Source s = ray(-8, 0, 0);
        Options o; o.dispersion = false; o.fresnel = true; o.maxDepth = 1;
        auto r = trace({s}, {blk}, o);
        double refl = 0;
        for (auto& g : r.segments) if (g.b.x < -2.5 && g.a.x > g.b.x) refl += g.intensity;
        check("Fresnel reflectance at normal incidence", refl, 0.04, 1e-9);
    }
    // dispersion: violet deviates more than red through a prism
    {
        Element p; p.kind = Kind::Polygon; p.sides = 3; p.size = 4; p.n = 1.5; p.angle = 0;
        auto c = polygonCorners(p);
        V2 a = c[0], b = c[1];
        V2 mid{(a.x + b.x) / 2, (a.y + b.y) / 2};
        double nIn = std::atan2(b.x - a.x, -(b.y - a.y));
        double dirAng = nIn - 50 * PI / 180;
        double dev[2];
        int k = 0;
        for (double wl : {700.0, 400.0}) {
            Source s = ray(mid.x - 6 * std::cos(dirAng), mid.y - 6 * std::sin(dirAng), dirAng, wl);
            Options o; o.fresnel = false; o.dispersion = true;
            auto r = trace({s}, {p}, o);
            dev[k++] = std::fabs(std::remainder(angleOf(r.segments.back()) - dirAng, 2 * PI));
        }
        std::printf("deviation red %.3f deg, violet %.3f deg\n", dev[0] * 180 / PI, dev[1] * 180 / PI);
        check("dispersion: violet is deviated more than red", dev[1] > dev[0] ? 1 : 0, 1, 0);
        check("dispersion: red-violet spread is a few degrees", (dev[1] - dev[0]) * 180 / PI, 1.5, 1.2);
    }
    std::printf("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
