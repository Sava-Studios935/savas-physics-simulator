// Nuclear Lab: binding energy (real atomic masses), nuclear reactions with Q-values, a fission chain-reaction toy and radioactive decay.
#include "labkit.h"
#include "labio.h"
#include <random>
#include <cstring>

namespace ui {
namespace {
using namespace lab;

// ---------------- data (atomic masses: NIST / AME2020, u) ----------------
const double U_MEV = 931.49410242;           // MeV per atomic mass unit
const double UMN = 1.00866491595, UMH = 1.00782503223, UME = 5.485799090e-4;
const double U_KG = 1.66053906660e-27, MEV_J = 1.602176634e-13, N_A = 6.02214076e23;

struct Nuc { const char* name; int Z, A; double mass; };
const Nuc NUC[] = {
    {"H-2 (deuterium)", 1, 2, 2.01410177812},   {"H-3 (tritium)", 1, 3, 3.0160492779},   {"He-3", 2, 3, 3.0160293201},   {"He-4 (alpha)", 2, 4, 4.00260325413},
    {"Li-6", 3, 6, 6.0151228874},               {"Li-7", 3, 7, 7.0160034366},            {"Be-9", 4, 9, 9.012183065},   {"B-10", 5, 10, 10.01293695},
    {"C-12", 6, 12, 12.0},                      {"N-14", 7, 14, 14.00307400443},         {"O-16", 8, 16, 15.99491461957}, {"Ne-20", 10, 20, 19.9924401762},
    {"Mg-24", 12, 24, 23.985041697},            {"Si-28", 14, 28, 27.97692653465},       {"S-32", 16, 32, 31.9720711744}, {"Ca-40", 20, 40, 39.962590863},
    {"Fe-56", 26, 56, 55.93493633},             {"Ni-62", 28, 62, 61.92834537},          {"Kr-84", 36, 84, 83.9114977282}, {"Ba-138", 56, 138, 137.905247},
    {"Pb-208", 82, 208, 207.9766525},           {"U-235", 92, 235, 235.0439301},         {"U-238", 92, 238, 238.0507884}, {"Pu-239", 94, 239, 239.0521636},
};
const int NN = sizeof(NUC) / sizeof(NUC[0]);
double bindingMeV(int Z, int A, double mass) { return (Z * UMH + (A - Z) * UMN - mass) * U_MEV; }

struct Part { const char* label; double mass; int A; unsigned col; bool light; };
struct React {
    const char* name; const char* kind;     // kind: "Fusion", "Fission", "Decay"
    std::vector<Part> in, out;
    double corr;                           // mass correction in u (positron emission: -2 m_e)
    const char* note;
};
unsigned CP = IM_COL32(220, 70, 60, 255), CN = IM_COL32(110, 120, 140, 255), CH = IM_COL32(60, 130, 220, 255), CG = IM_COL32(60, 170, 100, 255), CX = IM_COL32(240, 170, 30, 255), CV = IM_COL32(150, 90, 200, 255);
std::vector<React>& reactions() {
    static std::vector<React> R = {
        {"Deuterium + tritium (D-T fusion)", "Fusion", {{"D", 2.01410177812, 2, CH, 0}, {"T", 3.0160492779, 3, CG, 0}}, {{"He-4", 4.00260325413, 4, CX, 0}, {"n", UMN, 1, CN, 1}}, 0, "The reaction of fusion reactors (ITER) and thermonuclear weapons. The neutron carries 14.1 MeV, the alpha particle 3.5 MeV."},
        {"Deuterium + deuterium (to He-3)", "Fusion", {{"D", 2.01410177812, 2, CH, 0}, {"D", 2.01410177812, 2, CH, 0}}, {{"He-3", 3.0160293201, 3, CX, 0}, {"n", UMN, 1, CN, 1}}, 0, "One of the two equally likely D-D branches."},
        {"Deuterium + deuterium (to tritium)", "Fusion", {{"D", 2.01410177812, 2, CH, 0}, {"D", 2.01410177812, 2, CH, 0}}, {{"T", 3.0160492779, 3, CG, 0}, {"p", UMH - UME, 1, CP, 1}}, 0, "The other D-D branch. (The product proton is listed with its atomic mass: electron bookkeeping cancels.)"},
        {"Deuterium + helium-3", "Fusion", {{"D", 2.01410177812, 2, CH, 0}, {"He-3", 3.0160293201, 3, CX, 0}}, {{"He-4", 4.00260325413, 4, CX, 0}, {"p", UMH, 1, CP, 1}}, 0, "A neutron-free fusion reaction, one of the highest Q-values of the light nuclei."},
        {"Proton + proton (start of the Sun's chain)", "Fusion", {{"H-1", UMH, 1, CP, 0}, {"H-1", UMH, 1, CP, 0}}, {{"D", 2.01410177812, 2, CH, 0}, {"e+", UME, 0, CV, 1}, {"nu", 0, 0, CV, 1}}, -2 * UME, "This weak-interaction step is so slow that an average proton waits billions of years. The positron then annihilates with an electron and adds 1.022 MeV."},
        {"Three alpha particles (triple-alpha, red giants)", "Fusion", {{"He-4", 4.00260325413, 4, CX, 0}, {"He-4", 4.00260325413, 4, CX, 0}, {"He-4", 4.00260325413, 4, CX, 0}}, {{"C-12", 12.0, 12, CN, 0}, {"gamma", 0, 0, CV, 1}}, 0, "Makes the carbon in our bodies. The energy leaves as photons."},
        {"Carbon + carbon", "Fusion", {{"C-12", 12.0, 12, CN, 0}, {"C-12", 12.0, 12, CN, 0}}, {{"Ne-20", 19.9924401762, 20, CG, 0}, {"He-4", 4.00260325413, 4, CX, 0}}, 0, "Burns in the cores of massive stars at about 600 million kelvin."},
        {"Uranium-235 + neutron (fission)", "Fission", {{"n", UMN, 1, CN, 1}, {"U-235", 235.0439301, 235, CG, 0}}, {{"Ba-141", 140.9144064, 141, CH, 0}, {"Kr-92", 91.9261528, 92, CX, 0}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}}, 0, "One of many fission channels. The fragments are unstable and their beta decays release another ~25 MeV later, so the total is about 200 MeV."},
        {"Uranium-235 + neutron (xenon + strontium)", "Fission", {{"n", UMN, 1, CN, 1}, {"U-235", 235.0439301, 235, CG, 0}}, {{"Xe-140", 139.9216458, 140, CH, 0}, {"Sr-94", 93.9153556, 94, CX, 0}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}}, 0, "Another real fission channel: different fragments, different neutron count, a bit more energy. Fission never splits the nucleus into two equal halves; the typical split is about 95 : 140."},
        {"Uranium-235 + neutron (caesium + rubidium)", "Fission", {{"n", UMN, 1, CN, 1}, {"U-235", 235.0439301, 235, CG, 0}}, {{"Cs-140", 139.917284, 140, CH, 0}, {"Rb-93", 92.922039, 93, CX, 0}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}}, 0, "The fragments are far too rich in neutrons and decay by beta emission in chains, which is where reactor waste and decay heat come from."},
        {"Uranium-235 + neutron (zirconium + tellurium)", "Fission", {{"n", UMN, 1, CN, 1}, {"U-235", 235.0439301, 235, CG, 0}}, {{"Zr-100", 99.91801, 100, CH, 0}, {"Te-134", 133.9113964, 134, CX, 0}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}}, 0, "Fission products form two humps in the yield curve, around mass 95 and mass 135. Splitting into two equal halves is roughly a thousand times rarer."},
        {"Uranium-235 + neutron (molybdenum + tin)", "Fission", {{"n", UMN, 1, CN, 1}, {"U-235", 235.0439301, 235, CG, 0}}, {{"Mo-103", 102.913092, 103, CH, 0}, {"Sn-131", 130.917053, 131, CX, 0}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}}, 0, "Tin-131 is close to the magic proton number 50, which makes this split relatively favourable."},
        {"Uranium-235 + neutron (strontium-90 + xenon)", "Fission", {{"n", UMN, 1, CN, 1}, {"U-235", 235.0439301, 235, CG, 0}}, {{"Sr-90", 89.9077279, 90, CH, 0}, {"Xe-144", 143.938945, 144, CX, 0}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}}, 0, "Strontium-90 (half-life 28.8 years) behaves like calcium and lodges in bones: one of the most dangerous fission products."},
        {"Uranium-235 + neutron (iodine + yttrium)", "Fission", {{"n", UMN, 1, CN, 1}, {"U-235", 235.0439301, 235, CG, 0}}, {{"I-135", 134.9100594, 135, CH, 0}, {"Y-98", 97.922395, 98, CX, 0}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}}, 0, "Iodine-135 decays to xenon-135, the strongest neutron absorber known. It can poison a reactor shortly after shutdown."},
        {"Uranium-235 + neutron (caesium-137 + rubidium)", "Fission", {{"n", UMN, 1, CN, 1}, {"U-235", 235.0439301, 235, CG, 0}}, {{"Cs-137", 136.9070893, 137, CH, 0}, {"Rb-96", 95.934133, 96, CX, 0}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}}, 0, "Caesium-137 (half-life 30 years) is the main long-lived gamma emitter in spent fuel and in fallout."},
        {"Plutonium-239 + neutron (fission)", "Fission", {{"n", UMN, 1, CN, 1}, {"Pu-239", 239.0521636, 239, CG, 0}}, {{"Sr-94", 93.9153556, 94, CH, 0}, {"Ba-144", 143.922955, 144, CX, 0}, {"n", UMN, 1, CN, 1}, {"n", UMN, 1, CN, 1}}, 0, "Plutonium-239 fissions with slow neutrons just like uranium-235 and releases a little more energy; it is made in reactors from uranium-238."},
        {"Lithium-6 + neutron (tritium breeding)", "Fission", {{"n", UMN, 1, CN, 1}, {"Li-6", 6.0151228874, 6, CG, 0}}, {{"T", 3.0160492779, 3, CG, 0}, {"He-4", 4.00260325413, 4, CX, 0}}, 0, "Fusion reactors breed their tritium fuel from lithium this way."},
        {"Carbon-14 beta decay", "Decay", {{"C-14", 14.0032419884, 14, CG, 0}}, {{"N-14", 14.00307400443, 14, CH, 0}, {"e-", UME, 0, CV, 1}, {"nu", 0, 0, CV, 1}}, 0, "Radiocarbon dating: the Q-value is shared between the electron and an antineutrino. (With atomic masses the electron bookkeeping already works out.)"},
    };
    return R;
}
double qValue(const React& r) {
    double in = 0, out = 0;
    for (auto& p : r.in) in += p.mass;
    for (auto& p : r.out) out += p.mass;
    if (r.corr != 0) { /* e+ emission: parent atom -> daughter atom + e+ ; electrons already counted via the correction */
        // masses of the e+ listed in the products are removed by the correction below
        out -= UME;
    }
    return (in - out + r.corr) * U_MEV;
}

