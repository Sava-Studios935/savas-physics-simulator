// Double-precision 2D N-body gravity (kick-drift-kick leapfrog with adaptive sub-steps) for the Space Lab.
#pragma once
#include <string>
#include <vector>

namespace phys {

constexpr double kG = 6.67430e-11;
constexpr double kC = 299792458.0;
constexpr double kSun = 1.98847e30, kEarth = 5.9722e24, kAU = 1.495978707e11;

struct SBody {
    std::string name;
    double m = 1, x = 0, y = 0, vx = 0, vy = 0;
    double radius = 1;        // physical radius in metres (for collisions / drawing)
    bool blackHole = false;   // radius = Schwarzschild radius
    unsigned color = 0xFFFFFFFF;
    bool alive = true;
};

inline double schwarzschild(double m) { return 2 * kG * m / (kC * kC); }

class Space {
public:
    std::vector<SBody> b;
    bool merge = true;          // bodies that touch merge (momentum conserved)
    bool pseudoGR = false;      // Paczynski-Wiita force around black holes: a = GM/(r - r_s)^2
    double softening = 0;

    double step(double dt, long maxSub = 40000);   // advance by up to dt seconds (adaptive sub-steps); returns the time really advanced
    double kinetic() const;
    double potential() const;   // Newtonian potential energy
    void momentum(double& px, double& py) const;
    double angular() const;     // total angular momentum about the origin
    double time = 0;
    long substeps = 0;
    double lastSub = 0;
private:
    void accel(std::vector<double>& ax, std::vector<double>& ay) const;
    double suggestDt() const;
    void mergeContacts();
};

}  // namespace phys
