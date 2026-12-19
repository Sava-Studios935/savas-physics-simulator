// Formula Lab tab: typeset physics formulas, a calculator that solves for any variable, and curves.
#include "app.h"
#include "lang.h"
#include "labio.h"
#include "shell.h"
#include "phys/derivations.h"
#include "phys/formulas.h"
#include "plotutil.h"
#include "typeset.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ui {
namespace {

using namespace phys;

struct FormulaState {
    int cat = -1;      // -1 = all
    int cur = 0;       // index in allFormulas()
    char search[64] = "";
    std::vector<double> values;
    int unknown = 0;
    int curFormula = -1;
    FormulaResult result;
    bool dirty = true;
    int xVar = 1;
    PView view;
    bool viewInit = false;
    bool first = true;
    int mode = 0;       // 0 = calculator, 1 = derivation
};
FormulaState F;

const std::vector<std::string>& cats() {
    static std::vector<std::string> c = formulaCategories();
    return c;
}

ImU32 catColor(const std::string& c) {
    static const ImU32 pal[] = {IM_COL32(47, 107, 230, 255), IM_COL32(214, 90, 70, 255), IM_COL32(30, 150, 85, 255), IM_COL32(170, 90, 200, 255),
                                IM_COL32(232, 140, 20, 255), IM_COL32(0, 150, 160, 255), IM_COL32(200, 60, 140, 255), IM_COL32(110, 120, 40, 255)};
    auto& cs = cats();
    for (size_t i = 0; i < cs.size(); i++)
        if (cs[i] == c) return pal[i % 8];
    return pal[0];
}

bool lower_contains(const std::string& h, const std::string& n) {
    if (n.empty()) return true;
    auto lw = [](std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; };
    return lw(h).find(lw(n)) != std::string::npos;
}

void selectFormula(int idx) {
    F.cur = idx;
    const Formula& f = allFormulas()[idx];
    F.values.clear();
    for (auto& v : f.vars) F.values.push_back(v.def);
    F.unknown = 0;
    F.curFormula = idx;
    F.dirty = true;
    F.xVar = f.vars.size() > 1 ? 1 : 0;
    F.viewInit = false;
}

double linkValue(const SandboxLink& l, const std::string& key, bool& ok) {
    ok = true;
    if (key == "mass") return l.mass;
    if (key == "speed") return l.speed;
    if (key == "height") return l.height;
    if (key == "g") return l.g;
    if (key == "radius") return l.radius;
    if (key == "charge") return l.charge;
    if (key == "accel") return l.accel;
    if (key == "slope") return l.angleDeg;
    if (key == "rho") return l.rho;
    if (key == "area") return l.area;
    if (key == "mu") return l.mu;
    if (key == "ke") return l.ke;
    if (key == "pe") return l.pe;
    if (key == "momentum") return l.momentum;
    ok = false;
    return 0;
}

void recompute() {
    const Formula& f = allFormulas()[F.cur];
    F.result = solveFormula(f, F.unknown, F.values);
    if (F.result.ok) F.values[F.unknown] = F.result.value;
    F.dirty = false;
}

void drawCurve(const Formula& f, ImVec2 size) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##curve", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    bool hov = ImGui::IsItemHovered();
    F.view.a = p0;
    F.view.b = ImVec2(p0.x + size.x, p0.y + size.y);
    int xi = F.xVar, yi = F.unknown;
    if (xi == yi) return;
    double xv = F.values[xi];
    double yv = F.values[yi];
    std::vector<double> vals = F.values;
    if (!F.viewInit) {
        F.viewInit = true;
        double x0 = xv > 0 ? 0 : xv * 2, x1 = xv > 0 ? xv * 2 : (xv < 0 ? 0 : 1);
        if (xv == 0) { x0 = -1; x1 = 1; }
        double ymax = std::fabs(yv) > 0 ? std::fabs(yv) * 2 : 1;
        double ymin = yv >= 0 ? 0 : -ymax;
        if (yv < 0) ymax = 0;
        F.view.fit(x0, x1, ymin - (ymax - ymin) * 0.05, ymax + (ymax - ymin) * 0.1);
    }
    plotInteract(F.view, hov);
    dl->AddRectFilled(F.view.a, F.view.b, col::canvas, 8);
    drawGrid(dl, F.view);
    dl->PushClipRect(F.view.a, F.view.b, true);
    int w = (int)size.x;
    int step = 4;
    bool pen = false;
    ImVec2 last;
    ImU32 c = catColor(f.category);
    // The curve costs a full solve per sample, so the samples are cached and recomputed only when something that affects them changes.
    struct CurveCache { const Formula* f = nullptr; int xi = -1, yi = -1, w = -1; double xa = 0, xb = 0; std::vector<double> vals, xs, ys; };
    static CurveCache cc;
    double xa = F.view.wx(F.view.a.x), xb = F.view.wx(F.view.a.x + w);
    if (cc.f != &f || cc.xi != xi || cc.yi != yi || cc.w != w || cc.xa != xa || cc.xb != xb || cc.vals != vals) {
        cc.f = &f; cc.xi = xi; cc.yi = yi; cc.w = w; cc.xa = xa; cc.xb = xb; cc.vals = vals;
        cc.xs.clear(); cc.ys.clear();
        for (int i = 0; i <= w; i += step) {
            double x = F.view.wx(F.view.a.x + i);
            cc.xs.push_back(x);
            cc.ys.push_back(formulaCurve(f, yi, xi, x, vals));
        }
    }
    for (size_t k = 0; k < cc.xs.size(); k++) {
        double x = cc.xs[k], y = cc.ys[k];
        if (!std::isfinite(y)) { pen = false; continue; }
        ImVec2 sp = F.view.toScreen(x, y);
        if (pen) dl->AddLine(last, sp, c, 2.6f);
        last = sp;
        pen = true;
    }
    if (std::isfinite(yv)) {
        ImVec2 pt = F.view.toScreen(xv, yv);
        drawDashedLine(dl, ImVec2(pt.x, F.view.b.y), pt, IM_COL32(100, 100, 120, 160), 1.0f);
        dl->AddCircleFilled(pt, 6 * dpiScale, IM_COL32(255, 255, 255, 255));
        dl->AddCircle(pt, 6 * dpiScale, c, 0, 2.6f);
    }
    dl->PopClipRect();
    dl->AddRect(F.view.a, F.view.b, col::border, 8);
    // axis captions
    std::string xl = std::string(TR(f.vars[xi].name.c_str())) + " (" + f.vars[xi].unit + ")", yl = std::string(TR(f.vars[yi].name.c_str())) + " (" + f.vars[yi].unit + ")";
    dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(F.view.b.x - 8 - fonts.small->CalcTextSizeA(fonts.small->FontSize, FLT_MAX, 0, xl.c_str()).x, F.view.b.y - fonts.small->FontSize - 6), col::textDim, xl.c_str());
    dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(F.view.a.x + 8, F.view.a.y + 6), col::textDim, yl.c_str());
    if (hov) {
        double mx = F.view.wx(ImGui::GetIO().MousePos.x);
        double my = formulaCurve(f, yi, xi, mx, vals);
        if (std::isfinite(my)) {
            ImVec2 pt = F.view.toScreen(mx, my);
            dl->AddCircleFilled(pt, 4, c);
            char b[128];
            std::snprintf(b, sizeof b, "%s = %s,  %s = %s", f.vars[xi].sym.c_str(), formatNumber(mx, 4).c_str(), f.vars[yi].sym.c_str(), formatNumber(my, 4).c_str());
            ImGui::SetTooltip("%s", b);
        }
    }
}

}  // namespace

