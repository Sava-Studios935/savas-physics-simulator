// Math Solver tab: step-by-step equations, inequalities and systems.
#include "app.h"
#include "lang.h"
#include "labio.h"
#include "shell.h"
#include "core/solver.h"
#include "plotutil.h"
#include "solver_tr.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ui {
namespace {

struct Example {
    const char* group;
    const char* text;
};
const Example kExamples[] = {
    {"Linear", "3x + 5 = 20"},
    {"Linear", "(2x - 1)/3 + x/2 = 5"},
    {"Linear", "2(x + 3) - 4(x - 1) = 7"},
    {"Quadratic", "x^2 - 5x + 6 = 0"},
    {"Quadratic", "2x^2 + 3x - 7 = 0"},
    {"Quadratic", "x^2 + 4x + 13 = 0"},
    {"Quadratic", "x^2 = 3x + 10"},
    {"Polynomial", "x^3 - 6x^2 + 11x - 6 = 0"},
    {"Polynomial", "x^4 - 5x^2 + 4 = 0"},
    {"Rational", "1/(x-2) + 3/(x+1) = 2"},
    {"Rational", "(x^2 - 4)/(x - 2) = 4"},
    {"Absolute value", "|2x - 3| = 7"},
    {"Absolute value", "|x - 1| + |x + 2| = 5"},
    {"Radical", "sqrt(2x + 3) = x"},
    {"Radical", "sqrt(x + 5) + 1 = x"},
    {"Exponential", "2^x = 20"},
    {"Exponential", "4^x - 3*2^x + 2 = 0"},
    {"Logarithmic", "log2(x + 3) = 4"},
    {"Logarithmic", "ln(x) + ln(x - 2) = ln(3)"},
    {"Inequality", "3 - 2x > 7"},
    {"Inequality", "x^2 - 4x - 5 <= 0"},
    {"Inequality", "(x - 1)/(x + 2) >= 0"},
    {"Inequality", "|x - 3| < 4"},
    {"Inequality", "x^3 - x > 0"},
    {"System", "x + y = 10; x - y = 2"},
    {"System", "2x + 3y = 12; 4x - y = 5"},
    {"System", "x + y + z = 6; 2x - y + z = 3; x + 2y - z = 2"},
};

struct SolverState {
    char input[1024] = "x^2 - 5x + 6 = 0";
    int methodIdx = 0;
    SolveResult res;
    bool solved = false;
    PView view;
    bool viewInit = false;
    std::string lastInput;
    bool first = true;
    SolveResult resEn;        // result as produced by the engine (English); S.res is its translation
    int resLang = -1;
};
SolverState S;

const char* kMethodIds[] = {"auto", "factoring", "formula", "completing"};
const char* kMethodNames[] = {"Automatic", "Factoring", "Quadratic formula", "Completing the square"};

void doSolve() {
    SolveOptions o;
    o.method = kMethodIds[S.methodIdx];
    S.resEn = solveProblem(S.input, o);
    S.res = svLocalize(S.resEn);
    S.resLang = lang::current();
    S.solved = true;
    S.viewInit = false;
    S.lastInput = S.input;
}

void drawNumberLine(const SolveResult& r, float width) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float h = 64 * dpiScale;
    ImGui::Dummy(ImVec2(width, h));
    float x0 = p.x + 20 * dpiScale, x1 = p.x + width - 20 * dpiScale, y = p.y + h * 0.5f;

