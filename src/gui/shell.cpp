#include "shell.h"
#include "labio.h"
#include "app.h"
#include "glass.h"
#include "icons.h"
#include "lang.h"
#include "platform.h"
#include "sandbox_api.h"
#include "tutorial.h"
#include "phys/presets.h"
#include "phys/sim.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <chrono>
#include <map>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <set>
#include <sstream>

namespace ui {

// ---------------------------------------------------------------- settings
static Settings g_set;
Settings& settings() { return g_set; }

static std::string settingsPath() { return plat::appDataDir() + "\\settings.ini"; }

void applyQualitySettings() {
    static const int vi[3] = {8, 14, 24}, pi_[3] = {4, 8, 14};
    auto& q = phys::simQuality();
    q.velIter = vi[g_set.simPrecision]; q.posIter = pi_[g_set.simPrecision];
    q.maxFragments = g_set.maxFragments; q.fragSelfCollide = g_set.fragCollide; q.ccdAlways = g_set.ccdAll;
    ImGuiStyle& st = ImGui::GetStyle();
    st.AntiAliasedLines = st.AntiAliasedLinesUseTex = st.AntiAliasedFill = g_set.smoothShapes;
    st.CircleTessellationMaxError = g_set.shapeDetail == 0 ? 1.6f : (g_set.shapeDetail == 1 ? 0.3f : 0.08f);
    st.CurveTessellationTol = g_set.shapeDetail == 0 ? 2.0f : (g_set.shapeDetail == 1 ? 1.25f : 0.4f);
}

void loadSettings() {
    std::string t;
    if (!plat::readFile(settingsPath(), t)) return;
    std::istringstream in(t);
    std::string line;
    g_set.recent.clear();
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "language") { static const int oldToNew[] = {lang::EN, lang::SR, lang::SR, lang::ES, lang::FR, lang::DE}; int o = std::clamp(std::atoi(v.c_str()), 0, 5); g_set.language = oldToNew[o]; }   // pre-1.1 files: index 2 was Serbian Cyrillic
        else if (k == "langcode") { for (int i = 0; i < lang::COUNT; i++) if (v == lang::info(i).code) g_set.language = i; }
        else if (k == "windowed") g_set.windowed = v == "1";
        else if (k == "autosave") g_set.autosave = v != "0";
        else if (k == "confirmExit") g_set.confirmExit = v != "0";
        else if (k == "uiScale") g_set.uiScale = std::clamp((float)std::atof(v.c_str()), 0.7f, 2.0f);
        else if (k == "msaa") g_set.msaa = std::atoi(v.c_str());
        else if (k == "sharpText") g_set.sharpText = v != "0";
        else if (k == "dpiPercent") g_set.dpiPercent = std::clamp(std::atoi(v.c_str()), 0, 250);
        else if (k == "fontQuality") g_set.fontQuality = std::clamp(std::atoi(v.c_str()), 1, 3);
        else if (k == "smoothShapes") g_set.smoothShapes = v != "0";
        else if (k == "shapeDetail") g_set.shapeDetail = std::clamp(std::atoi(v.c_str()), 0, 2);
        else if (k == "simPrecision") g_set.simPrecision = std::clamp(std::atoi(v.c_str()), 0, 2);
        else if (k == "maxFragments") g_set.maxFragments = std::clamp(std::atoi(v.c_str()), 0, 5000);
        else if (k == "fragCollide") g_set.fragCollide = v == "1";
        else if (k == "ccdAll") g_set.ccdAll = v == "1";
        else if (k == "tutSeen") g_set.tutSeen = (unsigned)std::strtoul(v.c_str(), nullptr, 10);
        else if (k == "recent" && !v.empty()) g_set.recent.push_back(v);
    }
}

void saveSettings() {
    std::ostringstream o;
    o << "language=" << g_set.language << "\nlangcode=" << lang::info(g_set.language).code << "\nwindowed=" << (g_set.windowed ? 1 : 0) << "\nautosave=" << (g_set.autosave ? 1 : 0)
      << "\nconfirmExit=" << (g_set.confirmExit ? 1 : 0) << "\nuiScale=" << g_set.uiScale
      << "\nmsaa=" << g_set.msaa << "\nsharpText=" << (g_set.sharpText ? 1 : 0) << "\ndpiPercent=" << g_set.dpiPercent << "\nfontQuality=" << g_set.fontQuality << "\nsmoothShapes=" << (g_set.smoothShapes ? 1 : 0)
      << "\nshapeDetail=" << g_set.shapeDetail << "\nsimPrecision=" << g_set.simPrecision << "\nmaxFragments=" << g_set.maxFragments
      << "\nfragCollide=" << (g_set.fragCollide ? 1 : 0) << "\nccdAll=" << (g_set.ccdAll ? 1 : 0) << "\ntutSeen=" << g_set.tutSeen << "\n";
    for (auto& r : g_set.recent) o << "recent=" << r << "\n";
    plat::writeFile(settingsPath(), o.str());
}

void addRecent(const std::string& path) {
    auto& r = g_set.recent;
    r.erase(std::remove(r.begin(), r.end(), path), r.end());
    r.insert(r.begin(), path);
    if (r.size() > 8) r.resize(8);
    saveSettings();
}

// ---------------------------------------------------------------- state
static Screen g_screen = Screen::Home;
static bool g_quit = false;
static bool g_openExit = false, g_openSettings = false;
static std::string g_recoverName, g_recoverPath;   // pending recovery offer
static bool g_recoverOffered = false;
static bool g_showExamples = false;
static GLFWwindow* g_win = nullptr;
static void setScreen(Screen s);   // defined below, past kTools; marks non-Sandbox labs as used

bool shellQuit() { return g_quit; }
void shellRequestClose() {
    if (g_set.confirmExit) g_openExit = true;
    else g_quit = true;
}

static std::string recoveryFile() { return plat::appDataDir() + "/recovery.sps"; }

static void clearRecovery() { plat::removeFile(recoveryFile()); }

void shellOpenPath(const std::string& p) {
    std::string text;
    usedLabsClear();   // full projects repopulate this themselves (see projectApply); a single-lab or
                        // plain scene file only uses one screen, added below by setScreen()
    if (plat::readFile(p, text)) {
        int sc = labOpenText(p, text);
        if (sc >= 0) { addRecent(p); setScreen((Screen)sc); return; }
        if (sc == -2) return;
    }
    if (sandboxOpen(p)) { projectSetPath(p); addRecent(p); setScreen(Screen::Sandbox); }
}

// ---------------------------------------------------------------- window mode
void applyWindowMode(GLFWwindow* w, bool windowed) {
    // pick the monitor that contains the window centre
    int wx, wy, ww, wh;
    glfwGetWindowPos(w, &wx, &wy);
    glfwGetWindowSize(w, &ww, &wh);
    int n = 0;
    GLFWmonitor** mons = glfwGetMonitors(&n);
    GLFWmonitor* best = glfwGetPrimaryMonitor();
    for (int i = 0; i < n; i++) {
        int mx, my;
        glfwGetMonitorPos(mons[i], &mx, &my);
        const GLFWvidmode* vm = glfwGetVideoMode(mons[i]);
        if (vm && wx + ww / 2 >= mx && wx + ww / 2 < mx + vm->width && wy + wh / 2 >= my && wy + wh / 2 < my + vm->height) best = mons[i];
    }
    int mx = 0, my = 0;
    glfwGetMonitorPos(best, &mx, &my);
    const GLFWvidmode* vm = glfwGetVideoMode(best);
    int mw = vm ? vm->width : 1920, mh = vm ? vm->height : 1080;
    if (windowed) {
        glfwSetWindowAttrib(w, GLFW_DECORATED, GLFW_TRUE);
        glfwSetWindowAttrib(w, GLFW_RESIZABLE, GLFW_TRUE);
        int nw = std::min(1500, mw * 85 / 100), nh = std::min(900, mh * 85 / 100);
        glfwSetWindowSize(w, nw, nh);
        glfwSetWindowPos(w, mx + (mw - nw) / 2, my + (mh - nh) / 2 + 20);
    } else {
        glfwSetWindowAttrib(w, GLFW_DECORATED, GLFW_FALSE);
        glfwSetWindowAttrib(w, GLFW_RESIZABLE, GLFW_FALSE);
        glfwSetWindowPos(w, mx, my);
        glfwSetWindowSize(w, mw, mh);
    }
}

void shellInit(GLFWwindow* w) {
    g_win = w;
    plat::setWindowIcon(w);
    lang::set(g_set.language);
    // crash recovery offer
    std::string t;
    if (plat::readFile(recoveryFile(), t) && t.size() > 10) {
        g_recoverName = "Untitled";
        size_t nm = t.find("name=\"");
        if (nm != std::string::npos) {
            size_t e = t.find('"', nm + 6);
            if (e != std::string::npos) g_recoverName = t.substr(nm + 6, e - nm - 6);
        }
        if (t.rfind("# path=", 0) == 0) g_recoverPath = t.substr(7, t.find('\n') - 7);
        g_recoverOffered = true;
    }
}

