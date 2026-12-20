#include "labio.h"
#include "app.h"
#include "lang.h"
#include "platform.h"
#include "shell.h"
#include "sandbox_api.h"
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <set>
#include <sstream>
#include <vector>
#include <functional>

namespace ui {

// forward declarations of the lab hooks (defined in each lab file)
std::string opticsSnapshot();      bool opticsRestore(const std::string&);
std::string acousticsSnapshot();   bool acousticsRestore(const std::string&);
std::string nuclearSnapshot();     bool nuclearRestore(const std::string&);
std::string quantumSnapshot();     bool quantumRestore(const std::string&);
void nuclearSelfTestPrep();
std::string spaceSnapshot();       bool spaceRestore(const std::string&);
std::string grapherSnapshot();     bool grapherRestore(const std::string&);
std::string vectorsSnapshot();     bool vectorsRestore(const std::string&);
std::string formulasSnapshot();    bool formulasRestore(const std::string&);
std::string solverSnapshot();      bool solverRestore(const std::string&);
std::string electronicsSnapshot(); bool electronicsRestore(const std::string&);

const std::vector<LabKind>& labKinds() {
    static const std::vector<LabKind> k = {
        {"optics", (int)Screen::Optics, opticsSnapshot, opticsRestore},
        {"acoustics", (int)Screen::Acoustics, acousticsSnapshot, acousticsRestore},
        {"nuclear", (int)Screen::Nuclear, nuclearSnapshot, nuclearRestore},
        {"quantum2d", (int)Screen::Quantum, quantumSnapshot, quantumRestore},
        {"space", (int)Screen::Space, spaceSnapshot, spaceRestore},
        {"grapher", (int)Screen::Grapher, grapherSnapshot, grapherRestore},
        {"vectors", (int)Screen::Vectors, vectorsSnapshot, vectorsRestore},
        {"formulas", (int)Screen::Formulas, formulasSnapshot, formulasRestore},
        {"solver", (int)Screen::Solver, solverSnapshot, solverRestore},
        {"electronics", (int)Screen::Electronics, electronicsSnapshot, electronicsRestore},
    };
    return k;
}

// ------------------------------------------------------------------ codecs
std::string rleEncode(const std::vector<uint8_t>& v) {
    std::string o;
    for (size_t i = 0; i < v.size();) {
        size_t j = i;
        while (j < v.size() && v[j] == v[i]) j++;
        if (!o.empty()) o += ',';
        o += std::to_string((int)v[i]) + "*" + std::to_string(j - i);
        i = j;
    }
    return o.empty() ? "-" : o;
}
bool rleDecode(const std::string& s, std::vector<uint8_t>& out, size_t expected) {
    out.clear();
    if (s == "-") return expected == 0;
    const char* p = s.c_str();
    while (*p) {
        char* e;
        long v = std::strtol(p, &e, 10);
        if (*e != '*') return false;
        long n = std::strtol(e + 1, &e, 10);
        if (n <= 0 || v < 0 || v > 255 || out.size() + (size_t)n > expected) return false;
        out.insert(out.end(), (size_t)n, (uint8_t)v);
        p = e;
        if (*p == ',') p++;
        else if (*p) return false;
    }
    return out.size() == expected;
}
std::string rleEncodeF(const std::vector<float>& v) {
    std::string o;
    char b[48];
    for (size_t i = 0; i < v.size();) {
        size_t j = i;
        while (j < v.size() && v[j] == v[i]) j++;
        std::snprintf(b, sizeof b, "%s%.9g*%zu", o.empty() ? "" : ",", (double)v[i], j - i);
        o += b;
        i = j;
    }
    return o.empty() ? "-" : o;
}
bool rleDecodeF(const std::string& s, std::vector<float>& out, size_t expected) {
    out.clear();
    if (s == "-") return expected == 0;
    const char* p = s.c_str();
    while (*p) {
        char* e;
        double v = std::strtod(p, &e);
        if (*e != '*') return false;
        long n = std::strtol(e + 1, &e, 10);
        if (n <= 0 || out.size() + (size_t)n > expected) return false;
        out.insert(out.end(), (size_t)n, (float)v);
        p = e;
        if (*p == ',') p++;
        else if (*p) return false;
    }
    return out.size() == expected;
}
static const char* kB64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
std::string b64Encode(const void* data, size_t bytes) {
    const uint8_t* d = (const uint8_t*)data;
    std::string o;
    o.reserve((bytes + 2) / 3 * 4);
    for (size_t i = 0; i < bytes; i += 3) {
        uint32_t v = d[i] << 16 | (i + 1 < bytes ? d[i + 1] << 8 : 0) | (i + 2 < bytes ? d[i + 2] : 0);
        o += kB64[v >> 18 & 63]; o += kB64[v >> 12 & 63];
        o += i + 1 < bytes ? kB64[v >> 6 & 63] : '=';
        o += i + 2 < bytes ? kB64[v & 63] : '=';
    }
    return o.empty() ? "-" : o;
}
bool b64Decode(const std::string& s, std::vector<uint8_t>& out) {
    out.clear();
    if (s == "-") return true;
    if (s.size() % 4) return false;
    int inv[256];
    for (int& x : inv) x = -1;
    for (int i = 0; i < 64; i++) inv[(unsigned char)kB64[i]] = i;
    for (size_t i = 0; i < s.size(); i += 4) {
        int a = inv[(unsigned char)s[i]], b = inv[(unsigned char)s[i + 1]];
        int c = s[i + 2] == '=' ? 0 : inv[(unsigned char)s[i + 2]], d = s[i + 3] == '=' ? 0 : inv[(unsigned char)s[i + 3]];
        if (a < 0 || b < 0 || c < 0 || d < 0) return false;
        uint32_t v = a << 18 | b << 12 | c << 6 | d;
        out.push_back(v >> 16 & 255);
        if (s[i + 2] != '=') out.push_back(v >> 8 & 255);
        if (s[i + 3] != '=') out.push_back(v & 255);
    }
    return true;
}

// ------------------------------------------------------------------ text format
LabText::LabText(const std::string& body) {
    std::istringstream in(body);
    std::string ln;
    while (std::getline(in, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        std::istringstream ls(ln);
        std::vector<std::string> t;
        std::string w;
        while (ls >> w) t.push_back(w);
        if (!t.empty() && t[0][0] != '#') lines.push_back(std::move(t));
    }
}
const std::vector<std::string>* LabText::get(const char* key) const {
    for (auto& l : lines) if (l[0] == key) return &l;
    return nullptr;
}
std::vector<const std::vector<std::string>*> LabText::all(const char* key) const {
    std::vector<const std::vector<std::string>*> r;
    for (auto& l : lines) if (l[0] == key) r.push_back(&l);
    return r;
}
double LabText::num(const char* key, double def, size_t idx) const {
    auto l = get(key);
    if (!l || l->size() <= idx) return def;
    char* e;
    double v = std::strtod((*l)[idx].c_str(), &e);
    return (e != (*l)[idx].c_str() && std::isfinite(v)) ? v : def;
}
std::string LabText::str(const char* key, const std::string& def) const {
    auto l = get(key);
    return (l && l->size() > 1) ? (*l)[1] : def;
}
std::string labLine(const char* key, std::initializer_list<double> nums) {
    std::string o = key;
    char b[40];
    for (double v : nums) { std::snprintf(b, sizeof b, " %.10g", v); o += b; }
    return o + "\n";
}

std::string labEnc(const std::string& n) {
    std::string o;
    char b[8];
    for (unsigned char c : n) { if (c <= 32 || c == '%' || c >= 127) { std::snprintf(b, sizeof b, "%%%02X", c); o += b; } else o += (char)c; }
    return o.empty() ? "%20%00" : o;
}
std::string labDec(const std::string& t) {
    std::string o;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '%' && i + 2 < t.size() + 0 && std::isxdigit((unsigned char)t[i + 1]) && std::isxdigit((unsigned char)t[i + 2])) { o += (char)std::strtol(t.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
        else o += t[i];
    }
    if (o == std::string(" \0", 2)) o.clear();
    return o;
}

// ------------------------------------------------------------------ toast
static std::string g_toast;
static double g_toastUntil = 0;
void labToast(const std::string& s) { g_toast = s; g_toastUntil = ImGui::GetTime() + 4.0; }
void labToastDraw() {
    if (ImGui::GetTime() >= g_toastUntil) return;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 ts = ImGui::CalcTextSize(g_toast.c_str());
    ImVec2 vs = ImGui::GetIO().DisplaySize;
    float s = dpiScale;
    ImVec2 p((vs.x - ts.x) * 0.5f, vs.y - 70 * s);
    dl->AddRectFilled(ImVec2(p.x - 14 * s, p.y - 8 * s), ImVec2(p.x + ts.x + 14 * s, p.y + ts.y + 8 * s), IM_COL32(30, 30, 36, 225), 12 * s);
    dl->AddText(p, IM_COL32(255, 255, 255, 255), g_toast.c_str());
}

// ------------------------------------------------------------------ project file (File menu)
// One .sps project holds the Physics Sandbox scene and the state of every lab:
//   SPS-PROJECT 1
//   screen <n>
//   @@ <kind> <byte count>
//   <exactly that many bytes>
// Older single-lab files ("SPS-LAB ...") and plain sandbox scenes still open.
static std::string g_projPath;
static bool g_labDirty = false;

std::string projectPath() { return g_projPath; }
std::string projectName() { return g_projPath.empty() ? sandboxName() : plat::baseName(g_projPath); }
void projectTouched() { g_labDirty = true; }
bool projectDirty() { return g_labDirty || sandboxDirty(); }

std::string projectText(int screen) {
    std::string o = "SPS-PROJECT 1\nscreen " + std::to_string(screen) + "\nused " + usedLabsEncode() + "\n";
    auto sec = [&](const char* kind, const std::string& body) { o += "@@ " + std::string(kind) + " " + std::to_string(body.size()) + "\n" + body + "\n"; };
    // only tabs that are open are stored: closing a tab (after the warning) removes that lab from the project
    if (usedLabsOpen((int)Screen::Sandbox)) sec("sandbox", sandboxSnapshot());
    for (auto& k : labKinds()) if (usedLabsOpen(k.screen)) sec(k.kind, k.snapshot());
    return o;
}

// ---- pristine state of every lab, for resets
static std::map<std::string, std::string> g_pristine;
static bool g_pristineDone = false;
void labCapturePristine() {
    if (g_pristineDone) return;
    g_pristineDone = true;
    for (auto& k : labKinds()) g_pristine[k.kind] = k.snapshot();
}
void labResetScreen(int screen) {
    if (screen == (int)Screen::Sandbox) { sandboxNew(0); return; }
    for (auto& k : labKinds()) if (k.screen == screen) { auto it = g_pristine.find(k.kind); if (it != g_pristine.end()) k.restore(it->second); }
}
bool labIsPristine(int screen) {
    if (screen == (int)Screen::Sandbox) return !sandboxDirty();
    for (auto& k : labKinds()) if (k.screen == screen) { auto it = g_pristine.find(k.kind); return it != g_pristine.end() && it->second == k.snapshot(); }
    return true;
}

// returns the number of sections that failed to load (-1: not a project)
static int projectApply(const std::string& text, int& screen, bool dryRun = false) {
    if (text.compare(0, 12, "SPS-PROJECT ") != 0) return -1;
    size_t pos = text.find('\n');
    if (pos == std::string::npos) return -1;
    pos++;
    int bad = 0;
    screen = 0;
    bool sawUsed = false;
    std::set<std::string> seen;   // sections present in the file
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        if (nl == std::string::npos) break;
        std::string ln = text.substr(pos, nl - pos);
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        pos = nl + 1;
        if (ln.compare(0, 7, "screen ") == 0) { screen = std::atoi(ln.c_str() + 7); continue; }
        if (ln.compare(0, 5, "used ") == 0) { if (!dryRun) { usedLabsDecode(ln.substr(5)); sawUsed = true; } continue; }
        if (ln.compare(0, 3, "@@ ") != 0) continue;
        std::istringstream ls(ln.substr(3));
        std::string kind;
        size_t len = 0;
        if (!(ls >> kind >> len) || pos + len > text.size()) { bad++; break; }
        std::string body = text.substr(pos, len);
        pos += len + 1;
        if (dryRun) continue;
        seen.insert(kind);
        if (kind == "sandbox") { if (!sandboxLoadText(body, g_projPath)) bad++; continue; }
        bool found = false;
        for (auto& k : labKinds()) if (kind == k.kind) { found = true; if (!k.restore(body)) bad++; }
        (void)found;   // unknown sections (written by a newer version) are ignored
    }
    if (!dryRun && !sawUsed) usedLabsSetAll();   // older project file: show every lab, nothing hidden
    if (!dryRun) {
        // labs this project does not contain must not keep the previous project's content
        if (!seen.count("sandbox")) sandboxNew(0);
        for (auto& k : labKinds()) if (!seen.count(k.kind)) labResetScreen(k.screen);
    }
    return bad;
}

std::string projectRecoveryText(int screen, const std::string& path) {
    return "# path=" + path + "\n# screen=" + std::to_string(screen) + "\n" + projectText(screen);
}
bool projectRecover(const std::string& file, int& screen, std::string& path) {
    std::string t;
    if (!plat::readFile(file, t)) return false;
    path.clear();
    screen = (int)Screen::Sandbox;
    // header lines "# key=value"
    while (t.compare(0, 2, "# ") == 0) {
        size_t nl = t.find('\n');
        if (nl == std::string::npos) break;
        std::string ln = t.substr(2, nl - 2);
        if (ln.compare(0, 5, "path=") == 0) path = ln.substr(5);
        else if (ln.compare(0, 7, "screen=") == 0) screen = std::atoi(ln.c_str() + 7);
        t.erase(0, nl + 1);
    }
    std::string keep = g_projPath;
    g_projPath = path;
    if (t.compare(0, 12, "SPS-PROJECT ") == 0) {
        int sc = 0;
        int bad = projectApply(t, sc);
        if (bad < 0) { g_projPath = keep; return false; }
        if (screen < 0 || screen > 11) screen = sc;
    } else {   // recovery file written by an older version: sandbox scene only
        usedLabsClear();
        if (!sandboxRestore(t, path)) { g_projPath = keep; return false; }
    }
    g_labDirty = true;   // recovered work is unsaved work
    return true;
}

static bool writeProject(const std::string& path, int screen) {
    if (!plat::writeFile(path, projectText(screen))) { labToast(lang::Tf("toast.savefail", {plat::baseName(path)})); return false; }
    g_projPath = path;
    sandboxSetSaved(path);
    g_labDirty = false;
    addRecent(path);
    labToast(lang::Tf("toast.saved", {plat::baseName(path)}));
    return true;
}
void projectSave(bool saveAs, int screen, std::function<void(bool)> done) {
    if (g_projPath.empty() || saveAs) {
        std::string start = g_projPath.empty() ? std::string("simulation.sps") : g_projPath;
        FileDialog(true, "Sava's Physics Simulator", "sps", start, [screen, done](const std::string& p) {
            bool ok = !p.empty() && writeProject(p, screen);
            if (done) done(ok);
        });
        return;
    }
    bool ok = writeProject(g_projPath, screen);
    if (done) done(ok);
}
void projectOpenDialog() {
    FileDialog(false, "Sava's Physics Simulator", "sps", g_projPath, [](const std::string& p) { if (!p.empty()) shellOpenPath(p); });
}
void projectForgetPath() { g_projPath.clear(); g_labDirty = false; }
void projectSetPath(const std::string& p) { g_projPath = p; g_labDirty = false; }

int labOpenText(const std::string& path, const std::string& text) {
    if (text.compare(0, 12, "SPS-PROJECT ") == 0) {
        int screen = 0;
        std::string keep = g_projPath;
        g_projPath = path;
        int bad = projectApply(text, screen);
        if (bad < 0) { g_projPath = keep; labToast(lang::Tf("toast.openfail", {plat::baseName(path)})); return -2; }
        sandboxSetSaved(path);
        g_labDirty = false;
        if (bad > 0) labToast(lang::Tf("toast.openfail", {plat::baseName(path)}));
        return screen >= 0 && screen <= 11 ? screen : 0;
    }
    if (text.compare(0, 8, "SPS-LAB ") != 0) return -1;
    size_t nl = text.find('\n');
    std::string head = text.substr(8, nl == std::string::npos ? std::string::npos : nl - 8);
    if (!head.empty() && head.back() == '\r') head.pop_back();
    size_t sp = head.find(' ');
    std::string kind = sp == std::string::npos ? "" : head.substr(sp + 1);
    for (auto& k : labKinds()) {
        if (kind != k.kind) continue;
        bool ok = nl != std::string::npos && k.restore(text.substr(nl + 1));
        if (!ok) { labToast(lang::Tf("toast.openfail", {plat::baseName(path)})); return -2; }
        g_projPath = path;
        return k.screen;
    }
    labToast(lang::Tf("toast.openfail", {plat::baseName(path)}));
    return -2;
}

// Developer check: FIZLAB_LABTEST=<output file> runs snapshot -> restore -> snapshot for every lab and writes the result.
std::string electronicsFuzz();
void labSelfTest() {
    if (const char* fz = std::getenv("FIZLAB_ELFUZZ")) { static bool d2 = false; if (!d2) { d2 = true; plat::writeFile(fz, electronicsFuzz()); } }
    const char* out = std::getenv("FIZLAB_LABTEST");
    static bool done = false;
    if (!out || done) return;
    done = true;
    std::string rep;
    nuclearSelfTestPrep();
    for (auto& k : labKinds()) {
        std::string a = k.snapshot();
        bool ok = k.restore(a);
        std::string b = k.snapshot();
        std::string bad = a.substr(0, 0);
        bool corrupt = k.restore("garbage\nwall 1*5\n") ;   // must be rejected, not crash
        rep += std::string(k.kind) + ": restore=" + (ok ? "ok" : "FAIL") + " identical=" + (a == b ? "yes" : "NO") + " rejectsGarbage=" + (!corrupt ? "yes" : "NO") + " bytes=" + std::to_string(a.size()) + "\n";
        k.restore(a);   // put the state back
    }
    {
        std::string a = projectText(3);
        int scr = 0;
        std::string keep = g_projPath;
        int bad = projectApply(a, scr);
        std::string b = projectText(3);
        rep += std::string("project: restore=") + (bad == 0 ? "ok" : "FAIL(" + std::to_string(bad) + ")") + " screen=" + std::to_string(scr) + " identical=" + (a == b ? "yes" : "NO") + " bytes=" + std::to_string(a.size()) + "\n";
        g_projPath = keep;
    }
    std::vector<uint8_t> v = {0, 0, 0, 5, 5, 7}, r;
    rep += std::string("rle=") + ((rleDecode(rleEncode(v), r, v.size()) && r == v) ? "ok" : "FAIL") + "\n";
    std::vector<uint8_t> b64in = {1, 2, 3, 4, 5, 250, 251}, b64out;
    rep += std::string("b64=") + ((b64Decode(b64Encode(b64in.data(), b64in.size()), b64out) && b64in == b64out) ? "ok" : "FAIL") + "\n";
    plat::writeFile(out, rep);
}

}  // namespace ui
