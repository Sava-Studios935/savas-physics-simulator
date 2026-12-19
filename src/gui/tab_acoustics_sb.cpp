// Acoustics sandbox: a real 2D wave-equation simulation (FDTD) where you place sound sources and microphones, draw rigid
// walls, absorbing foam and regions with a different speed of sound, and watch reflection, diffraction and interference.
#include "labkit.h"
#include <algorithm>
#include <chrono>
#include "labio.h"
#include <cstring>
#include <cstdlib>
#include "shell.h"
#include "undo.h"
#include "app.h"
#include "tutorial.h"
#include <set>
#include "../phys/wave2d.h"

namespace ui {
namespace {
using namespace lab;
using namespace phys;

struct AS {
    Wave2D w;
    bool init = false, run = true;
    int tool = 0;                // 0 select/move, 1 source, 2 microphone, 3 wall, 4 foam, 5 medium, 6 erase
    double brush = 0.25;
    double speedSlider = 1.0, gain = 2.0, vmax = 1e-3;
    int medium = 1;
    bool intensity = false;
    std::vector<float> ema;
    int selKind = 0, sel = -1, drag = 0;
    double newFreq = 600;
    int newKind = 0;
    GlTex tex;
    std::vector<uint32_t> pix;
    std::set<int> ms, mm;        // selected sources / microphones (selKind/sel = the primary one)
    UndoStack undo;
    bool touched = false;
    std::vector<WaveSource> clipS; std::vector<WaveMic> clipM;
    bool band = false; ImVec2 bandA{0, 0};
};
AS A;

struct Medium { const char* name; double c; };
const Medium kMedia[] = {{"Air 20 C", 343}, {"Carbon dioxide", 267}, {"Hot air 200 C", 453}, {"Helium", 1007}, {"Argon", 319}};

ImU32 pressureCol(double p) {
    p = std::clamp(p, -1.0, 1.0);
    double a = std::fabs(p);
    int r, g, b;
    if (p >= 0) { r = (int)(24 + 231 * a); g = (int)(26 + 90 * a * a); b = (int)(44 - 20 * a); }
    else { r = (int)(24 - 14 * a); g = (int)(26 + 120 * a); b = (int)(44 + 211 * a); }
    return IM_COL32(r, g, b, 255);
}

void preset(int k) {
    Wave2D& w = A.w;
    w.sources.clear(); w.mics.clear();
    w.clearAll(343);
    w.absorbingEdges = true;
    auto src = [&](double x, double y, double f, int kind = 0) { WaveSource s; s.x = x; s.y = y; s.freq = f; s.kind = kind; w.sources.push_back(s); };
    auto mic = [&](double x, double y) { WaveMic m; m.x = x; m.y = y; w.mics.push_back(m); };
    auto line = [&](double x0, double y0, double x1, double y1, double r, bool on) {
        double l = std::hypot(x1 - x0, y1 - y0); int n = std::max(1, (int)(l / 0.02));
        for (int i = 0; i <= n; i++) w.paintWall(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, r, on);
    };
    switch (k) {
        case 0: src(4.5, 4, 600); src(7.5, 4, 600); mic(9, 6); break;                         // two sources
        case 1: for (int i = 0; i < 40; i++) src(2.0, 1.2 + i * 0.14, 600); line(5, 0, 5, 3.4, 0.1, true); line(5, 4.6, 5, 8, 0.1, true); mic(9, 4); break;   // single slit, plane wave
        case 2: for (int i = 0; i < 40; i++) src(2.0, 1.2 + i * 0.14, 600); line(5, 0, 5, 3.0, 0.1, true); line(5, 3.6, 5, 4.4, 0.1, true); line(5, 5.0, 5, 8, 0.1, true); mic(9, 4); break;   // double slit
        case 3: line(2, 1, 10, 1, 0.1, true); line(10, 1, 10, 7, 0.1, true); line(10, 7, 2, 7, 0.1, true); line(2, 7, 2, 1, 0.1, true); src(4, 4, 500, 1); mic(8, 3); mic(8, 5.5); w.absorbingEdges = false; break;   // room with echoes
        case 4: for (int i = 0; i < 30; i++) src(1.8, 2 + i * 0.13, 500); w.paintSpeed(6.2, 4, 1.7, 267); for (int j = 0; j < 8; j++) {} mic(10.3, 4); break;   // CO2 lens
        case 5: src(2, 4, 600); line(6, 0, 6, 5, 0.12, true); mic(9, 6.5); mic(9, 1.5); break;     // barrier: diffraction
        case 6: {   // parabolic reflector: plane wave focused onto a microphone
            for (int i = 0; i < 40; i++) src(1.8, 2.4 + i * 0.08, 600);
            for (double y = -2.2; y <= 2.2; y += 0.015) { double x = 9.0 - y * y / 2.2; line(x, 4 + y, x, 4 + y, 0.09, true); }
            mic(8.5, 4); mic(5, 6.5);
            break;
        }
        case 7: {   // whispering gallery: sound creeps along a circular wall
            const double R = 3.2;
            for (int i = 0; i < 400; i++) { double a = 2 * 3.14159265 * i / 400; line(6 + R * std::cos(a), 4 + R * std::sin(a), 6 + R * std::cos(a), 4 + R * std::sin(a), 0.1, true); }
            src(6 + R - 0.35, 4, 700, 1); mic(6 - R + 0.35, 4); mic(6, 4);
            w.absorbingEdges = false;
            break;
        }
        case 8: {   // Helmholtz-like resonator: cavity with a narrow neck
            line(6, 2, 10, 2, 0.1, true); line(10, 2, 10, 6, 0.1, true); line(10, 6, 6, 6, 0.1, true);
            line(6, 6, 6, 4.4, 0.1, true); line(6, 3.6, 6, 2, 0.1, true);
            src(2, 4, 300); mic(8, 4); mic(3.5, 4);
            break;
        }
        case 9: {   // noise barrier with a foam wall
            src(2.5, 4, 500); line(6, 0, 6, 6, 0.12, true);
            for (double y = 0; y < 6; y += 0.1) w.paintDamping(6.35, y, 0.15, 400);
            mic(9.5, 2); mic(9.5, 6);
            break;
        }
        case 10: {  // sound in helium next to air: a speed-of-sound boundary refracts the wave
            for (int i = 0; i < 40; i++) src(2.0, 1.2 + i * 0.14, 600);
            for (double x = 6; x <= 12; x += 0.1) for (double y = 0; y <= 8; y += 0.1) if (y > 4 + (x - 6) * 0.0 && x > 6) w.paintSpeed(x, y, 0.07, 1007);
            mic(10, 2); mic(10, 6);
            break;
        }
        default: break;
    }
    A.vmax = 1e-3; A.selKind = 0; A.sel = -1; A.ms.clear(); A.mm.clear();
    A.undo.started = false;   // the new example is the first undo state
}

// ----- undo model: sources, microphones, walls, foam, gases (not the running field)
std::string modelText() {
    Wave2D& w = A.w;
    std::string o;
    o += labLine("edges", {(double)w.absorbingEdges});
    for (auto& s : w.sources) o += labLine("src", {s.x, s.y, s.freq, s.amp, s.phase, (double)s.kind, (double)s.on});
    for (auto& m : w.mics) o += labLine("mic", {m.x, m.y});
    o += "wall " + rleEncode(w.wall) + "\n";
    o += "speed " + rleEncodeF(w.speed) + "\n";
    o += "damp " + rleEncodeF(w.damping) + "\n";
    return o;
}
void clearSel() { A.selKind = 0; A.sel = -1; A.ms.clear(); A.mm.clear(); A.drag = 0; }
void applyModel(const std::string& text) {
    Wave2D& w = A.w;
    LabText t(text);
    size_t n = (size_t)w.W * w.H;
    std::vector<uint8_t> wall; std::vector<float> sp, dm;
    if (!rleDecode(t.str("wall"), wall, n) || !rleDecodeF(t.str("speed"), sp, n) || !rleDecodeF(t.str("damp"), dm, n)) return;
    std::vector<WaveSource> srcs; std::vector<WaveMic> mics;
    for (auto l : t.all("src")) {
        if (l->size() < 8) return;
        WaveSource s; s.x = std::atof((*l)[1].c_str()); s.y = std::atof((*l)[2].c_str()); s.freq = std::atof((*l)[3].c_str());
        s.amp = std::atof((*l)[4].c_str()); s.phase = std::atof((*l)[5].c_str()); s.kind = std::atoi((*l)[6].c_str()) ? 1 : 0; s.on = std::atoi((*l)[7].c_str()) != 0;
        s.t0 = srcs.size() < w.sources.size() ? w.sources[srcs.size()].t0 : w.time;
        srcs.push_back(s);
    }
    for (auto l : t.all("mic")) {
        if (l->size() < 3) return;
        WaveMic m; m.x = std::atof((*l)[1].c_str()); m.y = std::atof((*l)[2].c_str());
        if (mics.size() < w.mics.size()) m.hist = w.mics[mics.size()].hist;
        mics.push_back(m);
    }
    w.wall = wall; w.speed = sp; w.damping = dm; w.sources = srcs; w.mics = mics;
    w.absorbingEdges = t.num("edges", 1, 1) != 0;
    clearSel();
}
void doUndo() { std::string s; if (A.undo.undo(s)) applyModel(s); }
void doRedo() { std::string s; if (A.undo.redo(s)) applyModel(s); }
bool hasSel() { return !A.ms.empty() || !A.mm.empty(); }
void deleteSelected() {
    Wave2D& w = A.w;
    for (auto it = A.ms.rbegin(); it != A.ms.rend(); ++it) if (*it >= 0 && *it < (int)w.sources.size()) w.sources.erase(w.sources.begin() + *it);
    for (auto it = A.mm.rbegin(); it != A.mm.rend(); ++it) if (*it >= 0 && *it < (int)w.mics.size()) w.mics.erase(w.mics.begin() + *it);
    clearSel(); A.touched = true;
}
void copySelected() {
    Wave2D& w = A.w;
    A.clipS.clear(); A.clipM.clear();
    for (int i : A.ms) if (i >= 0 && i < (int)w.sources.size()) A.clipS.push_back(w.sources[i]);
    for (int i : A.mm) if (i >= 0 && i < (int)w.mics.size()) { WaveMic m = w.mics[i]; m.hist.clear(); A.clipM.push_back(m); }
}
void pasteClip() {
    Wave2D& w = A.w;
    if (A.clipS.empty() && A.clipM.empty()) return;
    if (w.sources.size() + A.clipS.size() > 200 || w.mics.size() + A.clipM.size() > 200) return;
    clearSel();
    const double off = 0.4, xmax = w.W * w.dx - 0.1, ymax = w.H * w.dx - 0.1;
    for (auto s : A.clipS) { s.x = std::min(s.x + off, xmax); s.y = std::min(s.y + off, ymax); s.t0 = w.time; w.sources.push_back(s); A.ms.insert((int)w.sources.size() - 1); A.selKind = 1; A.sel = (int)w.sources.size() - 1; }
    for (auto m : A.clipM) { m.x = std::min(m.x + off, xmax); m.y = std::min(m.y + off, ymax); w.mics.push_back(m); A.mm.insert((int)w.mics.size() - 1); if (A.ms.empty()) { A.selKind = 2; A.sel = (int)w.mics.size() - 1; } }
    for (auto& s : A.clipS) { s.x = std::min(s.x + off, xmax); s.y = std::min(s.y + off, ymax); }
    for (auto& m : A.clipM) { m.x = std::min(m.x + off, xmax); m.y = std::min(m.y + off, ymax); }
    A.touched = true;
}
void selectAll() {
    Wave2D& w = A.w;
    clearSel();
    for (int i = 0; i < (int)w.sources.size(); i++) A.ms.insert(i);
    for (int i = 0; i < (int)w.mics.size(); i++) A.mm.insert(i);
    if (!w.sources.empty()) { A.selKind = 1; A.sel = 0; } else if (!w.mics.empty()) { A.selKind = 2; A.sel = 0; }
}

}  // namespace

void acousticsGoSandbox();
std::string acousticsStateSnapshot();
void acousticsStateRestore(const LabText& t);
std::string acousticsSnapshot() {
    Wave2D& w = A.w;
    if (!A.init) { A.init = true; w.init(300, 200, 0.04); preset(0); }
    std::string o;
    o += acousticsStateSnapshot();
    o += labLine("grid", {(double)w.W, (double)w.H, w.dx});
    o += labLine("aui", {(double)A.run, (double)A.tool, A.brush, A.speedSlider, A.gain, A.vmax, (double)A.medium, (double)A.intensity, A.newFreq, (double)A.newKind, w.time});
    o += "field " + b64Encode(w.p.data(), w.p.size() * sizeof(float)) + "\n";
    o += "fieldprev " + b64Encode(w.pPrev.data(), w.pPrev.size() * sizeof(float)) + "\n";
    o += "ema " + b64Encode(A.ema.data(), A.ema.size() * sizeof(float)) + "\n";
    for (size_t i = 0; i < w.mics.size(); i++) o += "hist " + std::to_string(i) + " " + b64Encode(w.mics[i].hist.data(), w.mics[i].hist.size() * sizeof(float)) + "\n";
    o += labLine("edges", {(double)w.absorbingEdges});
    for (auto& s : w.sources) o += labLine("src", {s.x, s.y, s.freq, s.amp, s.phase, (double)s.kind, (double)s.on, s.t0});
    for (auto& m : w.mics) o += labLine("mic", {m.x, m.y});
    o += "wall " + rleEncode(w.wall) + "\n";
    o += "speed " + rleEncodeF(w.speed) + "\n";
    o += "damp " + rleEncodeF(w.damping) + "\n";
    return o;
}
bool acousticsRestore(const std::string& body) {
    LabText t(body);
    Wave2D& w = A.w;
    if ((int)t.num("grid", 0, 1) != 300 || (int)t.num("grid", 0, 2) != 200) return false;   // only the built-in grid size is supported
    size_t n = (size_t)300 * 200;
    std::vector<uint8_t> wall; std::vector<float> sp, dm;
    if (!rleDecode(t.str("wall"), wall, n) || !rleDecodeF(t.str("speed"), sp, n) || !rleDecodeF(t.str("damp"), dm, n)) return false;
    for (float c : sp) if (!(c > 1.0f && c <= (float)Wave2D::kMaxSpeed)) return false;
    for (float g : dm) if (!(g >= 0.0f) || !std::isfinite(g)) return false;
    std::vector<WaveSource> srcs; std::vector<WaveMic> mics;
    for (auto l : t.all("src")) {
        if (l->size() < 9) return false;
        WaveSource s; s.x = std::atof((*l)[1].c_str()); s.y = std::atof((*l)[2].c_str()); s.freq = std::atof((*l)[3].c_str());
        s.amp = std::atof((*l)[4].c_str()); s.phase = std::atof((*l)[5].c_str()); s.kind = std::atoi((*l)[6].c_str()) ? 1 : 0;
        s.on = std::atoi((*l)[7].c_str()) != 0; s.t0 = std::atof((*l)[8].c_str());
        if (!(s.freq > 0) || !std::isfinite(s.x) || !std::isfinite(s.y)) return false;
        srcs.push_back(s);
    }
    for (auto l : t.all("mic")) {
        if (l->size() < 3) return false;
        WaveMic m; m.x = std::atof((*l)[1].c_str()); m.y = std::atof((*l)[2].c_str());
        mics.push_back(m);
    }
    if (srcs.size() > 200 || mics.size() > 200) return false;
    A.init = true;
    w.init(300, 200, 0.04);
    w.wall = wall; w.speed = sp; w.damping = dm;
    w.sources = srcs; w.mics = mics;
    w.absorbingEdges = t.num("edges", 1, 1) != 0;
    w.clearField();
    {   // the running field, when the file has it
        std::vector<uint8_t> r1, r2;
        if (b64Decode(t.str("field", "-"), r1) && b64Decode(t.str("fieldprev", "-"), r2) && r1.size() == n * sizeof(float) && r2.size() == n * sizeof(float)) {
            std::memcpy(w.p.data(), r1.data(), r1.size()); std::memcpy(w.pPrev.data(), r2.data(), r2.size());
            bool fin = true;
            for (float x : w.p) if (!std::isfinite(x)) { fin = false; break; }
            if (!fin) { std::fill(w.p.begin(), w.p.end(), 0.f); std::fill(w.pPrev.begin(), w.pPrev.end(), 0.f); }
            else w.time = t.num("aui", 0, 11);
        }
        std::vector<uint8_t> re;
        A.ema.clear();
        if (b64Decode(t.str("ema", "-"), re) && re.size() % sizeof(float) == 0 && re.size() / sizeof(float) <= n) { A.ema.resize(re.size() / sizeof(float)); if (!re.empty()) std::memcpy(A.ema.data(), re.data(), re.size()); }
        for (auto l : t.all("hist")) {
            if (l->size() < 3) continue;
            size_t i = (size_t)std::atoi((*l)[1].c_str());
            std::vector<uint8_t> rh;
            if (i < w.mics.size() && b64Decode((*l)[2], rh) && rh.size() % sizeof(float) == 0 && rh.size() / sizeof(float) <= 100000) { w.mics[i].hist.resize(rh.size() / sizeof(float)); if (!rh.empty()) std::memcpy(w.mics[i].hist.data(), rh.data(), rh.size()); }
        }
    }
    if (t.get("aui")) {
        A.run = t.num("aui", 1, 1) != 0; A.tool = std::clamp((int)t.num("aui", 0, 2), 0, 6); A.brush = std::clamp(t.num("aui", 0.25, 3), 0.05, 2.0); A.speedSlider = std::clamp(t.num("aui", 1, 4), 0.01, 5.0);
        A.gain = std::clamp(t.num("aui", 2, 5), 0.01, 100.0); A.vmax = std::max(t.num("aui", 1e-3, 6), 1e-9); A.medium = std::clamp((int)t.num("aui", 1, 7), 0, 4); A.intensity = t.num("aui", 0, 8) != 0;
        A.newFreq = std::clamp(t.num("aui", 600, 9), 20.0, 5000.0); A.newKind = std::clamp((int)t.num("aui", 0, 10), 0, 1);
    }
    clearSel();
    A.undo.reset(modelText());
    acousticsStateRestore(t);
    return true;
}

bool acousticsEdit(EditCmd c, bool run) {
    Wave2D& w = A.w;
    if (!A.init) return false;
    switch (c) {
        case EditCmd::Undo: if (run) doUndo(); return A.undo.canUndo();
        case EditCmd::Redo: if (run) doRedo(); return A.undo.canRedo();
        case EditCmd::Cut: if (run) { copySelected(); deleteSelected(); } return hasSel();
        case EditCmd::Copy: if (run) copySelected(); return hasSel();
        case EditCmd::Paste: if (run) pasteClip(); return !A.clipS.empty() || !A.clipM.empty();
        case EditCmd::Delete: if (run) deleteSelected(); return hasSel();
        case EditCmd::SelectAll: if (run) selectAll(); return !w.sources.empty() || !w.mics.empty();
    }
    return false;
}

void acousticsSandboxPanel() {
    Wave2D& w = A.w;
    if (!A.init) { A.init = true; w.init(300, 200, 0.04); preset((std::getenv("FIZLAB_LABPRESET") ? std::atoi(std::getenv("FIZLAB_LABPRESET")) : 0)); }
    note("A real 2D wave simulation (12 m x 8 m room, shown in slow motion). Add sources and microphones, draw walls and foam, change the gas.");
    ImGui::Spacing();
    SectionTitle(TR("Tool"));
    const char* tools[] = {"Select / move", "Add sound source", "Add microphone", "Draw rigid wall", "Draw absorbing foam", "Paint a gas (speed of sound)", "Erase walls / foam / gas"};
    for (int i = 0; i < 7; i++) if (ImGui::RadioButton(TR(tools[i]), A.tool == i)) A.tool = i;
    if (A.tool >= 3) slider("Brush radius (m)", &A.brush, 0.05, 1.0, "%.2f");
    if (A.tool == 5) {
        for (int i = 0; i < 5; i++) { if (ImGui::RadioButton(TR(kMedia[i].name), A.medium == i)) A.medium = i; if (i % 2 == 0 && i < 4) ImGui::SameLine(); }
        ImGui::TextDisabled("%s %.0f m/s", TR("Speed of sound:"), kMedia[A.medium].c);
    }
    if (A.tool == 1) {
        slider("New source frequency (Hz)", &A.newFreq, 100, 1500, "%.0f");
        const char* kn[] = {"Continuous tone", "Single pulse (clap)"};
        for (int i = 0; i < 2; i++) { if (ImGui::RadioButton(TR(kn[i]), A.newKind == i)) A.newKind = i; if (i == 0) ImGui::SameLine(); }
    }
    ImGui::Spacing();
    {
        note("Shift+click or drag a box (Select tool) to select several sources and microphones. Ctrl+C / V / X, Ctrl+Z / Y, Del, Ctrl+A (also in the Edit menu).");
    }
    ImGui::Spacing();
    SectionTitle(TR("Examples"));
    const char* pn[] = {"Two sources", "Single slit", "Double slit", "Room with echoes", "Gas lens (CO2)", "Barrier and diffraction", "Parabolic reflector", "Whispering gallery", "Resonator with a neck", "Noise barrier with foam", "Helium half-space"};
    for (int i = 0; i < 11; i++) { ImGui::PushID(4000 + i); if (ListButton(Icon::Acoustics, TR(pn[i]))) preset(i); ImGui::PopID(); ImGui::Spacing(); }
    ImGui::Spacing();
    if (ImGui::Button(A.run ? TR("Pause") : TR("Run"))) A.run = !A.run;
    ImGui::SameLine();
    if (ImGui::Button(TR("Fire pulses"))) w.fire();
    ImGui::SameLine();
    if (ImGui::Button(TR("Clear waves"))) { w.clearField(); A.vmax = 1e-3; }
    if (ImGui::Button(TR("Clear everything"))) { w.sources.clear(); w.mics.clear(); w.clearAll(343); clearSel(); }
    slider("Simulation speed", &A.speedSlider, 0.25, 4.0, "%.2f");
    slider("Display gain", &A.gain, 0.3, 10.0, "%.1f", true);
    ImGui::Checkbox(TR("Absorbing room edges"), &w.absorbingEdges);
    ImGui::Checkbox(TR("Show average intensity instead of pressure"), &A.intensity);
    ImGui::Spacing();
    SectionTitle(TR("Selected"));
    if (A.selKind == 1 && A.sel >= 0 && A.sel < (int)w.sources.size()) {
        WaveSource& s = w.sources[A.sel];
        ImGui::Text("%s %d", TR("Sound source"), A.sel + 1);
        slider("Frequency (Hz)", &s.freq, 100, 1500, "%.0f");
        slider("Amplitude", &s.amp, 0.1, 4, "%.2f");
        double ph = s.phase * 180 / PI; if (slider("Phase (degrees)", &ph, -180, 180, "%.0f")) s.phase = ph * PI / 180;
        ImGui::Checkbox(TR("Switched on"), &s.on);
        ImGui::SameLine();
        if (ImGui::Button(TR("Delete"))) deleteSelected();
        row("Wavelength", fmt("%.2f m", w.speed[(size_t)w.iy(s.y) * w.W + w.ix(s.x)] / s.freq));
    } else if (A.selKind == 2 && A.sel >= 0 && A.sel < (int)w.mics.size()) {
        ImGui::Text("%s %d", TR("Microphone"), A.sel + 1);
        if (ImGui::Button(TR("Delete"))) deleteSelected();
    } else note("Use the Select tool and click a source or a microphone on the canvas.");
    ImGui::Spacing();
    SectionTitle(TR("Readouts"));
    row("Simulated time", fmt("%.2f ms", w.time * 1000));
    row("Cell size", fmt("%.0f mm", w.dx * 1000));
    note("Sources above about 1200 Hz are poorly resolved on this grid (fewer than 7 cells per wavelength). Slow motion: one second on screen is a few milliseconds of sound.");
}

void acousticsSandboxCanvas(PView& v, bool hov) {
    Wave2D& w = A.w;
    if (!A.init) return;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGuiIO& io = ImGui::GetIO();
    if (A.run) {
        int steps = std::max(1, (int)std::lround(A.speedSlider * 14));
        // fluid UI on slow computers: never spend much more than ~12 ms per frame on wave steps (the simulation then just runs a bit slower)
        static double tps = 0;   // measured seconds per step (smoothed)
        if (tps > 0) steps = std::max(1, std::min(steps, (int)(0.012 / tps)));
        auto tb = std::chrono::steady_clock::now();
        for (int i = 0; i < steps; i++) w.step();
        double used = std::chrono::duration<double>(std::chrono::steady_clock::now() - tb).count() / steps;
        tps = tps > 0 ? tps * 0.8 + used * 0.2 : used;
        if (A.ema.size() != w.p.size()) A.ema.assign(w.p.size(), 0.f);
    }
    if (A.ema.size() != w.p.size()) A.ema.assign(w.p.size(), 0.f);
    // layout
    float scopeH = w.mics.empty() ? 0 : std::min((v.b.y - v.a.y) * 0.28f, S(150));
    float availW = v.b.x - v.a.x - S(12), availH = v.b.y - v.a.y - scopeH - S(12);
    float sc = std::min(availW / w.W, availH / w.H);
    ImVec2 p0(v.a.x + S(6) + (availW - sc * w.W) / 2, v.a.y + S(6)), p1(p0.x + sc * w.W, p0.y + sc * w.H);
    auto toS = [&](double x, double y) { return ImVec2(p0.x + (float)(x / w.dx * sc), p0.y + (float)(y / w.dx * sc)); };
    auto toW = [&](ImVec2 m, double& x, double& y) { x = (m.x - p0.x) / sc * w.dx; y = (m.y - p0.y) / sc * w.dx; };
    // texture
    double mx = 1e-9;
    for (size_t k = 0; k < w.p.size(); k++) { mx = std::max(mx, (double)std::fabs(w.p[k])); A.ema[k] = A.ema[k] * 0.985f + 0.015f * w.p[k] * w.p[k]; }
    A.vmax = std::max(mx, A.vmax * 0.995);
    double emx = 1e-12; for (float e : A.ema) emx = std::max(emx, (double)e);
    A.pix.resize(w.p.size());
    for (int j = 0; j < w.H; j++)
        for (int i = 0; i < w.W; i++) {
            size_t k = (size_t)j * w.W + i;
            ImU32 c;
            if (w.wall[k]) c = IM_COL32(205, 210, 222, 255);
            else {
                if (A.intensity) { double q = std::sqrt(A.ema[k] / emx) * A.gain * 0.5; q = std::clamp(q, 0.0, 1.0); c = IM_COL32((int)(20 + 235 * q), (int)(20 + 200 * q * q), (int)(40 + 30 * q), 255); }
                else c = pressureCol(w.p[k] / A.vmax * A.gain * 0.5);
                if (w.damping[k] > 0) c = IM_COL32(((c & 255) + 140) / 2 + 40, (((c >> 8) & 255) + 120) / 2 + 20, (((c >> 16) & 255) + 30) / 2, 255);
                else if (std::fabs(w.speed[k] - 343.f) > 1.f) { bool slow = w.speed[k] < 343.f; int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255; c = slow ? IM_COL32(r / 2 + 20, g / 2 + 70, b / 2 + 20, 255) : IM_COL32(r / 2 + 70, g / 2 + 20, b / 2 + 70, 255); if (std::fabs(w.p[k]) > 0) c = slow ? IM_COL32(std::min(255, r + 25), std::min(255, g + 45), std::min(255, b + 15), 255) : IM_COL32(std::min(255, r + 45), std::min(255, g + 15), std::min(255, b + 45), 255); }
            }
            A.pix[k] = c;
        }
    A.tex.upload(w.W, w.H, A.pix.data());
    dl->AddImage(A.tex.tex(), p0, p1);
    dl->AddRect(p0, p1, IM_COL32(60, 66, 80, 255), 0, 0, 1.5f);
    // sources and microphones
    for (size_t i = 0; i < w.sources.size(); i++) {
        const WaveSource& s = w.sources[i];
        ImVec2 q = toS(s.x, s.y);
        if (w.sources.size() > 12 && A.selKind != 1) { dl->AddCircleFilled(q, 2.0f, IM_COL32(255, 255, 255, 200)); continue; }
        bool sel = A.ms.count((int)i) > 0;
        dl->AddCircleFilled(q, S(7), s.on ? IM_COL32(255, 190, 60, 255) : IM_COL32(120, 120, 120, 255));
        dl->AddCircle(q, S(7), sel ? IM_COL32(255, 255, 255, 255) : IM_COL32(30, 30, 40, 255), 16, sel ? 3.0f : 1.5f);
    }
    ImU32 micCol[4] = {IM_COL32(90, 230, 120, 255), IM_COL32(120, 200, 255, 255), IM_COL32(255, 140, 220, 255), IM_COL32(255, 230, 120, 255)};
    for (size_t i = 0; i < w.mics.size(); i++) {
        ImVec2 q = toS(w.mics[i].x, w.mics[i].y);
        bool sel = A.mm.count((int)i) > 0;
        dl->AddRectFilled(ImVec2(q.x - S(6), q.y - S(6)), ImVec2(q.x + S(6), q.y + S(6)), micCol[i % 4], 3);
        dl->AddRect(ImVec2(q.x - S(6), q.y - S(6)), ImVec2(q.x + S(6), q.y + S(6)), sel ? IM_COL32(255, 255, 255, 255) : IM_COL32(20, 20, 30, 255), 3, 0, sel ? 3.0f : 1.5f);
        label(dl, ImVec2(q.x + S(9), q.y - S(8)), "M" + std::to_string(i + 1), IM_COL32(255, 255, 255, 240));
    }
    // interaction
    bool inside = io.MousePos.x >= p0.x && io.MousePos.x <= p1.x && io.MousePos.y >= p0.y && io.MousePos.y <= p1.y;
    double mxw = 0, myw = 0;
    toW(io.MousePos, mxw, myw);
    if (hov && inside) {
        if (A.tool >= 3) {
            dl->AddCircle(io.MousePos, (float)(A.brush / w.dx * sc), IM_COL32(255, 255, 255, 220), 24, 1.5f);
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                double ox, oy; toW(ImVec2(io.MousePos.x - io.MouseDelta.x, io.MousePos.y - io.MouseDelta.y), ox, oy);
                double l = std::hypot(mxw - ox, myw - oy); int n = std::max(1, (int)(l / (w.dx * 0.5)));
                for (int i = 0; i <= n; i++) {
                    double x = ox + (mxw - ox) * i / n, y = oy + (myw - oy) * i / n;
                    if (A.tool == 3) w.paintWall(x, y, A.brush, true);
                    else if (A.tool == 4) w.paintDamping(x, y, A.brush, 1800);
                    else if (A.tool == 5) w.paintSpeed(x, y, A.brush, kMedia[A.medium].c);
                    else { w.paintWall(x, y, A.brush, false); w.paintDamping(x, y, A.brush, 0); w.paintSpeed(x, y, A.brush, 343); }
                }
            }
        } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (A.tool == 1) { WaveSource s; s.x = mxw; s.y = myw; s.freq = A.newFreq; s.kind = A.newKind; s.t0 = w.time; w.sources.push_back(s); clearSel(); A.selKind = 1; A.sel = (int)w.sources.size() - 1; A.ms.insert(A.sel); A.tool = 0; }
            else if (A.tool == 2) { WaveMic m; m.x = mxw; m.y = myw; w.mics.push_back(m); clearSel(); A.selKind = 2; A.sel = (int)w.mics.size() - 1; A.mm.insert(A.sel); A.tool = 0; }
            else {
                bool multi = io.KeyShift || io.KeyCtrl;
                A.drag = 0; A.band = false;
                int hk = 0, hi = -1;
                for (size_t i = 0; i < w.sources.size(); i++) if (std::hypot(toS(w.sources[i].x, w.sources[i].y).x - io.MousePos.x, toS(w.sources[i].x, w.sources[i].y).y - io.MousePos.y) < S(11)) { hk = 1; hi = (int)i; }
                if (!hk) for (size_t i = 0; i < w.mics.size(); i++) if (std::hypot(toS(w.mics[i].x, w.mics[i].y).x - io.MousePos.x, toS(w.mics[i].x, w.mics[i].y).y - io.MousePos.y) < S(11)) { hk = 2; hi = (int)i; }
                if (hi < 0) {
                    if (!multi) clearSel();
                    A.band = true; A.bandA = io.MousePos;
                } else {
                    std::set<int>& setH = hk == 1 ? A.ms : A.mm;
                    if (multi) {
                        if (setH.count(hi)) {
                            setH.erase(hi);
                            if (A.selKind == hk && A.sel == hi) { A.selKind = 0; A.sel = -1; if (!A.ms.empty()) { A.selKind = 1; A.sel = *A.ms.begin(); } else if (!A.mm.empty()) { A.selKind = 2; A.sel = *A.mm.begin(); } }
                        } else { setH.insert(hi); A.selKind = hk; A.sel = hi; A.drag = 1; }
                    } else {
                        if (!setH.count(hi)) { clearSel(); setH.insert(hi); }
                        A.selKind = hk; A.sel = hi; A.drag = 1;
                    }
                }
            }
        }
    }
    if (A.drag && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        double ox, oy; toW(ImVec2(io.MousePos.x - io.MouseDelta.x, io.MousePos.y - io.MouseDelta.y), ox, oy);
        double dx = mxw - ox, dy = myw - oy;
        double xmax = w.W * w.dx - 0.1, ymax = w.H * w.dx - 0.1;
        for (int i : A.ms) if (i >= 0 && i < (int)w.sources.size()) { w.sources[i].x = std::clamp(w.sources[i].x + dx, 0.1, xmax); w.sources[i].y = std::clamp(w.sources[i].y + dy, 0.1, ymax); }
        for (int i : A.mm) if (i >= 0 && i < (int)w.mics.size()) { w.mics[i].x = std::clamp(w.mics[i].x + dx, 0.1, xmax); w.mics[i].y = std::clamp(w.mics[i].y + dy, 0.1, ymax); w.mics[i].hist.clear(); }
    } else A.drag = 0;
    if (A.band) {
        ImVec2 a(std::min(A.bandA.x, io.MousePos.x), std::min(A.bandA.y, io.MousePos.y)), b(std::max(A.bandA.x, io.MousePos.x), std::max(A.bandA.y, io.MousePos.y));
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            dl->AddRectFilled(a, b, IM_COL32(255, 255, 255, 30));
            dl->AddRect(a, b, IM_COL32(255, 255, 255, 220));
        } else {
            if (b.x - a.x > S(4) || b.y - a.y > S(4)) {
                for (int i = 0; i < (int)w.sources.size(); i++) { ImVec2 q = toS(w.sources[i].x, w.sources[i].y); if (q.x >= a.x && q.x <= b.x && q.y >= a.y && q.y <= b.y) { A.ms.insert(i); A.selKind = 1; A.sel = i; } }
                for (int i = 0; i < (int)w.mics.size(); i++) { ImVec2 q = toS(w.mics[i].x, w.mics[i].y); if (q.x >= a.x && q.x <= b.x && q.y >= a.y && q.y <= b.y) { A.mm.insert(i); if (A.ms.empty()) { A.selKind = 2; A.sel = i; } } }
            }
            A.band = false;
        }
    }
    if (hov && !io.WantTextInput && !tutorialActive()) {
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z) && !io.KeyShift) { doUndo(); A.touched = false; }
        else if ((io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y)) || (io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z))) { doRedo(); A.touched = false; }
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C)) copySelected();
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_X)) { copySelected(); deleteSelected(); }
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V)) pasteClip();
        else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_A)) selectAll();
        else if (!io.KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace)) && hasSel()) deleteSelected();
        else if (ImGui::IsKeyPressed(ImGuiKey_Escape)) clearSel();
    }
    // one undo step per finished gesture; the (large) model text is only built after a click or an edit
    if (io.MouseClicked[0]) A.touched = true;
    if (!A.undo.started) A.undo.reset(modelText());
    if (A.touched && !io.MouseDown[0] && !ImGui::IsAnyItemActive()) { A.undo.commit(modelText()); A.touched = false; }
    // scale bar
    ImVec2 b0(p0.x + S(10), p1.y - S(12));
    dl->AddLine(b0, ImVec2(b0.x + (float)(1.0 / w.dx * sc), b0.y), IM_COL32(255, 255, 255, 230), 3);
    label(dl, ImVec2(b0.x, b0.y - S(20)), "1 m", IM_COL32(255, 255, 255, 230));
    // oscilloscope
    if (scopeH > 0) {
        ImVec2 s0(v.a.x + S(6), p1.y + S(8)), s1(v.b.x - S(6), v.b.y - S(6));
        dl->AddRectFilled(s0, s1, IM_COL32(10, 12, 20, 255), 6);
        dl->AddLine(ImVec2(s0.x, (s0.y + s1.y) / 2), ImVec2(s1.x, (s0.y + s1.y) / 2), IM_COL32(255, 255, 255, 40));
        double amax = 1e-9;
        for (auto& m : w.mics) for (size_t i = m.hist.size() > 600 ? m.hist.size() - 600 : 0; i < m.hist.size(); i++) amax = std::max(amax, (double)std::fabs(m.hist[i]));
        for (size_t mi = 0; mi < w.mics.size(); mi++) {
            const auto& h = w.mics[mi].hist;
            size_t n = std::min<size_t>(h.size(), 600);
            if (n < 2) continue;
            std::vector<ImVec2> pts;
            for (size_t i = 0; i < n; i++) {
                float x = s0.x + (s1.x - s0.x) * i / 599.0f;
                float y = (s0.y + s1.y) / 2 - (float)(h[h.size() - n + i] / amax) * (s1.y - s0.y) * 0.45f;
                pts.push_back(ImVec2(x, y));
            }
            dl->AddPolyline(pts.data(), (int)pts.size(), micCol[mi % 4], 0, 1.8f);
            double rms = 0; for (size_t i = h.size() - n; i < h.size(); i++) rms += (double)h[i] * h[i]; rms = std::sqrt(rms / n);
            label(dl, ImVec2(s0.x + S(8), s0.y + S(4) + S(16) * mi), fmt("M%d  peak %.3f  rms %.3f", (int)mi + 1, std::max(0.0, [&] { double m2 = 0; for (size_t i = h.size() - n; i < h.size(); i++) m2 = std::max(m2, (double)std::fabs(h[i])); return m2; }()), rms), micCol[mi % 4]);
        }
        label(dl, ImVec2(s1.x - S(190), s1.y - S(20)), TR("Microphone signals (last ~40 ms)"), IM_COL32(170, 176, 190, 255));
    }
}

}  // namespace ui