// ---------------------------------------------------------------- tool table
struct ToolInfo { Screen s; Icon icon; unsigned rgb; const char* key; };
static const ToolInfo kTools[] = {
    {Screen::Sandbox, Icon::Sandbox, 0x0A84FF, "tool.sandbox"},   {Screen::Formulas, Icon::Formulas, 0x5E5CE6, "tool.formulas"},
    {Screen::Solver, Icon::Solver, 0xFF9F0A, "tool.solver"},      {Screen::Grapher, Icon::Grapher, 0x30B94D, "tool.grapher"},
    {Screen::Vectors, Icon::Vectors, 0xFF453A, "tool.vectors"},   {Screen::Optics, Icon::Optics, 0x32ADE6, "tool.optics"},
    {Screen::Space, Icon::Space, 0xAF52DE, "tool.space"},         {Screen::Nuclear, Icon::Nuclear, 0xE6B800, "tool.nuclear"},
    {Screen::Acoustics, Icon::Acoustics, 0xFF2D55, "tool.acoustics"}, {Screen::Quantum, Icon::Quantum, 0x00B3A4, "tool.quantum"},
    {Screen::Electronics, Icon::Circuit, 0xB5651D, "tool.electronics"},
};
unsigned toolColorRgb(Screen s) { for (auto& t : kTools) if (t.s == s) return t.rgb; return 0x0A84FF; }

// Which tools are open as tabs in the top bar, in the order the user arranged them (drag to reorder,
// x to close). New projects start with just the Sandbox; the rest live behind "+". Closing a tab only
// hides it - the lab keeps its data and it is still saved in the .sps file. Opening an older .sps with
// no recorded list falls back to showing everything (see usedLabsSetAll()).
static std::vector<int> g_usedLabs{(int)Screen::Sandbox};
bool usedLabsOpen(int v);
static bool tabIsOpen(int v) { return std::find(g_usedLabs.begin(), g_usedLabs.end(), v) != g_usedLabs.end(); }
bool usedLabsOpen(int v) { return tabIsOpen(v); }
void usedLabsClear() { g_usedLabs.clear(); g_usedLabs.push_back((int)Screen::Sandbox); }
void usedLabsSetAll() { g_usedLabs.clear(); for (auto& t : kTools) g_usedLabs.push_back((int)t.s); }
void usedLabsMark(Screen s) { if (s >= Screen::Sandbox && s < Screen::Help && !tabIsOpen((int)s)) g_usedLabs.push_back((int)s); }
std::string usedLabsEncode() {
    std::string o = "v2";   // marks the new format, where Sandbox is listed like every other tab
    for (int v : g_usedLabs) { o += ','; o += std::to_string(v); }
    return o;
}
void usedLabsDecode(const std::string& s) {
    g_usedLabs.clear();
    std::istringstream is(s);
    std::string tok;
    bool v2 = false;
    while (std::getline(is, tok, ',')) {
        if (tok.empty()) continue;
        if (tok == "v2") { v2 = true; continue; }
        int v = std::atoi(tok.c_str());
        if (v >= (int)Screen::Sandbox && v < (int)Screen::Help && !tabIsOpen(v)) g_usedLabs.push_back(v);
    }
    // older files never listed the Sandbox (it was always shown): keep it first
    if (!v2 && !tabIsOpen((int)Screen::Sandbox)) g_usedLabs.insert(g_usedLabs.begin(), (int)Screen::Sandbox);
}

static void setScreen(Screen s) { g_screen = s; usedLabsMark(s); }

void goTo(Screen s) { setScreen(s); }
static ImU32 rgb32(unsigned c, int a = 255) { return IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, a); }

// ---------------------------------------------------------------- widgets
struct PillRect { ImVec2 a, b; bool hov, active; };
static std::vector<PillRect> g_pills;
static bool pill(const char* id, Icon ic, const char* label, unsigned color, bool active, bool showLabel, float h, bool* closeHit = nullptr) {
    float s = dpiScale;
    ImFont* f = fonts.bold;
    float tw = showLabel ? f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, label).x : 0;
    float closeW = closeHit ? 24 * s : 0;   // room for the tab's x
    float w = h * 0.5f + 20 * s + (showLabel ? tw + 8 * s : 0) + (showLabel ? 12 * s : 0) + closeW;
    ImVec2 p = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton(id, ImVec2(w, h));
    bool hov = ImGui::IsItemHovered();
    ImVec2 cc(0, 0); float cr = 0; bool onX = false;
    if (closeHit) {
        // small round x at the right end of the tab; its own hit area, so a click there closes instead of selecting
        cc = ImVec2(p.x + w - closeW * 0.5f - 6 * s, p.y + h * 0.5f);
        cr = 9 * s;
        onX = ImGui::IsMouseHoveringRect(ImVec2(cc.x - cr, cc.y - cr), ImVec2(cc.x + cr, cc.y + cr)) && hov;
        if (onX && clicked) { *closeHit = true; clicked = false; }
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float ht = animTo(ImGui::GetItemID(), hov ? 1.0f : 0.0f);
    float at = animTo(ImGui::GetItemID() + 1, active ? 1.0f : 0.0f, 10.0f);
    g_pills.push_back({p, ImVec2(p.x + w, p.y + h), hov, active});
    if (at > 0.01f) drawGlass(dl, p, ImVec2(p.x + w, p.y + h), h * 0.5f, rgb32(color), ht, 0, at, false);
    ImU32 fg = active ? rgb32(color) : (hov ? col::text : col::textDim);
    if (!active && !hov) fg = rgb32(color, 190);
    drawIcon(dl, ic, ImVec2(p.x + 10 * s + h * 0.25f, p.y + h * 0.5f), h * 0.46f, fg);
    if (showLabel) dl->AddText(f, f->FontSize, ImVec2(p.x + 10 * s + h * 0.5f + 6 * s, p.y + (h - f->FontSize) * 0.5f), active ? rgb32(color) : col::text, label);
    if (!showLabel && hov) ImGui::SetTooltip("%s", label);
    if (closeHit && (hov || active)) {
        ImDrawList* d2 = ImGui::GetWindowDrawList();
        if (onX) d2->AddCircleFilled(cc, cr, IM_COL32(255, 69, 58, 46));
        ImU32 xc = onX ? IM_COL32(215, 55, 50, 255) : IM_COL32(110, 110, 120, 220);
        float k = 3.3f * s;
        d2->AddLine(ImVec2(cc.x - k, cc.y - k), ImVec2(cc.x + k, cc.y + k), xc, 1.7f * s);
        d2->AddLine(ImVec2(cc.x - k, cc.y + k), ImVec2(cc.x + k, cc.y - k), xc, 1.7f * s);
    }
    ImGui::SameLine(0, 2 * s);
    return clicked;
}

// big tile with an icon, title and subtitle
static bool tile(const char* id, ImVec2 size, Icon ic, unsigned color, const char* title, const char* sub, bool filled = false) {
    float s = dpiScale;
    ImVec2 p = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton(id, size);
    bool hov = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float ht = animTo(ImGui::GetItemID(), hov ? 1.0f : 0.0f);
    float pt = animTo(ImGui::GetItemID() + 1, held ? 1.0f : 0.0f, 22.0f);
    float lift = ht * 3 * s - pt * 1.5f * s;
    float grow = ht * 0.018f * size.x * 0.5f - pt * 0.006f * size.x;
    ImVec2 a(p.x - grow, p.y - lift - grow * 0.6f), b(p.x + size.x + grow, p.y + size.y - lift + grow * 0.6f);
    if (filled) {
        // flat accent card, one solid tone: the hero action earns the one bold colour on this screen
        drawSoftShadow(dl, a, b, 8 * s, (5 + 3 * ht) * s, 55);
        ImU32 c1 = rgb32(color);
        dl->AddRectFilled(a, b, c1, 8 * s);
        if (ht > 0.01f) dl->AddRectFilled(a, b, IM_COL32(255, 255, 255, (int)(18 * ht)), 8 * s);
        if (held) dl->AddRectFilled(a, b, IM_COL32(0, 0, 0, 22), 8 * s);
    } else {
        drawGlass(dl, a, b, 8 * s, rgb32(color), ht, pt);
    }
    float is = std::min(size.y - 28 * s, 54 * s);
    ImVec2 ic_c(a.x + 18 * s + is * 0.5f, a.y + size.y * 0.5f);
    if (filled) drawTile(dl, ic, ic_c, is, IM_COL32(255, 255, 255, 50), IM_COL32(255, 255, 255, 255));
    else drawTile(dl, ic, ic_c, is, rgb32(color, 36), rgb32(color));
    float tx = a.x + 18 * s + is + 14 * s;
    ImFont* fb = filled ? fonts.title : fonts.bold;
    ImU32 tc = filled ? IM_COL32(255, 255, 255, 255) : col::text;
    ImU32 sc = filled ? IM_COL32(255, 255, 255, 210) : col::textDim;
    ImFont* fs = fonts.small;
    float wrapW = std::max(20.0f * s, b.x - 14 * s - tx);
    // sub text wraps into at most two lines; the title + sub block is centred vertically in the tile
    float lineH = fs->FontSize * 1.18f;
    float subH = 0;
    if (sub && *sub) {
        float full = fs->CalcTextSizeA(fs->FontSize, FLT_MAX, wrapW, sub).y;
        subH = std::min(full, lineH * 2.0f + 1);
    }
    float blockH = fb->FontSize + (subH > 0 ? 3 * s + subH : 0);
    float ty = a.y + (size.y - blockH) * 0.5f;
    dl->PushClipRect(ImVec2(tx, a.y), ImVec2(b.x - 8 * s, b.y), true);
    dl->AddText(fb, fb->FontSize, ImVec2(tx, ty), tc, title);
    if (subH > 0) {
        dl->PushClipRect(ImVec2(tx, ty + fb->FontSize + 3 * s), ImVec2(b.x - 8 * s, ty + fb->FontSize + 3 * s + subH + 1), true);
        dl->AddText(fs, fs->FontSize, ImVec2(tx, ty + fb->FontSize + 3 * s), sc, sub, nullptr, wrapW);
        dl->PopClipRect();
    }
    dl->PopClipRect();
    return clicked;
}