std::string formulasSnapshot() {
    const auto& all = allFormulas();
    if (F.first) { F.first = false; for (size_t i = 0; i < all.size(); i++) if (all[i].title == "Newton's second law") { selectFormula((int)i); break; } if (F.curFormula < 0) selectFormula(0); }
    std::string o;
    o += "formula " + labEnc(all[F.curFormula].title) + "\n";
    o += labLine("fui", {(double)F.cat, (double)F.unknown, (double)F.xVar, (double)F.mode, (double)F.viewInit});
    o += "search " + labEnc(F.search) + "\n";
    o += "values";
    char b[40];
    for (double v : F.values) { std::snprintf(b, sizeof b, " %.17g", v); o += b; }
    o += "\n";
    o += labLine("view", {F.view.cx, F.view.cy, F.view.sx, F.view.sy});
    return o;
}
bool formulasRestore(const std::string& body) {
    LabText t(body);
    const auto& all = allFormulas();
    std::string title = labDec(t.str("formula"));
    int idx = -1;
    for (size_t i = 0; i < all.size(); i++) if (all[i].title == title) idx = (int)i;
    if (idx < 0) return false;
    auto vals = t.get("values");
    if (!vals || vals->size() - 1 != all[idx].vars.size()) return false;
    F.first = false;
    selectFormula(idx);
    for (size_t i = 0; i < F.values.size(); i++) { double v = std::atof((*vals)[i + 1].c_str()); if (std::isfinite(v)) F.values[i] = v; }
    F.cat = (int)t.num("fui", -1, 1); F.unknown = std::clamp((int)t.num("fui", 0, 2), 0, (int)all[idx].vars.size() - 1);
    F.xVar = std::clamp((int)t.num("fui", 1, 3), 0, (int)all[idx].vars.size() - 1); F.mode = t.num("fui", 0, 4) != 0 ? 1 : 0;
    std::snprintf(F.search, sizeof F.search, "%s", labDec(t.str("search")).c_str());
    double sx = t.num("view", 0, 3), sy = t.num("view", 0, 4);
    if (t.num("fui", 0, 5) != 0 && sx > 0 && sy > 0) { F.view.cx = t.num("view", 0, 1); F.view.cy = t.num("view", 0, 2); F.view.sx = sx; F.view.sy = sy; F.viewInit = true; } else F.viewInit = false;
    F.dirty = true;
    return true;
}

