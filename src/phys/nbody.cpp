#include "nbody.h"
#include <algorithm>
#include <cmath>

namespace phys {

void Space::accel(std::vector<double>& ax, std::vector<double>& ay) const {
    size_t n = b.size();
    ax.assign(n, 0.0);
    ay.assign(n, 0.0);
    for (size_t i = 0; i < n; i++) {
        if (!b[i].alive) continue;
        for (size_t j = i + 1; j < n; j++) {
            if (!b[j].alive) continue;
            double dx = b[j].x - b[i].x, dy = b[j].y - b[i].y;
            double r2 = dx * dx + dy * dy + softening * softening, r = std::sqrt(r2);
            if (r <= 0) continue;
            // acceleration of i caused by j and vice versa
            double fi = kG * b[j].m / r2, fj = kG * b[i].m / r2;
            if (pseudoGR) {
                if (b[j].blackHole) { double d = r - schwarzschild(b[j].m); fi = kG * b[j].m / (std::max(d, 1e-3 * r) * std::max(d, 1e-3 * r)); }
                if (b[i].blackHole) { double d = r - schwarzschild(b[i].m); fj = kG * b[i].m / (std::max(d, 1e-3 * r) * std::max(d, 1e-3 * r)); }
            }
            ax[i] += fi * dx / r; ay[i] += fi * dy / r;
            ax[j] -= fj * dx / r; ay[j] -= fj * dy / r;
        }
    }
}

double Space::suggestDt() const {
    double best = 1e30;
    size_t n = b.size();
    for (size_t i = 0; i < n; i++) {
        if (!b[i].alive) continue;
        for (size_t j = i + 1; j < n; j++) {
            if (!b[j].alive) continue;
            double dx = b[j].x - b[i].x, dy = b[j].y - b[i].y;
            double r = std::sqrt(dx * dx + dy * dy + softening * softening);
            double M = b[i].m + b[j].m;
            double tdyn = std::sqrt(r * r * r / (kG * M));          // ~ orbital time / 2 pi
            double v = std::hypot(b[j].vx - b[i].vx, b[j].vy - b[i].vy);
            double tcross = v > 0 ? r / v : 1e30;                   // time to cross the separation
            best = std::min(best, std::min(0.003 * tdyn, 0.05 * tcross));
        }
    }
    return best;
}

void Space::mergeContacts() {
    for (size_t i = 0; i < b.size(); i++) {
        if (!b[i].alive) continue;
        for (size_t j = i + 1; j < b.size(); j++) {
            if (!b[j].alive) continue;
            double d = std::hypot(b[j].x - b[i].x, b[j].y - b[i].y);
            if (d >= b[i].radius + b[j].radius) continue;
            SBody& a = b[b[i].m >= b[j].m ? i : j];
            SBody& c = b[b[i].m >= b[j].m ? j : i];
            double M = a.m + c.m;
            a.x = (a.x * a.m + c.x * c.m) / M; a.y = (a.y * a.m + c.y * c.m) / M;
            a.vx = (a.vx * a.m + c.vx * c.m) / M; a.vy = (a.vy * a.m + c.vy * c.m) / M;
            a.radius = std::cbrt(a.radius * a.radius * a.radius + c.radius * c.radius * c.radius);
            a.m = M;
            if (a.blackHole || c.blackHole) { a.blackHole = true; a.radius = schwarzschild(M); }
            c.alive = false;
        }
    }
}

double Space::step(double total, long maxSub) {
    double left = total;
    std::vector<double> ax, ay;
    int guard = 0;
    while (left > 0 && guard++ < maxSub) {
        double h = std::min(left, suggestDt());
        if (!(h > 0)) h = left;
        accel(ax, ay);
        for (size_t i = 0; i < b.size(); i++) if (b[i].alive) { b[i].vx += 0.5 * h * ax[i]; b[i].vy += 0.5 * h * ay[i]; }
        for (size_t i = 0; i < b.size(); i++) if (b[i].alive) {
            double sp = std::hypot(b[i].vx, b[i].vy);
            if (sp >= kC) { double f = 0.999999 * kC / sp; b[i].vx *= f; b[i].vy *= f; }
            b[i].x += h * b[i].vx; b[i].y += h * b[i].vy;
        }
        accel(ax, ay);
        for (size_t i = 0; i < b.size(); i++) if (b[i].alive) { b[i].vx += 0.5 * h * ax[i]; b[i].vy += 0.5 * h * ay[i]; }
        if (merge) mergeContacts();
        left -= h; time += h; substeps++; lastSub = h;
    }
    return total - std::max(left, 0.0);
}

double Space::kinetic() const {
    double k = 0;
    for (auto& s : b) if (s.alive) k += 0.5 * s.m * (s.vx * s.vx + s.vy * s.vy);
    return k;
}
double Space::potential() const {
    double u = 0;
    for (size_t i = 0; i < b.size(); i++) {
        if (!b[i].alive) continue;
        for (size_t j = i + 1; j < b.size(); j++) {
            if (!b[j].alive) continue;
            double r = std::sqrt(std::pow(b[j].x - b[i].x, 2) + std::pow(b[j].y - b[i].y, 2) + softening * softening);
            u -= kG * b[i].m * b[j].m / r;
        }
    }
    return u;
}
void Space::momentum(double& px, double& py) const {
    px = py = 0;
    for (auto& s : b) if (s.alive) { px += s.m * s.vx; py += s.m * s.vy; }
}
double Space::angular() const {
    double L = 0;
    for (auto& s : b) if (s.alive) L += s.m * (s.x * s.vy - s.y * s.vx);
    return L;
}

}  // namespace phys