struct Iso { const char* name; double halfLifeS; double A; };
const Iso ISO[] = {
    {"Po-212", 2.99e-7, 212}, {"Tc-99m", 6.0067 * 3600, 99}, {"Na-24", 14.997 * 3600, 24}, {"I-131", 8.0252 * 86400, 131}, {"Rn-222", 3.8235 * 86400, 222},
    {"Co-60", 5.2713 * 3.15576e7, 60}, {"H-3 (tritium)", 12.32 * 3.15576e7, 3}, {"Sr-90", 28.79 * 3.15576e7, 90}, {"Cs-137", 30.08 * 3.15576e7, 137},
    {"Ra-226", 1600 * 3.15576e7, 226}, {"C-14", 5730 * 3.15576e7, 14}, {"Pu-239", 24110 * 3.15576e7, 239}, {"U-235", 7.04e8 * 3.15576e7, 235}, {"K-40", 1.248e9 * 3.15576e7, 40}, {"U-238", 4.468e9 * 3.15576e7, 238},
};
const int NISO = sizeof(ISO) / sizeof(ISO[0]);

enum Mode { Binding, Reaction, Chain, Decay, SandboxN, NM };
const char* modeKeys[NM] = {"Binding energy", "Nuclear reactions", "Chain reaction", "Radioactive decay", "Free sandbox"};

// ---------------- chain reaction toy ----------------
struct Neutron { float x, y, vx, vy; float age; bool thermal; };
struct Flash { float x, y, t; };
struct Frag { float x, y, vx, vy, life; };
struct Core {
    std::vector<ImVec2> nuc; std::vector<char> alive;
    std::vector<Neutron> ns; std::vector<Flash> fl; std::vector<Frag> fr;
    int N = 260; double rods = 0.0; bool moderator = true; double pFis = 0.55; double coreScale = 1.0;
    long fissions = 0, absorbed = 0, leaked = 0;
    double time = 0; std::vector<float> hist; double histT = 0; int gen0 = 0;
    bool run = true, built = false;
    std::mt19937 rng{12345};
};
Core CH_;
const float CW = 1.0f, CHH = 0.62f;     // core rectangle in normalised units