// ---------------------------------------------------------------- File menu
static bool g_openFileMenu = false;
static bool g_openNew = false;
static bool menuRow(const char* id, Icon ic, unsigned color, const char* label, const char* hint, float w, float h, bool en = true) {
    float s = dpiScale;
    ImVec2 p = ImGui::GetCursorScreenPos();
    bool clicked = ImGui::InvisibleButton(id, ImVec2(w, h)) && en;
    bool hov = ImGui::IsItemHovered() && en;
    float ht = animTo(ImGui::GetItemID(), hov ? 1.0f : 0.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (ht > 0.01f) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), rgb32(color, (int)(34 * ht)), 12 * s);
    float is = h - 14 * s;
    drawTile(dl, ic, ImVec2(p.x + 8 * s + is * 0.5f, p.y + h * 0.5f), is, en ? rgb32(color) : IM_COL32(190, 195, 205, 255), IM_COL32(255, 255, 255, en ? 255 : 200));
    ImFont* f = fonts.bold;
    dl->AddText(f, f->FontSize, ImVec2(p.x + 8 * s + is + 12 * s, p.y + (h - f->FontSize) * 0.5f), en ? col::text : col::textDim, label);
    if (hint && *hint) {
        ImFont* fs = fonts.small;
        float tw = fs->CalcTextSizeA(fs->FontSize, FLT_MAX, 0, hint).x;
        dl->AddText(fs, fs->FontSize, ImVec2(p.x + w - tw - 12 * s, p.y + (h - fs->FontSize) * 0.5f), col::textDim, hint);
    }
    return clicked;
}
static bool g_openEditMenu = false;
static bool editCmd(EditCmd c, bool run) {
    switch (g_screen) {
        case Screen::Sandbox: return sandboxEdit(c, run);
        case Screen::Vectors: return vectorsEdit(c, run);
        case Screen::Optics: return opticsEdit(c, run);
        case Screen::Space: return spaceEdit(c, run);
        case Screen::Nuclear: return nuclearEdit(c, run);
        case Screen::Acoustics: return acousticsEdit(c, run);
        case Screen::Quantum: return quantumEdit(c, run);
        case Screen::Electronics: return electronicsEdit(c, run);
        default: return false;
    }
}
static void editMenuPopup(ImVec2 anchorMin, ImVec2 anchorMax) {
    float s = dpiScale;
    if (g_openEditMenu) { ImGui::OpenPopup("##editmenu"); g_openEditMenu = false; }
    ImGui::SetNextWindowPos(ImVec2(anchorMin.x, anchorMax.y + 8 * s));
    ImGui::SetNextWindowSize(ImVec2(320 * s, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 20 * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * s, 14 * s));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4 * s));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(252, 253, 255, 255));
    ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(200, 210, 230, 200));
    if (ImGui::BeginPopup("##editmenu", ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
        float w = ImGui::GetContentRegionAvail().x, rh = 42 * s;
        ImGui::PushFont(fonts.title);
        ImGui::TextUnformatted(TR("Edit"));
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(1, 6 * s));
        struct Row { const char* id; Icon ic; unsigned col; const char* key; const char* hint; EditCmd c; bool sepAfter; };
        static const Row rows[] = {
            {"##e_undo", Icon::Undo, 0x5E5CE6, "Undo", "Ctrl+Z", EditCmd::Undo, false},
            {"##e_redo", Icon::Redo, 0x5E5CE6, "Redo", "Ctrl+Y", EditCmd::Redo, true},
            {"##e_cut", Icon::Copy, 0xFF9F0A, "Cut", "Ctrl+X", EditCmd::Cut, false},
            {"##e_copy", Icon::Copy, 0x0A84FF, "Copy", "Ctrl+C", EditCmd::Copy, false},
            {"##e_paste", Icon::Plus, 0x30B94D, "Paste", "Ctrl+V", EditCmd::Paste, true},
            {"##e_del", Icon::Trash, 0xFF453A, "Delete", "Del", EditCmd::Delete, false},
            {"##e_all", Icon::Check, 0x8E8E93, "Select all", "Ctrl+A", EditCmd::SelectAll, false}};
        for (auto& r : rows) {
            bool en = editCmd(r.c, false);
            if (menuRow(r.id, r.ic, r.col, TR(r.key), r.hint, w, rh, en)) { ImGui::CloseCurrentPopup(); editCmd(r.c, true); }
            if (r.sepAfter) { ImGui::Dummy(ImVec2(1, 3 * s)); ImGui::Separator(); ImGui::Dummy(ImVec2(1, 3 * s)); }
        }
        if (g_screen == Screen::Home || g_screen == Screen::Formulas || g_screen == Screen::Solver || g_screen == Screen::Grapher || g_screen == Screen::Help) {
            ImGui::Dummy(ImVec2(1, 6 * s));
            ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
            ImGui::TextWrapped("%s", TR("Editing commands apply to the labs with objects: Sandbox, Vectors, Optics, Space, Nuclear, Acoustics, Quantum and Electronics."));
            ImGui::PopStyleColor();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
}
static void fileMenuPopup(ImVec2 anchorMin, ImVec2 anchorMax) {
    float s = dpiScale;
    if (g_openFileMenu) { ImGui::OpenPopup("##filemenu"); g_openFileMenu = false; }
    ImGui::SetNextWindowPos(ImVec2(anchorMin.x, anchorMax.y + 8 * s));
    ImGui::SetNextWindowSize(ImVec2(400 * s, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 20 * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * s, 14 * s));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4 * s));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(252, 253, 255, 255));
    ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(200, 210, 230, 200));
    if (ImGui::BeginPopup("##filemenu", ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
        float w = ImGui::GetContentRegionAvail().x, rh = 46 * s;
        // current project
        {
            ImGui::PushFont(fonts.title);
            ImGui::TextUnformatted(TR("File"));
            ImGui::PopFont();
            std::string nm = projectName();
            if (projectDirty()) nm += "  \xE2\x80\xA2";
            ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
            ImGui::TextUnformatted(nm.c_str());
            ImGui::PopStyleColor();
            ImGui::Dummy(ImVec2(1, 6 * s));
        }
        if (menuRow("##f_new", Icon::Plus, 0x0A84FF, TR("New simulation"), "Ctrl+N", w, rh)) { ImGui::CloseCurrentPopup(); g_openNew = true; }
        if (menuRow("##f_open", Icon::Folder, 0xFF9F0A, TR("Open..."), "Ctrl+O", w, rh)) { ImGui::CloseCurrentPopup(); projectOpenDialog(); }
        if (menuRow("##f_save", Icon::Save, 0x30B94D, TR("Save everything"), "Ctrl+S", w, rh)) { ImGui::CloseCurrentPopup(); projectSave(false, (int)g_screen, [](bool ok) { if (ok) clearRecovery(); }); }
        if (menuRow("##f_saveas", Icon::Copy, 0x5E5CE6, TR("Save as..."), "Ctrl+Shift+S", w, rh)) { ImGui::CloseCurrentPopup(); projectSave(true, (int)g_screen, [](bool ok) { if (ok) clearRecovery(); }); }
        ImGui::Dummy(ImVec2(1, 4 * s));
        ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
        ImGui::TextWrapped("%s", TR("One file stores the Physics Sandbox and every lab: objects, simulations in progress, planets, graphs, views."));
        ImGui::PopStyleColor();
        ImGui::Dummy(ImVec2(1, 6 * s));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(1, 6 * s));
        ImGui::PushFont(fonts.bold);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(col::textDim), "%s", TR("home.recent"));
        ImGui::PopFont();
        int shown = 0;
        auto rec = g_set.recent;
        for (auto& r : rec) {
            if (shown >= 5) break;
            if (!plat::fileExists(r)) continue;
            shown++;
            if (menuRow((std::string("##fr") + r).c_str(), Icon::Clock, 0x8E8E93, plat::baseName(r).c_str(), nullptr, w, 40 * s)) { ImGui::CloseCurrentPopup(); shellOpenPath(r); }
        }
        if (!shown) TextDim("%s", TR("home.recent.none"));
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
}