    // collect finite endpoints / solutions
    std::vector<double> marks;
    if (r.hasSet) {
        for (auto& pt : r.set.parts) {
            if (!pt.loInf()) marks.push_back(pt.lo);
            if (!pt.hiInf()) marks.push_back(pt.hi);
        }
    }
    for (double s : r.solutions) marks.push_back(s);
    std::sort(marks.begin(), marks.end());
    marks.erase(std::unique(marks.begin(), marks.end(), [](double a, double b) { return std::fabs(a - b) < 1e-9; }), marks.end());
    double lo, hi;
    if (marks.empty()) { lo = -5; hi = 5; }
    else {
        lo = marks.front();
        hi = marks.back();
        double span = std::max(hi - lo, 1.0);
        lo -= span * 0.45;
        hi += span * 0.45;
        if (hi - lo < 4) { double m = 0.5 * (hi + lo); lo = m - 2; hi = m + 2; }
    }
    auto X = [&](double v) { return (float)(x0 + (std::clamp(v, lo, hi) - lo) / (hi - lo) * (x1 - x0)); };
    ImU32 axis = IM_COL32(90, 100, 120, 255);
    dl->AddLine(ImVec2(x0 - 8, y), ImVec2(x1 + 8, y), axis, 2);
    dl->AddTriangleFilled(ImVec2(x1 + 14, y), ImVec2(x1 + 4, y - 5), ImVec2(x1 + 4, y + 5), axis);
    dl->AddTriangleFilled(ImVec2(x0 - 14, y), ImVec2(x0 - 4, y - 5), ImVec2(x0 - 4, y + 5), axis);
    ImFont* sf = fonts.small;
    // shaded solution set
    if (r.hasSet && r.isInequality) {
        for (auto& pt : r.set.parts) {
            float a = pt.loInf() ? x0 - 12 : X(pt.lo), b = pt.hiInf() ? x1 + 12 : X(pt.hi);
            dl->AddRectFilled(ImVec2(a, y - 6), ImVec2(b, y + 6), IM_COL32(47, 107, 230, 90), 4);
            dl->AddLine(ImVec2(a, y), ImVec2(b, y), col::accent, 5);
        }
    }
    for (double m : marks) {
        float mx = X(m);
        bool closed = true;
        bool onSet = false;
        if (r.hasSet && r.isInequality) {
            for (auto& pt : r.set.parts) {
                if (!pt.loInf() && std::fabs(pt.lo - m) < 1e-9) { onSet = true; closed = pt.loClosed; }
                if (!pt.hiInf() && std::fabs(pt.hi - m) < 1e-9) { onSet = true; closed = pt.hiClosed; }
            }
        } else onSet = true;
        float rad = 6.5f * dpiScale;
        if (onSet && closed) dl->AddCircleFilled(ImVec2(mx, y), rad, col::accent);
        else {
            dl->AddCircleFilled(ImVec2(mx, y), rad, IM_COL32(255, 255, 255, 255));
            dl->AddCircle(ImVec2(mx, y), rad, col::accent, 0, 2.2f);
        }
        std::string t = num(m, 4);
        ImVec2 ts = sf->CalcTextSizeA(sf->FontSize, FLT_MAX, 0, t.c_str());
        dl->AddText(sf, sf->FontSize, ImVec2(mx - ts.x * 0.5f, y + 10 * dpiScale), col::text, t.c_str());
    }
    if (marks.empty() && r.hasSet && r.set.isAll()) dl->AddRectFilled(ImVec2(x0 - 12, y - 6), ImVec2(x1 + 12, y + 6), IM_COL32(47, 107, 230, 120), 4);
}

struct PlotFn {
    NodeP n;
    bool ok = false;
};
PlotFn compilePlot(const std::string& s, const std::string& var) {
    PlotFn f;
    try {
        f.n = parseExpression(s);
        bindVars(f.n, {var});
        f.ok = true;
    } catch (...) {}
    return f;
}

