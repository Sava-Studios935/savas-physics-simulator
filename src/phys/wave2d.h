// 2D acoustic wave equation (FDTD, leapfrog) for the Acoustics sandbox: p_tt = c^2 (laplacian p) - gamma p_t.
// Rigid walls (zero normal gradient), absorbing material, regions with a different speed of sound, point sources and microphones.
#pragma once
#include <functional>
#include <vector>

namespace phys {

struct WaveSource {
    double x = 0, y = 0;       // metres
    double freq = 600;         // Hz
    double amp = 1.0;
    double phase = 0;          // radians
    int kind = 0;              // 0 = continuous sine, 1 = single Ricker pulse (re-fire with Wave2D::fire)
    bool on = true;
    double t0 = 0;             // pulse start time (s)
};

struct WaveMic {
    double x = 0, y = 0;
    std::vector<float> hist;   // pressure samples, newest last (ring-trimmed)
};

class Wave2D {
public:
    int W = 300, H = 200;
    double dx = 0.04;          // metres per cell
    double dt = 0;             // seconds per step
    double time = 0;
    bool absorbingEdges = true;
    std::vector<float> p, pPrev;
    std::vector<unsigned char> wall;   // 1 = rigid wall
    std::vector<float> speed;          // speed of sound per cell (m/s)
    std::vector<float> damping;        // extra absorption per cell (1/s), e.g. foam
    std::vector<WaveSource> sources;
    std::vector<WaveMic> mics;
    static constexpr double kMaxSpeed = 1100.0;   // stability limit the time step is built for

    void init(int w, int h, double cell);
    void clearField();
    void clearAll(double airSpeed);
    void step();
    void fire();                                       // restart all pulse sources
    int ix(double x) const;                            // cell index from metres (clamped)
    int iy(double y) const;
    void paintWall(double x, double y, double r, bool on);
    void paintDamping(double x, double y, double r, double g);
    void paintSpeed(double x, double y, double r, double c);
    double energy() const;                             // sum of p^2 over free cells
private:
    std::vector<float> gammaEdge_, next_;
    int sampleCounter_ = 0;
    void rebuildEdges();
};

}  // namespace phys
