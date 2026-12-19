// Nuclear sandbox numerics: (1) a 2D Monte Carlo neutron-transport / criticality model with two energy groups (fast, thermal)
// and (2) stochastic radioactive-decay chains with real half-lives.
#pragma once
#include <cstdint>
#include <map>
#include <queue>
#include <random>
#include <string>
#include <vector>

namespace phys {
namespace nuc {

// ------------------------------------------------------------------ neutron transport
enum Material : uint8_t { Void = 0, EnrichedU, NaturalU, Plutonium, Water, HeavyWater, Graphite, Boron, NMAT };
const char* materialName(int m);

struct Track { std::vector<float> xy; };   // polyline x0 y0 x1 y1 ... (cell units)

struct Source { double x = 0, y = 0; };

class ReactorMC {
public:
    int W = 120, H = 80;                 // cells of 1 cm
    std::vector<uint8_t> mat;
    double enrichment = 0.04;            // U-235 fraction of the "enriched uranium" fuel
    bool reflective = false;             // mirror boundaries (an infinite array) instead of leakage
    bool sourceDriven = false;           // fixed external sources instead of the fission-source (criticality) iteration
    std::vector<Source> sources;
    // results
    std::vector<float> fission, thermal, fast, heat;      // per-cell tallies (running exponential averages for display)
    double kBatch = 0, kMean = 0, kErr = 0, multiplication = 0;
    int batches = 0, active = 0;
    long fissionsLast = 0, absorbedLast = 0, leakedLast = 0, startedLast = 0;
    double pu239Bred = 0;                // Pu-239 atoms created by U-238 capture (cumulative, per batch normalisation: counts)
    double energyMeV = 0;                // fission energy released (cumulative, MeV, in the units of simulated neutrons)
    bool runaway = false;
    std::vector<Track> tracks;           // paths of the first few neutrons of the last batch
    int recordTracks = 0;                // how many neutrons to record

    void init(int w, int h);
    void clearResults();
    void paintDisk(double x, double y, double r, uint8_t m);
    void paintRect(double x0, double y0, double x1, double y1, uint8_t m);
    // run one batch of n neutrons
    void runBatch(int n);
    // helpers exposed for tests
    double sigmaTotal(uint8_t m, bool thermalGroup) const;
    double sigmaFission(uint8_t m, bool thermalGroup) const;
    int collisionsToThermalize(uint8_t m) const;
    std::mt19937_64 rng{987654321ULL};
    // complete running state (tallies, fission bank, random generator) as key/value text, for save files
    std::vector<std::pair<std::string, std::string>> saveRun() const;
    bool loadRun(const std::map<std::string, std::string>& kv);
private:
    struct Xs { double f, c, s, nuf, c238; };   // macroscopic (1/cm); nuf = nu * Sigma_f; c238 = capture in U-238
    Xs xs_[NMAT][2];
    std::vector<std::pair<float, float>> bank_;
    std::vector<float> scratchTherm_, scratchFast_, scratchFis_;
    double m2_ = 0;
    void buildXs();
    // tracks a neutron to its end; fission sites (x, y) are appended to `sites`, secondary count to `produced`
    void history(double x, double y, bool thermalStart, std::vector<std::pair<float, float>>& sites, long& produced, long& fissions, long& absorbed, long& leaked, Track* rec, std::vector<char>* thermFlag);
    int sampleNu(double nuMean);
    double pTherm_[NMAT];
};

// ------------------------------------------------------------------ decay chains
struct Branch { int to; double prob; const char* mode; double energyMeV; };
struct Nuclide { const char* name; double halfLife; std::vector<Branch> br; };   // halfLife in seconds; empty branch list = stable / end of the chain
struct Chain { const char* name; const char* note; std::vector<Nuclide> nuclides; };
const std::vector<Chain>& chains();

class DecaySim {
public:
    const Chain* chain = nullptr;
    std::vector<int> species;            // per atom: nuclide index
    std::vector<double> nextTime;        // per atom: absolute time of its next decay (inf when stable)
    std::vector<long> counts;            // atoms per nuclide
    std::vector<long> decays;            // decays of each nuclide so far
    long alpha = 0, beta = 0, other = 0;
    double energyMeV = 0;
    double time = 0;
    std::vector<std::pair<int, int>> recent;   // (atom, from-nuclide) of the latest decays (for flashes), cleared by the caller
    void init(const Chain& c, int n, uint64_t seed);
    void advanceTo(double t);
    long total() const;
    std::vector<std::pair<std::string, std::string>> saveRun() const;
    bool loadRun(const Chain& c, const std::map<std::string, std::string>& kv);
private:
    std::mt19937_64 rng_{12345};
    std::priority_queue<std::pair<double, int>, std::vector<std::pair<double, int>>, std::greater<std::pair<double, int>>> q_;
    void schedule(int atom);
};

}  // namespace nuc
}  // namespace phys
