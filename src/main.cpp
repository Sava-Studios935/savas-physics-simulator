#include "gui/app.h"
#include "gui/lang.h"
#include "gui/platform.h"
#include "gui/shell.h"
#include "gui/labio.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl2.h"
#include "imgui_internal.h"
#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>

static GLFWwindow* g_win = nullptr;

// ---- debug aid (FIZLAB_ERRLOG set): report two visible widgets with the same ID in one window, with their labels ----
extern void (*FizIdHook)(ImGuiID, const char*, const char*);
extern void (*FizItemHook)(ImGuiWindow*, ImGuiID, const ImRect&, ImGuiItemFlags);
#include <unordered_map>
#include <unordered_set>
#include <string>
static std::unordered_map<ImGuiID, std::string> g_idLabel;
static std::unordered_map<unsigned long long, std::string> g_seen;
static int g_seenFrame = -1;
static void idHook(ImGuiID id, const char* s, const char* e) { if (s && g_idLabel.size() < 200000) g_idLabel[id] = e ? std::string(s, e) : std::string(s); }
static void itemHook(ImGuiWindow* w, ImGuiID id, const ImRect& bb, ImGuiItemFlags fl) {
    ImGuiContext& g = *ImGui::GetCurrentContext();
    if (!id || (fl & ImGuiItemFlags_AllowDuplicateId) || !w->ClipRect.Overlaps(bb) || w->SkipItems) return;
    if (g.FrameCount != g_seenFrame) { g_seen.clear(); g_seenFrame = g.FrameCount; }
    unsigned long long key = ((unsigned long long)w->ID << 32) | id;
    auto it = g_seen.find(key);
    if (it == g_seen.end()) { g_seen[key] = g_idLabel.count(id) ? g_idLabel[id] : "?"; return; }
    static std::unordered_set<unsigned long long> reported;
    if (!reported.insert(key).second) return;
    if (const char* lf = std::getenv("FIZLAB_ERRLOG"))
        if (FILE* f = std::fopen(lf, "a")) { std::fprintf(f, "ID conflict in window '%s': label '%s' at (%.0f,%.0f)\n", w->Name, it->second.c_str(), bb.Min.x, bb.Min.y); std::fclose(f); }
}


static void onClose(GLFWwindow* w) {
    // Alt+F4 / OS close request: never close immediately - the shell decides (exit dialog).
    glfwSetWindowShouldClose(w, GLFW_FALSE);
    ui::shellRequestClose();
}