void drawPlot(const SolveResult& r, ImVec2 size) {
    if (!r.plot.valid) { TextDim(TR("No graph for this problem.")); return; }
    static std::string cachedKey;
    static PlotFn fl, fr;
    std::string key = r.plot.lhs + "|" + r.plot.rhs + "|" + r.plot.var;
    if (key != cachedKey) {
        cachedKey = key;
        fl = compilePlot(r.plot.lhs, r.plot.var);
        fr = compilePlot(r.plot.rhs, r.plot.var);
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##plot", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    bool hov = ImGui::IsItemHovered();
    S.view.a = p0;
    S.view.b = ImVec2(p0.x + size.x, p0.y + size.y);
    auto eval = [](const PlotFn& f, double x) {
        if (!f.ok) return (double)NAN;
        double v = x;
        return evalBound(f.n.get(), &v);
    };
    if (!S.viewInit) {
        S.viewInit = true;
        double x0 = -6, x1 = 6;
        std::vector<double> marks = r.solutions;
        if (r.hasSet)
            for (auto& pt : r.set.parts) {
                if (!pt.loInf()) marks.push_back(pt.lo);
                if (!pt.hiInf()) marks.push_back(pt.hi);
            }
        if (!marks.empty()) {
            double lo = *std::min_element(marks.begin(), marks.end()), hi = *std::max_element(marks.begin(), marks.end());
            double span = std::max(hi - lo, 4.0);
            double mid = 0.5 * (lo + hi);
            x0 = std::min(lo - span * 0.6, mid - span * 0.6);
            x1 = std::max(hi + span * 0.6, mid + span * 0.6);
        }
        std::vector<double> ys;
        for (int i = 0; i <= 200; i++) {
            double x = x0 + (x1 - x0) * i / 200;
            for (auto* f : {&fl, &fr}) {
                double y = eval(*f, x);
                if (std::isfinite(y) && std::fabs(y) < 1e7) ys.push_back(y);
            }
        }
        double y0 = -5, y1 = 5;
        if (ys.size() > 4) {
            std::sort(ys.begin(), ys.end());
            double a = ys[ys.size() * 8 / 100], b = ys[ys.size() * 92 / 100];
            double sp = std::max(b - a, 1.0);
            y0 = a - sp * 0.3; y1 = b + sp * 0.3;
            y0 = std::min(y0, -0.2 * sp); y1 = std::max(y1, 0.2 * sp);
        }
        S.view.fit(x0, x1, y0, y1);
    }
    plotInteract(S.view, hov);
    dl->AddRectFilled(S.view.a, S.view.b, col::canvas, 8);
    drawGrid(dl, S.view);
    dl->PushClipRect(S.view.a, S.view.b, true);
    // shaded solution set along x axis
    if (r.hasSet && r.isInequality) {
        float yy = std::clamp(S.view.toScreen(0, 0).y, S.view.a.y + 6, S.view.b.y - 6);
        for (auto& pt : r.set.parts) {
            float a = pt.loInf() ? S.view.a.x : S.view.toScreen(pt.lo, 0).x, b = pt.hiInf() ? S.view.b.x : S.view.toScreen(pt.hi, 0).x;
            dl->AddRectFilled(ImVec2(a, S.view.a.y), ImVec2(b, S.view.b.y), IM_COL32(47, 107, 230, 28));
            dl->AddLine(ImVec2(a, yy), ImVec2(b, yy), IM_COL32(47, 107, 230, 255), 5);
        }
    }
    struct Curve { PlotFn* f; ImU32 c; const char* name; const std::string* expr; };
    Curve curves[2] = {{&fl, IM_COL32(47, 107, 230, 255), "left side", &r.plot.lhs}, {&fr, IM_COL32(230, 110, 40, 255), "right side", &r.plot.rhs}};
    int w = (int)(S.view.b.x - S.view.a.x);
    for (auto& c : curves) {
        if (!c.f->ok) continue;
        bool pen = false;
        double prev = 0;
        ImVec2 last;
        for (int i = 0; i <= w; i += 1) {
            double x = S.view.wx(S.view.a.x + i);
            double y = eval(*c.f, x);
            if (!std::isfinite(y) || std::fabs(y) > 1e9) { pen = false; continue; }
            ImVec2 sp = S.view.toScreen(x, y);
            if (pen && std::fabs(sp.y - last.y) < size.y * 1.5f && std::fabs(y - prev) < (S.view.ymax() - S.view.ymin()) * 3) dl->AddLine(last, sp, c.c, 2.4f);
            last = sp;
            prev = y;
            pen = true;
        }
    }
    for (double s : r.solutions) {
        ImVec2 sp = S.view.toScreen(s, 0);
        dl->AddCircleFilled(sp, 5.5f * dpiScale, IM_COL32(22, 150, 90, 255));
        dl->AddCircle(sp, 5.5f * dpiScale, IM_COL32(255, 255, 255, 255), 0, 1.5f);
    }
    // intersection markers for equations
    if (!r.isInequality) {
        for (double s : r.solutions) {
            double y = eval(fl, s);
            if (std::isfinite(y)) dl->AddCircle(S.view.toScreen(s, y), 5.0f * dpiScale, IM_COL32(22, 150, 90, 255), 0, 2);
        }
    }
    dl->PopClipRect();
    dl->AddRect(S.view.a, S.view.b, col::border, 8);
    // legend
    float lx = S.view.a.x + 10, ly = S.view.a.y + 8;
    for (auto& c : curves) {
        if (!c.f->ok || c.expr->empty()) continue;
        dl->AddLine(ImVec2(lx, ly + 8), ImVec2(lx + 22, ly + 8), c.c, 3);
        std::string t = *c.expr;
        if (t.size() > 36) t = t.substr(0, 33) + "...";
        dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(lx + 28, ly), col::text, t.c_str());
        ly += fonts.small->FontSize + 4;
    }
}

