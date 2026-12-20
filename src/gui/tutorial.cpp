// Guided tour: a floating glass card at the bottom of each lab that walks through the lab in a few short steps.
// Texts live in lang.txt as tut.<lab>.<n>.t (title) and tut.<lab>.<n>.b (body).
#include "tutorial.h"
#include "app.h"
#include "imgui_internal.h"
#include "glass.h"
#include "icons.h"
#include "lang.h"
#include "shell.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace ui {

namespace {
struct Tut { const char* lab; int steps; };
const Tut kTut[] = {
#include "tutorial_data.inc"
};
const char* labOf(Screen s) {
    switch (s) {
        case Screen::Sandbox: return "sandbox";   case Screen::Formulas: return "formulas"; case Screen::Solver: return "solver";
        case Screen::Grapher: return "grapher";   case Screen::Vectors: return "vectors";   case Screen::Optics: return "optics";
        case Screen::Space: return "space";       case Screen::Nuclear: return "nuclear";   case Screen::Acoustics: return "acoustics";
        case Screen::Quantum: return "quantum";   case Screen::Electronics: return "electronics";   default: return nullptr;
    }
}
ImU32 accentOf(Screen s) {
    switch (s) {
        case Screen::Sandbox: return IM_COL32(10, 132, 255, 255);   case Screen::Formulas: return IM_COL32(175, 82, 222, 255);
        case Screen::Solver: return IM_COL32(255, 159, 10, 255);    case Screen::Grapher: return IM_COL32(48, 176, 199, 255);
        case Screen::Vectors: return IM_COL32(52, 199, 89, 255);    case Screen::Optics: return IM_COL32(255, 204, 0, 255);
        case Screen::Space: return IM_COL32(94, 92, 230, 255);      case Screen::Nuclear: return IM_COL32(255, 69, 58, 255);
        case Screen::Acoustics: return IM_COL32(255, 55, 95, 255);  case Screen::Quantum: return IM_COL32(100, 210, 255, 255);   case Screen::Electronics: return IM_COL32(181, 101, 29, 255);
        default: return IM_COL32(10, 132, 255, 255);
    }
}
int stepsOf(Screen s) {
    const char* l = labOf(s);
    if (!l) return 0;
    for (auto& t : kTut) if (!std::strcmp(t.lab, l)) return t.steps;
    return 0;
}
// What each step points at: 'H' = a panel heading, 'P' = a button, 'C' = the canvas, 'T' = the top strip of the lab. key may list alternatives with '|'.
struct Target { char kind; const char* key; float extra; };
struct LabTargets { const char* lab; Target t[6]; };
const LabTargets kTargets[] = {
    {"sandbox",   {{'H', "sb.scene", 150}, {'H', "add.title", 190}, {'H', "insp.title", 200}, {'H', "forces.title", 200}}},
    {"formulas",  {{'H', "Topics", 220}, {'H', "Calculator+Result", 230}, {'P', "Derivation", 0}}},
    {"solver",    {{'T', "", 150}, {'T', "", 150}, {'T', "", 150}}},
    {"grapher",   {{'H', "Curves", 190}, {'H', "Parameters (use a, b, c, d in any formula)", 150}, {'C', "", 0}}},
    {"vectors",   {{'H', "Vectors", 200}, {'C', "", 0}, {'H', "Sum of the checked vectors (\xCE\xA3)", 150}}},
    {"optics",    {{'H', "Add light", 190}, {'C', "", 0}, {'H', "Examples", 200}}},
    {"space",     {{'H', "Space Lab", 190}, {'H', "Bodies", 200}, {'C', "", 0}, {'H', "View", 170}}},
    {"nuclear",   {{'H', "Nuclear Lab", 130}, {'H', "Paint with", 200}, {'H', "Result", 200}, {'H', "Examples", 200}, {'P', "Nuclear reactions", 0}}},
    {"acoustics", {{'H', "Tool", 190}, {'H', "Tool", 190}, {'H', "Readouts", 160}, {'H', "Examples", 200}}},
    {"quantum",   {{'H', "Quantum Laboratory", 140}, {'H', "Tool", 190}, {'H', "Tool", 190}, {'H', "Scenes", 200}}},
    {"electronics", {{'H', "Parts", 190}, {'C', "", 0}, {'C', "", 0}, {'H', "Examples", 200}}},
};
const Target* targetOf(Screen s, int step) {
    const char* l = labOf(s);
    if (!l || step < 0 || step >= 6) return nullptr;
    for (auto& e : kTargets) if (!std::strcmp(e.lab, l)) return e.t[step].kind ? &e.t[step] : nullptr;
    return nullptr;
}
struct Rect { ImVec2 a{0, 0}, b{0, 0}; bool ok = false; };
Rect g_found, g_canvas, g_content;       // marks collected this frame
Rect g_shown;                            // smoothly animated spotlight
float g_pulse = 0;
bool matches(const char* keys, const char* shown) {
    std::string k = keys;
    size_t p = 0;
    while (p <= k.size()) {
        size_t e = k.find('|', p);
        std::string one = k.substr(p, e == std::string::npos ? std::string::npos : e - p);
        if (!one.empty() && (one == shown || std::strcmp(lang::T(one.c_str()), shown) == 0)) return true;
        if (e == std::string::npos) break;
        p = e + 1;
    }
    return false;
}
Screen g_scr = Screen::Home;   // lab whose tour is showing (Home = none)
int g_step = 0, g_lastStep = -1;
float g_anim = 0;              // card fade-in
bool g_hover = false;
float g_cardH = 0;
}  // namespace