void chainBuild(Core& c) {
    c.nuc.clear(); c.alive.clear(); c.ns.clear(); c.fl.clear(); c.fr.clear();
    std::uniform_real_distribution<float> U(0, 1);
    float w = (float)(CW * c.coreScale), h = (float)(CHH * c.coreScale);
    for (int i = 0; i < c.N; i++) {
        for (int tries = 0; tries < 40; tries++) {
            ImVec2 p((U(c.rng) - 0.5f) * w, (U(c.rng) - 0.5f) * h);
            bool ok = true;
            for (auto& q : c.nuc) if (std::hypot(q.x - p.x, q.y - p.y) < 0.022f) { ok = false; break; }
            if (ok) { c.nuc.push_back(p); c.alive.push_back(1); break; }
        }
    }
    c.fissions = c.absorbed = c.leaked = 0; c.time = 0; c.hist.clear(); c.histT = 0; c.built = true;
}
void chainInject(Core& c) {
    std::uniform_real_distribution<float> U(0, 1);
    float a = U(c.rng) * 6.2832f;
    float w = (float)(CW * c.coreScale);
    c.ns.push_back({-w * 0.5f, (U(c.rng) - 0.5f) * (float)(CHH * c.coreScale), std::cos(a) * 0.0f + 0.9f, std::sin(a) * 0.12f, 0, !c.moderator});
}
void chainStep(Core& c, float dt) {
    std::uniform_real_distribution<float> U(0, 1);
    float w = (float)(CW * c.coreScale) * 0.5f, h = (float)(CHH * c.coreScale) * 0.5f;
    // control rods: 5 vertical bars, inserted from the top by `rods`
    const int NR = 5;
    for (size_t i = 0; i < c.ns.size();) {
        Neutron& n = c.ns[i];
        n.x += n.vx * dt; n.y += n.vy * dt; n.age += dt;
        bool kill = false;
        if (c.moderator && !n.thermal && n.age > 0.45f) { n.thermal = true; float sp = 0.22f, a = std::atan2(n.vy, n.vx); n.vx = std::cos(a) * sp; n.vy = std::sin(a) * sp; }
        if (n.x < -w || n.x > w || n.y < -h || n.y > h) { c.leaked++; kill = true; }
        if (!kill) {
            for (int r = 0; r < NR; r++) {
                float rx = -w + (r + 0.5f) * (2 * w) / NR, depth = (float)(c.rods * 2 * h);
                if (std::fabs(n.x - rx) < 0.012f && n.y > h - depth) { c.absorbed++; kill = true; break; }
            }
        }
        if (!kill) {
            for (size_t k = 0; k < c.nuc.size(); k++) {
                if (!c.alive[k]) continue;
                float d = std::hypot(c.nuc[k].x - n.x, c.nuc[k].y - n.y);
                if (d < 0.016f) {
                    // probability of fission when passing through: fast neutrons are much less likely to fission U-235
                    float p = (float)c.pFis * (n.thermal ? 1.0f : (c.moderator ? 0.12f : 0.45f));
                    if (U(c.rng) < p) {
                        c.alive[k] = 0; c.fissions++;
                        c.fl.push_back({c.nuc[k].x, c.nuc[k].y, 0});
                        int nn = U(c.rng) < 0.43f ? 3 : 2;
                        for (int q = 0; q < nn; q++) { float a = U(c.rng) * 6.2832f, sp = 0.95f; c.ns.push_back({c.nuc[k].x, c.nuc[k].y, std::cos(a) * sp, std::sin(a) * sp, 0, !c.moderator && false}); }
                        for (int q = 0; q < 2; q++) { float a = U(c.rng) * 6.2832f; c.fr.push_back({c.nuc[k].x, c.nuc[k].y, std::cos(a) * 0.3f, std::sin(a) * 0.3f, 1.0f}); }
                        kill = true;
                    }
                    break;
                }
            }
        }
        if (kill) { c.ns[i] = c.ns.back(); c.ns.pop_back(); } else i++;
    }
    for (auto& f : c.fl) f.t += dt;
    c.fl.erase(std::remove_if(c.fl.begin(), c.fl.end(), [](const Flash& f) { return f.t > 0.5f; }), c.fl.end());
    for (auto& f : c.fr) { f.x += f.vx * dt; f.y += f.vy * dt; f.life -= dt * 1.4f; }
    c.fr.erase(std::remove_if(c.fr.begin(), c.fr.end(), [](const Frag& f) { return f.life <= 0; }), c.fr.end());
    c.time += dt;
    c.histT += dt;
    if (c.histT > 0.1) { c.histT = 0; c.hist.push_back((float)c.ns.size()); if (c.hist.size() > 400) c.hist.erase(c.hist.begin()); }
}

// ---------------- decay ----------------
struct Dec {
    std::vector<float> flash;
    int iso = 8;   // Cs-137
    int N0 = 400;
    std::vector<char> alive;
    double t = 0;               // in half-lives
    double rate = 0.25;         // half-lives per second of real time
    bool run = true;
    std::vector<float> hist;    // fraction remaining, sampled at fixed half-life steps
    double histT = 0;
    double massG = 1.0;
    std::mt19937 rng{777};
    bool built = false;
};
Dec DC_;
void decayBuild(Dec& d) { d.alive.assign(d.N0, 1); d.flash.assign(d.N0, 0.0f); d.t = 0; d.hist.clear(); d.histT = 0; d.built = true; }

