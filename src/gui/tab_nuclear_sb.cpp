// Nuclear sandbox: (1) paint a reactor out of fuel, moderators and absorbers and watch a Monte Carlo neutron simulation
// find its multiplication factor k; (2) radioactive decay chains with real half-lives and a time-warp slider.
#include "labkit.h"
#include "labio.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <map>
#include "shell.h"
#include "undo.h"
#include "app.h"
#include "tutorial.h"
#include "../phys/nuclear_sb.h"

namespace ui {
namespace {
using namespace lab;
using namespace phys::nuc;

enum Sub { Reactor, Decay };

struct NS {
    int sub = Reactor;
    // reactor
    ReactorMC mc;
    bool init = false, run = true;
    int tool = EnrichedU;            // material to paint, or 100 = source, 101 = shape rectangle? (kept simple)
    bool rectMode = false;
    double brush = 3.0;
    int perBatch = 1500;
    int layer = 0;                   // 0 materials, 1 fission density, 2 thermal flux, 3 fast flux, 4 heat
    bool showTracks = true;
    double enrichPct = 4.0;
    double dragX = 0, dragY = 0; bool dragging = false;
    GlTex tex;
    std::vector<uint32_t> pix;
    std::vector<float> kHist;
    // decay
    DecaySim ds;
    int chainIdx = 0;
    double nAtoms = 2000;
    double warpExp = 3.0;            // log10 of simulated seconds per real second
    bool dInit = false, dRun = true;
    struct Sample { double t; std::vector<float> c; };
    std::vector<Sample> hist;
    std::vector<ImVec2> dotPos;
    std::vector<float> flash;
    GlTex dtex;
    UndoStack undo; bool touched = false;
};
NS N;

const ImU32 kMatCol[NMAT] = {IM_COL32(245, 246, 250, 255), IM_COL32(236, 160, 40, 255), IM_COL32(176, 156, 66, 255), IM_COL32(205, 60, 125, 255), IM_COL32(80, 140, 225, 255), IM_COL32(60, 190, 200, 255), IM_COL32(78, 82, 94, 255), IM_COL32(40, 130, 80, 255)};

ImU32 heatCol(double t) {
    t = std::clamp(t, 0.0, 1.0);
    double r = std::min(1.0, t * 2.2), g = std::clamp((t - 0.35) * 2.0, 0.0, 1.0), b = std::clamp((t - 0.75) * 3.0, 0.0, 1.0);
    return IM_COL32((int)(255 * (0.05 + 0.95 * r)), (int)(255 * (0.04 + 0.96 * g)), (int)(255 * (0.12 + 0.88 * b)), 255);
}

void clearMat() { std::fill(N.mc.mat.begin(), N.mc.mat.end(), (uint8_t)Void); }
void rodGrid(double pitch, double r, uint8_t m, double off = 0) {
    for (double i = pitch / 2 + off; i < N.mc.W; i += pitch) for (double j = pitch / 2 + off; j < N.mc.H; j += pitch) N.mc.paintDisk(i, j, r, m);
}
void reactorPreset(int k) {
    ReactorMC& m = N.mc;
    clearMat(); m.sources.clear(); m.reflective = false; m.sourceDriven = false; N.enrichPct = 4.0; m.enrichment = 0.04;
    switch (k) {
        case 0: m.enrichment = 0.93; N.enrichPct = 93; m.paintDisk(60, 40, 14, EnrichedU); break;                               // bare HEU
        case 1: m.paintRect(0, 0, 119, 79, Water); rodGrid(12, 3.0, EnrichedU); m.reflective = true; break;                  // PWR-like
        case 2: m.paintRect(0, 0, 119, 79, Graphite); rodGrid(16, 1.5, NaturalU); m.reflective = true; break;                // graphite pile
        case 3: m.paintRect(0, 0, 119, 79, HeavyWater); rodGrid(20, 1.5, NaturalU); m.reflective = true; break;              // CANDU-like
        case 4: m.paintRect(0, 0, 119, 79, Water); rodGrid(12, 3.0, EnrichedU); rodGrid(12, 1.6, Boron, 6); m.reflective = true; break;   // control rods in
        case 5: m.paintRect(20, 10, 100, 70, Water); rodGrid(12, 3.0, EnrichedU); m.paintRect(0, 0, 119, 79, Void);
                m.paintRect(20, 10, 100, 70, Water);
                for (double i = 26; i < 100; i += 12) for (double j = 16; j < 70; j += 12) m.paintDisk(i, j, 2.4, EnrichedU);
                m.sourceDriven = true; m.sources.push_back({10, 40}); m.paintDisk(10, 40, 2, Graphite); break;                    // subcritical assembly with a source
        case 6: m.paintRect(0, 0, 119, 79, Water); rodGrid(12, 3.0, NaturalU); m.reflective = true; break;                    // natural U in light water: never critical
        case 7: m.paintRect(0, 0, 119, 79, Void); m.paintRect(24, 14, 96, 66, Water); rodGrid(12, 3.0, EnrichedU, 2); m.paintRect(0, 0, 119, 79, Void);
                m.paintRect(10, 4, 110, 76, Graphite); m.paintRect(24, 14, 96, 66, Water);
                for (double i = 30; i < 96; i += 12) for (double j = 20; j < 66; j += 12) m.paintDisk(i, j, 3.0, EnrichedU);
                break;                                                                                                       // water core inside a graphite reflector, with leakage
        case 8: m.paintRect(0, 0, 39, 79, Water); m.paintRect(40, 0, 79, 79, Graphite); m.paintRect(80, 0, 119, 79, HeavyWater);
                for (double i = 20; i < 120; i += 20) for (double j = 10; j < 80; j += 20) m.paintDisk(i, j, 1.5, NaturalU);
                m.reflective = true; break;                                                                                  // same natural-uranium rods in three moderators
        case 9: m.paintRect(0, 0, 119, 79, Water); rodGrid(12, 3.0, Plutonium); m.reflective = true; break;                  // plutonium fuel in water
        case 10: m.paintRect(0, 0, 119, 79, Water); rodGrid(12, 3.0, EnrichedU); m.paintDisk(60, 40, 18, Void); m.reflective = true; break;   // a steam void in the middle of the core
        default: break;
    }
    m.clearResults(); N.kHist.clear();
}

std::string humanTime(double s) {
    if (!std::isfinite(s)) return TR("stable");
    const double Y = 3.15576e7;
    if (s < 1e-3) return fmt("%.3g us", s * 1e6);
    if (s < 1) return fmt("%.3g ms", s * 1e3);
    if (s < 120) return fmt("%.3g s", s);
    if (s < 7200) return fmt("%.3g min", s / 60);
    if (s < 172800) return fmt("%.3g h", s / 3600);
    if (s < 100 * 86400) return fmt("%.3g d", s / 86400);
    if (s < 1e4 * Y) return fmt("%.4g y", s / Y);
    return fmt("%.3g y", s / Y);
}

ImU32 specCol(int i) {
    static const ImU32 c[] = {IM_COL32(230, 90, 70, 255), IM_COL32(240, 160, 50, 255), IM_COL32(220, 200, 60, 255), IM_COL32(140, 200, 70, 255), IM_COL32(60, 180, 120, 255), IM_COL32(50, 180, 200, 255), IM_COL32(70, 130, 230, 255), IM_COL32(120, 100, 230, 255),
                              IM_COL32(180, 90, 220, 255), IM_COL32(230, 90, 170, 255), IM_COL32(150, 150, 160, 255), IM_COL32(200, 140, 110, 255), IM_COL32(110, 170, 150, 255), IM_COL32(190, 190, 90, 255), IM_COL32(90, 90, 100, 255)};
    return c[i % 15];
}

void decayInit() {
    const Chain& c = chains()[N.chainIdx];
    N.ds.init(c, (int)N.nAtoms, 20240611);
    N.hist.clear(); N.dInit = true;
    N.warpExp = std::clamp(std::log10(std::max(1e-6, c.nuclides[0].halfLife) / 25.0), -3.0, 17.0);   // the first half-life passes in about 25 s
    N.dotPos.clear();
    std::mt19937 g(5);
    int shown = std::min((int)N.nAtoms, 2500);
    for (int i = 0; i < shown; i++) N.dotPos.push_back(ImVec2((g() % 10000) / 10000.0f, (g() % 10000) / 10000.0f));
    N.flash.assign(shown, 0.f);
}

// ----- undo model of the reactor editor: materials, sources, enrichment, reflector
std::string modelText() {
    ReactorMC& m = N.mc;
    std::string o = labLine("m", {m.enrichment, (double)m.reflective, (double)m.sourceDriven});
    for (auto& s : m.sources) o += labLine("source", {s.x, s.y});
    o += "mat " + rleEncode(m.mat) + "\n";
    return o;
}
void applyModel(const std::string& text) {
    LabText t(text);
    ReactorMC& m = N.mc;
    std::vector<uint8_t> mat;
    if (!rleDecode(t.str("mat"), mat, (size_t)m.W * m.H)) return;
    for (uint8_t v : mat) if (v >= NMAT) return;
    std::vector<Source> srcs;
    for (auto l : t.all("source")) { if (l->size() < 3) return; srcs.push_back({std::atof((*l)[1].c_str()), std::atof((*l)[2].c_str())}); }
    m.mat = mat; m.sources = srcs;
    double enr = t.num("m", m.enrichment, 1); if (enr > 0 && enr <= 1) m.enrichment = enr;
    m.reflective = t.num("m", 0, 2) != 0; m.sourceDriven = t.num("m", 0, 3) != 0;
    m.clearResults(); N.kHist.clear();
}

}  // namespace

bool nuclearEdit(EditCmd c, bool run) {
    if (!N.init || N.sub != Reactor) return false;
    if (c == EditCmd::Undo) { if (run) { std::string s; if (N.undo.undo(s)) applyModel(s); } return N.undo.canUndo(); }
    if (c == EditCmd::Redo) { if (run) { std::string s; if (N.undo.redo(s)) applyModel(s); } return N.undo.canRedo(); }
    return false;
}

void nuclearStateRestore(const LabText& t);
std::string nuclearStateSnapshot();
std::string nuclearSnapshot() {
    if (!N.init) { N.init = true; N.tex.nearest = true; N.mc.init(120, 80); reactorPreset(1); }
    ReactorMC& m = N.mc;
    std::string o;
    o += nuclearStateSnapshot();
    o += labLine("sub", {(double)N.sub});
    o += labLine("grid", {(double)m.W, (double)m.H});
    o += labLine("reactor", {m.enrichment, (double)m.reflective, (double)m.sourceDriven, (double)N.perBatch, (double)N.layer, N.enrichPct});
    for (auto& s : m.sources) o += labLine("source", {s.x, s.y});
    o += "mat " + rleEncode(m.mat) + "\n";
    o += labLine("decay", {(double)N.chainIdx, N.nAtoms});
    o += labLine("nui", {(double)N.tool, (double)N.rectMode, N.brush, (double)N.showTracks, (double)N.run, N.warpExp, (double)N.dRun});
    for (auto& kvp : m.saveRun()) o += "mcrun " + kvp.first + " " + kvp.second + "\n";
    o += "khist " + b64Encode(N.kHist.data(), N.kHist.size() * sizeof(float)) + "\n";
    if (N.dInit) {
        for (auto& kvp : N.ds.saveRun()) o += "dsrun " + kvp.first + " " + kvp.second + "\n";
        std::vector<double> h;
        for (auto& sm : N.hist) { h.push_back(sm.t); for (float c : sm.c) h.push_back(c); }
        o += labLine("dhist", {(double)N.hist.size(), (double)(N.hist.empty() ? 0 : N.hist[0].c.size())}) + "dhistdata " + b64Encode(h.data(), h.size() * sizeof(double)) + "\n";
    }
    return o;
}
bool nuclearRestore(const std::string& body) {
    LabText t(body);
    ReactorMC& m = N.mc;
    if ((int)t.num("grid", 0, 1) != 120 || (int)t.num("grid", 0, 2) != 80) return false;
    std::vector<uint8_t> mat;
    if (!rleDecode(t.str("mat"), mat, (size_t)120 * 80)) return false;
    for (uint8_t v : mat) if (v >= NMAT) return false;
    double enr = t.num("reactor", 0.04, 1);
    if (!(enr > 0 && enr <= 1)) return false;
    int chain = (int)t.num("decay", 0, 1);
    if (chain < 0 || chain >= (int)chains().size()) return false;
    double nAt = std::clamp(t.num("decay", 2000, 2), 100.0, 20000.0);
    std::vector<Source> srcs;
    for (auto l : t.all("source")) { if (l->size() < 3) return false; srcs.push_back({std::atof((*l)[1].c_str()), std::atof((*l)[2].c_str())}); }
    if (srcs.size() > 100) return false;
    N.init = true; N.tex.nearest = true;
    m.init(120, 80);
    m.mat = mat; m.enrichment = enr;
    m.reflective = t.num("reactor", 0, 2) != 0; m.sourceDriven = t.num("reactor", 0, 3) != 0;
    m.sources = srcs;
    N.perBatch = std::clamp((int)t.num("reactor", 1500, 4), 100, 20000);
    N.layer = std::clamp((int)t.num("reactor", 0, 5), 0, 4);
    N.enrichPct = std::clamp(t.num("reactor", 4.0, 6), 0.72, 95.0);
    m.clearResults(); N.kHist.clear();
    N.chainIdx = chain; N.nAtoms = nAt; N.dInit = false;
    N.sub = t.num("sub", 0, 1) != 0 ? Decay : Reactor;
    // running state: restored when present (files from older versions simply restart the statistics)
    std::map<std::string, std::string> mcrun, dsrun;
    for (auto l : t.all("mcrun")) if (l->size() >= 3) mcrun[(*l)[1]] = (*l)[2];
    for (auto l : t.all("dsrun")) if (l->size() >= 3) dsrun[(*l)[1]] = (*l)[2];
    if (!mcrun.empty()) m.loadRun(mcrun);
    {
        std::vector<uint8_t> raw;
        N.kHist.clear();
        if (b64Decode(t.str("khist", "-"), raw) && raw.size() % sizeof(float) == 0 && raw.size() / sizeof(float) <= 300) { N.kHist.resize(raw.size() / sizeof(float)); if (!raw.empty()) std::memcpy(N.kHist.data(), raw.data(), raw.size()); }
    }
    if (N.sub == Decay || !dsrun.empty()) {
        decayInit();
        if (!dsrun.empty() && N.ds.loadRun(chains()[N.chainIdx], dsrun)) {
            N.hist.clear();
            size_t cnt = (size_t)t.num("dhist", 0, 1), nc = (size_t)t.num("dhist", 0, 2);
            std::vector<uint8_t> raw;
            if (cnt && cnt <= 1500 && nc == chains()[N.chainIdx].nuclides.size() && b64Decode(t.str("dhistdata", "-"), raw) && raw.size() == cnt * (nc + 1) * sizeof(double)) {
                std::vector<double> h(raw.size() / sizeof(double));
                std::memcpy(h.data(), raw.data(), raw.size());
                for (size_t i = 0; i < cnt; i++) { NS::Sample sm; sm.t = h[i * (nc + 1)]; for (size_t k = 0; k < nc; k++) sm.c.push_back((float)h[i * (nc + 1) + 1 + k]); N.hist.push_back(sm); }
            }
        }
    }
    if (t.get("nui")) {
        N.tool = std::clamp((int)t.num("nui", EnrichedU, 1), 0, 100); N.rectMode = t.num("nui", 0, 2) != 0; N.brush = std::clamp(t.num("nui", 3, 3), 0.5, 15.0);
        N.showTracks = t.num("nui", 1, 4) != 0; N.run = t.num("nui", 1, 5) != 0; N.warpExp = std::clamp(t.num("nui", 3, 6), -3.0, 17.0); N.dRun = t.num("nui", 1, 7) != 0;
    }
    nuclearStateRestore(t);
    N.undo.started = false;
    return true;
}

// developer self-test helper: puts the decay chains into a non-trivial running state
void nuclearSelfTestPrep() {
    if (!N.init) { N.init = true; N.tex.nearest = true; N.mc.init(120, 80); reactorPreset(1); }
    N.sub = Decay; N.chainIdx = 1; N.nAtoms = 500; decayInit();
    N.ds.advanceTo(1e10 * 3.15576e7);
    NS::Sample sm; sm.t = N.ds.time; for (long c : N.ds.counts) sm.c.push_back((float)c);
    N.hist.push_back(sm);
    for (int i = 0; i < 3; i++) N.mc.runBatch(300);
    N.kHist.push_back((float)N.mc.kBatch);
}

// ============================================================ panel
void nuclearSandboxPanel() {
    if (!N.init) { N.init = true; N.tex.nearest = true; N.mc.init(120, 80); reactorPreset((std::getenv("FIZLAB_LABPRESET") ? std::atoi(std::getenv("FIZLAB_LABPRESET")) : 1)); }
    if (PillButton(Icon::Nuclear, TR("Reactor and criticality"), N.sub == Reactor)) N.sub = Reactor;
    ImGui::SameLine();
    if (PillButton(Icon::Clock, TR("Decay chains"), N.sub == Decay)) { N.sub = Decay; if (!N.dInit) decayInit(); }
    ImGui::Spacing();
    if (N.sub == Reactor) {
        ReactorMC& m = N.mc;
        note("Paint a reactor: fuel, moderator, absorber. A Monte Carlo simulation follows thousands of neutrons (fast and thermal) and estimates the multiplication factor k: k > 1 chain reaction grows, k = 1 steady, k < 1 dies out.");
        if (ImGui::CollapsingHeader(TR("What does what?"), ImGuiTreeNodeFlags_DefaultOpen)) {
            guideItem("Fuel (enriched or natural uranium, plutonium)", "Its nuclei split when a neutron hits them, and every fission frees 2 or 3 new neutrons.");
            guideItem("Moderator (light water, heavy water, graphite)", "Slows fast neutrons down. Slow (thermal) neutrons split uranium-235 far more easily.");
            guideItem("Absorber (boron carbide)", "Swallows neutrons without giving any back. These are the control rods.");
            guideItem("k, the multiplication factor", "How many new fissions one fission causes on average. Above 1 the reaction grows, at 1 it is steady, below 1 it dies out.");
            guideItem("Quick start", "Pick an example below, press Run, then paint with a material to change the reactor and watch k respond.");
            guideItem("Show", "Switches the picture between the materials, where the fissions happen, the slow and fast neutron flux and the accumulated heat.");
        }
        ImGui::Spacing();
        SectionTitle(TR("Paint with"));
        for (int i = 1; i < NMAT; i++) { if (ImGui::RadioButton(TR(materialName(i)), N.tool == i)) N.tool = i; }
        if (ImGui::RadioButton(TR("Eraser"), N.tool == Void)) N.tool = Void;
        if (ImGui::RadioButton(TR("Neutron source (source-driven mode)"), N.tool == 100)) N.tool = 100;
        slider("Brush radius (cm)", &N.brush, 0.5, 15, "%.1f");
        ImGui::Checkbox(TR("Drag a rectangle instead of a brush"), &N.rectMode);
        if (slider("Enrichment of 'enriched uranium' (% U-235)", &N.enrichPct, 0.72, 95, "%.2f")) { m.enrichment = N.enrichPct / 100; m.clearResults(); N.kHist.clear(); }
        if (ImGui::Checkbox(TR("Reflective edges (infinite lattice)"), &m.reflective)) { m.clearResults(); N.kHist.clear(); }
        if (ImGui::Checkbox(TR("Source-driven (fixed neutron sources)"), &m.sourceDriven)) { m.clearResults(); N.kHist.clear(); }
        ImGui::Spacing();
        SectionTitle(TR("Examples"));
        const char* pn[] = {"Bare uranium-235 sphere", "Water reactor (4 % fuel)", "Graphite pile (natural uranium)", "Heavy-water reactor", "Water reactor with control rods", "Subcritical assembly with a source", "Natural uranium in light water", "Water core in a graphite reflector", "Three moderators compared", "Plutonium fuel in water", "Steam void in the core"};
        for (int i = 0; i < 11; i++) { ImGui::PushID(4100 + i); if (ListButton(Icon::Nuclear, TR(pn[i]))) reactorPreset(i); ImGui::PopID(); ImGui::Spacing(); }
        if (ListButton(Icon::Trash, TR("Clear everything"))) { clearMat(); m.sources.clear(); m.clearResults(); N.kHist.clear(); }
        ImGui::Spacing();
        if (ImGui::Button(N.run ? TR("Pause") : TR("Run"))) N.run = !N.run;
        ImGui::SameLine();
        if (ImGui::Button(TR("Reset statistics"))) { m.clearResults(); N.kHist.clear(); }
        ImGui::TextUnformatted(TR("Neutrons per batch"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::SliderInt("##npb", &N.perBatch, 300, 6000);
        ImGui::TextUnformatted(TR("Show"));
        const char* ln[] = {"Materials", "Fission density", "Thermal neutron flux", "Fast neutron flux", "Accumulated heat"};
        for (int i = 0; i < 5; i++) { if (ImGui::RadioButton(TR(ln[i]), N.layer == i)) N.layer = i; }
        ImGui::Checkbox(TR("Show neutron paths"), &N.showTracks);
        m.recordTracks = N.showTracks ? 40 : 0;
        ImGui::Spacing();
        SectionTitle(TR("Result"));
        if (m.sourceDriven) {
            row("Multiplication M", m.runaway ? TR("diverges") : fmt("%.2f", m.multiplication), col::accent);
            row("k estimated from M", m.runaway ? "> 1" : fmt("%.3f +- %.3f", m.kMean, m.kErr), col::accent);
        } else {
            row("Multiplication factor k", fmt("%.4f +- %.4f", m.kMean, m.kErr), col::accent);
        }
        double k = m.kMean;
        const char* st = m.runaway ? "Supercritical: the chain reaction runs away" : (k > 1.0 + 2 * m.kErr + 0.002) ? "Supercritical: the chain reaction grows" : (k < 1.0 - 2 * m.kErr - 0.002) ? "Subcritical: the chain reaction dies out" : "Critical: a steady chain reaction";
        if (m.batches > 6 || m.sourceDriven) { ImGui::PushStyleColor(ImGuiCol_Text, k > 1.002 ? col::bad : (k < 0.998 ? col::good : col::warn)); ImGui::TextWrapped("%s", TR(st)); ImGui::PopStyleColor(); }
        row("Batches", fmt("%d", m.batches));
        if (m.startedLast > 0) {
            row("Last batch: fission", fmt("%.1f %%", 100.0 * m.fissionsLast / m.startedLast));
            row("Last batch: absorbed without fission", fmt("%.1f %%", 100.0 * m.absorbedLast / m.startedLast));
            row("Last batch: leaked out", fmt("%.1f %%", 100.0 * m.leakedLast / m.startedLast));
        }
        row("Plutonium-239 bred from U-238", fmt("%.0f", m.pu239Bred));
        note("One fission releases about 200 MeV = 3.2e-11 J. Fissioning 1 kg of uranium-235 completely would give 8.2e13 J, about 20 000 tonnes of TNT.");
        note("Teaching model: two energy groups (fast and thermal), effective cross sections, 2D geometry, no temperature feedback, no delayed neutrons, no time evolution. It reproduces k_inf of real reactor types qualitatively (natural uranium works in graphite or heavy water, never in light water).");
    } else {
        const auto& cs = chains();
        note("Every atom decays at a random moment, but half of them go every half-life. Use the time-warp slider to watch a decay chain unfold, from microseconds to billions of years.");
        ImGui::Spacing();
        SectionTitle(TR("Isotope"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::BeginCombo("##chain", TR(cs[N.chainIdx].name))) {
            for (int i = 0; i < (int)cs.size(); i++) if (ImGui::Selectable(TR(cs[i].name), i == N.chainIdx)) { N.chainIdx = i; decayInit(); }
            ImGui::EndCombo();
        }
        note(cs[N.chainIdx].note);
        slider("Number of atoms", &N.nAtoms, 100, 30000, "%.0f", true);
        if (ImGui::Button(TR("Restart"))) decayInit();
        ImGui::SameLine();
        if (ImGui::Button(N.dRun ? TR("Pause") : TR("Run"))) N.dRun = !N.dRun;
        ImGui::SameLine();
        if (ImGui::Button(TR("Jump one half-life of the first isotope"))) { N.ds.advanceTo(N.ds.time + cs[N.chainIdx].nuclides[0].halfLife); }
        slider("Time warp (log10 of simulated seconds per second)", &N.warpExp, -3, 17, "%.1f");
        row("1 s of screen time =", humanTime(std::pow(10.0, N.warpExp)));
        ImGui::Spacing();
        SectionTitle(TR("Result"));
        row("Simulated time", humanTime(N.ds.time));
        row("Alpha decays", fmt("%ld", N.ds.alpha));
        row("Beta decays", fmt("%ld", N.ds.beta));
        row("Other decays", fmt("%ld", N.ds.other));
        double J = N.ds.energyMeV * 1.602176634e-13;
        row("Energy released so far", fmt("%.3g MeV = %.3g J", N.ds.energyMeV, J));
        ImGui::Spacing();
        const Chain& c = cs[N.chainIdx];
        for (size_t i = 0; i < c.nuclides.size(); i++) {
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + S(7), p.y + S(9)), S(5), specCol((int)i));
            ImGui::Dummy(ImVec2(S(16), S(16))); ImGui::SameLine();
            ImGui::TextWrapped("%s   %s   %ld", c.nuclides[i].name, std::isfinite(c.nuclides[i].halfLife) ? (std::string("t1/2 ") + humanTime(c.nuclides[i].halfLife)).c_str() : TR("stable"), N.ds.counts.size() > i ? N.ds.counts[i] : 0L);
        }
    }
}

// ============================================================ canvas
void nuclearSandboxCanvas(PView& v, bool hov) {
    if (!N.init) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGuiIO& io = ImGui::GetIO();
    if (N.sub == Reactor) {
        // undo / redo: one step per finished gesture (the model text is only built after a click)
        if (!N.undo.started) N.undo.reset(modelText());
        if (io.MouseClicked[0]) N.touched = true;
        if (N.touched && !io.MouseDown[0] && !ImGui::IsAnyItemActive()) { N.undo.commit(modelText()); N.touched = false; }
        if (hov && !io.WantTextInput && !tutorialActive() && io.KeyCtrl) {
            if (ImGui::IsKeyPressed(ImGuiKey_Z) && !io.KeyShift) nuclearEdit(EditCmd::Undo, true);
            else if (ImGui::IsKeyPressed(ImGuiKey_Y) || (io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z))) nuclearEdit(EditCmd::Redo, true);
            N.touched = false;
        }
        ReactorMC& m = N.mc;
        if (N.run) {
            // keep the interface fluid on slow computers: the batch size is lowered automatically so one batch never takes much longer than ~10 ms
            static double tpn = 0;   // measured seconds per neutron history (smoothed)
            int eff = N.perBatch;
            if (tpn > 0) eff = std::clamp((int)(0.010 / tpn), 300, N.perBatch);
            auto tb = std::chrono::steady_clock::now();
            m.runBatch(eff);
            double used = std::chrono::duration<double>(std::chrono::steady_clock::now() - tb).count() / std::max(1, eff);
            tpn = tpn > 0 ? tpn * 0.8 + used * 0.2 : used;
            if (m.batches % 1 == 0) { N.kHist.push_back((float)m.kBatch); if (N.kHist.size() > 300) N.kHist.erase(N.kHist.begin()); }
        }
        float gh = std::min((v.b.y - v.a.y) * 0.22f, S(130));
        float availW = v.b.x - v.a.x - S(12), availH = v.b.y - v.a.y - gh - S(16);
        float sc = std::min(availW / m.W, availH / m.H);
        ImVec2 p0(v.a.x + S(6) + (availW - sc * m.W) / 2, v.a.y + S(6)), p1(p0.x + sc * m.W, p0.y + sc * m.H);
        // texture
        double mx = 1e-12;
        const std::vector<float>* L = N.layer == 1 ? &m.fission : N.layer == 2 ? &m.thermal : N.layer == 3 ? &m.fast : N.layer == 4 ? &m.heat : nullptr;
        if (L) for (float f : *L) mx = std::max(mx, (double)f);
        N.pix.resize((size_t)m.W * m.H);
        for (int j = 0; j < m.H; j++)
            for (int i = 0; i < m.W; i++) {
                size_t k = (size_t)j * m.W + i;
                ImU32 c = kMatCol[m.mat[k]];
                if (L) {
                    double t = (*L)[k] / mx;
                    ImU32 hc = heatCol(std::pow(t, 0.6));
                    // keep a faint outline of the materials: blend the layer over a dimmed material colour
                    int r = (int)((c & 255) * 0.25 + (hc & 255) * 0.75 * (m.mat[k] == Void ? 0.0 : 1.0) + (m.mat[k] == Void ? (hc & 255) : 0) * 0.75);
                    int g = (int)(((c >> 8) & 255) * 0.25 + ((hc >> 8) & 255) * 0.75);
                    int b = (int)(((c >> 16) & 255) * 0.25 + ((hc >> 16) & 255) * 0.75);
                    c = IM_COL32(std::min(255, r), std::min(255, g), std::min(255, b), 255);
                }
                N.pix[(size_t)(m.H - 1 - j) * m.W + i] = c;   // y up
            }
        N.tex.upload(m.W, m.H, N.pix.data());
        dl->AddImage(N.tex.tex(), p0, p1);
        dl->AddRect(p0, p1, IM_COL32(60, 66, 80, 255), 0, 0, 1.5f);
        auto toS = [&](double x, double y) { return ImVec2(p0.x + (float)(x * sc), p1.y - (float)(y * sc)); };
        if (N.showTracks) for (auto& t : m.tracks) {
            std::vector<ImVec2> pts;
            for (size_t i = 0; i + 1 < t.xy.size(); i += 2) pts.push_back(toS(t.xy[i], t.xy[i + 1]));
            if (pts.size() > 1) dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(255, 255, 255, 120), 0, 1.0f);
        }
        for (auto& s : m.sources) { ImVec2 q = toS(s.x, s.y); glowDot(dl, q, 5, IM_COL32(255, 230, 120, 255)); }
        // interaction
        bool inside = io.MousePos.x >= p0.x && io.MousePos.x <= p1.x && io.MousePos.y >= p0.y && io.MousePos.y <= p1.y;
        double wx = (io.MousePos.x - p0.x) / sc, wy = (p1.y - io.MousePos.y) / sc;
        if (hov && inside) {
            if (N.tool != 100 && !N.rectMode) dl->AddCircle(io.MousePos, (float)(N.brush * sc), IM_COL32(40, 40, 50, 220), 24, 1.5f);
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
                if (N.tool == 100) { m.sources.push_back({wx, wy}); m.clearResults(); N.kHist.clear(); }
                else if (N.rectMode) { N.dragging = true; N.dragX = wx; N.dragY = wy; }
            }
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && N.tool == 100) {
                for (size_t i = 0; i < m.sources.size(); i++) if (std::hypot(m.sources[i].x - wx, m.sources[i].y - wy) < 3) { m.sources.erase(m.sources.begin() + i); m.clearResults(); break; }
            }
            if (!N.rectMode && N.tool != 100 && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                double ox = (io.MousePos.x - io.MouseDelta.x - p0.x) / sc, oy = (p1.y - (io.MousePos.y - io.MouseDelta.y)) / sc;
                int n = std::max(1, (int)(std::hypot(wx - ox, wy - oy) / 0.5));
                for (int i = 0; i <= n; i++) m.paintDisk(ox + (wx - ox) * i / n, oy + (wy - oy) * i / n, N.brush, (uint8_t)N.tool);
                m.clearResults(); N.kHist.clear();
            }
        }
        if (N.dragging) {
            ImVec2 a = toS(N.dragX, N.dragY);
            dl->AddRect(a, io.MousePos, IM_COL32(40, 40, 50, 255), 0, 0, 2.0f);
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) { N.dragging = false; m.paintRect(N.dragX, N.dragY, std::clamp(wx, 0.0, (double)m.W - 1e-6), std::clamp(wy, 0.0, (double)m.H - 1e-6), (uint8_t)N.tool); m.clearResults(); N.kHist.clear(); }
        }
        // k history graph
        ImVec2 g0(v.a.x + S(6), p1.y + S(10)), g1(v.b.x - S(6), v.b.y - S(6));
        dl->AddRectFilled(g0, g1, IM_COL32(250, 251, 255, 255), 6);
        auto Yk = [&](double k) { return (float)(g1.y - S(8) - (g1.y - g0.y - S(16)) * std::clamp(k / 2.2, 0.0, 1.0)); };
        dl->AddLine(ImVec2(g0.x, Yk(1.0)), ImVec2(g1.x, Yk(1.0)), IM_COL32(220, 60, 60, 160), 1.5f);
        label(dl, ImVec2(g0.x + S(6), Yk(1.0) - S(18)), "k = 1", IM_COL32(200, 50, 50, 255));
        std::vector<ImVec2> pts;
        for (size_t i = 0; i < N.kHist.size(); i++) pts.push_back(ImVec2(g0.x + (g1.x - g0.x) * i / 299.0f, Yk(N.kHist[i])));
        if (pts.size() > 1) dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(40, 90, 200, 255), 0, 1.8f);
        label(dl, ImVec2(g1.x - S(260), g0.y + S(4)), TR("k of each batch (statistical scatter is normal)"), IM_COL32(100, 106, 120, 255));
        // legend
        float lx = p0.x + S(6), ly = p0.y + S(6);
        if (N.layer == 0) {
            for (int i = 1; i < NMAT; i++) { dl->AddRectFilled(ImVec2(lx, ly + i * S(16)), ImVec2(lx + S(11), ly + i * S(16) + S(11)), kMatCol[i]); label(dl, ImVec2(lx + S(16), ly + i * S(16) - S(2)), TR(materialName(i)), IM_COL32(30, 36, 50, 255), true); }
        }
        label(dl, ImVec2(p0.x + S(6), p1.y - S(20)), TR("Left drag = paint, right click on a source = delete it. The window is 1.2 m x 0.8 m."), IM_COL32(60, 66, 80, 255), true);
    } else {
        // ---------------- decay chains
        DecaySim& d = N.ds;
        if (!N.dInit) decayInit();
        float dt = std::min(io.DeltaTime, 0.1f);
        if (N.dRun) {
            d.recent.clear();
            d.advanceTo(d.time + std::pow(10.0, N.warpExp) * dt);
            // history sample (log time)
            if (N.hist.empty() || d.time > N.hist.back().t * 1.01 + 1e-9) {
                NS::Sample s; s.t = d.time; for (long c : d.counts) s.c.push_back((float)c);
                N.hist.push_back(s);
                if (N.hist.size() > 1500) N.hist.erase(N.hist.begin());
            }
        }
        const Chain& c = *d.chain;
        float gh = std::min((v.b.y - v.a.y) * 0.4f, S(260));
        // dots
        ImVec2 a0(v.a.x + S(6), v.a.y + S(6)), a1(v.b.x - S(6), v.b.y - gh - S(10));
        dl->AddRectFilled(a0, a1, IM_COL32(16, 18, 28, 255), 6);
        int shown = (int)N.dotPos.size();
        for (int i = 0; i < shown; i++) {
            int sp = d.species[i];
            ImU32 col = specCol(sp);
            ImVec2 q(a0.x + S(8) + N.dotPos[i].x * (a1.x - a0.x - S(16)), a0.y + S(8) + N.dotPos[i].y * (a1.y - a0.y - S(16)));
            if (!std::isfinite(c.nuclides[sp].halfLife)) col = (col & 0x00FFFFFF) | 0x70000000;
            dl->AddCircleFilled(q, S(3.2f), col, 8);
        }
        for (auto& r : d.recent) if (r.first < shown) {
            ImVec2 q(a0.x + S(8) + N.dotPos[r.first].x * (a1.x - a0.x - S(16)), a0.y + S(8) + N.dotPos[r.first].y * (a1.y - a0.y - S(16)));
            dl->AddCircle(q, S(9), IM_COL32(255, 255, 255, 230), 12, 1.6f);
        }
        label(dl, ImVec2(a0.x + S(10), a0.y + S(6)), fmt("%s: %s    (%d / %ld atoms drawn)", TR("Time"), humanTime(d.time).c_str(), shown, d.total()), IM_COL32(200, 206, 220, 255));
        // plot: atoms vs time (log time)
        ImVec2 g0(v.a.x + S(6), a1.y + S(10)), g1(v.b.x - S(6), v.b.y - S(6));
        dl->AddRectFilled(g0, g1, IM_COL32(250, 251, 255, 255), 6);
        if (N.hist.size() > 2) {
            double t0 = std::max(N.hist.front().t, 1e-9), t1 = N.hist.back().t;
            double l0 = std::log10(t0), l1 = std::log10(std::max(t1, t0 * 1.0001));
            double maxc = d.total();
            float px0 = g0.x + S(50), px1 = g1.x - S(12), py0 = g1.y - S(26), py1 = g0.y + S(14);
            for (size_t sp = 0; sp < c.nuclides.size(); sp++) {
                std::vector<ImVec2> pts;
                bool any = false;
                for (auto& s : N.hist) { if (s.c[sp] > 0) any = true; double x = (std::log10(std::max(s.t, 1e-9)) - l0) / (l1 - l0); pts.push_back(ImVec2((float)(px0 + (px1 - px0) * x), (float)(py0 - (py0 - py1) * (s.c[sp] / maxc)))); }
                if (any && pts.size() > 1) dl->AddPolyline(pts.data(), (int)pts.size(), specCol((int)sp), 0, 2.0f);
            }
            dl->AddLine(ImVec2(px0, py0), ImVec2(px1, py0), IM_COL32(90, 96, 110, 255));
            dl->AddLine(ImVec2(px0, py0), ImVec2(px0, py1), IM_COL32(90, 96, 110, 255));
            label(dl, ImVec2(g0.x + S(6), g0.y + S(2)), TR("share of atoms"), IM_COL32(90, 96, 110, 255));
            label(dl, ImVec2(px0, g1.y - S(20)), fmt("%s ... %s   (%s)", humanTime(t0).c_str(), humanTime(t1).c_str(), TR("logarithmic time axis")), IM_COL32(90, 96, 110, 255));
        } else label(dl, ImVec2(g0.x + S(12), g0.y + S(12)), TR("Raise the time warp to see the decay."), IM_COL32(120, 126, 140, 255));
    }
}

}  // namespace ui