void tutorialMark(const char* shownText, ImVec2 a, ImVec2 b, ImVec2 clipA, ImVec2 clipB, bool button) {
    if (g_scr == Screen::Home || !shownText) return;
    const Target* tg = targetOf(g_scr, g_step);
    if (!tg || (tg->kind != 'H' && tg->kind != 'P') || (tg->kind == 'P') != button) return;
    // a key may be "A+B": both panels are lit together (union of their rectangles)
    bool uni = std::strchr(tg->key, '+') != nullptr;
    if (g_found.ok && !uni) return;
    bool hit = false;
    if (uni) {
        std::string k = tg->key;
        for (size_t p = 0; p <= k.size();) {
            size_t e = k.find('+', p);
            std::string one = k.substr(p, e == std::string::npos ? std::string::npos : e - p);
            if (matches(one.c_str(), shownText)) hit = true;
            if (e == std::string::npos) break;
            p = e + 1;
        }
    } else hit = matches(tg->key, shownText);
    if (!hit) return;
    float bottom = b.y + tg->extra * dpiScale;
    if (tg->kind == 'P') bottom = b.y;
    ImVec2 ra(std::max(a.x, clipA.x), std::max(a.y, clipA.y)), rb(std::min(b.x, clipB.x), std::min(bottom, clipB.y));
    if (tg->kind == 'H') {
        // light up the whole panel/card the heading belongs to (not just the heading), unless that is nearly the whole screen
        ImGuiWindow* w = ImGui::GetCurrentWindowRead();
        if (w && (w->Flags & ImGuiWindowFlags_ChildWindow)) {
            ImRect r = w->OuterRectClipped;
            float area = (r.Max.x - r.Min.x) * (r.Max.y - r.Min.y);
            float whole = g_content.ok ? (g_content.b.x - g_content.a.x) * (g_content.b.y - g_content.a.y) : 1e12f;
            if (r.Max.x > r.Min.x && r.Max.y > r.Min.y && area < 0.62f * whole) { ra = r.Min; rb = r.Max; }
        }
    }
    if (!(rb.x > ra.x && rb.y > ra.y)) return;
    if (!g_found.ok) { g_found.a = ra; g_found.b = rb; g_found.ok = true; }
    else { g_found.a = ImVec2(std::min(g_found.a.x, ra.x), std::min(g_found.a.y, ra.y)); g_found.b = ImVec2(std::max(g_found.b.x, rb.x), std::max(g_found.b.y, rb.y)); }
}
void tutorialMarkCanvas(ImVec2 a, ImVec2 b) { if (g_scr != Screen::Home) { g_canvas.a = a; g_canvas.b = b; g_canvas.ok = true; } }
void tutorialMarkContent(ImVec2 a, ImVec2 b) { if (g_scr != Screen::Home) { g_content.a = a; g_content.b = b; g_content.ok = true; } }

bool tutorialHas(Screen s) { return stepsOf(s) > 0; }
bool tutorialHovered() { return g_scr != Screen::Home && g_hover; }
bool tutorialActive() { return g_scr != Screen::Home; }
void tutorialStop() { g_scr = Screen::Home; }

void opticsGoSandbox();
void acousticsGoSandbox();
void nuclearGoSandbox();