// ---------------- reaction animation ----------------
struct Anim { int idx = 0; double t = 0; bool run = true; std::vector<ImVec2> dir; std::vector<double> ke; bool built = false; std::mt19937 rng{99}; };
Anim AN_;
void animBuild(Anim& a) {
    const React& r = reactions()[a.idx];
    double Q = qValue(r);
    a.t = 0; a.dir.clear(); a.ke.clear();
    std::uniform_real_distribution<float> U(0, 1);
    size_t n = r.out.size();
    float base = U(a.rng) * 6.2832f;
    if (n == 2) {
        double m1 = r.out[0].mass, m2 = r.out[1].mass;
        double e1 = Q * m2 / (m1 + m2), e2 = Q - e1;   // equal and opposite momenta: E1/E2 = m2/m1
        a.ke = {e1, e2};
        a.dir = {ImVec2(std::cos(base), std::sin(base)), ImVec2(-std::cos(base), -std::sin(base))};
    } else if (r.out.size() >= 3 && r.out[0].A > 20 && r.out[1].A > 20) {   // fission: two fragments back to back, the rest are neutrons of ~2 MeV each
        int kn = (int)r.out.size() - 2;
        double en = 2.0, ef = Q - kn * en;
        double mBa = r.out[0].mass, mKr = r.out[1].mass;   // the two heavy fragments
        double eBa = ef * mKr / (mBa + mKr), eKr = ef - eBa;
        a.ke = {eBa, eKr};
        for (int k = 0; k < kn; k++) a.ke.push_back(en);
        a.dir = {ImVec2(std::cos(base), std::sin(base)), ImVec2(-std::cos(base), -std::sin(base))};
        for (int k = 0; k < kn; k++) { float ang = base + 1.2f + k * 2.0f + U(a.rng) * 0.6f; a.dir.push_back(ImVec2(std::cos(ang), std::sin(ang))); }
    } else {   // 3 products: a heavy nucleus recoils a little, the light particles share the energy
        float sp = U(a.rng);
        a.ke = {0.0, Q * sp, Q * (1 - sp)};
        a.dir = {ImVec2(0, 0), ImVec2(std::cos(base), std::sin(base)), ImVec2(-std::cos(base + 0.5f), -std::sin(base + 0.5f))};
    }
    a.built = true;
}

}  // namespace

static int g_nuclearMode = SandboxN, g_selNuc = 16;
void nuclearGoSandbox() { g_nuclearMode = SandboxN; }
std::string nuclearStateSnapshot() { return labLine("nmode", {(double)g_nuclearMode, (double)g_selNuc}); }
void nuclearStateRestore(const LabText& t) {
    g_nuclearMode = t.get("nmode") ? std::clamp((int)t.num("nmode", SandboxN, 1), 0, (int)NM - 1) : (int)SandboxN;
    g_selNuc = std::clamp((int)t.num("nmode", 16, 2), 0, NN - 1);
}