// ---------------------------------------------------------------- closing a tab
// Closing a tab removes that lab from the project: it is no longer written to the .sps file. So a tab with
// content asks first ("Close tab" dialog); an untouched one just closes.
static int g_pendingClose = -1;
static bool g_openCloseDlg = false;
static void doCloseTab(int v) {
    auto it = std::find(g_usedLabs.begin(), g_usedLabs.end(), v);
    if (it == g_usedLabs.end()) return;
    int idx = (int)(it - g_usedLabs.begin());
    g_usedLabs.erase(it);
    labResetScreen(v);   // the lab goes back to a blank state; nothing of it stays hidden in memory
    projectTouched();
    if ((int)g_screen == v) {
        // leave the closed tab: go to its right-hand neighbour, else the left one, else Home
        if (g_usedLabs.empty()) g_screen = Screen::Home;
        else g_screen = (Screen)g_usedLabs[std::min(idx, (int)g_usedLabs.size() - 1)];
    }
}
static void requestCloseTab(int v) {
    if (!tabIsOpen(v)) return;
    g_pendingClose = v;
    g_openCloseDlg = true;
}
void shellCloseCurrentTab() { if (tutorialActive()) return; if (g_screen != Screen::Home && g_screen != Screen::Help) requestCloseTab((int)g_screen); }
static void closeTabDialog() {
    float sc = dpiScale;
    if (g_openCloseDlg) { ImGui::OpenPopup("##closetab"); g_openCloseDlg = false; }
    ImVec2 c = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(c, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(490 * sc, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 18 * sc);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24 * sc, 20 * sc));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 12 * sc);
    if (ImGui::BeginPopupModal("##closetab", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize)) {
        const char* nm = "";
        for (auto& t : kTools) if ((int)t.s == g_pendingClose) nm = TR(t.key);
        ImGui::PushFont(fonts.big);
        ImGui::TextUnformatted(lang::Tf("tab.close.title", {nm}).c_str());
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(1, 6 * sc));
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 442 * sc);
        ImGui::TextUnformatted(TR("tab.close.text"));
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(1, 12 * sc));
        float w = ImGui::GetContentRegionAvail().x, bh = 38 * sc;
        ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(215, 55, 50, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(235, 80, 72, 255));
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
        if (ImGui::Button(TR("tab.close.yes"), ImVec2((w - 10 * sc) * 0.5f, bh))) { doCloseTab(g_pendingClose); g_pendingClose = -1; ImGui::CloseCurrentPopup(); }
        ImGui::PopStyleColor(3);
        ImGui::SameLine(0, 10 * sc);
        if (ImGui::Button(TR("exit.cancel"), ImVec2(-FLT_MIN, bh)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { g_pendingClose = -1; ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(3);
}

// ---------------------------------------------------------------- top bar
static void topBar(GLFWwindow* w) {
    float s = dpiScale;
    float h = 56 * s;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    float totalW = ImGui::GetContentRegionAvail().x;
    dl->AddRectFilledMultiColor(p0, ImVec2(p0.x + totalW, p0.y + h), IM_COL32(255, 255, 255, 215), IM_COL32(255, 255, 255, 215), IM_COL32(250, 252, 255, 185), IM_COL32(250, 252, 255, 185));
    dl->AddLine(ImVec2(p0.x, p0.y + h), ImVec2(p0.x + totalW, p0.y + h), col::border);
    g_pills.clear();
    dl->ChannelsSplit(2);
    dl->ChannelsSetCurrent(1);

    float ph = 38 * s;
    ImGui::SetCursorScreenPos(ImVec2(p0.x + 12 * s, p0.y + (h - ph) * 0.5f));
    // logo + name (click = home)
    {
        ImVec2 lp = ImGui::GetCursorScreenPos();
        float ls = 34 * s;
        if (ImGui::InvisibleButton("##logo", ImVec2(ls + 4 * s, ph))) g_screen = Screen::Home;
        ImVec2 c(lp.x + ls * 0.5f, lp.y + ph * 0.5f);
        dl->AddRectFilled(ImVec2(c.x - ls * 0.5f, c.y - ls * 0.5f), ImVec2(c.x + ls * 0.5f, c.y + ls * 0.5f), IM_COL32(14, 24, 52, 255), ls * 0.24f);
        for (int k = 0; k < 3; k++) dl->AddEllipse(c, ImVec2(ls * 0.38f, ls * 0.15f), IM_COL32(70, 150, 255, 255), k * 3.14159f / 3, 28, 1.6f * s);
        dl->AddCircleFilled(c, ls * 0.07f, IM_COL32(255, 205, 60, 255));
        ImGui::SameLine(0, 6 * s);
    }
    bool narrow = totalW < 1500 * s;
    if (!narrow) {
        ImVec2 tp = ImGui::GetCursorScreenPos();
        ImFont* f = fonts.title;
        dl->AddText(f, f->FontSize, ImVec2(tp.x, tp.y + (ph - f->FontSize) * 0.5f), col::text, TR("app.name"));
        ImGui::Dummy(ImVec2(f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, TR("app.name")).x + 14 * s, ph));
        ImGui::SameLine(0, 4 * s);
    }
    ImVec2 fileMin, fileMax;
    if (pill("##file", Icon::Folder, TR("File"), 0x0A84FF, ImGui::IsPopupOpen("##filemenu"), !narrow, ph)) g_openFileMenu = true;
    fileMin = ImGui::GetItemRectMin(); fileMax = ImGui::GetItemRectMax();
    ImVec2 editMin, editMax;
    if (pill("##edit", Icon::Undo, TR("Edit"), 0x5E5CE6, ImGui::IsPopupOpen("##editmenu"), !narrow, ph)) g_openEditMenu = true;
    editMin = ImGui::GetItemRectMin(); editMax = ImGui::GetItemRectMax();
    if (pill("##home", Icon::Home, TR("nav.home"), 0x6E6E73, g_screen == Screen::Home, !narrow, ph)) g_screen = Screen::Home;
    // Open tabs, in the user's order. A tool that is on screen is always a tab. Each tab has an x to
    // close it and can be dragged left/right to reorder, like browser tabs; closed tools live behind "+".
    usedLabsMark(g_screen);
    std::vector<const ToolInfo*> hidden;
    for (auto& t : kTools) if (!tabIsOpen((int)t.s)) hidden.push_back(&t);
    auto toolOf = [&](int v) -> const ToolInfo* { for (auto& t : kTools) if (t.s == (Screen)v) return &t; return nullptr; };
    // estimate whether labels fit
    float need = 0;
    for (int v : g_usedLabs) if (auto* t = toolOf(v)) need += ph * 0.5f + 44 * s + fonts.bold->CalcTextSizeA(fonts.bold->FontSize, FLT_MAX, 0, TR(t->key)).x + 22 * s;
    float used = ImGui::GetCursorScreenPos().x - p0.x;
    bool labels = used + need + 260 * s < totalW;

    // ---- tabs: slide like browser tabs. The dragged tab follows the cursor, the others glide into their slots.
    static int dragTab = -1;                       // tool id being dragged, -1 = none
    static float grabDx = 0;                       // cursor offset inside the dragged tab
    static std::map<int, float> slideX;            // displayed left edge of each tab
    int closeTab = -1;
    float dtT = std::min(0.05f, ImGui::GetIO().DeltaTime);
    ImVec2 strip = ImGui::GetCursorScreenPos();
    float gapT = 2 * s;
    // widths exactly as pill() computes them
    auto tabW = [&](const ToolInfo* t, bool showLabel) {
        ImFont* f = fonts.bold;
        float tw = showLabel ? f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, TR(t->key)).x : 0;
        return ph * 0.5f + 20 * s + (showLabel ? tw + 20 * s : 0) + 24 * s;
    };
    std::vector<int> order = g_usedLabs;
    std::vector<float> wv(order.size()), lx(order.size());
    float cur = strip.x;
    for (size_t i = 0; i < order.size(); i++) {
        const ToolInfo* t = toolOf(order[i]);
        wv[i] = t ? tabW(t, labels || g_screen == t->s) : 0;
        lx[i] = cur;
        cur += wv[i] + gapT;
    }
    float endX = cur;
    // reorder while dragging: the tab takes the slot its centre is over
    if (dragTab >= 0) {
        size_t di = std::find(order.begin(), order.end(), dragTab) - order.begin();
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || di >= order.size()) dragTab = -1;
        else {
            // the tab swaps as soon as its leading edge passes the middle of a neighbour
            float dl_ = ImGui::GetIO().MousePos.x - grabDx, dr_ = dl_ + wv[di];
            size_t to = di;
            for (size_t i = di + 1; i < order.size(); i++) { if (dr_ > lx[i] + wv[i] * 0.5f) to = i; else break; }
            for (size_t i = di; i-- > 0;) { if (dl_ < lx[i] + wv[i] * 0.5f) to = i; else break; }
            if (to != di) {
                int val = order[di];
                order.erase(order.begin() + di);
                order.insert(order.begin() + to, val);
                g_usedLabs = order;
                projectTouched();
                // recompute slots for the new order
                cur = strip.x;
                for (size_t i = 0; i < order.size(); i++) {
                    const ToolInfo* t = toolOf(order[i]);
                    wv[i] = t ? tabW(t, labels || g_screen == t->s) : 0;
                    lx[i] = cur;
                    cur += wv[i] + gapT;
                }
            }
        }
    }
    // draw: the dragged tab last, so it floats above the others
    std::vector<size_t> drawOrder;
    for (size_t i = 0; i < order.size(); i++) if (order[i] != dragTab) drawOrder.push_back(i);
    for (size_t i = 0; i < order.size(); i++) if (order[i] == dragTab) drawOrder.push_back(i);
    for (size_t i : drawOrder) {
        int v = order[i];
        const ToolInfo* t = toolOf(v);
        if (!t) continue;
        float target = lx[i];
        if (v == dragTab) target = std::clamp(ImGui::GetIO().MousePos.x - grabDx, strip.x, std::max(strip.x, endX - gapT - wv[i]));
        auto it = slideX.find(v);
        if (it == slideX.end()) it = slideX.emplace(v, target).first;
        // the grabbed tab trails the cursor a little (loose, not glued); the others glide quickly into their slots
        if (v == dragTab) it->second += (target - it->second) * std::min(1.0f, dtT * 26.0f);
        else it->second += (target - it->second) * std::min(1.0f, dtT * 28.0f);
        ImGui::SetCursorScreenPos(ImVec2(std::round(it->second), strip.y));
        bool act = g_screen == t->s;
        bool closed = false;
        bool clicked = pill(t->key, t->icon, TR(t->key), t->rgb, act, labels || act, ph, &closed);
        ImVec2 r0 = ImGui::GetItemRectMin();
        if (ImGui::IsItemActive() && dragTab < 0) grabDx = ImGui::GetIO().MousePos.x - r0.x;   // remember where the tab was grabbed
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 3 * s) && !closed) dragTab = v;
        if (clicked && dragTab != v) setScreen(t->s);   // a drag that ends on the tab is not a click
        if (closed) closeTab = v;
    }
    if (dragTab >= 0) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    // the "+" button and everything after it sit right behind the last tab
    ImGui::SetCursorScreenPos(ImVec2(endX, strip.y));
    if (closeTab >= 0) requestCloseTab(closeTab);
    hidden.clear();
    for (auto& t : kTools) if (!tabIsOpen((int)t.s)) hidden.push_back(&t);
    ImVec2 addMin, addMax;
    bool openAddMenu = false;
    if (!hidden.empty()) {
        if (pill("##addlab", Icon::Plus, TR("nav.addlab"), 0x6E6E73, ImGui::IsPopupOpen("##addlabmenu"), false, ph)) openAddMenu = true;
        addMin = ImGui::GetItemRectMin(); addMax = ImGui::GetItemRectMax();
    }

    // liquid-glass lens that glides (spring, with overshoot and stretch) to the hovered tab
    {
        struct L { float x0 = 0, x1 = 0, y0 = 0, y1 = 0, vx0 = 0, vx1 = 0, vy0 = 0, vy1 = 0, alpha = 0; bool init = false; };
        static L lens;
        const PillRect* tgt = nullptr;
        for (auto& r : g_pills) if (r.hov) tgt = &r;
        float dt = std::min(0.05f, ImGui::GetIO().DeltaTime);
        if (tgt) {
            if (!lens.init) { lens.x0 = tgt->a.x; lens.x1 = tgt->b.x; lens.y0 = tgt->a.y; lens.y1 = tgt->b.y; lens.init = true; }
            auto spring = [&](float& x, float& v, float target) {
                const float k = 380.0f, c = 2.0f * std::sqrt(k) * 0.55f;
                v += ((target - x) * k - v * c) * dt;
                x += v * dt;
            };
            spring(lens.x0, lens.vx0, tgt->a.x); spring(lens.x1, lens.vx1, tgt->b.x);
            spring(lens.y0, lens.vy0, tgt->a.y); spring(lens.y1, lens.vy1, tgt->b.y);
        }
        lens.alpha += ((tgt ? 1.0f : 0.0f) - lens.alpha) * std::min(1.0f, dt * 12.0f);
        if (lens.alpha > 0.02f && lens.init) {
            float stretch = std::min(10.0f * s, (std::fabs(lens.vx0) + std::fabs(lens.vx1)) * 0.012f);
            ImVec2 a(lens.x0 - stretch - 2 * s, lens.y0 - 2 * s), b(lens.x1 + stretch + 2 * s, lens.y1 + 2 * s);
            float rr = (b.y - a.y) * 0.5f;
            dl->ChannelsSetCurrent(0);
            drawGlass(dl, a, b, rr, IM_COL32(120, 170, 255, 255), 1.0f, 0.0f, lens.alpha, true);
            // refraction fringe + specular streak
            dl->AddRect(ImVec2(a.x - 1.2f * s, a.y), ImVec2(b.x - 1.2f * s, b.y), IM_COL32(60, 200, 255, (int)(90 * lens.alpha)), rr, 0, 1.4f * s);
            dl->AddRect(ImVec2(a.x + 1.2f * s, a.y), ImVec2(b.x + 1.2f * s, b.y), IM_COL32(255, 90, 200, (int)(80 * lens.alpha)), rr, 0, 1.4f * s);
            dl->AddRect(a, b, IM_COL32(255, 255, 255, (int)(230 * lens.alpha)), rr, 0, 1.6f * s);
            dl->AddRectFilled(ImVec2(a.x + rr * 0.8f, a.y + 3 * s), ImVec2(b.x - rr * 0.8f, a.y + 3 * s + 4 * s), IM_COL32(255, 255, 255, (int)(150 * lens.alpha)), 3 * s);
        }
    }
    dl->ChannelsMerge();
    fileMenuPopup(fileMin, fileMax);
    editMenuPopup(editMin, editMax);
    if (!hidden.empty()) {
        if (openAddMenu) ImGui::OpenPopup("##addlabmenu");
        ImGui::SetNextWindowPos(ImVec2(addMin.x, addMax.y + 8 * s));
        ImGui::SetNextWindowSize(ImVec2(260 * s, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 20 * s);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * s, 14 * s));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4 * s));
        ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(252, 253, 255, 255));
        ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(200, 210, 230, 200));
        if (ImGui::BeginPopup("##addlabmenu", ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
            float w = ImGui::GetContentRegionAvail().x, rh = 42 * s;
            ImGui::PushFont(fonts.title);
            ImGui::TextUnformatted(TR("nav.addlab"));
            ImGui::PopFont();
            ImGui::Dummy(ImVec2(1, 6 * s));
            for (auto* t : hidden) {
                if (menuRow(t->key, t->icon, t->rgb, TR(t->key), "", w, rh, true)) { ImGui::CloseCurrentPopup(); setScreen(t->s); }
            }
            ImGui::EndPopup();
        }
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(3);
    }

    // right cluster
    float bs = 38 * s;
    bool hasTut = tutorialHas(g_screen);
    float rightW = bs * (4 + (hasTut ? 1 : 0)) + (g_screen == Screen::Sandbox ? bs * 2 + 10 * s : 0) + 24 * s;
    ImGui::SetCursorScreenPos(ImVec2(p0.x + totalW - rightW - 8 * s, p0.y + (h - bs) * 0.5f));
    if (g_screen == Screen::Sandbox) {
        ImGui::BeginDisabled(!sandboxCanUndo());
        if (IconButton("##undo", Icon::Undo, bs, col::text, IM_COL32(0, 0, 0, 20), TR("menu.undo"))) sandboxUndo();
        ImGui::EndDisabled();
        ImGui::SameLine(0, 0);
        ImGui::BeginDisabled(!sandboxCanRedo());
        if (IconButton("##redo", Icon::Redo, bs, col::text, IM_COL32(0, 0, 0, 20), TR("menu.redo"))) sandboxRedo();
        ImGui::EndDisabled();
        ImGui::SameLine(0, 10 * s);
    }
    if (hasTut) {
        if (IconButton("##tut", Icon::Book, bs, col::text, IM_COL32(0, 0, 0, 20), TR("tut.button"), tutorialActive())) { if (tutorialActive()) tutorialStop(); else tutorialStart(g_screen); }
        ImGui::SameLine(0, 0);
    }
    if (IconButton("##help", Icon::Help, bs, col::text, IM_COL32(0, 0, 0, 20), TR("menu.help"), g_screen == Screen::Help)) g_screen = Screen::Help;
    ImGui::SameLine(0, 0);
    if (IconButton("##set", Icon::Gear, bs, col::text, IM_COL32(0, 0, 0, 20), TR("menu.settings"))) g_openSettings = true;
    ImGui::SameLine(0, 0);
    if (IconButton("##min", Icon::Minimize, bs, col::text, IM_COL32(0, 0, 0, 20), TR("menu.minimize"))) glfwIconifyWindow(w);
    ImGui::SameLine(0, 0);
    if (IconButton("##close", Icon::Close, bs, IM_COL32(215, 55, 50, 255), IM_COL32(255, 69, 58, 40), TR("menu.close"))) shellRequestClose();
    ImGui::SetCursorScreenPos(ImVec2(p0.x, p0.y + h + 2));
}