// ---- startup splash: animated atom + progress bar, drawn while the program initialises ----
static float g_textT0 = -1;
static void drawSplash(float t, float prog, float alpha, bool withText) {
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    auto A = [&](float a) { return (int)(255.0f * a * alpha); };
    dl->AddRectFilledMultiColor({0, 0}, {W, H}, IM_COL32(250, 250, 255, A(1)), IM_COL32(250, 250, 255, A(1)),
                                IM_COL32(226, 232, 248, A(1)), IM_COL32(226, 232, 248, A(1)));
    const float u = std::min(W, H) / 900.0f;
    const ImVec2 c(W * 0.5f, H * 0.5f - 60 * u);
    const float R = 120 * u, r = 44 * u;
    const ImU32 cols[3] = {IM_COL32(10, 132, 255, 255), IM_COL32(175, 82, 222, 255), IM_COL32(48, 185, 77, 255)};
    // soft glow
    for (int i = 5; i >= 1; i--) dl->AddCircleFilled(c, 34 * u + i * 12 * u, IM_COL32(10, 132, 255, A(0.035f)), 48);
    for (int k = 0; k < 3; k++) {
        float rot = k * 3.14159265f / 3.0f + t * 0.35f;
        float cr = std::cos(rot), sr = std::sin(rot);
        auto pt = [&](float ang) {
            float x = R * std::cos(ang), y = r * std::sin(ang);
            return ImVec2(c.x + x * cr - y * sr, c.y + x * sr + y * cr);
        };
        ImVec2 poly[72];
        for (int i = 0; i < 72; i++) poly[i] = pt(i * 6.2831853f / 72.0f);
        ImU32 oc = (cols[k] & 0x00FFFFFF) | ((ImU32)A(0.35f) << 24);
        dl->AddPolyline(poly, 72, oc, ImDrawFlags_Closed, 2.0f * std::max(u, 0.8f));
        float ang = t * (2.4f + k * 0.5f) + k * 2.1f;
        ImVec2 e = pt(ang);
        for (int i = 1; i <= 8; i++) {  // comet tail
            ImVec2 q = pt(ang - i * 0.11f);
            dl->AddCircleFilled(q, (9 - i) * 0.9f * u, (cols[k] & 0x00FFFFFF) | ((ImU32)A(0.30f * (1 - i / 9.0f)) << 24), 12);
        }
        dl->AddCircleFilled(e, 8 * u, (cols[k] & 0x00FFFFFF) | ((ImU32)A(1) << 24), 20);
    }
    float pulse = 1.0f + 0.07f * std::sin(t * 5.0f);
    dl->AddCircleFilled(c, 22 * u * pulse, IM_COL32(255, 159, 10, A(1)), 32);
    dl->AddCircleFilled({c.x - 6 * u, c.y - 7 * u}, 7 * u, IM_COL32(255, 255, 255, A(0.55f)), 16);
    // title (only once the real fonts are loaded: the built-in bitmap font looks coarse when scaled up)
    float fs0 = 44 * std::max(u, 0.8f);
    float ta = 0;
    if (withText) { if (g_textT0 < 0) g_textT0 = t; ta = std::min(1.0f, (t - g_textT0) / 0.5f); }
    float baked = fs0;
    ImFont* f = withText ? ui::texFont(fs0, &baked) : ImGui::GetFont();
    float fs = withText ? baked : fs0;
    const char* title = "Sava's Physics Simulator";
    ImVec2 ts = f->CalcTextSizeA(fs, 1e9f, 0, title);
    float ty = c.y + R + 50 * u;
    if (withText) {
        char ver[16];
        std::snprintf(ver, sizeof ver, "v%s", ui::kAppVersion);
        float vb = 0;
        ImFont* fv = ui::texFont(18 * std::max(u, 0.9f), &vb);
        ImVec2 vs = fv->CalcTextSizeA(vb, 1e9f, 0, ver);
        float totalW = ts.x + 12 * u + vs.x, x0 = c.x - totalW / 2;
        dl->AddText(f, fs, {x0, ty}, IM_COL32(28, 28, 36, A(ta)), title);
        dl->AddText(fv, vb, {x0 + ts.x + 12 * u, ty + fs - vb - 4 * u}, IM_COL32(10, 132, 255, A(ta)), ver);
    }
    // progress bar
    float bw = 320 * std::max(u, 0.8f), bh = 6 * std::max(u, 0.8f);
    float by = ty + fs0 + 34 * u;
    dl->AddRectFilled({c.x - bw / 2, by}, {c.x + bw / 2, by + bh}, IM_COL32(0, 0, 0, A(0.10f)), bh);
    float pw = bw * std::min(1.0f, std::max(0.02f, prog));
    dl->AddRectFilled({c.x - bw / 2, by}, {c.x - bw / 2 + pw, by + bh}, IM_COL32(10, 132, 255, A(1)), bh);
    float sh = std::fmod(t * 0.9f, 1.4f) - 0.2f;  // moving highlight
    float hx = c.x - bw / 2 + bw * sh;
    if (hx > c.x - bw / 2 && hx < c.x - bw / 2 + pw)
        dl->AddRectFilled({hx - 14, by}, {std::min(hx + 14, c.x - bw / 2 + pw), by + bh}, IM_COL32(255, 255, 255, A(0.45f)), bh);
    if (withText) {
        const char* tag = lang::T("splash.tag");
        float b2 = 0;
        ImFont* f2 = ui::texFont(18 * std::max(u, 0.9f), &b2);
        ImVec2 s2 = f2->CalcTextSizeA(b2, 1e9f, 0, tag);
        dl->AddText(f2, b2, {c.x - s2.x / 2, by + bh + 18 * u}, IM_COL32(90, 90, 110, A(ta)), tag);
    }
}

