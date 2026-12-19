#include "nuclear_sb.h"
#include "b64.h"
#include <sstream>
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <limits>

namespace phys {
namespace nuc {
static const double kBarn = 1e-24;

const char* materialName(int m) {
    static const char* n[NMAT] = {"Empty (vacuum)", "Enriched uranium fuel", "Natural uranium metal", "Plutonium-239", "Light water", "Heavy water", "Graphite", "Boron carbide absorber"};
    return n[std::clamp(m, 0, (int)NMAT - 1)];
}

// ------------------------------------------------------------------ cross sections (barns, approximate textbook values for two groups)
void ReactorMC::buildXs() {
    auto zero = [](Xs& x) { x = {0, 0, 0, 0, 0}; };
    for (int m = 0; m < NMAT; m++) for (int g = 0; g < 2; g++) zero(xs_[m][g]);
    // helper: add isotope with number density N (1/cm^3), cross sections in barns
    auto add = [&](int m, int g, double N, double sf, double nu, double sc, double ss, bool u238 = false) {
        Xs& x = xs_[m][g];
        x.f += N * sf * kBarn; x.nuf += N * sf * nu * kBarn; x.c += N * sc * kBarn; x.s += N * ss * kBarn;
        if (u238) x.c238 += N * sc * kBarn;
    };
    const double NUO2 = 2.32e22;       // uranium atoms per cm^3 in UO2 (10.4 g/cm^3)
    const double NUM = 4.83e22;        // uranium metal (19.1 g/cm^3)
    const double NPU = 4.99e22;        // plutonium metal (19.8 g/cm^3)
    auto uranium = [&](int m, double N, double e, double NO) {
        // fast group (g = 0): spectrum-averaged effective values; U-238 capture includes the resonance region
        add(m, 0, N * e, 1.25, 2.55, 0.09, 4.5);
        add(m, 0, N * (1 - e), 0.04, 2.8, 0.40, 5.0, true);   // effective over the slowing-down spectrum (threshold fission above ~1.4 MeV only)
        add(m, 1, N * e, 585, 2.43, 99, 15);
        add(m, 1, N * (1 - e), 0.0, 0, 2.7, 9, true);
        if (NO > 0) { add(m, 0, NO, 0, 0, 0, 3.0); add(m, 1, NO, 0, 0, 0, 3.8); }
    };
    uranium(EnrichedU, NUO2, enrichment, 2 * NUO2);
    uranium(NaturalU, NUM, 0.0072, 0);
    add(Plutonium, 0, NPU, 1.8, 3.0, 0.05, 4.5);
    add(Plutonium, 1, NPU, 750, 2.88, 270, 8);
    // light water: H 6.69e22, O 3.34e22
    add(Water, 0, 6.69e22, 0, 0, 0, 4.0); add(Water, 0, 3.34e22, 0, 0, 0, 3.0);
    add(Water, 1, 6.69e22, 0, 0, 0.33, 20); add(Water, 1, 3.34e22, 0, 0, 0.0002, 3.8);
    // heavy water: D 6.63e22, O 3.32e22
    add(HeavyWater, 0, 6.63e22, 0, 0, 0, 3.0); add(HeavyWater, 0, 3.32e22, 0, 0, 0, 3.0);
    add(HeavyWater, 1, 6.63e22, 0, 0, 0.0005, 7.0); add(HeavyWater, 1, 3.32e22, 0, 0, 0.0002, 3.8);
    // graphite 1.13e23
    add(Graphite, 0, 1.13e23, 0, 0, 0, 4.7); add(Graphite, 1, 1.13e23, 0, 0, 0.0035, 4.7);
    // boron carbide: B-10 2.19e22, B-11 8.8e22, C 2.75e22
    add(Boron, 0, 2.19e22, 0, 0, 0.5, 2.0); add(Boron, 0, 8.8e22, 0, 0, 0, 4.5); add(Boron, 0, 2.75e22, 0, 0, 0, 4.7);
    add(Boron, 1, 2.19e22, 0, 0, 3840, 2.2); add(Boron, 1, 8.8e22, 0, 0, 0.005, 4.5); add(Boron, 1, 2.75e22, 0, 0, 0.0035, 4.7);
    // collisions a fast neutron needs to reach thermal energy (ln(2 MeV / 0.025 eV) / mean log energy loss per collision)
    for (int m = 0; m < NMAT; m++) pTherm_[m] = 0;
    pTherm_[Water] = 1.0 / 20; pTherm_[HeavyWater] = 1.0 / 36; pTherm_[Graphite] = 1.0 / 114; pTherm_[Boron] = 1.0 / 90;
    pTherm_[EnrichedU] = pTherm_[NaturalU] = pTherm_[Plutonium] = 1.0 / 2000;
}

double ReactorMC::sigmaTotal(uint8_t m, bool th) const { const Xs& x = xs_[m][th ? 1 : 0]; return x.f + x.c + x.s; }
double ReactorMC::sigmaFission(uint8_t m, bool th) const { return xs_[m][th ? 1 : 0].f; }
int ReactorMC::collisionsToThermalize(uint8_t m) const { return pTherm_[m] > 0 ? (int)std::lround(1.0 / pTherm_[m]) : 0; }

void ReactorMC::init(int w, int h) {
    W = w; H = h;
    mat.assign((size_t)W * H, Void);
    buildXs();
    clearResults();
}

void ReactorMC::clearResults() {
    buildXs();
    size_t n = (size_t)W * H;
    fission.assign(n, 0.f); thermal.assign(n, 0.f); fast.assign(n, 0.f); heat.assign(n, 0.f);
    kBatch = kMean = kErr = multiplication = 0; batches = active = 0;
    fissionsLast = absorbedLast = leakedLast = startedLast = 0;
    pu239Bred = 0; energyMeV = 0; runaway = false;
    bank_.clear(); tracks.clear();
}

void ReactorMC::paintDisk(double x, double y, double r, uint8_t m) {
    for (int j = std::max(0, (int)(y - r - 1)); j <= std::min(H - 1, (int)(y + r + 1)); j++)
        for (int i = std::max(0, (int)(x - r - 1)); i <= std::min(W - 1, (int)(x + r + 1)); i++) {
            double a = i + 0.5 - x, b = j + 0.5 - y;
            if (a * a + b * b <= r * r) mat[(size_t)j * W + i] = m;
        }
}
void ReactorMC::paintRect(double x0, double y0, double x1, double y1, uint8_t m) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
    for (int j = std::max(0, (int)std::floor(y0)); j <= std::min(H - 1, (int)std::floor(y1)); j++)
        for (int i = std::max(0, (int)std::floor(x0)); i <= std::min(W - 1, (int)std::floor(x1)); i++) mat[(size_t)j * W + i] = m;
}

int ReactorMC::sampleNu(double nu) {
    int lo = (int)std::floor(nu);
    return lo + (std::uniform_real_distribution<double>(0, 1)(rng) < nu - lo ? 1 : 0);
}

void ReactorMC::history(double x, double y, bool th, std::vector<std::pair<float, float>>& sites, long& produced, long& fissions, long& absorbed, long& leaked, Track* rec, std::vector<char>* thermFlag) {
    (void)thermFlag;
    std::uniform_real_distribution<double> U(0, 1);
    double ang = 2 * 3.14159265358979323846 * U(rng), dx = std::cos(ang), dy = std::sin(ang);
    if (rec) { rec->xy.push_back((float)x); rec->xy.push_back((float)y); }
    for (int step = 0; step < 60000; step++) {
        int ix = (int)std::floor(x), iy = (int)std::floor(y);
        if (ix < 0 || iy < 0 || ix >= W || iy >= H) {
            if (reflective) {
                if (x < 0) { x = -x; dx = -dx; } else if (x >= W) { x = 2.0 * W - x; dx = -dx; }
                if (y < 0) { y = -y; dy = -dy; } else if (y >= H) { y = 2.0 * H - y; dy = -dy; }
                ix = std::clamp((int)std::floor(x), 0, W - 1); iy = std::clamp((int)std::floor(y), 0, H - 1);
            } else { leaked++; if (rec) { rec->xy.push_back((float)x); rec->xy.push_back((float)y); } return; }
        }
        size_t cell = (size_t)iy * W + ix;
        uint8_t m = mat[cell];
        const Xs& X = xs_[m][th ? 1 : 0];
        double st = X.f + X.c + X.s;
        double tx = dx > 1e-14 ? (ix + 1 - x) / dx : (dx < -1e-14 ? (ix - x) / dx : 1e30);
        double ty = dy > 1e-14 ? (iy + 1 - y) / dy : (dy < -1e-14 ? (iy - y) / dy : 1e30);
        double d = std::min(tx, ty);
        double s = st > 0 ? -std::log(1.0 - U(rng)) / st : 1e30;
        float& flux = th ? scratchTherm_[cell] : scratchFast_[cell];
        if (s >= d) { flux += (float)(st > 0 ? d : 0); x += dx * (d + 1e-7); y += dy * (d + 1e-7); continue; }
        flux += (float)s;
        x += dx * s; y += dy * s;
        // collision
        double r = U(rng) * st;
        if (r < X.f) {
            int nu = sampleNu(X.nuf / X.f);
            for (int k = 0; k < nu; k++) sites.push_back({(float)x, (float)y});
            produced += nu; fissions++;
            heat[cell] += 0.f;
            scratchFis_[cell] += 1.f;
            if (rec) { rec->xy.push_back((float)x); rec->xy.push_back((float)y); }
            return;
        }
        if (r < X.f + X.c) {
            absorbed++;
            if (X.c238 > 0 && U(rng) < X.c238 / X.c) pu239Bred += 1;
            if (rec) { rec->xy.push_back((float)x); rec->xy.push_back((float)y); }
            return;
        }
        ang = 2 * 3.14159265358979323846 * U(rng); dx = std::cos(ang); dy = std::sin(ang);
        if (!th && U(rng) < pTherm_[m]) th = true;
        if (rec && rec->xy.size() < 600) { rec->xy.push_back((float)x); rec->xy.push_back((float)y); }
    }
    absorbed++;   // safety: a neutron that never ends is counted as absorbed
}

void ReactorMC::runBatch(int n) {
    n = std::max(10, n);
    size_t cells = (size_t)W * H;
    if (xs_[Water][1].s <= 0) buildXs();
    scratchTherm_.assign(cells, 0.f); scratchFast_.assign(cells, 0.f); scratchFis_.assign(cells, 0.f);
    std::vector<std::pair<float, float>> sites;
    long produced = 0, fissions = 0, absorbed = 0, leaked = 0;
    std::uniform_real_distribution<double> U(0, 1);
    tracks.clear();
    int started = 0;
    auto rec = [&](int k) -> Track* { if (k < recordTracks) { tracks.emplace_back(); return &tracks.back(); } return nullptr; };
    if (!sourceDriven) {
        runaway = false;
        if (bank_.empty()) {
            // initial fission source: uniformly in fissile cells
            std::vector<size_t> fis;
            for (size_t i = 0; i < cells; i++) if (mat[i] == EnrichedU || mat[i] == NaturalU || mat[i] == Plutonium) fis.push_back(i);
            if (fis.empty()) { kBatch = 0; batches++; return; }
            for (int i = 0; i < n; i++) { size_t c = fis[(size_t)(U(rng) * fis.size()) % fis.size()]; bank_.push_back({(float)((c % W) + U(rng)), (float)((c / W) + U(rng))}); }
        }
        for (int i = 0; i < n; i++) {
            auto& b = bank_[(size_t)i % bank_.size()];
            history(b.first, b.second, false, sites, produced, fissions, absorbed, leaked, rec(i), nullptr);
            started++;
        }
        kBatch = (double)produced / started;
        bank_.clear();
        if (!sites.empty()) for (int i = 0; i < n; i++) bank_.push_back(sites[(size_t)(U(rng) * sites.size()) % sites.size()]);
        batches++;
        if (batches > 5) {
            active++;
            double dlt = kBatch - kMean;
            kMean += dlt / active;
            m2_ += dlt * (kBatch - kMean);
            kErr = active > 1 ? std::sqrt(m2_ / (active - 1) / active) : 0;
        } else { kMean = kBatch; m2_ = 0; active = 0; }
    } else {
        std::vector<std::pair<float, float>> work;
        if (sources.empty()) { kBatch = 0; batches++; return; }
        for (int i = 0; i < n; i++) { auto& s = sources[(size_t)i % sources.size()]; work.push_back({(float)s.x, (float)s.y}); }
        long total = 0; runaway = false;
        for (size_t k = 0; k < work.size(); k++) {
            auto p = work[k];
            sites.clear();
            history(p.first, p.second, false, sites, produced, fissions, absorbed, leaked, rec((int)k), nullptr);
            total++; started++;
            for (auto& s : sites) work.push_back(s);
            if (total > 40L * n) { runaway = true; break; }
        }
        multiplication = (double)total / n;
        kBatch = multiplication > 1 ? 1.0 - 1.0 / multiplication : 0;
        batches++; active++;
        double dlt = kBatch - kMean; kMean += dlt / active; m2_ += dlt * (kBatch - kMean);
        kErr = active > 1 ? std::sqrt(m2_ / (active - 1) / active) : 0;
        bank_.clear();
    }
    fissionsLast = fissions; absorbedLast = absorbed; leakedLast = leaked; startedLast = started;
    energyMeV += 200.0 * fissions;
    // display tallies: exponential average of the per-neutron values
    const float a = 0.25f, nrm = 1.0f / started;
    for (size_t i = 0; i < cells; i++) {
        fission[i] = (1 - a) * fission[i] + a * scratchFis_[i] * nrm;
        thermal[i] = (1 - a) * thermal[i] + a * scratchTherm_[i] * nrm;
        fast[i] = (1 - a) * fast[i] + a * scratchFast_[i] * nrm;
        heat[i] += scratchFis_[i] * 200.f;
    }
}

// ------------------------------------------------------------------ decay chains
static const double Y = 3.15576e7, D = 86400.0, HR = 3600.0, MIN = 60.0;
static const double INF = std::numeric_limits<double>::infinity();

const std::vector<Chain>& chains() {
    static std::vector<Chain> C;
    if (!C.empty()) return C;
    auto A = [](int to, double p, double e) { return Branch{to, p, "alpha", e}; };
    auto B = [](int to, double p, double e) { return Branch{to, p, "beta-", e}; };
    auto IT = [](int to, double p, double e) { return Branch{to, p, "gamma", e}; };
    auto EC = [](int to, double p, double e) { return Branch{to, p, "electron capture", e}; };
    C.push_back({"Uranium-238 series (radium, radon, polonium)", "The longest natural chain: 14 decays from uranium to stable lead-206. Radon-222 is the radioactive gas that seeps out of the ground.",
        {{"U-238", 4.468e9 * Y, {A(1, 1, 4.27)}}, {"Th-234", 24.10 * D, {B(2, 1, 0.27)}}, {"Pa-234m", 1.17 * MIN, {B(3, 1, 2.27)}}, {"U-234", 2.455e5 * Y, {A(4, 1, 4.86)}},
         {"Th-230", 7.538e4 * Y, {A(5, 1, 4.77)}}, {"Ra-226", 1600 * Y, {A(6, 1, 4.87)}}, {"Rn-222", 3.8235 * D, {A(7, 1, 5.59)}}, {"Po-218", 3.098 * MIN, {A(8, 1, 6.11)}},
         {"Pb-214", 26.8 * MIN, {B(9, 1, 1.02)}}, {"Bi-214", 19.9 * MIN, {B(10, 1, 3.27)}}, {"Po-214", 164.3e-6, {A(11, 1, 7.83)}}, {"Pb-210", 22.2 * Y, {B(12, 1, 0.06)}},
         {"Bi-210", 5.012 * D, {B(13, 1, 1.16)}}, {"Po-210", 138.376 * D, {A(14, 1, 5.41)}}, {"Pb-206 (stable)", INF, {}}}});
    C.push_back({"Thorium-232 series (with a branch at bismuth-212)", "Bismuth-212 decays by alpha (36 %) or beta (64 %); both paths end at stable lead-208.",
        {{"Th-232", 1.405e10 * Y, {A(1, 1, 4.08)}}, {"Ra-228", 5.75 * Y, {B(2, 1, 0.046)}}, {"Ac-228", 6.15 * HR, {B(3, 1, 2.12)}}, {"Th-228", 1.9116 * Y, {A(4, 1, 5.52)}},
         {"Ra-224", 3.66 * D, {A(5, 1, 5.79)}}, {"Rn-220", 55.6, {A(6, 1, 6.40)}}, {"Po-216", 0.145, {A(7, 1, 6.91)}}, {"Pb-212", 10.64 * HR, {B(8, 1, 0.57)}},
         {"Bi-212", 60.55 * MIN, {A(10, 0.3593, 6.21), B(9, 0.6407, 2.25)}}, {"Po-212", 299e-9, {A(11, 1, 8.95)}}, {"Tl-208", 3.053 * MIN, {B(11, 1, 5.0)}}, {"Pb-208 (stable)", INF, {}}}});
    C.push_back({"Carbon-14 (radiocarbon dating)", "Half-life 5730 years: after about 50 000 years too little is left to measure.", {{"C-14", 5730 * Y, {B(1, 1, 0.156)}}, {"N-14 (stable)", INF, {}}}});
    C.push_back({"Potassium-40 (in bananas and in you)", "Decays two ways: beta to calcium-40 (89 %) or electron capture to argon-40 (11 %), the basis of K-Ar rock dating.",
        {{"K-40", 1.248e9 * Y, {B(1, 0.8928, 1.31), EC(2, 0.1072, 1.505)}}, {"Ca-40 (stable)", INF, {}}, {"Ar-40 (stable)", INF, {}}}});
    C.push_back({"Caesium-137 (fission product)", "Most decays go through barium-137m, whose 2.55-minute gamma emission is what detectors see.",
        {{"Cs-137", 30.17 * Y, {B(1, 0.947, 1.17), B(2, 0.053, 1.176)}}, {"Ba-137m", 2.552 * MIN, {IT(2, 1, 0.662)}}, {"Ba-137 (stable)", INF, {}}}});
    C.push_back({"Iodine-131 (medicine, reactor accidents)", "Half-life of 8 days: it is taken up by the thyroid, which is why potassium iodide tablets are given after reactor accidents.", {{"I-131", 8.0197 * D, {B(1, 1, 0.97)}}, {"Xe-131 (stable)", INF, {}}}});
    C.push_back({"Cobalt-60 (radiotherapy, sterilisation)", "A strong gamma source (1.17 and 1.33 MeV) with a 5.27-year half-life.", {{"Co-60", 5.2713 * Y, {B(1, 1, 2.82)}}, {"Ni-60 (stable)", INF, {}}}});
    C.push_back({"Technetium-99m (medical imaging)", "The most used medical isotope: a 6-hour gamma emitter that then decays to long-lived technetium-99.", {{"Tc-99m", 6.0067 * HR, {IT(1, 1, 0.14)}}, {"Tc-99", 2.111e5 * Y, {B(2, 1, 0.294)}}, {"Ru-99 (stable)", INF, {}}}});
    C.push_back({"Americium-241 (smoke detectors) and neptunium series", "The alpha source in smoke detectors; the chain is followed down to thorium-229.",
        {{"Am-241", 432.6 * Y, {A(1, 1, 5.64)}}, {"Np-237", 2.144e6 * Y, {A(2, 1, 4.96)}}, {"Pa-233", 26.98 * D, {B(3, 1, 0.57)}}, {"U-233", 1.592e5 * Y, {A(4, 1, 4.91)}}, {"Th-229 (chain continues, not simulated)", INF, {}}}});
    C.push_back({"Plutonium-239 and the actinium series", "Reactor-bred plutonium decays to uranium-235; the chain is followed to actinium-227.",
        {{"Pu-239", 24110 * Y, {A(1, 1, 5.24)}}, {"U-235", 7.04e8 * Y, {A(2, 1, 4.68)}}, {"Th-231", 25.52 * HR, {B(3, 1, 0.39)}}, {"Pa-231", 3.276e4 * Y, {A(4, 1, 5.15)}}, {"Ac-227 (chain continues, not simulated)", INF, {}}}});
    return C;
}

void DecaySim::schedule(int atom) {
    const Nuclide& nu = chain->nuclides[species[atom]];
    if (!std::isfinite(nu.halfLife)) { nextTime[atom] = INF; return; }
    double lam = std::log(2.0) / nu.halfLife;
    double t = time + (-std::log(1.0 - std::uniform_real_distribution<double>(0, 1)(rng_)) / lam);
    nextTime[atom] = t;
    q_.push({t, atom});
}

void DecaySim::init(const Chain& c, int n, uint64_t seed) {
    chain = &c; rng_.seed(seed);
    species.assign(n, 0); nextTime.assign(n, INF);
    counts.assign(c.nuclides.size(), 0); decays.assign(c.nuclides.size(), 0);
    counts[0] = n; alpha = beta = other = 0; energyMeV = 0; time = 0; recent.clear();
    q_ = decltype(q_)();
    for (int i = 0; i < n; i++) schedule(i);
}

void DecaySim::advanceTo(double t) {
    while (!q_.empty() && q_.top().first <= t) {
        auto [tt, atom] = q_.top(); q_.pop();
        int from = species[atom];
        const Nuclide& nu = chain->nuclides[from];
        double r = std::uniform_real_distribution<double>(0, 1)(rng_), acc = 0;
        const Branch* br = &nu.br.back();
        for (auto& b : nu.br) { acc += b.prob; if (r < acc) { br = &b; break; } }
        counts[from]--; counts[br->to]++; decays[from]++;
        std::string md = br->mode;
        if (md == "alpha") alpha++; else if (md == "beta-") beta++; else other++;
        energyMeV += br->energyMeV;
        species[atom] = br->to;
        time = tt;
        if (recent.size() < 400) recent.push_back({atom, from});
        schedule(atom);
    }
    time = t;
}

long DecaySim::total() const { long s = 0; for (long c : counts) s += c; return s; }

// ------------------------------------------------------------------ save / load of the running state
static std::string rngToText(const std::mt19937_64& g) { std::ostringstream o; o << g; return o.str(); }
static bool rngFromText(std::mt19937_64& g, const std::string& t) { std::istringstream i(t); std::mt19937_64 tmp; i >> tmp; if (!i) return false; g = tmp; return true; }
static std::string textToB64(const std::string& t) { return b64enc(t.data(), t.size()); }
static bool b64ToText(const std::string& s, std::string& t) { std::vector<uint8_t> r; if (!b64dec(s, r)) return false; t.assign(r.begin(), r.end()); return true; }

std::vector<std::pair<std::string, std::string>> ReactorMC::saveRun() const {
    std::vector<std::pair<std::string, std::string>> o;
    char b[512];
    std::snprintf(b, sizeof b, "%.17g,%.17g,%.17g,%.17g,%d,%d,%ld,%ld,%ld,%ld,%.17g,%.17g,%d,%.17g", kBatch, kMean, kErr, multiplication, batches, active, fissionsLast, absorbedLast, leakedLast, startedLast, pu239Bred, energyMeV, (int)runaway, m2_);
    o.push_back({"scal", b});
    o.push_back({"fission", b64vec(fission)}); o.push_back({"thermal", b64vec(thermal)}); o.push_back({"fast", b64vec(fast)}); o.push_back({"heat", b64vec(heat)});
    std::vector<float> bank;
    for (auto& p : bank_) { bank.push_back(p.first); bank.push_back(p.second); }
    o.push_back({"bank", b64vec(bank)});
    o.push_back({"rng", textToB64(rngToText(rng))});
    return o;
}
bool ReactorMC::loadRun(const std::map<std::string, std::string>& kv) {
    auto get = [&](const char* k) -> const std::string* { auto it = kv.find(k); return it == kv.end() ? nullptr : &it->second; };
    const std::string *sc = get("scal"), *fi = get("fission"), *th = get("thermal"), *fa = get("fast"), *he = get("heat"), *bk = get("bank"), *rg = get("rng");
    if (!sc || !fi || !th || !fa || !he || !bk || !rg) return false;
    size_t n = (size_t)W * H;
    std::vector<float> f1, f2, f3, f4, bank;
    if (!b64unvec(*fi, f1, n) || !b64unvec(*th, f2, n) || !b64unvec(*fa, f3, n) || !b64unvec(*he, f4, n) || !b64unvec(*bk, bank, 400000, false) || bank.size() % 2) return false;
    double kb, km, ke, mu, pu, en, m2; int ba, ac, ru; long fl, ab, le, st;
    if (std::sscanf(sc->c_str(), "%lf,%lf,%lf,%lf,%d,%d,%ld,%ld,%ld,%ld,%lf,%lf,%d,%lf", &kb, &km, &ke, &mu, &ba, &ac, &fl, &ab, &le, &st, &pu, &en, &ru, &m2) != 14) return false;
    std::string rt;
    std::mt19937_64 g;
    if (!b64ToText(*rg, rt) || !rngFromText(g, rt)) return false;
    for (float v : f1) if (!std::isfinite(v)) return false;
    fission = f1; thermal = f2; fast = f3; heat = f4;
    kBatch = kb; kMean = km; kErr = ke; multiplication = mu; batches = ba; active = ac; fissionsLast = fl; absorbedLast = ab; leakedLast = le; startedLast = st;
    pu239Bred = pu; energyMeV = en; runaway = ru != 0; m2_ = m2;
    bank_.clear();
    for (size_t i = 0; i + 1 < bank.size(); i += 2) bank_.push_back({bank[i], bank[i + 1]});
    rng = g;
    tracks.clear();
    return true;
}

std::vector<std::pair<std::string, std::string>> DecaySim::saveRun() const {
    std::vector<std::pair<std::string, std::string>> o;
    char b[256];
    std::snprintf(b, sizeof b, "%ld,%ld,%ld,%.17g,%.17g", alpha, beta, other, energyMeV, time);
    o.push_back({"scal", b});
    o.push_back({"species", b64vec(species)}); o.push_back({"next", b64vec(nextTime)});
    std::vector<int64_t> c(counts.begin(), counts.end()), d(decays.begin(), decays.end());
    o.push_back({"counts", b64vec(c)}); o.push_back({"decays", b64vec(d)});
    o.push_back({"rng", textToB64(rngToText(rng_))});
    return o;
}
bool DecaySim::loadRun(const Chain& c, const std::map<std::string, std::string>& kv) {
    auto get = [&](const char* k) -> const std::string* { auto it = kv.find(k); return it == kv.end() ? nullptr : &it->second; };
    const std::string *sc = get("scal"), *sp = get("species"), *nx = get("next"), *co = get("counts"), *de = get("decays"), *rg = get("rng");
    if (!sc || !sp || !nx || !co || !de || !rg) return false;
    std::vector<int> spv; std::vector<double> nxv; std::vector<int64_t> cov, dev;
    size_t nn = c.nuclides.size();
    if (!b64unvec(*sp, spv, 20000, false) || spv.empty() || !b64unvec(*nx, nxv, spv.size()) || !b64unvec(*co, cov, nn) || !b64unvec(*de, dev, nn)) return false;
    for (int s : spv) if (s < 0 || s >= (int)nn) return false;
    long a, bt, ot; double en, tm;
    if (std::sscanf(sc->c_str(), "%ld,%ld,%ld,%lf,%lf", &a, &bt, &ot, &en, &tm) != 5) return false;
    std::string rt; std::mt19937_64 g;
    if (!b64ToText(*rg, rt) || !rngFromText(g, rt)) return false;
    chain = &c; species = spv; nextTime = nxv;
    counts.assign(cov.begin(), cov.end()); decays.assign(dev.begin(), dev.end());
    alpha = a; beta = bt; other = ot; energyMeV = en; time = tm; recent.clear();
    rng_ = g;
    q_ = decltype(q_)();
    for (size_t i = 0; i < nextTime.size(); i++) if (std::isfinite(nextTime[i])) q_.push({nextTime[i], (int)i});
    return true;
}

}  // namespace nuc
}  // namespace phys