// ---------------------------------------------------------------- home screen
static void homeScreen() {
    float s = dpiScale;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
    ImGui::BeginChild("##home", ImVec2(0, 0), false);
    ImGui::PopStyleColor();
    float avail = ImGui::GetContentRegionAvail().x;
    float colW = std::min(avail - 40 * s, 1180.0f * s);
    float x0 = (avail - colW) * 0.5f;
    ImGui::SetCursorPosX(x0);
    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(colW, 18 * s));

    if (g_recoverOffered) {
        ImVec2 p = ImGui::GetCursorScreenPos();
        float bh = 78 * s;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p, ImVec2(p.x + colW, p.y + bh), IM_COL32(255, 244, 214, 255), 16 * s);
        dl->AddRect(p, ImVec2(p.x + colW, p.y + bh), IM_COL32(255, 190, 60, 255), 16 * s, 0, 1.5f);
        dl->AddText(fonts.bold, fonts.bold->FontSize, ImVec2(p.x + 20 * s, p.y + 14 * s), col::text, TR("home.recover.title"));
        dl->AddText(fonts.regular, fonts.regular->FontSize, ImVec2(p.x + 20 * s, p.y + 40 * s), col::textDim, lang::Tf("home.recover.text", {g_recoverName}).c_str());
        ImGui::SetCursorScreenPos(ImVec2(p.x + colW - 260 * s, p.y + 20 * s));
        ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(10, 132, 255, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(40, 150, 255, 255));
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
        if (ImGui::Button(TR("home.recover"), ImVec2(120 * s, 38 * s))) {
            int rsc = 1; std::string rpath;
            if (projectRecover(recoveryFile(), rsc, rpath)) {
                if (rsc <= 0 || rsc > 11) rsc = (int)Screen::Sandbox;
                setScreen((Screen)rsc);
            }
            g_recoverOffered = false;
        }
        ImGui::PopStyleColor(3);
        ImGui::SameLine();
        if (ImGui::Button(TR("home.discard"), ImVec2(110 * s, 38 * s))) { clearRecovery(); g_recoverOffered = false; }
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + bh + 14 * s));
    }

    ImGui::PushFont(fonts.big);
    ImGui::TextUnformatted(TR("home.title"));
    ImGui::PopFont();
    {   // version tag next to the heading (drawn directly so it does not change the layout)
        ImVec2 hmax = ImGui::GetItemRectMax(), hmin = ImGui::GetItemRectMin();
        char vb[24];
        std::snprintf(vb, sizeof vb, "v%s", kAppVersion);
        ImGui::GetWindowDrawList()->AddText(fonts.bold, fonts.bold->FontSize, ImVec2(hmax.x + 12 * s, hmin.y + 12 * s), col::accent, vb);
    }
    ImGui::Dummy(ImVec2(1, 8 * s));

    // primary actions
    float gap = 14 * s;
    float bigH = 96 * s;
    if (tile("##new", ImVec2((colW - gap) * 0.6f, bigH), Icon::Plus, 0x0A84FF, TR("home.new"), TR("tool.sandbox.desc"), true)) { sandboxNew(0); projectForgetPath(); usedLabsClear(); setScreen(Screen::Sandbox); }
    ImGui::SameLine(0, gap);
    if (tile("##open", ImVec2((colW - gap) * 0.4f, bigH), Icon::Folder, 0xFF9F0A, TR("home.open"), ".sps")) {
        projectOpenDialog();
    }

    ImGui::Dummy(ImVec2(1, 14 * s));
    ImGui::PushFont(fonts.bold);
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(col::textDim), "%s", TR("home.templates"));
    ImGui::PopFont();
    {
        const auto& T = sandboxTemplates();
        int perRow = std::max(2, (int)((colW + gap) / (170 * s + gap)));
        float tw = (colW - gap * (perRow - 1)) / perRow;
        for (size_t i = 1; i < T.size(); i++) {
            char key[48], dkey[52];
            std::snprintf(key, sizeof key, "tpl.%s", T[i].key);
            std::snprintf(dkey, sizeof dkey, "tpl.%s.desc", T[i].key);
            if (tile((std::string("##t") + T[i].key).c_str(), ImVec2(tw, 92 * s), (Icon)T[i].icon, T[i].color, TR(key), TR(dkey))) { sandboxNew((int)i); projectForgetPath(); usedLabsClear(); setScreen(Screen::Sandbox); }
            if ((int)(i % perRow) != perRow - 1 && i + 1 < T.size()) ImGui::SameLine(0, gap);
            else if (i + 1 >= T.size()) {}
        }
    }
    ImGui::Dummy(ImVec2(1, 10 * s));
    ImGui::PushFont(fonts.bold);
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(col::textDim), "%s", TR("home.labs"));
    ImGui::PopFont();
    {
        int perRow = std::max(1, (int)((colW + gap) / (330 * s + gap)));
        float tw = (colW - gap * (perRow - 1)) / perRow;
        int i = 0;
        for (auto& t : kTools) {
            if (t.s == Screen::Sandbox) continue;
            std::string dk = std::string(t.key) + ".desc";
            if (tile(t.key, ImVec2(tw, 84 * s), t.icon, t.rgb, TR(t.key), TR(dk.c_str()))) setScreen(t.s);
            i++;
            if (i % perRow) ImGui::SameLine(0, gap);
        }
    }
    ImGui::Dummy(ImVec2(1, 10 * s));
    ImGui::PushFont(fonts.bold);
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(col::textDim), "%s", TR("home.recent"));
    ImGui::PopFont();
    {
        bool any = false;
        auto rec = g_set.recent;
        for (auto& r : rec) {
            if (!plat::fileExists(r)) continue;
            any = true;
            if (tile((std::string("##r") + r).c_str(), ImVec2(colW, 56 * s), Icon::Blank, 0x8E8E93, plat::baseName(r).c_str(), plat::dirName(r).c_str())) shellOpenPath(r);
        }
        if (!any) TextDim("%s", TR("home.recent.none"));
    }
    ImGui::Dummy(ImVec2(1, 30 * s));
    ImGui::EndGroup();
    ImGui::EndChild();
}