static void splashFrame(float t, float prog, bool withText) {
    glfwPollEvents();
    if (withText) ui::syncFonts();
    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    drawSplash(t, prog, 1.0f, withText);
    ImGui::Render();
    int fw, fh;
    glfwGetFramebufferSize(g_win, &fw, &fh);
    glViewport(0, 0, fw, fh);
    glClearColor(0.98f, 0.98f, 1.0f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(g_win);
}

#ifndef _WIN32
// The icon pixels, embedded by CMake as raw RGBA (see gen/icon_<n>.inc).
namespace {
const unsigned char kIcon32[] = {
#include "icon_32.inc"
};
const unsigned char kIcon48[] = {
#include "icon_48.inc"
};
const unsigned char kIcon64[] = {
#include "icon_64.inc"
};
const unsigned char kIcon128[] = {
#include "icon_128.inc"
};
void setWindowIcon(GLFWwindow* win) {
    GLFWimage imgs[4] = {
        {32, 32, const_cast<unsigned char*>(kIcon32)},
        {48, 48, const_cast<unsigned char*>(kIcon48)},
        {64, 64, const_cast<unsigned char*>(kIcon64)},
        {128, 128, const_cast<unsigned char*>(kIcon128)},
    };
    glfwSetWindowIcon(win, 4, imgs);
}
}  // namespace
#endif

int main() {
    auto T=[](const char*m){ if(std::getenv("FIZLAB_TRACE")){ fprintf(stderr,"T:%s\n",m); fflush(stderr);} };
    T("start");
    lang::init();T("lang");
    ui::loadSettings();T("settings");
    if (!glfwInit()) return 1;
    const bool windowed = ui::settings().windowed || std::getenv("FIZLAB_NOMAX");
    GLFWmonitor* mon = glfwGetPrimaryMonitor();
    const GLFWvidmode* vm = glfwGetVideoMode(mon);
    int mx = 0, my = 0, mw = vm ? vm->width : 1920, mh = vm ? vm->height : 1080;
    glfwGetMonitorPos(mon, &mx, &my);
    glfwWindowHint(GLFW_SAMPLES, ui::settings().msaa);
    glfwWindowHint(GLFW_DECORATED, windowed ? GLFW_TRUE : GLFW_FALSE);
    glfwWindowHint(GLFW_RESIZABLE, windowed ? GLFW_TRUE : GLFW_FALSE);
    int w = windowed ? 1480 : mw, h = windowed ? 880 : mh;
    g_win = glfwCreateWindow(w, h, "Sava's Physics Simulator", nullptr, nullptr);
    if (!g_win) { glfwTerminate(); return 2; }
#ifndef _WIN32
    setWindowIcon(g_win);
#endif
    if (!windowed) glfwSetWindowPos(g_win, mx, my);
    T("window");
    glfwSetWindowCloseCallback(g_win, onClose);
    glfwMakeContextCurrent(g_win);
    glfwSwapInterval(1);
    glEnable(0x809D);  // GL_MULTISAMPLE

    auto computeScale = [&]() {
        float sx = 1, sy = 1;
        glfwGetWindowContentScale(g_win, &sx, &sy);
        if (sx < 0.75f) sx = 1.0f;
        if (ui::settings().dpiPercent > 0) sx = ui::settings().dpiPercent / 100.0f;   // manual display scaling override
        return sx * 1.05f * ui::settings().uiScale;   // the "1.00" in Settings is really 1.05: the base size was a little too small
    };
    float sx = computeScale();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    // ImGui programmer-error recovery: never show the red "Message from Dear ImGui" tooltip or assert to the user; log to a file for debugging instead
    io.ConfigDebugHighlightIdConflicts = false;   // the red hover tooltip about shared IDs is for programmers only
    if (std::getenv("FIZLAB_ERRLOG")) { FizIdHook = idHook; FizItemHook = itemHook; }
    io.ConfigErrorRecoveryEnableAssert = false;
    io.ConfigErrorRecoveryEnableTooltip = false;
    ImGui::GetCurrentContext()->ErrorCallback = [](ImGuiContext*, void*, const char* msg) {
        if (const char* lf = std::getenv("FIZLAB_ERRLOG")) { if (FILE* f = std::fopen(lf, "a")) { std::fprintf(f, "%s\n", msg); std::fclose(f); } }
    };
    // keyboard navigation stays OFF: arrows / WASD / Space are camera and simulation keys, and nav would re-click the last pressed button on Space/Enter
    io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
    ImGui_ImplGlfw_InitForOpenGL(g_win, true);
    ImGui_ImplOpenGL2_Init();
    T("imgui");
    const double t0 = glfwGetTime();
    const bool noSplash = std::getenv("FIZLAB_NOSPLASH") != nullptr;
    if (!noSplash) splashFrame(0.0f, 0.05f, false);
    ui::loadFonts(sx);T("fonts");
    ImGui_ImplOpenGL2_DestroyFontsTexture();
    if (!noSplash) splashFrame((float)(glfwGetTime() - t0), 0.45f, false);
    ui::setupTheme(sx);
    ui::applyQualitySettings();
    ui::shellInit(g_win);T("shell");
    if (!noSplash) {  // keep the splash up for a moment so it reads as a start-up, not a flicker
        const float total = 3.8f;
        float el;
        while ((el = (float)(glfwGetTime() - t0)) < total) {
            float p = 0.45f + 0.55f * (1 - std::pow(1 - std::min(1.0f, el / total), 2.0f));
            splashFrame(el, p, true);
        }
    }
    const double tFade = glfwGetTime();
    ui::labCapturePristine();   // blank-lab state, taken before any project is opened
    for (auto& f : plat::commandLineFiles()) ui::shellOpenPath(f);
    if (const char* l = std::getenv("FIZLAB_LANG")) lang::set(std::atoi(l));
    if (const char* t = std::getenv("FIZLAB_TAB")) ui::goTo((ui::Screen)std::atoi(t));

    // FIZLAB_FUZZ=<seed>: developer stress test - random clicks, drags, wheel and keys, to shake out crashes and ID clashes
    const char* fuzzEnv = std::getenv("FIZLAB_FUZZ");
    unsigned fuzzSeed = fuzzEnv ? (unsigned)std::atoi(fuzzEnv) : 0;
    long fuzzFrame = 0;
    auto rnd = [&]() { fuzzSeed = fuzzSeed * 1664525u + 1013904223u; return (fuzzSeed >> 8) & 0xFFFF; };
    bool fuzzDown = false;
    while (!ui::shellQuit()) {
        glfwPollEvents();
        if (fuzzEnv) {
            ImGuiIO& fio = ImGui::GetIO();
            fuzzFrame++;
            float W = fio.DisplaySize.x, H = fio.DisplaySize.y;
            if (fuzzFrame % 4 == 0) {
                if (fuzzDown) { fio.AddMouseButtonEvent(0, false); fuzzDown = false; }
                else {
                    float x = (rnd() / 65536.0f) * W, y = (rnd() / 65536.0f) * H;
                    if (y < 70 && x > W - 200) x = W * 0.5f;   // keep away from minimise / close
                    if (rnd() % 40 == 0) { y = 22; x = (rnd() / 65536.0f) * (W - 300); }  // sometimes hop between tools
                    fio.AddMousePosEvent(x, y);
                    fio.AddMouseButtonEvent(0, true); fuzzDown = true;
                }
            } else if (fuzzFrame % 4 == 2 && fuzzDown) {
                fio.AddMousePosEvent(fio.MousePos.x + (int)(rnd() % 80) - 40, fio.MousePos.y + (int)(rnd() % 80) - 40);
            }
            if (fuzzFrame % 17 == 0) fio.AddMouseWheelEvent(0, ((int)(rnd() % 5) - 2) * 0.5f);
            if (fuzzFrame % 23 == 0) {
                static const ImGuiKey ks[] = {ImGuiKey_Space, ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_UpArrow, ImGuiKey_W, ImGuiKey_A, ImGuiKey_S, ImGuiKey_D, ImGuiKey_Q, ImGuiKey_E, ImGuiKey_Equal, ImGuiKey_Minus, ImGuiKey_Delete, ImGuiKey_Home};
                ImGuiKey k = ks[rnd() % (sizeof ks / sizeof *ks)];
                fio.AddKeyEvent(k, true);
                if (rnd() % 2) fio.AddKeyEvent(k, false);
            }
        }
        if (glfwGetWindowAttrib(g_win, GLFW_ICONIFIED)) { glfwWaitEventsTimeout(0.1); continue; }
        if (ui::takeRescale()) {   // interface size changed in Settings: apply it right now, no restart
            ImGui_ImplOpenGL2_DestroyFontsTexture();
            float ns = computeScale();
            ui::loadFonts(ns);
            ui::setupTheme(ns);
            ui::applyQualitySettings();   // setupTheme resets the style: put the smooth-shapes / detail choices back
        }
        ui::syncFonts();
        ImGui_ImplOpenGL2_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        T("frame");
        const double fT0 = glfwGetTime();
        ui::shellFrame(g_win);
        if (const char* pf = std::getenv("FIZLAB_PERF")) {  // debug aid: average CPU time of the UI/simulation frame, written every 90 frames
            static double acc = 0, worst = 0; static int n = 0;
            double d = (glfwGetTime() - fT0) * 1000.0;
            acc += d; worst = std::max(worst, d);
            if (++n == 25) { if (FILE* f = std::fopen(pf, "a")) { std::fprintf(f, "avg %.2f ms  worst %.2f ms\n", acc / n, worst); std::fclose(f); } acc = worst = 0; n = 0; }
        }
        if (!noSplash) {  // fade the splash out over the first frames of the app
            float fa = 1.0f - (float)((glfwGetTime() - tFade) / 0.45);
            if (fa > 0) drawSplash((float)(glfwGetTime() - t0), 1.0f, fa, true);
        }
        ImGui::Render();
        int fw, fh;
        glfwGetFramebufferSize(g_win, &fw, &fh);
        glViewport(0, 0, fw, fh);
        glClearColor(0.949f, 0.949f, 0.969f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(g_win);
    }
    ui::saveSettings();
    ImGui_ImplOpenGL2_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(g_win);
    glfwTerminate();
    return 0;
}
