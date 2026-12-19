// Quantum Lab numerics: 1D time-dependent Schroedinger equation (split-step Fourier), eigenstates of an arbitrary
// 1D potential (tridiagonal QL), hydrogen orbitals and the far-field double-slit pattern.
// Natural units for the 1D part: hbar = m = 1 (energies in hbar^2/(m L^2), lengths in L, times in m L^2/hbar).
#pragma once
#include <complex>
#include <random>
#include <vector>

namespace phys {

using cplx = std::complex<double>;

class Schrod1D {
public:
    int N = 512;
    double xmin = -20, xmax = 20, dx = 0;
    std::vector<double> V;       // potential on the grid
    std::vector<cplx> psi;
    bool absorbing = true;       // complex absorbing layer at both ends (otherwise periodic)
    double time = 0;

    void init(int n, double x0, double x1);
    double x(int i) const { return xmin + (i + 0.5) * dx; }
    void setGaussian(double x0, double sigma, double k0);
    void step(double dt);        // advance by dt (one split-step)
    double norm() const;
    void normalize();
    double meanX() const, meanP() const, meanE() const, sigmaX() const, sigmaP() const;
    double probIn(double a, double b) const;
    // Position measurement with finite resolution: picks x from |psi|^2 and multiplies psi by a Gaussian window (width `res`).
    double measure(std::mt19937& rng, double res);
private:
    std::vector<double> absorb_;
    std::vector<double> kk_;
    void fft(std::vector<cplx>& a, bool inverse) const;
    void moments(double& mean, double& var, double& kinetic) const;
};

// Eigenstates of H = -1/2 d^2/dx^2 + V on a grid (hard walls outside). E ascending; phi[n][i] normalised (sum phi^2 dx = 1).
bool eigenStates(const std::vector<double>& V, double dx, int nStates, std::vector<double>& E, std::vector<std::vector<double>>& phi);

// Hydrogen (atomic units, a0 = 1). R_nl normalised: integral R^2 r^2 dr = 1.
double hydrogenRadial(int n, int l, double r);
double hydrogenEnergyEV(int n);                          // -13.6057 / n^2
// |psi_nlm|^2 in the x-z plane for the real orbital with |m| (cos-type); r, theta measured from the z axis.
double hydrogenDensity(int n, int l, int m, double x, double z);
double legendreP(int l, int m, double x);                // associated Legendre (no Condon-Shortley phase)

// Double slit, far field (Fraunhofer): intensity relative to the central maximum.
// d slit separation, a slit width, lambda wavelength, y position on the screen, L distance to the screen (all metres).
double doubleSlit(double y, double d, double a, double lambda, double L, bool whichPath);

constexpr double kPlanck = 6.62607015e-34;

}  // namespace phys