// ---------------------------------------------------------------- dialogs
static void settingsDialog() {
    float s = dpiScale;
    if (g_openSettings) { ImGui::OpenPopup("##settings"); g_openSettings = false; }
    ImVec2 c = ImGui::GetMainViewport()->GetCenter();
    ImVec2 disp = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(c, ImGuiCond_Always, ImVec2(0.5f, 0.5f));   // always centred, also right after the interface size changed
    ImGui::SetNextWindowSize(ImVec2(std::min(560 * s, disp.x - 30), 0));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(disp.x - 30, disp.y - 30));   // never bigger than the window: scrolls instead
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 18 * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24 * s, 20 * s));
    if (ImGui::BeginPopupModal("##settings", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushFont(fonts.title);
        ImGui::TextUnformatted(TR("set.title"));
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(1, 8 * s));

        // four coloured section tabs instead of one long scrolling wall of controls
        struct Tab { Icon ic; unsigned col; const char* key; };
        static const Tab tabs[] = {
            {Icon::Gear, 0x6E6E73, "set.tab.general"}, {Icon::Info, 0x0A84FF, "set.tab.display"},
            {Icon::Grapher, 0x30B94D, "set.tab.graphics"}, {Icon::Sandbox, 0xFF9F0A, "set.tab.sim"}};
        static int tab = 0;
        float tw = (ImGui::GetContentRegionAvail().x - 3 * 8 * s) / 4;
        ImDrawList* dl2 = ImGui::GetWindowDrawList();
        ImVec2 rowStart = ImGui::GetCursorScreenPos();
        ImVec2 tabPos[4];
        bool tabHov[4] = {};
        int clickedIdx = -1;
        // pass 1: hit-test every tab first, so a click this frame updates `tab` before anything is drawn
        // (drawing the highlight from the pre-click value would lag the actual switch by one frame)
        for (int i = 0; i < 4; i++) {
            ImVec2 p = ImVec2(rowStart.x + i * (tw + 8 * s), rowStart.y);
            ImGui::SetCursorScreenPos(p);
            ImGui::PushID(i);
            if (ImGui::InvisibleButton("##tabbtn", ImVec2(tw, 52 * s))) clickedIdx = i;
            tabHov[i] = ImGui::IsItemHovered();
            ImGui::PopID();
            tabPos[i] = p;
        }
        if (clickedIdx >= 0) tab = clickedIdx;
        ImGui::SetCursorScreenPos(ImVec2(rowStart.x, rowStart.y + 52 * s));
        // pass 2: draw, now that `tab` reflects this frame's click
        for (int i = 0; i < 4; i++) {
            ImVec2 p = tabPos[i];
            bool act = tab == i;
            ImU32 c32 = IM_COL32((tabs[i].col >> 16) & 255, (tabs[i].col >> 8) & 255, tabs[i].col & 255, 255);
            if (act) dl2->AddRectFilled(p, ImVec2(p.x + tw, p.y + 52 * s), IM_COL32((tabs[i].col >> 16) & 255, (tabs[i].col >> 8) & 255, tabs[i].col & 255, 36), 12 * s);
            else if (tabHov[i]) dl2->AddRectFilled(p, ImVec2(p.x + tw, p.y + 52 * s), IM_COL32(0, 0, 0, 12), 12 * s);
            drawIcon(dl2, tabs[i].ic, ImVec2(p.x + tw * 0.5f, p.y + 19 * s), 20 * s, act ? c32 : col::textDim);
            ImVec2 tsz = fonts.small->CalcTextSizeA(fonts.small->FontSize, FLT_MAX, 0, TR(tabs[i].key));
            dl2->AddText(fonts.small, fonts.small->FontSize, ImVec2(p.x + (tw - tsz.x) * 0.5f, p.y + 36 * s), act ? c32 : col::textDim, TR(tabs[i].key));
        }
        ImGui::Dummy(ImVec2(1, 10 * s));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(1, 8 * s));

        if (tab == 0) {   // General: language, window mode, autosave / confirm exit
            ImGui::TextUnformatted(TR("set.language"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            // the Chinese glyphs are only loaded while Chinese is active, so other languages show the ASCII name
            auto langName = [](int i) -> const char* { return (i == lang::ZH && lang::current() == lang::ZH) ? "\xE4\xB8\xAD\xE6\x96\x87 (\xE7\xAE\x80\xE4\xBD\x93)" : lang::info(i).nativeName; };
            if (ImGui::BeginCombo("##lang", langName(g_set.language))) {
                for (int i = 0; i < lang::COUNT; i++)
                    if (ImGui::Selectable(langName(i), i == g_set.language)) {
                        g_set.language = i;
                        lang::set(i);
                        saveSettings();
                    }
                ImGui::EndCombo();
            }
            ImGui::Dummy(ImVec2(1, 10 * s));
            ImGui::TextUnformatted(TR("set.window"));
            bool changed = false;
            if (ImGui::RadioButton(TR("set.borderless"), !g_set.windowed)) { g_set.windowed = false; changed = true; }
            if (ImGui::RadioButton(TR("set.windowed"), g_set.windowed)) { g_set.windowed = true; changed = true; }
            if (changed) { applyWindowMode(g_win, g_set.windowed); saveSettings(); }
            ImGui::Dummy(ImVec2(1, 10 * s));
            if (ImGui::Checkbox(TR("set.autosave"), &g_set.autosave)) saveSettings();
            if (ImGui::Checkbox(TR("set.confirmExit"), &g_set.confirmExit)) saveSettings();
        } else if (tab == 1) {   // Display: DPI, sharp text, UI scale
            ImGui::TextUnformatted(TR("set.dpi"));
            static const int dv[6] = {0, 100, 125, 150, 175, 200};
            const char* dn[6] = {"auto", "100 %", "125 %", "150 %", "175 %", "200 %"};
            int di = 0;
            for (int i = 0; i < 6; i++) if (dv[i] == g_set.dpiPercent) di = i;
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::BeginCombo("##dpi", di == 0 ? TR("set.dpi.auto") : dn[di])) {
                for (int i = 0; i < 6; i++) if (ImGui::Selectable(i == 0 ? TR("set.dpi.auto") : dn[i], i == di)) { g_set.dpiPercent = dv[i]; saveSettings(); requestRescale(); }
                ImGui::EndCombo();
            }
            if (ImGui::Checkbox(TR("set.sharp"), &g_set.sharpText)) { saveSettings(); requestRescale(); }
            ImGui::PushStyleColor(ImGuiCol_Text, col::textDim); ImGui::TextWrapped("%s", TR("set.dpinote")); ImGui::PopStyleColor();
            ImGui::Dummy(ImVec2(1, 10 * s));
            ImGui::TextUnformatted(TR("set.uiscale"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::SliderFloat("##uis", &g_set.uiScale, 0.8f, 1.6f, "%.2f");
            if (ImGui::IsItemDeactivatedAfterEdit()) { saveSettings(); requestRescale(); }
        } else if (tab == 2) {   // Graphics: MSAA, font quality, smooth shapes, shape detail
            static const int msaaV[4] = {0, 2, 4, 8};
            int mi = 2;
            for (int i = 0; i < 4; i++) if (msaaV[i] == g_set.msaa) mi = i;
            const char* ml[4] = {"off", "2x", "4x", "8x"};
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::BeginCombo("##msaa", (std::string(TR("set.msaa")) + ": " + ml[mi]).c_str())) {
                for (int i = 0; i < 4; i++) if (ImGui::Selectable(ml[i], i == mi)) { g_set.msaa = msaaV[i]; saveSettings(); }
                ImGui::EndCombo();
            }
            const char* fl[3] = {"1 (fast)", "2", "3 (sharpest)"};
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::BeginDisabled(g_set.sharpText);   // sharp text uses pixel-aligned glyphs without oversampling
            if (ImGui::BeginCombo("##fq", (std::string(TR("set.fontq")) + ": " + fl[g_set.fontQuality - 1]).c_str())) {
                for (int i = 0; i < 3; i++) if (ImGui::Selectable(fl[i], i + 1 == g_set.fontQuality)) { g_set.fontQuality = i + 1; saveSettings(); requestRescale(); }
                ImGui::EndCombo();
            }
            ImGui::EndDisabled();
            if (ImGui::Checkbox(TR("set.smooth"), &g_set.smoothShapes)) { applyQualitySettings(); saveSettings(); }
            const char* dl[3] = {"low", "normal", "high"};
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::BeginCombo("##sd", (std::string(TR("set.detail")) + ": " + TR(dl[g_set.shapeDetail])).c_str())) {
                for (int i = 0; i < 3; i++) if (ImGui::Selectable(TR(dl[i]), i == g_set.shapeDetail)) { g_set.shapeDetail = i; applyQualitySettings(); saveSettings(); }
                ImGui::EndCombo();
            }
            ImGui::Dummy(ImVec2(1, 6 * s));
            ImGui::PushStyleColor(ImGuiCol_Text, col::textDim); ImGui::TextWrapped("%s", TR("set.gfxnote")); ImGui::PopStyleColor();
        } else {   // Simulation: solver precision, fragment limits
            const char* pl[3] = {"fast", "normal", "precise"};
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::BeginCombo("##sp", (std::string(TR("set.precision")) + ": " + TR(pl[g_set.simPrecision])).c_str())) {
                for (int i = 0; i < 3; i++) if (ImGui::Selectable(TR(pl[i]), i == g_set.simPrecision)) { g_set.simPrecision = i; applyQualitySettings(); saveSettings(); }
                ImGui::EndCombo();
            }
            ImGui::TextUnformatted(TR("set.maxfrag"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::SliderInt("##mf", &g_set.maxFragments, 0, 2000, g_set.maxFragments == 0 ? TR("set.unlimited") : "%d");
            if (ImGui::IsItemDeactivatedAfterEdit()) { applyQualitySettings(); saveSettings(); }
            if (ImGui::Checkbox(TR("set.fragcollide"), &g_set.fragCollide)) { applyQualitySettings(); saveSettings(); }
            if (ImGui::Checkbox(TR("set.ccdall"), &g_set.ccdAll)) { applyQualitySettings(); saveSettings(); }
            ImGui::Dummy(ImVec2(1, 6 * s));
            ImGui::PushStyleColor(ImGuiCol_Text, col::textDim); ImGui::TextWrapped("%s", TR("set.simnote")); ImGui::PopStyleColor();
        }

        ImGui::Dummy(ImVec2(1, 12 * s));
        if (ImGui::Button(TR("set.done"), ImVec2(-FLT_MIN, 40 * s)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

static void exitDialog() {
    float s = dpiScale;
    if (g_openExit) { ImGui::OpenPopup("##exit"); g_openExit = false; }
    ImVec2 c = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(c, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(520 * s, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 18 * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24 * s, 20 * s));
    if (ImGui::BeginPopupModal("##exit", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize)) {
        bool dirty = projectDirty();
        ImGui::PushFont(fonts.title);
        ImGui::TextUnformatted(TR("exit.title"));
        ImGui::PopFont();
        ImGui::Spacing();
        if (dirty) ImGui::TextWrapped("%s", lang::Tf("exit.unsaved", {projectName()}).c_str());
        else TextDim("%s", TR("exit.clean"));
        ImGui::Spacing();
        ImGui::Spacing();
        float w = ImGui::GetContentRegionAvail().x;
        float bh = 42 * s;
        if (dirty) {
            ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(10, 132, 255, 255));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(40, 150, 255, 255));
            ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
            if (ImGui::Button(TR("exit.save"), ImVec2(w, bh))) {
                projectSave(false, (int)g_screen, [](bool ok) { if (ok) { clearRecovery(); g_quit = true; } });
            }
            ImGui::PopStyleColor(3);
            ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(215, 55, 50, 255));
            if (ImGui::Button(TR("exit.nosave"), ImVec2(w, bh))) { clearRecovery(); g_quit = true; }
            ImGui::PopStyleColor();
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(215, 55, 50, 255));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(235, 80, 70, 255));
            ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
            if (ImGui::Button(TR("exit.exit"), ImVec2(w, bh)) || ImGui::IsKeyPressed(ImGuiKey_Enter)) { clearRecovery(); g_quit = true; }
            ImGui::PopStyleColor(3);
        }
        if (ImGui::Button(TR("exit.cancel"), ImVec2(w, bh)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

// ---------------------------------------------------------------- autosave (emergency save)
// Every few seconds, while there is unsaved work anywhere (Sandbox or any open lab), the WHOLE project is written to
// the recovery file. After a crash or power cut the Home screen offers to restore it. A normal save or exit removes it.
static void autosaveTick() {
    static int lastCC = -1;
    static double lastCheck = 0, lastWrite = -100;
    static size_t lastHash = 0;
    static bool wrote = false;
    double now = ImGui::GetTime();
    int cc = sandboxChangeCounter();
    bool sbChanged = cc != lastCC;
    lastCC = cc;
    if (!g_set.autosave) return;
    // a sandbox edit is written soon (1 s later, at most every 4 s); lab work is checked every 4 s
    static double sbAt = 0;
    if (sbChanged) sbAt = now;
    bool due = (sbAt > 0 && now - sbAt >= 1.0 && now - lastWrite >= 4.0) || now - lastCheck >= 4.0;
    if (!due) return;
    lastCheck = now;
    if (projectDirty()) {
        auto t0 = std::chrono::steady_clock::now();
        std::string txt = projectRecoveryText((int)g_screen, projectPath());
        if (std::getenv("FIZLAB_TRACE")) std::fprintf(stderr, "autosave: %zu bytes in %.1f ms\n", txt.size(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        size_t h = std::hash<std::string>()(txt);
        if (!wrote || h != lastHash) {
            if (plat::writeFile(recoveryFile(), txt)) { lastHash = h; wrote = true; }
        }
        lastWrite = now;
        sbAt = 0;
    } else if (wrote) {
        clearRecovery();
        wrote = false;
    }
}

// ---------------------------------------------------------------- new simulation (template gallery)
void shellRequestNew() { g_openNew = true; }
static void newDialog() {
    float sc = dpiScale;
    if (g_openNew) { ImGui::OpenPopup("##newsim"); g_openNew = false; }
    ImVec2 c = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(c, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(560 * sc, 0));
    if (ImGui::BeginPopupModal("##newsim", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::PushFont(fonts.big);
        ImGui::TextUnformatted(TR("home.new"));
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(1, 6 * sc));
        const auto& T = sandboxTemplates();
        float gap = 10 * sc, w = ImGui::GetContentRegionAvail().x;
        int perRow = 3;
        float tw = (w - gap * (perRow - 1)) / perRow;
        for (size_t i = 0; i < T.size(); i++) {
            char key[48];
            std::snprintf(key, sizeof key, "tpl.%s", T[i].key);
            const char* title = i == 0 ? TR("home.new") : TR(key);
            if (tile((std::string("##nt") + T[i].key).c_str(), ImVec2(tw, 64 * sc), (Icon)T[i].icon, T[i].color, title, nullptr)) {
                sandboxNew((int)i);
                projectForgetPath();
                usedLabsClear();
                setScreen(Screen::Sandbox);
                ImGui::CloseCurrentPopup();
            }
            if ((int)((i + 1) % perRow) != 0 && i + 1 < T.size()) ImGui::SameLine(0, gap);
        }
        ImGui::Dummy(ImVec2(1, 8 * sc));
        if (ImGui::Button(TR("exit.cancel"), ImVec2(-FLT_MIN, 36 * sc)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

// ---------------------------------------------------------------- shortcuts
static void globalShortcuts() {
    ImGuiIO& io = ImGui::GetIO();
    bool ctrl = io.KeyCtrl;
    if (!ctrl || tutorialActive()) return;   // the tour is modal: no tab/file shortcuts while it runs
    if (ImGui::IsKeyPressed(ImGuiKey_W, false)) shellCloseCurrentTab();
    if (ImGui::IsKeyPressed(ImGuiKey_N, false)) g_openNew = true;
    if (ImGui::IsKeyPressed(ImGuiKey_O, false)) projectOpenDialog();
    if (ImGui::IsKeyPressed(ImGuiKey_S, false)) projectSave(io.KeyShift, (int)g_screen, [](bool ok) { if (ok) clearRecovery(); });
    if (!io.WantTextInput && g_screen == Screen::Sandbox) {
        if (ImGui::IsKeyPressed(ImGuiKey_Z) && !io.KeyShift) sandboxUndo();
        if (ImGui::IsKeyPressed(ImGuiKey_Y) || (ImGui::IsKeyPressed(ImGuiKey_Z) && io.KeyShift)) sandboxRedo();
    }
}

// ---------------------------------------------------------------- frame
void shellFrame(GLFWwindow* w) {
    { static int frameNo = 0; if (++frameNo == 2) labCapturePristine(); }   // fresh state of every lab, for resets (see labio.h)
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##root", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleVar();
    drawBackdrop(ImGui::GetWindowDrawList(), vp->WorkPos, ImVec2(vp->WorkPos.x + vp->WorkSize.x, vp->WorkPos.y + vp->WorkSize.y));
    sandboxEnsureInit();
    topBar(w);
    float pad = 10 * dpiScale;
    ImGui::SetCursorPos(ImVec2(pad, ImGui::GetCursorPosY() + 4));
    static Screen lastScreen = g_screen;
    static float trans = 1.0f;
    if (lastScreen != g_screen) { lastScreen = g_screen; trans = 0.0f; }
    trans = std::min(1.0f, trans + ImGui::GetIO().DeltaTime * 5.0f);
    float ease = 1.0f - (1.0f - trans) * (1.0f - trans) * (1.0f - trans);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.15f + 0.85f * ease);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (1.0f - ease) * 14 * dpiScale);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
    ImGui::BeginChild("##content", ImVec2(ImGui::GetContentRegionAvail().x - pad, ImGui::GetContentRegionAvail().y - pad), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    tutorialMarkContent(ImGui::GetWindowPos(), ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowSize().x, ImGui::GetWindowPos().y + ImGui::GetWindowSize().y));
    ImGui::PopStyleColor();
    switch (g_screen) {
        case Screen::Home: homeScreen(); break;
        case Screen::Sandbox: tabSandbox(); break;
        case Screen::Formulas: tabFormulas(); break;
        case Screen::Solver: tabSolver(); break;
        case Screen::Grapher: tabGrapher(); break;
        case Screen::Vectors: tabVectors(); break;
        case Screen::Optics: tabOptics(); break;
        case Screen::Space: tabSpace(); break;
        case Screen::Quantum: tabQuantum(); break;
        case Screen::Electronics: tabElectronics(); break;
        case Screen::Nuclear: tabNuclear(); break;
        case Screen::Acoustics: tabAcoustics(); break;
        case Screen::Help: tabHelp(); break;
        default: break;
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::End();
    if (g_screen != Screen::Home && g_screen != Screen::Help && g_screen != Screen::Sandbox) {   // a lab is open: any click or key press counts as work to save
        ImGuiIO& io = ImGui::GetIO();
        bool act = io.MouseWheel != 0 && !io.WantTextInput ? true : false;
        for (int b = 0; b < 3; b++) if (ImGui::IsMouseClicked(b) && ImGui::GetMousePos().y > 70 * dpiScale && !tutorialHovered()) act = true;
        if (io.WantTextInput && !io.InputQueueCharacters.empty()) act = true;
        if (act) projectTouched();
    }
    tutorialFrame(g_screen);
    settingsDialog();
    exitDialog();
    closeTabDialog();
    newDialog();
    fileDialogFrame();
    globalShortcuts();
    labToastDraw();
    labSelfTest();
    autosaveTick();
}

}  // namespace ui