void tutorialStart(Screen s) {
    if (!tutorialHas(s)) return;
    g_scr = s; g_step = 0; g_anim = 0; g_shown.ok = false; g_lastStep = -1;
    settings().tutSeen |= 1u << (int)s;
    saveSettings();
}

namespace {
// Some steps only make sense in a particular mode of the lab: switch to it when the step opens.
void enterStep(Screen s, int step) {
    if (s == Screen::Optics) opticsGoSandbox();
    else if (s == Screen::Acoustics) acousticsGoSandbox();
    else if (s == Screen::Nuclear && step >= 1 && step <= 3) nuclearGoSandbox();
}
ImU32 withA(ImU32 c, int a) { return (c & 0x00FFFFFF) | ((ImU32)std::clamp(a, 0, 255) << 24); }
void clearMarks() { g_found.ok = g_canvas.ok = g_content.ok = false; }
}  // namespace

void tutorialFrame(Screen cur) {
    if (!tutorialHas(cur)) { g_scr = Screen::Home; clearMarks(); return; }
    // first visit of a lab: the tour opens by itself once
    static Screen lastCur = Screen::Home;
    if (cur != lastCur) {
        lastCur = cur;
        if (g_scr != cur) g_scr = Screen::Home;
        if (!(settings().tutSeen & (1u << (int)cur))) tutorialStart(cur);
    }
    if (g_scr != cur) { clearMarks(); return; }

    float s = dpiScale;
    int n = stepsOf(cur);
    g_step = std::clamp(g_step, 0, n - 1);
    if (g_step != g_lastStep) { g_lastStep = g_step; enterStep(cur, g_step); }
    // keyboard: Right / Enter = next (Enter only goes forward), Left = back, Esc = close
    if (g_anim > 0.3f && !ImGui::GetIO().WantTextInput) {
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, false) || ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) {
            if (g_step >= n - 1) g_scr = Screen::Home; else g_step++;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) && g_step > 0) g_step--;
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) g_scr = Screen::Home;
    }
    ImGuiIO& io = ImGui::GetIO();
    g_anim = std::min(1.0f, g_anim + io.DeltaTime * 4.0f);
    g_pulse += io.DeltaTime;
    float ease = 1.0f - (1.0f - g_anim) * (1.0f - g_anim);
    float W = std::min(640.0f * s, io.DisplaySize.x - 40 * s);
    unsigned rgb = toolColorRgb(cur);
    ImU32 acc = IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, 255);
    ImU32 accDark = mixColor(acc, IM_COL32(0, 0, 0, 255), 0.22f);

    // ---- spotlight on the thing the step talks about
    {
        const Target* tg = targetOf(cur, g_step);
        Rect want;
        if (tg) {
            if (tg->kind == 'C' && g_canvas.ok) { want = g_canvas; }
            else if (tg->kind == 'T' && g_content.ok) { want.a = g_content.a; want.b = ImVec2(g_content.b.x, g_content.a.y + tg->extra * s); want.ok = true; }
            else if ((tg->kind == 'H' || tg->kind == 'P') && g_found.ok) { want = g_found; }
        }
        // while the target is briefly missing (the lab is switching mode) keep the old spotlight, so it glides to the new place instead of popping in
        static int miss = 0;
        if (want.ok) {
            miss = 0;
            float pad = 6 * s;
            want.a.x -= pad; want.a.y -= pad; want.b.x += pad; want.b.y += pad;
            if (!g_shown.ok) g_shown = want;
            float k = std::min(1.0f, io.DeltaTime * 12.0f);
            g_shown.a.x += (want.a.x - g_shown.a.x) * k; g_shown.a.y += (want.a.y - g_shown.a.y) * k;
            g_shown.b.x += (want.b.x - g_shown.b.x) * k; g_shown.b.y += (want.b.y - g_shown.b.y) * k;
        } else if (g_shown.ok && ++miss > 60) g_shown.ok = false;
        {
            // the dimming lives in its own click-through window that sits just BELOW the tutorial card, so the card itself stays bright
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(io.DisplaySize);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
            ImGui::Begin("##tutdim", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav);
            // this window takes the mouse (no NoInputs), so nothing behind the tour can be clicked while it runs
            if (!g_shown.ok) { ImGui::End(); ImGui::PopStyleVar(2); ImGui::BringWindowToDisplayFront(ImGui::FindWindowByName("##tutdim")); goto dimDone; }
            ImDrawList* fg = ImGui::GetWindowDrawList();
            ImVec2 D = io.DisplaySize;
            ImVec2 a = g_shown.a, b = g_shown.b;
            int dim = (int)(70 * ease);
            ImU32 dc = IM_COL32(10, 14, 30, dim);
            fg->AddRectFilled(ImVec2(0, 0), ImVec2(D.x, a.y), dc);
            fg->AddRectFilled(ImVec2(0, b.y), ImVec2(D.x, D.y), dc);
            fg->AddRectFilled(ImVec2(0, a.y), ImVec2(a.x, b.y), dc);
            fg->AddRectFilled(ImVec2(b.x, a.y), ImVec2(D.x, b.y), dc);
            {   // the hole is rounded: dim the four corner slivers between the square cut-out and the rounded outline
                float rr = std::min(12 * s, std::min(b.x - a.x, b.y - a.y) * 0.5f);
                const int N = 8;
                for (int c = 0; c < 4; c++) {
                    float sx = (c & 1) ? 1.f : -1.f, sy = (c & 2) ? 1.f : -1.f;
                    ImVec2 corner((c & 1) ? b.x : a.x, (c & 2) ? b.y : a.y);
                    ImVec2 ctr(corner.x - sx * rr, corner.y - sy * rr);
                    ImVec2 prev(corner.x, ctr.y);
                    for (int i = 1; i <= N; i++) {
                        float t = (float)i / N * 1.5707963f;
                        ImVec2 q(ctr.x + sx * rr * std::cos(t), ctr.y + sy * rr * std::sin(t));
                        fg->AddTriangleFilled(corner, prev, q, dc);
                        prev = q;
                    }
                }
            }
            float pul = 0.5f + 0.5f * std::sin(g_pulse * 4.0f);
            float r = 12 * s;
            for (int i = 3; i >= 1; i--) fg->AddRect(ImVec2(a.x - i * 2.5f * s, a.y - i * 2.5f * s), ImVec2(b.x + i * 2.5f * s, b.y + i * 2.5f * s), withA(acc, (int)((26 + 30 * pul) * ease / i)), r + i * 2.5f * s, 0, 2.5f * s);
            fg->AddRect(a, b, withA(acc, (int)(255 * ease)), r, 0, (2.2f + 1.2f * pul) * s);
            ImGui::End();
            ImGui::PopStyleVar(2);
            ImGui::BringWindowToDisplayFront(ImGui::FindWindowByName("##tutdim"));
        }
        dimDone:;
    }

    // the card sits at the bottom, but jumps to the top when the highlighted thing is in the lower half (so it never covers it)
    static bool cardTop = false;
    if (g_shown.ok) {
        float h = g_cardH > 10 ? g_cardH : 190 * s;
        float x0 = io.DisplaySize.x * 0.5f - W * 0.5f, x1 = x0 + W;
        auto overlap = [&](float y0, float y1) {
            float ox = std::max(0.0f, std::min(x1, g_shown.b.x) - std::max(x0, g_shown.a.x));
            float oy = std::max(0.0f, std::min(y1, g_shown.b.y) - std::max(y0, g_shown.a.y));
            return ox * oy;
        };
        float ob = overlap(io.DisplaySize.y - 22 * s - h, io.DisplaySize.y - 22 * s);
        float ot = overlap(100 * s, 100 * s + h);
        // stay where we are unless the other spot covers clearly less of the highlighted area
        if (cardTop) { if (ot > 0 && ob + 1 < ot * 0.8f) cardTop = false; }
        else { if (ob > 0 && ot + 1 < ob * 0.8f) cardTop = true; }
    } else cardTop = false;
    if (cardTop) ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, 100 * s - (1 - ease) * 24 * s), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
    else ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y - 22 * s + (1 - ease) * 24 * s), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(W, 0), ImVec2(W, FLT_MAX));
    ImGui::SetNextWindowBgAlpha(0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20 * s, 16 * s));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ease);
    ImGui::Begin("##tutorial", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    dl->ChannelsSplit(2);
    dl->ChannelsSetCurrent(1);

    float innerW = W - 40 * s;
    char key[96];
    ImVec2 c0 = ImGui::GetCursorScreenPos();
    float bd = 30 * s;
    dl->AddCircleFilled(ImVec2(c0.x + bd * 0.5f, c0.y + bd * 0.5f), bd * 0.5f, acc);
    {
        char nb[16]; std::snprintf(nb, sizeof nb, "%d", g_step + 1);
        ImFont* f = fonts.bold; ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, nb);
        dl->AddText(f, f->FontSize, ImVec2(c0.x + (bd - ts.x) * 0.5f, c0.y + (bd - ts.y) * 0.5f), IM_COL32(255, 255, 255, 255), nb);
    }
    std::snprintf(key, sizeof key, "tut.%s.%d.t", labOf(cur), g_step + 1);
    {
        ImFont* f = fonts.title;
        dl->AddText(f, f->FontSize, ImVec2(c0.x + bd + 12 * s, c0.y + (bd - f->FontSize) * 0.5f), col::text, TR(key));
    }
    ImGui::SetCursorScreenPos(ImVec2(c0.x + innerW - 28 * s, c0.y - 2 * s));
    if (IconButton("##tutclose", Icon::Close, 30 * s, col::textDim, IM_COL32(0, 0, 0, 20), TR("tut.close"))) { g_scr = Screen::Home; }
    ImGui::SetCursorScreenPos(ImVec2(c0.x, c0.y + bd + 10 * s));

    std::snprintf(key, sizeof key, "tut.%s.%d.b", labOf(cur), g_step + 1);
    ImGui::PushFont(fonts.regular);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + innerW);
    ImGui::PushStyleColor(ImGuiCol_Text, col::text);
    ImGui::TextUnformatted(TR(key));
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, 8 * s));

    // footer: progress bar made of segments (click = jump), Back / Next in the lab's colour
    ImVec2 f0 = ImGui::GetCursorScreenPos();
    float bh = 34 * s, bw = 92 * s;
    float segW = 22 * s, gap = 6 * s;
    for (int i = 0; i < n; i++) {
        ImVec2 a(f0.x + i * (segW + gap), f0.y + bh * 0.5f - 3 * s), b(a.x + segW, a.y + 6 * s);
        dl->AddRectFilled(a, b, i <= g_step ? (i == g_step ? acc : withA(acc, 140)) : IM_COL32(0, 0, 0, 36), 3 * s);
        ImGui::SetCursorScreenPos(ImVec2(a.x, f0.y));
        char id[24]; std::snprintf(id, sizeof id, "##tutdot%d", i);
        if (ImGui::InvisibleButton(id, ImVec2(segW + gap, bh))) g_step = i;
    }
    bool last = g_step == n - 1;
    ImGui::SetCursorScreenPos(ImVec2(f0.x + innerW - bw * 2 - 8 * s, f0.y));
    ImGui::PushStyleColor(ImGuiCol_Text, col::text);
    ImGui::BeginDisabled(g_step == 0);
    if (ImGui::Button(TR("tut.back"), ImVec2(bw, bh))) g_step--;
    ImGui::EndDisabled();
    ImGui::PopStyleColor();
    ImGui::SameLine(0, 8 * s);
    ImGui::PushStyleColor(ImGuiCol_Button, acc);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, mixColor(acc, IM_COL32(255, 255, 255, 255), 0.18f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, accDark);
    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
    if (ImGui::Button(last ? TR("tut.done") : TR("tut.next"), ImVec2(bw, bh))) { if (last) g_scr = Screen::Home; else g_step++; }
    ImGui::PopStyleColor(4);

    g_hover = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows);
    g_cardH = ImGui::GetWindowSize().y;
    ImVec2 wsz = ImGui::GetWindowSize();
    dl->ChannelsSetCurrent(0);
    ImVec2 a = wp, b(wp.x + wsz.x, wp.y + wsz.y);
    drawSoftShadow(dl, a, b, 20 * s, 18 * s, 70);
    dl->AddRectFilled(a, b, mixColor(IM_COL32(255, 255, 255, 255), acc, 0.05f), 20 * s);
    drawGlass(dl, a, b, 20 * s, acc, 0.0f, 0.0f, 0.45f, false);
    dl->AddRectFilled(ImVec2(a.x + 20 * s, a.y), ImVec2(b.x - 20 * s, a.y + 4 * s), acc, 2 * s);   // accent strip on top
    dl->AddRect(a, b, withA(acc, 90), 20 * s, 0, 1.5f * s);
    dl->ChannelsMerge();
    ImGui::End();
    ImGui::PopStyleVar(3);
    clearMarks();
}

}  // namespace ui