void drawStepCard(int idx, const MathStep& s, float width) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 stripe = col::accent;
    ImU32 fill = IM_COL32(248, 250, 255, 255);
    const char* badge = nullptr;
    if (s.kind == MathStep::Check) { stripe = col::good; fill = IM_COL32(244, 252, 248, 255); badge = TR("CHECK"); }
    else if (s.kind == MathStep::Warning) { stripe = col::warn; fill = IM_COL32(255, 249, 240, 255); badge = TR("NOTE"); }
    else if (s.kind == MathStep::Note) { stripe = IM_COL32(120, 130, 150, 255); fill = IM_COL32(246, 247, 250, 255); }

    ImVec2 p = ImGui::GetCursorScreenPos();
    float pad = 12 * dpiScale;
    // measure
    float textW = width - 2 * pad - 8 * dpiScale;
    float h = pad;
    float titleH = fonts.bold->FontSize + 4;
    h += titleH;
    ImVec2 ts(0, 0);
    if (!s.text.empty()) {
        ts = ImGui::CalcTextSize(s.text.c_str(), nullptr, false, textW);
        h += ts.y + 4;
    }
    float lineH = ImGui::GetFontSize() * 1.45f;
    ImFont* mf = fonts.regular;
    std::vector<float> lw;
    for (auto& l : s.lines) {
        ImVec2 sz = mf->CalcTextSizeA(mf->FontSize * 1.12f, FLT_MAX, 0, l.c_str());
        lw.push_back(sz.x);
        h += lineH * (sz.x > textW ? std::ceil(sz.x / textW) : 1) + 2;
    }
    h += pad * 0.7f;
    ImGui::Dummy(ImVec2(width, h));
    dl->AddRectFilled(p, ImVec2(p.x + width, p.y + h), fill, 8);
    dl->AddRect(p, ImVec2(p.x + width, p.y + h), col::border, 8);
    dl->AddRectFilled(p, ImVec2(p.x + 5 * dpiScale, p.y + h), stripe, 8, ImDrawFlags_RoundCornersLeft);
    float x = p.x + pad + 6 * dpiScale, y = p.y + pad * 0.8f;
    // number bubble
    char nb[16];
    std::snprintf(nb, sizeof nb, "%d", idx);
    if (!badge && s.kind != MathStep::Note) {
        float r = 11 * dpiScale;
        dl->AddCircleFilled(ImVec2(x + r, y + titleH * 0.5f), r, stripe);
        ImVec2 ns = ImGui::CalcTextSize(nb);
        dl->AddText(ImVec2(x + r - ns.x * 0.5f, y + titleH * 0.5f - ns.y * 0.5f), IM_COL32(255, 255, 255, 255), nb);
        x += 2 * r + 8 * dpiScale;
    } else if (badge) {
        ImVec2 bs = fonts.small->CalcTextSizeA(fonts.small->FontSize, FLT_MAX, 0, badge);
        dl->AddRectFilled(ImVec2(x, y + 1), ImVec2(x + bs.x + 12, y + titleH - 1), stripe, 10);
        dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(x + 6, y + (titleH - bs.y) * 0.5f), IM_COL32(255, 255, 255, 255), badge);
        x += bs.x + 20;
    }
    dl->AddText(fonts.bold, fonts.bold->FontSize, ImVec2(x, y + 1), col::text, s.title.c_str());
    y += titleH + 2;
    float tx = p.x + pad + 6 * dpiScale;
    if (!s.text.empty()) {
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(tx, y), col::textDim, s.text.c_str(), nullptr, textW);
        y += ts.y + 4;
    }
    for (size_t i = 0; i < s.lines.size(); i++) {
        const std::string& l = s.lines[i];
        float fs = mf->FontSize * 1.12f;
        float cw = textW;
        float lx = tx + 14 * dpiScale;
        if (lw[i] < cw - 14 * dpiScale) {
            dl->AddText(mf, fs, ImVec2(lx, y), col::text, l.c_str());
            y += lineH + 2;
        } else {
            dl->AddText(mf, fs, ImVec2(tx, y), col::text, l.c_str(), nullptr, cw);
            y += lineH * std::ceil(lw[i] / cw) + 2;
        }
    }
}

}  // namespace

