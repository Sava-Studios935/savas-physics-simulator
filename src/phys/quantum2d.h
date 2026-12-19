// 2D time-dependent Schroedinger equation on a square grid (split-step Fourier), natural units hbar = m = 1.
// Used by the Quantum Lab sandbox: draw walls and potentials, add wave packets, watch interference and diffraction.
#pragma once
#include "quantum.h"

namespace phys {

class Schrod2D {
public:
    int N = 128;                 // grid points per side (power of two)
    double L = 64.0;             // box side length; coordinates run from -L/2 to +L/2
    double dx = 0;
    double time = 0;
    bool absorbing = true;       // complex absorbing layer at the edges (otherwise periodic wrap-around)
    std::vector<cplx> psi;       // psi[iy * N + ix]
    std::vector<double> V;       // potential

    void init(int n, double side);
    double coord(int i) const { return -L / 2 + (i + 0.5) * dx; }
    int index(double x) const;   // grid index of a coordinate (clamped)
    // Adds a Gaussian packet: |psi|^2 has standard deviation sigma on each axis, momentum (kx, ky); amplitude chosen so the packet's norm is `weight`.
    void addPacket(double x0, double y0, double sigma, double kx, double ky, double weight = 1.0);
    void clearWave();
    void clearPotential();
    void paintDisk(double x, double y, double radius, double value);          // sets V inside the disk (value 0 erases)
    void paintSegment(double x0, double y0, double x1, double y1, double halfWidth, double value);
    void step(double dt);        // one split-step
    double norm() const;         // integral |psi|^2 dA
    void normalize(double target = 1.0);
    double probInDisk(double x, double y, double r) const;
    double probInRect(double x0, double y0, double x1, double y1) const;
    double meanX() const, meanY() const, meanE() const;
    // Position measurement at (x, y) with detector radius r: returns true on "click". The wave function collapses
    // to the part inside (click) or outside (no click) the detector disk, then is renormalised to its previous norm.
    bool measureDisk(std::mt19937& rng, double x, double y, double r);
private:
    std::vector<double> absorb_, kk_;
    void fft2(std::vector<cplx>& a, bool inverse) const;
    void fft1(cplx* a, int stride, bool inverse) const;
};

}  // namespace phys