void tabFormulas() {
    const auto& all = allFormulas();
    if (F.first) {
        F.first = false;
        for (size_t i = 0; i < all.size(); i++)
            if (all[i].title == "Newton's second law") { selectFormula((int)i); break; }
        if (F.curFormula < 0) selectFormula(0);
    }
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float catW = 215 * dpiScale;
    float listW = std::clamp(avail.x * 0.30f, 330.0f * dpiScale, 460.0f * dpiScale);
    float calcW = avail.x - catW - listW - 2 * ImGui::GetStyle().ItemSpacing.x;

    // ---- categories
    ImGui::BeginChild("##cats", ImVec2(catW, avail.y), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    SectionTitle(TR("Topics"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputTextWithHint("##search", TR("Search formulas\xE2\x80\xA6"), F.search, sizeof F.search);
    ImGui::Spacing();
    float bw = ImGui::GetContentRegionAvail().x;
    if (PillButton(TR("All formulas"), F.cat == -1, ImVec2(bw, 0))) F.cat = -1;
    for (size_t i = 0; i < cats().size(); i++) {
        ImGui::PushStyleColor(ImGuiCol_Text, catColor(cats()[i]));
        ImGui::Text("\xE2\x97\x8F");
        ImGui::PopStyleColor();
        ImGui::SameLine();
        if (PillButton(TR(cats()[i].c_str()), F.cat == (int)i, ImVec2(ImGui::GetContentRegionAvail().x, 0))) F.cat = (int)i;
    }
    ImGui::Spacing();
    SectionTitle(TR("Constants"));
    TextDim("%s", TR("Click a constant to copy its value."));
    {
        std::string lastG;
        bool open = false;
        bool firstG = true;
        for (auto& c : physicalConstants()) {
            if (c.group != lastG) {
                if (open) ImGui::TreePop();
                lastG = c.group;
                ImGui::PushStyleColor(ImGuiCol_Text, col::accent);
                open = ImGui::TreeNodeEx(TR(c.group.c_str()), firstG ? ImGuiTreeNodeFlags_DefaultOpen : 0);
                ImGui::PopStyleColor();
                firstG = false;
            }
            if (!open) continue;
            ImGui::PushID(c.name.c_str());
            ImVec2 p0 = ImGui::GetCursorScreenPos();
            ImGui::PushFont(fonts.small);
            ImGui::TextUnformatted(TR(c.name.c_str()));
            ImGui::PopFont();
            tex::widget(c.tex + " = " + formatNumber(c.value, 6) + (c.unit.empty() ? std::string() : "\\,\\mathrm{" + c.unit + "}"), 14.0f * dpiScale, col::text);
            ImVec2 p1 = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(p0);
            ImGui::InvisibleButton("##cc", ImVec2(ImGui::GetContentRegionAvail().x, std::max(1.0f, p1.y - p0.y)));
            if (ImGui::IsItemHovered()) { ImGui::SetTooltip("%s", TR("Click to copy the value")); ImGui::GetWindowDrawList()->AddRectFilled(p0, ImVec2(p0.x + ImGui::GetItemRectSize().x, p1.y), IM_COL32(47, 107, 230, 18), 4); }
            if (ImGui::IsItemClicked()) ImGui::SetClipboardText(formatNumber(c.value, 10).c_str());
            ImGui::SetCursorScreenPos(p1);
            ImGui::PopID();
        }
        if (open) ImGui::TreePop();
    }
    ImGui::EndChild();
    ImGui::SameLine();

    // ---- list of formula cards
    ImGui::BeginChild("##flist", ImVec2(listW, avail.y), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    int shown = 0;
    std::string lastCat;
    // per-frame work kept small: measured sizes and lower-cased search text are cached, and cards outside the visible area are not drawn
    static std::vector<tex::Size> sizeCache;
    static float sizeCacheFs = -1;
    static std::vector<std::string> hay;
    static int hayLang = -1;
    const float cardFs = 22.0f * dpiScale;
    if (sizeCacheFs != cardFs || sizeCache.size() != all.size()) {
        sizeCache.assign(all.size(), tex::Size{0, 0, 0});
        sizeCacheFs = cardFs;
        for (size_t i = 0; i < all.size(); i++) sizeCache[i] = tex::measure(all[i].tex, cardFs);
    }
    const bool searching = F.search[0] != 0;
    if (searching && (hayLang != lang::current() || hay.size() != all.size())) {
        hayLang = lang::current();
        hay.assign(all.size(), std::string());
        for (size_t i = 0; i < all.size(); i++) {
            std::string h = std::string(TR(all[i].title.c_str())) + " " + TR(all[i].note.c_str()) + " " + TR(all[i].category.c_str());
            for (auto& c : h) c = (char)std::tolower((unsigned char)c);
            hay[i] = h;
        }
    }
    std::string needle = F.search;
    for (auto& c : needle) c = (char)std::tolower((unsigned char)c);
    const ImVec2 clipMin = ImGui::GetWindowDrawList()->GetClipRectMin(), clipMax = ImGui::GetWindowDrawList()->GetClipRectMax();
    for (size_t i = 0; i < all.size(); i++) {
        const Formula& f = all[i];
        if (F.cat >= 0 && f.category != cats()[F.cat]) continue;
        if (searching && hay[i].find(needle) == std::string::npos) continue;
        if (F.cat < 0 && f.category != lastCat) {
            lastCat = f.category;
            ImGui::PushFont(fonts.bold);
            ImGui::PushStyleColor(ImGuiCol_Text, catColor(f.category));
            ImGui::TextUnformatted(TR(f.category.c_str()));
            ImGui::PopStyleColor();
            ImGui::PopFont();
        }
        ImVec2 p = ImGui::GetCursorScreenPos();
        float w = ImGui::GetContentRegionAvail().x;
        const tex::Size ts = sizeCache[i];
        float h = ImGui::GetTextLineHeight() + ts.h() + 22 * dpiScale;
        shown++;
        if (p.y + h < clipMin.y - 4 || p.y > clipMax.y + 4) {   // off-screen: only reserve the space
            ImGui::Dummy(ImVec2(w, h));
            ImGui::Dummy(ImVec2(0, 2));
            continue;
        }
        ImGui::PushID((int)i);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        bool selected = (int)i == F.cur;
        ImGui::InvisibleButton("##card", ImVec2(w, h));
        bool hov = ImGui::IsItemHovered();
        if (ImGui::IsItemClicked()) selectFormula((int)i);
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), selected ? IM_COL32(231, 238, 253, 255) : (hov ? IM_COL32(244, 247, 253, 255) : IM_COL32(250, 251, 254, 255)), 8);
        dl->AddRect(p, ImVec2(p.x + w, p.y + h), selected ? col::accent : col::border, 8, 0, selected ? 2.0f : 1.0f);
        dl->AddRectFilled(p, ImVec2(p.x + 4 * dpiScale, p.y + h), catColor(f.category), 8, ImDrawFlags_RoundCornersLeft);
        dl->AddText(fonts.bold, fonts.bold->FontSize * 0.95f, ImVec2(p.x + 14 * dpiScale, p.y + 6 * dpiScale), col::text, TR(f.title.c_str()));
        float fs = cardFs;
        if (ts.w > w - 28 * dpiScale) fs *= (w - 28 * dpiScale) / ts.w;
        tex::draw(dl, f.tex, ImVec2(p.x + 16 * dpiScale, p.y + ImGui::GetTextLineHeight() + 12 * dpiScale), fs, col::text);
        ImGui::PopID();
        ImGui::Dummy(ImVec2(0, 2));
    }
    if (!shown) TextDim(TR("No formula matches \"%s\"."), F.search);
    ImGui::EndChild();
    ImGui::SameLine();

    // ---- calculator
    ImGui::BeginChild("##fcalc", ImVec2(calcW, avail.y), false);
    const Formula& f = all[F.cur];
    BeginCard("##fhead", ImVec2(0, 0), true);
    ImGui::PushFont(fonts.title);
    ImGui::PushStyleColor(ImGuiCol_Text, catColor(f.category));
    ImGui::TextUnformatted(TR(f.title.c_str()));
    ImGui::PopStyleColor();
    ImGui::PopFont();
    ImGui::SameLine();
    TextDim("   %s", TR(f.category.c_str()));
    ImGui::Spacing();
    tex::widget(f.tex, 40.0f * dpiScale, col::text, true);
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(TR(f.note.c_str()));
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    EndCard();

    {
        const Derivation* dv = findDerivation(f.title);
        ImGui::Spacing();
        if (PillButton(TR("Calculator"), F.mode == 0)) F.mode = 0;
        ImGui::SameLine();
        if (PillButton(TR("Derivation"), F.mode == 1)) F.mode = 1;
        ImGui::SameLine();
        TextDim("%s", !dv ? TR("no derivation yet") : dv->kind == 0 ? TR("derivation available") : TR("law or definition"));
        ImGui::Spacing();
        if (F.mode == 1) {
            BeginCard("##fder", ImVec2(0, 0), true);
            SectionTitle(TR("Where does this formula come from?"));
            if (!dv) {
                ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
                ImGui::PushTextWrapPos(0);
                ImGui::TextUnformatted(TR("No derivation has been written for this formula yet. Only part of the formulas have one (about a third); the others are definitions, experimental laws or still missing."));
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();
            } else {
                if (dv->kind == 1) {
                    ImGui::PushFont(fonts.bold);
                    ImGui::TextUnformatted(TR("This is a law or a definition, not something that can be derived from simpler facts."));
                    ImGui::PopFont();
                    ImGui::Spacing();
                }
                int n = 1;
                for (auto& st : dv->steps) {
                    ImGui::PushTextWrapPos(0);
                    if (dv->kind == 0) ImGui::Text("%d.  %s", n++, TR(st.text.c_str()));
                    else ImGui::TextUnformatted(TR(st.text.c_str()));
                    ImGui::PopTextWrapPos();
                    if (!st.tex.empty()) {
                        ImGui::Spacing();
                        tex::widget(st.tex, 26.0f * dpiScale, col::text, true);
                    }
                    ImGui::Spacing();
                    ImGui::Spacing();
                }
                if (dv->kind == 0) {
                    ImGui::Separator();
                    ImGui::PushStyleColor(ImGuiCol_Text, col::good);
                    tex::widget(f.tex, 30.0f * dpiScale, col::good, true);
                    ImGui::PopStyleColor();
                    TextDim("%s", TR("This is the formula that was to be shown. (Q.E.D.)"));
                }
            }
            EndCard();
            ImGui::EndChild();
            return;
        }
    }

    BeginCard("##fvars", ImVec2(0, 0), true);
    SectionTitle(TR("Calculator"));
    TextDim(TR("Choose the unknown with the round button \xE2\x80\x94 it is computed from all the other values. Edit any number."));
    SandboxLink link = sandboxLink();
    bool anyLink = false;
    for (auto& v : f.vars) { bool ok; linkValue(link, v.link, ok); anyLink |= ok && !v.link.empty(); }
    if (anyLink) {
        if (link.has) {
            if (ImGui::Button(TR("Use values of the object selected in the Sandbox"))) {
                for (size_t i = 0; i < f.vars.size(); i++) {
                    bool ok;
                    double v = linkValue(link, f.vars[i].link, ok);
                    if (ok && !f.vars[i].link.empty() && (int)i != F.unknown) F.values[i] = v;
                }
                F.dirty = true;
            }
        } else TextDim(TR("Tip: select a moving object in the Physics Sandbox to copy its mass, speed, \xE2\x80\xA6 here."));
    }
    if (ImGui::BeginTable("##vars", 4, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("solve", ImGuiTableColumnFlags_WidthFixed, 30 * dpiScale);
        ImGui::TableSetupColumn("sym", ImGuiTableColumnFlags_WidthFixed, 90 * dpiScale);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 3.0f);
        ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, 3.0f);
        for (size_t i = 0; i < f.vars.size(); i++) {
            const FVar& v = f.vars[i];
            ImGui::TableNextRow(0, 34 * dpiScale);
            ImGui::PushID((int)i);
            ImGui::TableNextColumn();
            bool isU = (int)i == F.unknown;
            if (ImGui::RadioButton("##u", isU)) { F.unknown = (int)i; F.dirty = true; if (F.xVar == F.unknown) F.xVar = (F.unknown + 1) % (int)f.vars.size(); F.viewInit = false; }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(TR("Solve for this variable"));
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            tex::Size s = tex::measure(v.tex, 22.0f * dpiScale);
            ImVec2 cp = ImGui::GetCursorScreenPos();
            tex::draw(ImGui::GetWindowDrawList(), v.tex, ImVec2(cp.x, cp.y + (ImGui::GetFrameHeight() - s.h()) * 0.5f), 22.0f * dpiScale, isU ? col::accent : col::text);
            ImGui::Dummy(ImVec2(s.w, ImGui::GetFrameHeight()));
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 70 * dpiScale);
            if (isU) {
                char b[64];
                std::snprintf(b, sizeof b, "%s", F.result.ok ? formatNumber(F.result.value, 7).c_str() : "\xE2\x80\x94");
                ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGui::ColorConvertU32ToFloat4(col::accentSoft));
                ImGui::InputText("##res", b, sizeof b, ImGuiInputTextFlags_ReadOnly);
                ImGui::PopStyleColor();
            } else {
                if (ImGui::InputDouble("##val", &F.values[i], 0, 0, "%.8g", ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) F.dirty = true;
                if (ImGui::IsItemDeactivatedAfterEdit()) F.dirty = true;
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(v.unit.empty() ? " " : v.unit.c_str());
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
            ImGui::TextUnformatted((std::string(TR(v.name.c_str())) + (v.constant ? std::string(" (") + TR("constant") + ")" : std::string())).c_str());
            ImGui::PopStyleColor();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::SameLine();
    if (ImGui::Button(TR("Reset to defaults"))) selectFormula(F.cur);
    {
        static int lastLang = -1;
        if (lastLang != lang::current()) {
            lastLang = lang::current();
            phys::setFormulaTranslator([](const char* k) { return std::string(TR(k)); });
            F.dirty = true;
        }
    }
    if (F.dirty) recompute();
    EndCard();

    BeginCard("##fres", ImVec2(0, 0), true);
    SectionTitle(TR("Result"));
    if (F.result.ok) {
        const FVar& u = f.vars[F.unknown];
        ImGui::PushFont(fonts.title);
        ImGui::PushStyleColor(ImGuiCol_Text, col::good);
        std::string r = u.tex + " = " + formatNumber(F.result.value, 6) + (u.unit.empty() ? "" : "\\;\\mathrm{" + u.unit + "}");
        tex::widget(r, 30.0f * dpiScale, col::good);
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 60 * dpiScale);
        CopyButton(TR("Copy"), formatNumber(F.result.value, 8));
        ImGui::Spacing();
        for (auto& s : F.result.steps) {
            ImGui::PushTextWrapPos(0);
            ImGui::TextUnformatted(s.c_str());
            ImGui::PopTextWrapPos();
        }
    } else {
        ImGui::PushStyleColor(ImGuiCol_Text, col::bad);
        ImGui::PushTextWrapPos(0);
        ImGui::TextUnformatted(F.result.error.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }
    EndCard();

    if (F.result.ok && f.vars.size() > 1) {
        BeginCard("##fcurve", ImVec2(0, std::max(280.0f * dpiScale, ImGui::GetContentRegionAvail().y)), true);
        SectionTitle(TR("How does the result depend on one variable?"));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(TR("Vary:"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(220 * dpiScale);
        if (ImGui::BeginCombo("##xv", TR(f.vars[F.xVar].name.c_str()))) {
            for (size_t i = 0; i < f.vars.size(); i++) {
                if ((int)i == F.unknown) continue;
                if (ImGui::Selectable(TR(f.vars[i].name.c_str()), (int)i == F.xVar)) { F.xVar = (int)i; F.viewInit = false; }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button(TR("Reset view"))) F.viewInit = false;
        ImGui::SameLine();
        TextDim(TR("All other values stay fixed. Scroll to zoom, drag to pan."));
        drawCurve(f, ImVec2(ImGui::GetContentRegionAvail().x, std::max(160.0f * dpiScale, ImGui::GetContentRegionAvail().y - 4)));
        EndCard();
    }
    ImGui::EndChild();
}

}  // namespace ui