void tabNuclear() {
    int& selNuc = g_selNuc;
    int& mode = g_nuclearMode;
    ImGuiIO& io = ImGui::GetIO();
    beginLeft(0.30f, 350, 450);
    SectionTitle(TR("Nuclear Lab"));
    note("Energies come from real atomic masses: E = (mass before - mass after) x c^2. Masses: NIST / AME2020.");
    ImGui::Spacing();
    for (int i = 0; i < NM; i++) { if (PillButton(Icon::Nuclear, TR(modeKeys[i]), mode == i)) mode = i; if (i % 2 == 0) ImGui::SameLine(); }
    ImGui::Spacing();
    if (mode == SandboxN) { nuclearSandboxPanel(); endLeft(); static PView vs; bool hv = beginCanvas(vs, IM_COL32(252, 253, 255, 255)); nuclearSandboxCanvas(vs, hv); endCanvas(); return; }
    ImVec2 avail = ImGui::GetContentRegionAvail();
    (void)avail;

    if (mode == Binding) {
        SectionTitle(TR("Nuclide"));
        note("How to use: click a dot on the chart or pick a nuclide here. The ball on the chart shows its protons (red) and neutrons (grey).");
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##nuc", TR(NUC[selNuc].name))) { for (int i = 0; i < NN; i++) if (ImGui::Selectable(TR(NUC[i].name), i == selNuc)) selNuc = i; ImGui::EndCombo(); }
        const Nuc& n = NUC[selNuc];
        double B = bindingMeV(n.Z, n.A, n.mass);
        double dm = n.Z * UMH + (n.A - n.Z) * UMN - n.mass;
        formula("B=\\left(Z\\,m_H+N\\,m_n-m_{atom}\\right)c^{2}", 20);
        row("Protons Z", fmt("%d", n.Z));
        row("Neutrons N", fmt("%d", n.A - n.Z));
        row("Mass of the atom", fmt("%.8f u", n.mass));
        row("Mass of separate parts", fmt("%.8f u", n.mass + dm));
        row("Mass defect", fmt("%.8f u", dm));
        row("Binding energy B", fmt("%.3f MeV", B), col::accent);
        row("Binding energy per nucleon", fmt("%.4f MeV", B / n.A), col::accent);
        row("In joules", fmt("%.4g J", B * MEV_J));
        row("Per kilogram of this nuclide", fmt("%.4g J", B * MEV_J / (n.mass * U_KG)));
        note("The more energy per nucleon is needed to pull a nucleus apart, the more stable it is. Iron-56 and nickel-62 are the most tightly bound: fusing lighter nuclei, or splitting heavier ones, moves toward them and releases energy.");
    } else if (mode == Reaction) {
        SectionTitle(TR("Reaction"));
        note("How to use: pick a reaction. Q is the energy that is released (green) or has to be supplied (red). Press Replay to watch the products fly apart with exactly that energy.");
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##rx", TR(reactions()[AN_.idx].name))) { for (int i = 0; i < (int)reactions().size(); i++) if (ImGui::Selectable(TR(reactions()[i].name), i == AN_.idx)) { AN_.idx = i; AN_.built = false; } ImGui::EndCombo(); }
        const React& r = reactions()[AN_.idx];
        double Q = qValue(r), min = 0, mout = 0;
        for (auto& p : r.in) min += p.mass;
        for (auto& p : r.out) mout += p.mass;
        if (r.corr != 0) mout -= UME - 0;
        formula("Q=\\left(\\sum m_{before}-\\sum m_{after}\\right)c^{2}", 20);
        row("Mass before", fmt("%.8f u", min));
        row("Mass after", fmt("%.8f u", min - Q / U_MEV));
        row("Mass converted to energy", fmt("%.8f u", Q / U_MEV));
        row("Energy released Q", fmt("%.3f MeV", Q), Q > 0 ? col::good : col::bad);
        row("In joules", fmt("%.4g J", Q * MEV_J));
        double perKg = Q * MEV_J / (min * U_KG);
        row("Energy from 1 kg of fuel", fmt("%.3g J", perKg));
        row("Equal to TNT", fmt("%.3g t", perKg / 4.184e9 / 1000.0));
        row("Fraction of the mass converted", fmt("%.4f %%", 100 * (Q / U_MEV) / min));
        ImGui::Spacing();
        ImGui::TextUnformatted(TR("Energy of the products (MeV):"));
        if (AN_.built) {
            for (size_t i = 0; i < r.out.size() && i < AN_.ke.size(); i++) row(r.out[i].label, fmt("%.3f", AN_.ke[i]));
        }
        if (PillButton(Icon::Redo, TR("Replay"), false)) animBuild(AN_);
        ImGui::SameLine();
        if (PillButton(AN_.run ? Icon::Pause : Icon::Play, AN_.run ? TR("Pause") : TR("Run"), AN_.run)) AN_.run = !AN_.run;
        note(r.note);
        if (!std::strcmp(r.kind, "Fusion")) note("Fusion needs temperatures of ~100 million kelvin so that the nuclei overcome their electric repulsion (Coulomb barrier).");
    } else if (mode == Chain) {
        Core& c = CH_;
        SectionTitle(TR("Reactor core (toy model)"));
        note("How to use: press 'Inject a neutron'. Every fission frees 2 or 3 new neutrons. Push the control rods in to absorb neutrons, switch the moderator on to slow them down, and watch the graph.");
        bool rebuild = false;
        ImGui::TextUnformatted(TR("Number of uranium-235 nuclei"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        int n = c.N;
        if (ImGui::SliderInt("##N", &n, 20, 600)) { c.N = n; rebuild = true; }
        double sc = c.coreScale;
        if (slider("Core size (same fuel spread over a larger or smaller area)", &sc, 0.4, 1.4, "%.2f")) { c.coreScale = sc; rebuild = true; }
        slider("Control rods inserted", &c.rods, 0, 1, "%.2f");
        ImGui::Checkbox(TR("Moderator (slows neutrons so that they fission U-235 more easily)"), &c.moderator);
        slider("Fission probability when a slow neutron hits a nucleus", &c.pFis, 0.1, 1.0, "%.2f");
        if (rebuild || !c.built) chainBuild(c);
        if (PillButton(Icon::Plus, TR("Inject a neutron"), false)) chainInject(c);
        ImGui::SameLine();
        if (ImGui::Button(TR("Reset"))) chainBuild(c);
        ImGui::SameLine();
        if (PillButton(c.run ? Icon::Pause : Icon::Play, c.run ? TR("Pause") : TR("Run"), c.run)) c.run = !c.run;
        SectionTitle(TR("Results"));
        double E = c.fissions * 173.3 * MEV_J;
        row("Free neutrons now", fmt("%d", (int)c.ns.size()));
        row("Fissions so far", fmt("%ld", c.fissions));
        row("Neutrons absorbed by control rods", fmt("%ld", c.absorbed));
        row("Neutrons that leaked out", fmt("%ld", c.leaked));
        row("Energy released (173 MeV each)", fmt("%.3g J", E));
        int alive = 0; for (char a : c.alive) alive += a;
        row("Fuel left", fmt("%d of %d", alive, (int)c.alive.size()));
        note("Each fission frees 2 or 3 new neutrons (2.43 on average). If more than one of them causes another fission (k > 1) the reaction grows exponentially; control rods and leakage keep k at or below 1.");
    } else {
        Dec& d = DC_;
        SectionTitle(TR("Isotope"));
        note("How to use: choose an isotope and press Run. Every atom decays at a random moment; the curve shows how many are left.");
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##iso", TR(ISO[d.iso].name))) { for (int i = 0; i < NISO; i++) if (ImGui::Selectable(TR(ISO[i].name), i == d.iso)) { d.iso = i; decayBuild(d); } ImGui::EndCombo(); }
        const Iso& I = ISO[d.iso];
        double lam = std::log(2.0) / I.halfLifeS;
        formula("N(t)=N_0\\,2^{-t/T_{1/2}},\\quad A=\\lambda N", 20);
        auto human = [](double s) {
            if (s < 1e-3) return fmt("%.3g ", s * 1e6) + TR("unit.us");
            if (s < 120) return fmt("%.4g ", s) + TR("unit.s");
            if (s < 7200) return fmt("%.4g ", s / 60) + TR("unit.min");
            if (s < 172800) return fmt("%.4g ", s / 3600) + TR("unit.hours");
            if (s < 3.15576e7 * 2) return fmt("%.4g ", s / 86400) + TR("unit.days");
            return fmt("%.4g ", s / 3.15576e7) + TR("unit.years");
        };
        row("Half-life", human(I.halfLifeS), col::accent);
        row("Decay constant lambda", fmt("%.4g 1/s", lam));
        row("Mean lifetime 1/lambda", human(1 / lam));
        slider("Simulation speed (half-lives per second)", &d.rate, 0.05, 2.0, "%.2f", true);
        slider("Mass of the sample (g)", &d.massG, 1e-9, 1000, "%.3g", true);
        double Nat = d.massG / I.A * N_A;
        row("Atoms in the sample", fmt("%.3g", Nat));
        row("Activity of the sample", fmt("%.3g Bq", lam * Nat), col::accent);
        row("= curies", fmt("%.3g Ci", lam * Nat / 3.7e10));
        row("Fraction left after t", fmt("%.4f %%", 100 * std::pow(2.0, -d.t)));
        row("Simulated time", human(d.t * I.halfLifeS));
        if (PillButton(d.run ? Icon::Pause : Icon::Play, d.run ? TR("Pause") : TR("Run"), d.run)) d.run = !d.run;
        ImGui::SameLine();
        if (ImGui::Button(TR("Restart"))) decayBuild(d);
        note("Each atom decays at a random moment: you cannot predict which one, but the fraction that decays per half-life is always one half. (Molar mass is taken as the mass number; activity of 1 g of Ra-226 is about 1 Ci, the original definition of the curie.)");
    }
    endLeft();


    static PView view;
    bool hov = beginCanvas(view, mode == Binding ? IM_COL32(252, 253, 255, 255) : IM_COL32(248, 249, 253, 255));
    PView& v = view;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(v.a, v.b, true);
    float W = v.b.x - v.a.x, H = v.b.y - v.a.y;
    ImU32 ink = IM_COL32(30, 40, 70, 255);
    float dt = std::min(io.DeltaTime, 0.1f);

    if (mode == Binding) {
        // chart of binding energy per nucleon
        float x0 = v.a.x + S(70), x1 = v.b.x - S(30), y0 = v.b.y - S(60), y1 = v.a.y + S(60);
        auto X = [&](double A) { return (float)(x0 + (x1 - x0) * A / 250.0); };
        auto Y = [&](double e) { return (float)(y0 + (y1 - y0) * e / 9.5); };
        for (int e = 0; e <= 9; e++) { dl->AddLine(ImVec2(x0, Y(e)), ImVec2(x1, Y(e)), IM_COL32(0, 0, 0, 22)); dl->AddText(ImVec2(x0 - S(26), Y(e) - S(8)), ink, fmt("%d", e).c_str()); }
        for (int A = 0; A <= 250; A += 50) { dl->AddLine(ImVec2(X(A), y0), ImVec2(X(A), y1), IM_COL32(0, 0, 0, 22)); dl->AddText(ImVec2(X(A) - S(8), y0 + S(6)), ink, fmt("%d", A).c_str()); }
        dl->AddText(ImVec2(x0, y0 + S(28)), ink, TR("Mass number A (number of nucleons)"));
        dl->AddText(ImVec2(v.a.x + S(10), v.a.y + S(10)), ink, TR("Binding energy per nucleon (MeV)"));
        // regions
        float xf = X(56);
        dl->AddRectFilled(ImVec2(x0, y1 - S(34)), ImVec2(xf, y1 - S(8)), IM_COL32(60, 150, 220, 40), 6);
        dl->AddText(ImVec2(x0 + S(8), y1 - S(30)), IM_COL32(30, 100, 180, 255), TR("FUSION releases energy  >>>"));
        dl->AddRectFilled(ImVec2(xf, y1 - S(34)), ImVec2(x1, y1 - S(8)), IM_COL32(230, 130, 50, 40), 6);
        dl->AddText(ImVec2(xf + S(8), y1 - S(30)), IM_COL32(190, 90, 20, 255), TR("<<<  FISSION releases energy"));
        std::vector<std::pair<double, double>> pts = {{1, 0.0}};
        for (auto& n : NUC) pts.push_back({(double)n.A, bindingMeV(n.Z, n.A, n.mass) / n.A});
        std::sort(pts.begin(), pts.end());
        std::vector<ImVec2> line;
        for (auto& p : pts) line.push_back(ImVec2(X(p.first), Y(p.second)));
        dl->AddPolyline(line.data(), (int)line.size(), IM_COL32(40, 100, 200, 120), 0, 2.0f);
        ImVec2 m = io.MousePos;
        int hover = -1; float bd = S(12);
        for (int i = 0; i < NN; i++) {
            const Nuc& n = NUC[i];
            ImVec2 p(X(n.A), Y(bindingMeV(n.Z, n.A, n.mass) / n.A));
            bool sel = i == selNuc;
            dl->AddCircleFilled(p, sel ? S(8) : S(4.5f), sel ? IM_COL32(230, 70, 50, 255) : IM_COL32(40, 100, 200, 255));
            if (sel) dl->AddCircle(p, S(12), IM_COL32(230, 70, 50, 140), 24, 2);
            if (std::hypot(m.x - p.x, m.y - p.y) < bd) { bd = std::hypot(m.x - p.x, m.y - p.y); hover = i; }
            bool show = sel || n.A == 4 || n.A == 12 || n.A == 56 || n.A == 235 || n.A == 62 || n.A == 208;
            if (show) dl->AddText(ImVec2(p.x + S(8), p.y + (sel ? -S(24) : S(4))), sel ? IM_COL32(200, 50, 30, 255) : ink, TR(n.name));
        }
        if (hover >= 0 && hov) { ImGui::SetMouseCursor(ImGuiMouseCursor_Hand); if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) selNuc = hover; }
        // nucleus picture: protons and neutrons packed in a ball
        const Nuc& n = NUC[selNuc];
        ImVec2 c(x1 - S(110), y0 - S(190));
        float R = S(10) * std::sqrt((float)n.A) * 0.62f + S(8);
        dl->AddCircleFilled(c, R + S(8), IM_COL32(240, 245, 255, 255), 48);
        std::mt19937 rr(n.A * 31 + n.Z);
        std::vector<int> kinds(n.A);
        for (int i = 0; i < n.A; i++) kinds[i] = i < n.Z ? 1 : 0;
        std::shuffle(kinds.begin(), kinds.end(), rr);
        float prad = std::max(S(3.0f), R / (std::sqrt((float)n.A) * 1.1f));
        for (int i = 0; i < n.A; i++) {
            float rad = R * std::sqrt((i + 0.5f) / n.A), ang = i * 2.39996323f;
            ImVec2 p(c.x + rad * std::cos(ang) * 0.95f, c.y + rad * std::sin(ang) * 0.95f);
            dl->AddCircleFilled(p, prad, kinds[i] ? IM_COL32(225, 70, 60, 255) : IM_COL32(120, 130, 150, 255), 14);
            dl->AddCircle(p, prad, IM_COL32(0, 0, 0, 70), 14);
        }
        dl->AddText(ImVec2(c.x - S(60), c.y + R + S(12)), ink, TR(NUC[selNuc].name));
        dl->AddCircleFilled(ImVec2(c.x - S(60), c.y + R + S(40)), S(5), IM_COL32(225, 70, 60, 255));
        dl->AddText(ImVec2(c.x - S(50), c.y + R + S(32)), ink, TR("proton"));
        dl->AddCircleFilled(ImVec2(c.x + S(20), c.y + R + S(40)), S(5), IM_COL32(120, 130, 150, 255));
        dl->AddText(ImVec2(c.x + S(30), c.y + R + S(32)), ink, TR("neutron"));
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {}
    } else if (mode == Reaction) {
        Anim& a = AN_;
        if (!a.built) animBuild(a);
        const React& r = reactions()[a.idx];
        if (a.run) a.t += dt;
        if (a.t > 8.5) animBuild(a);
        double sc = std::min(W / 18.0, H / 9.0);
        ImVec2 mid(v.a.x + W * 0.5f, v.a.y + H * 0.5f);
        auto Pn = [&](double x, double y) { return ImVec2(mid.x + (float)(x * sc), mid.y - (float)(y * sc)); };
        auto rad = [&](const Part& p) { return (float)(sc * (p.A ? 0.30 * std::cbrt((double)p.A) + 0.1 : 0.14)); };
        double t = a.t;
        const double tApproach = 2.2, tFlash = 2.6;
        if (t < tFlash) {
            // reactants slide towards each other (1, 2 or 3 of them)
            size_t n = r.in.size();
            double k = std::min(t / tApproach, 1.0); k = k * k * (3 - 2 * k);
            for (size_t i = 0; i < n; i++) {
                double ang = n == 1 ? 0 : (n == 2 ? (i ? 3.14159 : 0.0) : 6.2832 * i / n + 1.57);
                double d0 = 6.5, d1 = 0.45 + 0.45 * (n == 3);
                double d = d0 + (d1 - d0) * k;
                if (n == 1) d = 0;
                ImVec2 p = Pn(d * std::cos(ang), d * std::sin(ang));
                if (n == 2 && !std::strcmp(r.kind, "Fusion")) { /* nuclei approach each other */ }
                float rr = rad(r.in[i]);
                dl->AddCircleFilled(p, rr, r.in[i].col, 28);
                dl->AddCircle(p, rr, IM_COL32(0, 0, 0, 90), 28, 1.5f);
                ImVec2 sz = ImGui::CalcTextSize(r.in[i].label);
                dl->AddText(ImVec2(p.x - sz.x * 0.5f, p.y - sz.y * 0.5f), IM_COL32(255, 255, 255, 255), r.in[i].label);
                // moving arrow
                if (k < 0.99 && n >= 2) { ImVec2 q = Pn((d + 1.6) * std::cos(ang), (d + 1.6) * std::sin(ang)); drawArrow(dl, q, ImVec2(p.x + (q.x - p.x) * 0.5f, p.y + (q.y - p.y) * 0.5f), IM_COL32(0, 0, 0, 90), 1.5f, S(6)); }
            }
        }
        if (t >= tApproach - 0.1 && t < tFlash + 0.5) {
            double u = (t - (tApproach - 0.1)) / 0.9;
            float R = (float)(sc * 0.8 * std::sin(std::min(u, 1.0) * 3.14159) + sc * 0.2);
            for (int i = 4; i >= 1; i--) dl->AddCircleFilled(mid, R * (0.6f + 0.55f * i), IM_COL32(255, 200, 60, 40), 40);
            dl->AddCircleFilled(mid, R * 0.55f, IM_COL32(255, 250, 220, 220), 32);
        }
        double Q = qValue(r);
        if (t >= tFlash) {
            double te = t - tFlash;
            for (size_t i = 0; i < r.out.size() && i < a.ke.size(); i++) {
                const Part& p = r.out[i];
                double sp;
                if (p.light && p.mass < 0.01) sp = 6.0;                     // electrons, neutrinos, photons: close to the speed of light
                else sp = 1.1 * std::sqrt(std::max(a.ke[i], 0.0) / std::max(p.mass, 0.5));
                double dist = sp * te;
                // keep fast particles on screen by wrapping their drawn path into a trail
                ImVec2 c0 = Pn(a.dir[i].x * dist, a.dir[i].y * dist);
                ImVec2 c00 = mid;
                dl->AddLine(c00, c0, withAlpha(p.col, 70), 2.0f);
                float rr = rad(p);
                if (p.mass < 0.01 && std::strcmp(p.label, "gamma") == 0) {
                    for (int k = 0; k < 14; k++) { double u = k / 14.0; ImVec2 q = ImVec2(c00.x + (c0.x - c00.x) * (float)u + (float)(std::sin(u * 40) * 4), c00.y + (c0.y - c00.y) * (float)u); dl->AddCircleFilled(q, S(2), IM_COL32(150, 90, 200, 220)); }
                }
                bool onscreen = c0.x > v.a.x && c0.x < v.b.x && c0.y > v.a.y && c0.y < v.b.y;
                if (onscreen) {
                    dl->AddCircleFilled(c0, rr, p.col, 24);
                    dl->AddCircle(c0, rr, IM_COL32(0, 0, 0, 90), 24, 1.5f);
                    std::string l = std::string(p.label) + "  " + fmt("%.3g MeV", a.ke[i]);
                    dl->AddText(ImVec2(c0.x + rr + S(4), c0.y - S(8)), ink, l.c_str());
                }
            }
        }
        std::string title = std::string(TR(r.name));
        dl->AddText(ImVec2(v.a.x + S(14), v.a.y + S(12)), ink, title.c_str());
        std::string eq;
        for (size_t i = 0; i < r.in.size(); i++) eq += (i ? " + " : "") + std::string(r.in[i].label);
        eq += "  ->  ";
        for (size_t i = 0; i < r.out.size(); i++) eq += (i ? " + " : "") + std::string(r.out[i].label);
        dl->AddText(ImVec2(v.a.x + S(14), v.a.y + S(38)), IM_COL32(80, 90, 115, 255), eq.c_str());
        if (t > tFlash) label(dl, ImVec2(v.a.x + S(14), v.b.y - S(34)), fmt("Q = %.3f MeV", Q) + "   (" + fmt("%.3g J", Q * MEV_J) + ")", IM_COL32(190, 60, 20, 255), true);
    } else if (mode == Chain) {
        Core& c = CH_;
        if (!c.built) chainBuild(c);
        float sc = (float)(W / 1.35 / std::max(1.0, c.coreScale * 0.0 + 1.0));
        sc = std::min(sc, H * 0.8f / (CHH + 0.2f));
        ImVec2 mid(v.a.x + W * 0.5f, v.a.y + H * 0.42f);
        auto Pn = [&](float x, float y) { return ImVec2(mid.x + x * sc, mid.y + y * sc); };
        float w = (float)(CW * c.coreScale) * 0.5f, h = (float)(CHH * c.coreScale) * 0.5f;
        if (c.run) { int sub = 3; for (int i = 0; i < sub; i++) chainStep(c, dt * 0.45f / sub); }
        dl->AddRectFilled(Pn(-w, -h), Pn(w, h), c.moderator ? IM_COL32(190, 225, 250, 120) : IM_COL32(235, 235, 240, 255), 8);
        dl->AddRect(Pn(-w, -h), Pn(w, h), IM_COL32(60, 70, 100, 255), 8, 0, 2.5f);
        const int NR = 5;
        for (int r = 0; r < NR; r++) {
            float rx = -w + (r + 0.5f) * (2 * w) / NR, depth = (float)(c.rods * 2 * h);
            dl->AddRectFilled(Pn(rx - 0.012f, -h - 0.04f), Pn(rx + 0.012f, -h + depth), IM_COL32(90, 90, 100, 255), 2);
        }
        for (size_t k = 0; k < c.nuc.size(); k++) {
            ImVec2 p = Pn(c.nuc[k].x, c.nuc[k].y);
            if (c.alive[k]) { dl->AddCircleFilled(p, sc * 0.011f, IM_COL32(70, 170, 100, 255), 16); dl->AddCircle(p, sc * 0.011f, IM_COL32(0, 0, 0, 70), 16); }
            else dl->AddCircleFilled(p, sc * 0.006f, IM_COL32(140, 140, 150, 120), 8);
        }
        for (auto& f : c.fl) dl->AddCircle(Pn(f.x, f.y), sc * (0.015f + f.t * 0.12f), IM_COL32(255, 140, 30, (int)(255 * (1 - f.t / 0.5f))), 24, 2.5f);
        for (auto& f : c.fr) dl->AddCircleFilled(Pn(f.x, f.y), sc * 0.006f, IM_COL32(200, 90, 60, (int)(220 * f.life)), 8);
        for (auto& n : c.ns) glowDot(dl, Pn(n.x, n.y), S(3.2f), n.thermal ? IM_COL32(60, 120, 230, 255) : IM_COL32(250, 190, 30, 255));
        // history plot
        float gx0 = v.a.x + S(50), gx1 = v.b.x - S(30), gy1 = v.b.y - S(30), gy0 = v.b.y - H * 0.2f;
        dl->AddRectFilled(ImVec2(gx0, gy0), ImVec2(gx1, gy1), IM_COL32(255, 255, 255, 200), 4);
        dl->AddText(ImVec2(gx0 + S(6), gy0 + S(2)), ink, TR("Free neutrons in the core over time"));
        float mx = 10;
        for (float q : c.hist) mx = std::max(mx, q);
        std::vector<ImVec2> pl;
        for (size_t i = 0; i < c.hist.size(); i++) pl.push_back(ImVec2(gx0 + (gx1 - gx0) * (i / 400.0f), gy1 - (gy1 - gy0 - S(22)) * c.hist[i] / mx));
        if (pl.size() > 1) dl->AddPolyline(pl.data(), (int)pl.size(), IM_COL32(230, 130, 20, 255), 0, 2.2f);
        dl->AddText(ImVec2(gx0 - S(34), gy0 + S(20)), ink, fmt("%.0f", mx).c_str());
        dl->AddText(ImVec2(v.a.x + S(14), v.a.y + S(12)), ink, TR("Yellow = fast neutrons, blue = slow (thermal) neutrons, green = uranium-235, orange ring = fission"));
        if (c.ns.empty() && c.fissions == 0) dl->AddText(ImVec2(v.a.x + S(14), v.a.y + S(36)), IM_COL32(190, 60, 20, 255), TR("Press 'Inject a neutron' to start the chain reaction."));
    } else {
        Dec& d = DC_;
        if (!d.built) decayBuild(d);
        const Iso& I = ISO[d.iso];
        if (d.run) {
            double dhl = d.rate * dt;
            double p = 1.0 - std::pow(2.0, -dhl);
            std::uniform_real_distribution<double> U(0, 1);
            for (int i = 0; i < d.N0; i++) if (d.alive[i] && U(d.rng) < p) { d.alive[i] = 0; d.flash[i] = 1.0f; }
            d.t += dhl;
            d.histT += dhl;
            if (d.histT >= 0.04 || d.hist.empty()) { d.histT = 0; int a = 0; for (char x : d.alive) a += x; d.hist.push_back((float)a / d.N0); }
            if (d.t > 6.0) decayBuild(d);
        }
        int cols = 25, rows = (d.N0 + cols - 1) / cols;
        float gw = W * 0.9f, gh = H * 0.46f;
        float cell = std::min(gw / cols, gh / rows);
        ImVec2 o(v.a.x + W * 0.5f - cell * cols * 0.5f, v.a.y + S(50));
        for (int i = 0; i < d.N0; i++) {
            ImVec2 p(o.x + (i % cols + 0.5f) * cell, o.y + (i / cols + 0.5f) * cell);
            if (d.alive[i]) dl->AddCircleFilled(p, cell * 0.38f, IM_COL32(60, 170, 100, 255), 14);
            else {
                dl->AddCircleFilled(p, cell * 0.30f, IM_COL32(190, 195, 210, 255), 14);
                if (d.flash[i] > 0) { dl->AddCircle(p, cell * (0.4f + (1 - d.flash[i]) * 1.2f), IM_COL32(240, 150, 30, (int)(255 * d.flash[i])), 16, 2); d.flash[i] = std::max(0.0f, d.flash[i] - dt * 2.0f); }
            }
        }
        dl->AddText(ImVec2(v.a.x + S(14), v.a.y + S(12)), ink, (std::string(TR(I.name)) + " - " + TR("green = not yet decayed, grey = decayed")).c_str());
        // graph
        float x0 = v.a.x + S(70), x1 = v.b.x - S(30), y1 = v.b.y - S(46), y0 = o.y + cell * rows + S(40);
        for (int k = 0; k <= 6; k++) { float x = x0 + (x1 - x0) * k / 6.0f; dl->AddLine(ImVec2(x, y0), ImVec2(x, y1), IM_COL32(0, 0, 0, 22)); dl->AddText(ImVec2(x - S(4), y1 + S(4)), ink, fmt("%d", k).c_str()); }
        for (int k = 0; k <= 4; k++) { float y = y1 - (y1 - y0) * k / 4.0f; dl->AddLine(ImVec2(x0, y), ImVec2(x1, y), IM_COL32(0, 0, 0, 22)); dl->AddText(ImVec2(x0 - S(40), y - S(8)), ink, fmt("%d %%", k * 25).c_str()); }
        dl->AddText(ImVec2(x0, y1 + S(22)), ink, TR("time in half-lives"));
        std::vector<ImVec2> th;
        for (int i = 0; i <= 120; i++) { double t = 6.0 * i / 120; th.push_back(ImVec2((float)(x0 + (x1 - x0) * t / 6.0), (float)(y1 - (y1 - y0) * std::pow(2.0, -t)))); }
        dl->AddPolyline(th.data(), (int)th.size(), IM_COL32(40, 100, 200, 200), 0, 2.5f);
        std::vector<ImVec2> sm;
        for (size_t i = 0; i < d.hist.size(); i++) sm.push_back(ImVec2((float)(x0 + (x1 - x0) * (i * 0.04) / 6.0), y1 - (y1 - y0) * d.hist[i]));
        if (sm.size() > 1) dl->AddPolyline(sm.data(), (int)sm.size(), IM_COL32(230, 90, 40, 255), 0, 2.5f);
        dl->AddText(ImVec2(x1 - S(250), y0 + S(4)), IM_COL32(40, 100, 200, 255), TR("blue: exponential law"));
        dl->AddText(ImVec2(x1 - S(250), y0 + S(22)), IM_COL32(230, 90, 40, 255), TR("orange: this random experiment"));
    }
    dl->PopClipRect();
    endCanvas();
}

}  // namespace ui