std::string solverSnapshot() {
    if (S.first) { S.first = false; doSolve(); }
    std::string o;
    o += "input " + labEnc(S.input) + "\n";
    o += labLine("sui", {(double)S.methodIdx});
    return o;
}
bool solverRestore(const std::string& body) {
    LabText t(body);
    if (!t.get("input")) return false;
    std::string in = labDec(t.str("input"));
    if (in.size() >= sizeof S.input) return false;
    S.first = false;
    std::snprintf(S.input, sizeof S.input, "%s", in.c_str());
    S.methodIdx = std::max(0, (int)t.num("sui", 0, 1));
    S.viewInit = false;
    doSolve();
    return true;
}

void tabSolver() {
    if (S.first) {
        S.first = false;
        doSolve();
    }
    if (S.solved && S.resLang != lang::current()) { S.res = svLocalize(S.resEn); S.resLang = lang::current(); }   // language changed after solving
    ImVec2 avail = ImGui::GetContentRegionAvail();

    // ---- input card
    BeginCard("##solver_in", ImVec2(0, 0), true);
    ImGui::AlignTextToFramePadding();
    ImGui::PushFont(fonts.bold);
    ImGui::TextUnformatted(TR("Problem"));
    ImGui::PopFont();
    ImGui::SameLine();
    TextDim(TR("one equation, an inequality, or a system separated by ';' (use ^ for powers, |x| for abs, sqrt(), ln(), log2(), pi)"));
    float bw = 400 * dpiScale;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - bw);
    bool enter = ImGui::InputTextMultiline("##problem", S.input, sizeof S.input, ImVec2(ImGui::GetContentRegionAvail().x - bw, ImGui::GetFrameHeight() * 2.1f),
                                          ImGuiInputTextFlags_CtrlEnterForNewLine | ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::PushStyleColor(ImGuiCol_Button, col::accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(30, 90, 210, 255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(20, 70, 180, 255));
    ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
    bool solve = ImGui::Button((std::string("  ") + TR("Solve") + "  ").c_str(), ImVec2(110 * dpiScale, 0));
    ImGui::PopStyleColor(4);
    ImGui::SameLine();
    if (ImGui::Button(TR("Examples  \xE2\x96\xBE"))) ImGui::OpenPopup("##examples");
    ImGui::SameLine();
    if (ImGui::Button(TR("Clear"))) { S.input[0] = 0; S.solved = false; }
    if (ImGui::BeginPopup("##examples")) {
        const char* group = "";
        for (auto& e : kExamples) {
            if (std::strcmp(group, e.group) != 0) {
                group = e.group;
                ImGui::SeparatorText(TR(group));
            }
            if (ImGui::Selectable(e.text)) {
                std::strncpy(S.input, e.text, sizeof S.input - 1);
                solve = true;
            }
        }
        ImGui::EndPopup();
    }
    if (!S.solved || !S.res.availableMethods.empty()) {
        ImGui::TextUnformatted(TR("Quadratic method:"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(200 * dpiScale);
        {
            const char* names[4];
            for (int i = 0; i < 4; i++) names[i] = TR(kMethodNames[i]);
            if (ImGui::Combo("##method", &S.methodIdx, names, 4) && S.solved) solve = true;
        }
    }
    ImGui::EndGroup();
    if (enter || solve) doSolve();
    EndCard();

    avail = ImGui::GetContentRegionAvail();
    if (!S.solved) {
        TextDim("%s", svTr(supportedProblemsText()).c_str());
        return;
    }
    const SolveResult& r = S.res;
    float rightW = std::clamp(avail.x * 0.36f, 340.0f * dpiScale, 560.0f * dpiScale);
    float leftW = avail.x - rightW - ImGui::GetStyle().ItemSpacing.x;

    ImGui::BeginChild("##steps", ImVec2(leftW, avail.y), false);
    if (!r.ok) {
        BeginCard("##err", ImVec2(0, 0), true);
        ImGui::PushStyleColor(ImGuiCol_Text, col::bad);
        ImGui::PushFont(fonts.bold);
        ImGui::TextUnformatted(TR("This problem can't be solved here"));
        ImGui::PopFont();
        ImGui::PopStyleColor();
        ImGui::PushTextWrapPos(0);
        ImGui::TextUnformatted(r.error.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        TextDim(TR("What the solver understands:"));
        ImGui::PushTextWrapPos(0);
        TextDim("%s", svTr(supportedProblemsText()).c_str());
        ImGui::PopTextWrapPos();
        EndCard();
        // partial steps (if any)
        int idx = 1;
        for (auto& s : r.steps) drawStepCard(idx++, s, ImGui::GetContentRegionAvail().x - 4);
    } else {
        // header: type + original
        BeginCard("##hdr", ImVec2(0, 0), true);
        ImGui::PushFont(fonts.bold);
        ImGui::PushStyleColor(ImGuiCol_Text, col::accent);
        ImGui::TextUnformatted(r.typeLabel.c_str());
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::SameLine();
        TextDim("    %s", TR("original problem"));
        ImGui::PushFont(fonts.title);
        ImGui::PushTextWrapPos(0);
        ImGui::TextUnformatted(r.original.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        EndCard();
        float w = ImGui::GetContentRegionAvail().x - 2;
        int idx = 1;
        for (auto& s : r.steps) {
            drawStepCard(idx, s, w);
            if (s.kind == MathStep::Normal) idx++;
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();
    ImGui::BeginChild("##side", ImVec2(rightW, avail.y), false);
    if (r.ok) {
        BeginCard("##answer", ImVec2(0, 0), true);
        ImGui::PushFont(fonts.bold);
        ImGui::PushStyleColor(ImGuiCol_Text, col::good);
        ImGui::TextUnformatted(TR("Answer"));
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 70 * dpiScale);
        CopyButton(TR("Copy"), r.plainText());
        ImGui::PushFont(fonts.title);
        ImGui::PushTextWrapPos(0);
        for (auto& l : r.answerLines) ImGui::TextUnformatted(l.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        EndCard();

        if (r.isInequality || !r.solutions.empty() || (r.hasSet && r.set.isAll())) {
            BeginCard("##nline", ImVec2(0, 0), true);
            SectionTitle(TR("Number line"));
            drawNumberLine(r, ImGui::GetContentRegionAvail().x);
            if (r.isInequality) TextDim(TR("Filled dot: endpoint included.  Hollow dot: excluded."));
            EndCard();
        }
        if (r.plot.valid) {
            BeginCard("##graph", ImVec2(0, std::max(260.0f * dpiScale, ImGui::GetContentRegionAvail().y)), true);
            SectionTitle(TR("Graph"));
            ImVec2 sz(ImGui::GetContentRegionAvail().x, std::max(180.0f * dpiScale, ImGui::GetContentRegionAvail().y - 26 * dpiScale));
            drawPlot(r, sz);
            TextDim(TR("Drag to pan, scroll to zoom. Green dots mark the solution(s)."));
            EndCard();
        }
    }
    ImGui::EndChild();
}

}  // namespace ui
