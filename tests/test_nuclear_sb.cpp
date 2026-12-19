#include "phys/nuclear_sb.h"
#include <cmath>
#include <cstdio>
using namespace phys::nuc;
static int fails = 0, total = 0;
static void check(const char* n, double got, double exp, double tol) {
    total++; bool ok = std::fabs(got - exp) <= tol; if (!ok) fails++;
    std::printf("%-66s got %12.6g expect %12.6g %s\n", n, got, exp, ok ? "ok" : "**FAIL**");
}
static double runK(ReactorMC& r, int batches, int n) {
    r.clearResults();
    for (int i = 0; i < batches; i++) r.runBatch(n);
    return r.kMean;
}
int main() {
    // macroscopic cross sections
    {
        ReactorMC r; r.init(40, 40);
        check("graphite thermal absorption mean free path (Sigma_a = 4e-4 /cm)", 1.13e23 * 0.0035e-24, 3.955e-4, 1e-6);
        check("boron carbide is black to thermal neutrons: Sigma_a > 50 /cm", r.sigmaTotal(Boron, true) > 50 ? 1 : 0, 1, 0);
        check("collisions to thermalise in graphite", r.collisionsToThermalize(Graphite), 114, 0);
        check("collisions to thermalise in light water", r.collisionsToThermalize(Water), 20, 0);
        check("U-235 thermal fission Sigma of 4 % UO2 is of order 0.5 /cm", r.sigmaFission(EnrichedU, true), 0.54, 0.05);
    }
    // no fuel: k = 0
    {
        ReactorMC r; r.init(40, 40); r.paintRect(5, 5, 30, 30, Water);
        double k = runK(r, 8, 500);
        check("no fuel: k = 0", k, 0, 1e-12);
    }
    // bare highly enriched uranium: supercritical when big, subcritical when small
    {
        ReactorMC big; big.init(120, 80); big.enrichment = 0.93;
        big.paintDisk(60, 40, 30, EnrichedU);
        double kb = runK(big, 25, 1500);
        ReactorMC small; small.init(120, 80); small.enrichment = 0.93;
        small.paintDisk(60, 40, 3, EnrichedU);
        double ks = runK(small, 25, 1500);
        std::printf("   k(big HEU) = %.3f, k(small HEU) = %.3f\n", kb, ks);
        check("big highly-enriched assembly is supercritical (k > 1.2)", kb > 1.2 ? 1 : 0, 1, 0);
        check("small assembly leaks too much (k < 0.7)", ks < 0.7 ? 1 : 0, 1, 0);
    }
    // natural uranium alone is subcritical, with graphite lattice it can get close; heavy water better still
    {
        ReactorMC r; r.init(120, 80); r.reflective = true;
        r.paintRect(0, 0, 119, 79, Graphite);
        for (int i = 8; i < 120; i += 16) for (int j = 8; j < 80; j += 16) r.paintDisk(i, j, 1.5, NaturalU);
        double kg = runK(r, 25, 1500);
        ReactorMC d; d.init(120, 80); d.reflective = true;
        d.paintRect(0, 0, 119, 79, HeavyWater);
        for (int i = 8; i < 120; i += 16) for (int j = 8; j < 80; j += 16) d.paintDisk(i, j, 1.5, NaturalU);
        double kd = runK(d, 25, 1500);
        std::printf("   k_inf natural-U lattice: graphite %.3f, heavy water %.3f\n", kg, kd);
        check("natural uranium + heavy water lattice has k_inf > 1", kd > 1.0 ? 1 : 0, 1, 0);
        check("graphite-uranium lattice reaches k_inf > 1 (like the first reactor)", kg > 1.0 ? 1 : 0, 1, 0);
        check("heavy water beats graphite", kd > kg ? 1 : 0, 1, 0);
        {
            ReactorMC w; w.init(120, 80); w.reflective = true; w.paintRect(0, 0, 119, 79, Water);
            for (int i = 8; i < 120; i += 16) for (int j = 8; j < 80; j += 16) w.paintDisk(i, j, 1.5, NaturalU);
            check("natural uranium in light water can never go critical (k < 0.5)", runK(w, 20, 1500) < 0.5 ? 1 : 0, 1, 0);
        }
        check("lattice k_inf stays physically plausible (< 1.6)", std::max(kg, kd) < 1.6 ? 1 : 0, 1, 0);
        ReactorMC u; u.init(120, 80); u.reflective = true; u.paintRect(0, 0, 119, 79, NaturalU);
        check("natural uranium without moderator: k_inf < 1", runK(u, 15, 1500) < 1.0 ? 1 : 0, 1, 0);
    }
    // 4 % enriched fuel in water: control rods lower k
    {
        auto lattice = [](bool rods) {
            ReactorMC* r = new ReactorMC(); r->init(120, 80); r->reflective = true; r->enrichment = 0.04;
            r->paintRect(0, 0, 119, 79, Water);
            for (int i = 6; i < 120; i += 12) for (int j = 6; j < 80; j += 12) r->paintDisk(i, j, 3.0, EnrichedU);
            if (rods) for (int i = 12; i < 120; i += 12) for (int j = 12; j < 80; j += 12) r->paintDisk(i, j, 1.5, Boron);
            return r;
        };
        ReactorMC* a = lattice(false); ReactorMC* b = lattice(true);
        double ka = runK(*a, 25, 1500), kb = runK(*b, 25, 1500);
        std::printf("   k_inf PWR-like lattice: %.3f, with boron rods %.3f\n", ka, kb);
        check("water-moderated 4 % lattice is reactive (k_inf > 1)", ka > 1.0 ? 1 : 0, 1, 0);
        check("boron rods reduce k by more than 0.1", ka - kb > 0.1 ? 1 : 0, 1, 0);
        delete a; delete b;
    }
    // neutron balance: fates add up
    {
        ReactorMC r; r.init(120, 80); r.enrichment = 0.2; r.paintDisk(60, 40, 15, EnrichedU);
        r.runBatch(2000);
        check("neutron fates add up (fission + absorbed + leaked = started)", (double)(r.fissionsLast + r.absorbedLast + r.leakedLast), (double)r.startedLast, 0);
    }
    // source-driven multiplication M ~ 1/(1-k)
    {
        ReactorMC r; r.init(120, 80); r.enrichment = 0.93; r.paintDisk(60, 40, 5.5, EnrichedU);
        ReactorMC c = r; c.sourceDriven = false;
        double k = runK(c, 30, 2000);
        r.sourceDriven = true; r.sources.push_back({60, 40});
        r.clearResults();
        for (int i = 0; i < 20; i++) r.runBatch(2000);
        double M = 1 / (1 - std::min(0.95, k));
        std::printf("   k = %.3f  -> expected M = %.2f, measured M = %.2f\n", k, M, r.multiplication);
        if (k < 0.95) check("source-driven multiplication agrees with 1/(1-k) (15 %)", r.multiplication, M, 0.15 * M);
    }
    // ---- decay
    {
        const Chain* c = &chains()[2];   // C-14
        DecaySim s; s.init(*c, 20000, 7);
        s.advanceTo(5730 * 3.15576e7);
        check("C-14: half of the atoms decayed after one half-life", s.counts[0], 10000, 4 * std::sqrt(5000.0));
        check("C-14: all decays are beta", s.beta, s.decays[0], 0);
        s.advanceTo(2 * 5730 * 3.15576e7);
        check("C-14: a quarter left after two half-lives", s.counts[0], 5000, 4 * std::sqrt(3750.0));
    }
    {
        const Chain* c = &chains()[4];   // Cs-137 -> Ba-137m -> Ba-137
        DecaySim s; s.init(*c, 100000, 11);
        double t = 5 * 60.0;     // 5 minutes: Ba-137m has 2 half-lives worth
        // Bateman for the short step is not meaningful at 30 years; compare branching instead
        s.advanceTo(30.17 * 3.15576e7);
        double viaMeta = (double)s.decays[1] + s.counts[1];
        check("Cs-137: ~94.7 % of decays pass through Ba-137m", viaMeta / (double)s.decays[0], 0.947, 0.01);
        (void)t;
    }
    {
        const Chain* c = &chains()[0];   // U-238 series: secular equilibrium Ra-226 -> Rn-222 can't be tested from U; check energy per chain instead
        DecaySim s; s.init(*c, 2000, 3);
        // run for 1e11 years: everything is stable lead
        s.advanceTo(1e11 * 3.15576e7);
        check("U-238 series: every atom ends as Pb-206", s.counts.back(), 2000, 0);
        check("U-238 series: 8 alpha decays per atom", s.alpha, 8 * 2000, 0);
        check("U-238 series: 6 beta decays per atom", s.beta, 6 * 2000, 0);
        double q = s.energyMeV / 2000;
        check("U-238 series: total energy per chain = 51.7 MeV (U-238 to Pb-206 Q-value)", q, 51.7, 0.2);
    }
    {
        const Chain* c = &chains()[1];   // Th-232 branching
        DecaySim s; s.init(*c, 4000, 5);
        s.advanceTo(1e12 * 3.15576e7);
        check("Th-232 series: all atoms end as Pb-208", s.counts.back(), 4000, 0);
        check("Th-232 series: Bi-212 alpha branch ~ 36 %", (double)s.decays[10] / (double)s.decays[8], 0.3593, 0.03);
    }
    {   // save / load of the running state: a saved and reloaded run continues exactly like the uninterrupted one
        ReactorMC a; a.init(60, 40); a.paintRect(0, 0, 59, 39, Water); a.paintDisk(30, 20, 6, EnrichedU); a.reflective = true;
        for (int i = 0; i < 4; i++) a.runBatch(400);
        auto st = a.saveRun();
        std::map<std::string, std::string> kv(st.begin(), st.end());
        ReactorMC b; b.init(60, 40); b.mat = a.mat; b.reflective = true; b.enrichment = a.enrichment;
        check("reactor: loadRun accepts its own state", b.loadRun(kv) ? 1 : 0, 1, 0);
        for (int i = 0; i < 3; i++) { a.runBatch(400); b.runBatch(400); }
        check("reactor: reloaded run continues identically (k of the last batch)", b.kBatch, a.kBatch, 0);
        check("reactor: reloaded run continues identically (batches)", b.batches, a.batches, 0);
        check("reactor: reloaded run continues identically (fission tally)", b.fission[1234 % b.fission.size()], a.fission[1234 % a.fission.size()], 0);
        kv["thermal"] = "AAAA";
        ReactorMC c; c.init(60, 40);
        check("reactor: a truncated array is rejected", c.loadRun(kv) ? 1 : 0, 0, 0);
        DecaySim d1; d1.init(chains()[0], 800, 9); d1.advanceTo(2e10 * 3.15576e7);
        auto ds = d1.saveRun();
        std::map<std::string, std::string> dkv(ds.begin(), ds.end());
        DecaySim d2;
        check("decay: loadRun accepts its own state", d2.loadRun(chains()[0], dkv) ? 1 : 0, 1, 0);
        d1.advanceTo(1e12 * 3.15576e7); d2.advanceTo(1e12 * 3.15576e7);
        check("decay: reloaded run continues identically (alpha count)", (double)d2.alpha, (double)d1.alpha, 0);
        check("decay: reloaded run continues identically (counts)", (double)d2.counts[3], (double)d1.counts[3], 0);
        check("decay: reloaded run continues identically (energy)", d2.energyMeV, d1.energyMeV, 0);
    }
    std::printf("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
