#include "typeset.h"
#include "app.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <vector>

namespace tex {
namespace {

struct N {
    enum T { Text, Row, Frac, Script, Sqrt, Accent, Paren, Space } t = Row;
    std::string s;       // text / accent kind / left bracket
    std::string r;       // right bracket
    std::vector<N> k;    // children
    float sp = 0;        // Space width (em)
    bool op = false;     // text is an operator (affects spacing decisions)
};

const std::map<std::string, std::string>& symbols() {
    static const std::map<std::string, std::string> m = {
        {"alpha", "\xCE\xB1"}, {"beta", "\xCE\xB2"}, {"gamma", "\xCE\xB3"}, {"delta", "\xCE\xB4"},
        {"epsilon", "\xCE\xB5"}, {"varepsilon", "\xCE\xB5"}, {"zeta", "\xCE\xB6"}, {"eta", "\xCE\xB7"},
        {"theta", "\xCE\xB8"}, {"vartheta", "\xCE\xB8"}, {"iota", "\xCE\xB9"}, {"kappa", "\xCE\xBA"},
        {"lambda", "\xCE\xBB"}, {"mu", "\xCE\xBC"}, {"nu", "\xCE\xBD"}, {"xi", "\xCE\xBE"},
        {"pi", "\xCF\x80"}, {"rho", "\xCF\x81"}, {"sigma", "\xCF\x83"}, {"tau", "\xCF\x84"},
        {"upsilon", "\xCF\x85"}, {"phi", "\xCF\x86"}, {"varphi", "\xCF\x86"}, {"chi", "\xCF\x87"},
        {"psi", "\xCF\x88"}, {"omega", "\xCF\x89"},
        {"Gamma", "\xCE\x93"}, {"Delta", "\xCE\x94"}, {"Theta", "\xCE\x98"}, {"Lambda", "\xCE\x9B"},
        {"Xi", "\xCE\x9E"}, {"Pi", "\xCE\xA0"}, {"Sigma", "\xCE\xA3"}, {"Phi", "\xCE\xA6"},
        {"Psi", "\xCE\xA8"}, {"Omega", "\xCE\xA9"},
        {"cdot", "\xC2\xB7"}, {"times", "\xC3\x97"}, {"pm", "\xC2\xB1"}, {"mp", "\xE2\x88\x93"},
        {"le", "\xE2\x89\xA4"}, {"leq", "\xE2\x89\xA4"}, {"ge", "\xE2\x89\xA5"}, {"geq", "\xE2\x89\xA5"},
        {"ne", "\xE2\x89\xA0"}, {"neq", "\xE2\x89\xA0"}, {"approx", "\xE2\x89\x88"}, {"propto", "\xE2\x88\x9D"},
        {"infty", "\xE2\x88\x9E"}, {"partial", "\xE2\x88\x82"}, {"nabla", "\xE2\x88\x87"},
        {"to", "\xE2\x86\x92"}, {"rightarrow", "\xE2\x86\x92"}, {"Rightarrow", "\xE2\x87\x92"},
        {"leftrightarrow", "\xE2\x86\x94"}, {"Leftrightarrow", "\xE2\x87\x94"}, {"circ", "\xC2\xB0"},
        {"degree", "\xC2\xB0"}, {"hbar", "\xE2\x84\x8F"}, {"ell", "\xE2\x84\x93"}, {"sum", "\xCE\xA3"},
        {"in", "\xE2\x88\x88"}, {"cup", "\xE2\x88\xAA"}, {"cap", "\xE2\x88\xA9"}, {"emptyset", "\xE2\x88\x85"},
        {"perp", "\xE2\x8A\xA5"}, {"parallel", "\xE2\x88\xA5"}, {"angle", "\xE2\x88\xA0"}, {"sim", "\xE2\x88\xBC"},
        {"ldots", "\xE2\x80\xA6"}, {"dots", "\xE2\x80\xA6"}, {"int", "\xE2\x88\xAB"}, {"oint", "\xE2\x88\xAE"},
        {"equiv", "\xE2\x89\xA1"}, {"ll", "\xE2\x89\xAA"}, {"gg", "\xE2\x89\xAB"}, {"mathbb{R}", "\xE2\x84\x9D"},
        {"R", "\xE2\x84\x9D"}, {"lt", "<"}, {"gt", ">"},
    };
    return m;
}

bool isOperatorSym(const std::string& s) {
    static const char* ops[] = {"=", "<", ">", "\xE2\x89\xA4", "\xE2\x89\xA5", "\xE2\x89\xA0", "\xE2\x89\x88", "\xE2\x88\x9D",
                                "\xE2\x86\x92", "\xE2\x87\x92", "\xE2\x86\x94", "\xE2\x87\x94", "\xE2\x89\xA1", "\xE2\x88\x88", "\xE2\x88\xBC"};
    for (auto o : ops) if (s == o) return true;
    return false;
}

struct Parser {
    const std::string& s;
    size_t i = 0;
    explicit Parser(const std::string& str) : s(str) {}

    static N text(const std::string& t, bool op = false) { N n; n.t = N::Text; n.s = t; n.op = op; return n; }
    static N space(float em) { N n; n.t = N::Space; n.sp = em; return n; }

    std::string group() {  // reads {...} (balanced) or one token; returns inner source
        skipWs();
        if (i >= s.size()) return "";
        if (s[i] == '{') {
            int depth = 0;
            size_t st = i + 1;
            for (; i < s.size(); i++) {
                if (s[i] == '{') depth++;
                else if (s[i] == '}') { depth--; if (depth == 0) break; }
            }
            std::string in = s.substr(st, i - st);
            if (i < s.size()) i++;
            return in;
        }
        if (s[i] == '\\') {
            size_t st = i++;
            while (i < s.size() && std::isalpha((unsigned char)s[i])) i++;
            if (i == st + 1 && i < s.size()) i++;
            return s.substr(st, i - st);
        }
        // one UTF-8 character
        size_t st = i++;
        while (i < s.size() && ((unsigned char)s[i] & 0xC0) == 0x80) i++;
        return s.substr(st, i - st);
    }
    void skipWs() { while (i < s.size() && s[i] == ' ') i++; }

    static N sub(const std::string& src) {
        Parser p(src);
        return p.row(false);
    }

    N row(bool untilRight) {
        N r;
        r.t = N::Row;
        while (i < s.size()) {
            char c = s[i];
            if (untilRight && c == '\\' && s.compare(i, 6, "\\right") == 0) break;
            if (c == ' ') { i++; continue; }
            if (c == '^' || c == '_') {
                i++;
                std::string g = group();
                N base;
                if (!r.k.empty()) { base = r.k.back(); r.k.pop_back(); }
                else base = text("");
                if (base.t == N::Script && base.k.size() == 3) {
                    // x_a^b or x^a_b: fill the empty slot
                    int slot = (c == '^') ? 1 : 2;
                    if (base.k[slot].k.empty() && base.k[slot].t == N::Row) { base.k[slot] = sub(g); r.k.push_back(base); continue; }
                }
                N sc;
                sc.t = N::Script;
                N empty; empty.t = N::Row;
                sc.k = {base, empty, empty};
                sc.k[(c == '^') ? 1 : 2] = sub(g);
                r.k.push_back(sc);
                continue;
            }
            if (c == '{') { std::string g = group(); r.k.push_back(sub(g)); continue; }
            if (c == '\\') { command(r); continue; }
            if (std::isdigit((unsigned char)c) || (c == '.' && i + 1 < s.size() && std::isdigit((unsigned char)s[i + 1]))) {
                size_t st = i;
                while (i < s.size() && (std::isdigit((unsigned char)s[i]) || s[i] == '.')) i++;
                r.k.push_back(text(s.substr(st, i - st)));
                continue;
            }
            if (c == '=' || c == '<' || c == '>') {
                i++;
                r.k.push_back(space(0.28f));
                r.k.push_back(text(std::string(1, c), true));
                r.k.push_back(space(0.28f));
                continue;
            }
            if (c == '+' || c == '-') {
                i++;
                bool binary = !r.k.empty();
                if (binary) {
                    const N& p = r.k.back();
                    if (p.t == N::Text && (p.op || p.s == "(" || p.s == "[" || p.s == ",")) binary = false;
                    if (p.t == N::Space) binary = false;
                }
                std::string glyph = (c == '-') ? "\xE2\x88\x92" : "+";
                if (binary) {
                    r.k.push_back(space(0.22f));
                    r.k.push_back(text(glyph, true));
                    r.k.push_back(space(0.22f));
                } else r.k.push_back(text(glyph, true));
                continue;
            }
            if (c == ',') { i++; r.k.push_back(text(",")); r.k.push_back(space(0.16f)); continue; }
            // generic single UTF-8 character
            size_t st = i++;
            while (i < s.size() && ((unsigned char)s[i] & 0xC0) == 0x80) i++;
            std::string ch = s.substr(st, i - st);
            N t = text(ch);
            if (isOperatorSym(ch)) { r.k.push_back(space(0.28f)); t.op = true; r.k.push_back(t); r.k.push_back(space(0.28f)); }
            else r.k.push_back(t);
        }
        return r;
    }

    void command(N& r) {
        size_t st = ++i;
        if (i < s.size() && !std::isalpha((unsigned char)s[i])) {
            char c = s[i++];
            if (c == ',') r.k.push_back(space(0.17f));
            else if (c == ';') r.k.push_back(space(0.28f));
            else if (c == ':') r.k.push_back(space(0.22f));
            else if (c == '!') r.k.push_back(space(-0.1f));
            else if (c == '{' || c == '}' ) r.k.push_back(text(std::string(1, c)));
            else if (c == '\\') r.k.push_back(space(0.5f));
            else if (c == ' ') r.k.push_back(space(0.28f));
            else r.k.push_back(text(std::string(1, c)));
            return;
        }
        while (i < s.size() && std::isalpha((unsigned char)s[i])) i++;
        std::string name = s.substr(st, i - st);
        if (name == "frac" || name == "dfrac") {
            N f; f.t = N::Frac;
            std::string a = group(), b = group();
            f.k = {sub(a), sub(b)};
            r.k.push_back(f);
        } else if (name == "sqrt") {
            skipWs();
            N q; q.t = N::Sqrt;
            N idx; idx.t = N::Row;
            if (i < s.size() && s[i] == '[') {
                size_t e = s.find(']', i);
                if (e != std::string::npos) { idx = sub(s.substr(i + 1, e - i - 1)); i = e + 1; }
            }
            std::string a = group();
            q.k = {sub(a), idx};
            r.k.push_back(q);
        } else if (name == "vec" || name == "hat" || name == "bar" || name == "dot" || name == "ddot" || name == "overline" || name == "tilde") {
            N a; a.t = N::Accent; a.s = name;
            std::string g = group();
            a.k = {sub(g)};
            r.k.push_back(a);
        } else if (name == "text" || name == "mathrm" || name == "mathcal" || name == "operatorname" || name == "textbf" || name == "mathbf") {
            std::string g = group();
            r.k.push_back(text(g));
        } else if (name == "left") {
            std::string l = group();
            N p; p.t = N::Paren; p.s = l;
            N in = row(true);
            if (s.compare(i, 6, "\\right") == 0) { i += 6; p.r = group(); }
            p.k = {in};
            r.k.push_back(p);
        } else if (name == "quad") r.k.push_back(space(1.0f));
        else if (name == "qquad") r.k.push_back(space(2.0f));
        else if (name == "sin" || name == "cos" || name == "tan" || name == "ln" || name == "log" || name == "exp" ||
                 name == "arcsin" || name == "arccos" || name == "arctan" || name == "max" || name == "min" || name == "lim" || name == "det") {
            r.k.push_back(text(name));
            r.k.push_back(space(0.12f));
        } else {
            auto it = symbols().find(name);
            if (it != symbols().end()) {
                bool op = isOperatorSym(it->second);
                if (op) r.k.push_back(space(0.28f));
                N t = text(it->second, op);
                r.k.push_back(t);
                if (op) r.k.push_back(space(0.28f));
            } else r.k.push_back(text("\\" + name));
        }
    }
};

// ---------------- layout + drawing -----------------
struct M { float w, asc, desc; };

float textW(const std::string& s, float size) {
    if (s.empty()) return 0;
    float bs;
    ImFont* f = ui::texFont(size, &bs);
    return f->CalcTextSizeA(bs, FLT_MAX, 0, s.c_str()).x;
}

M measureN(const N& n, float sz);

M measureRow(const std::vector<N>& k, float sz) {
    M m{0, sz * 0.52f, sz * 0.18f};
    for (auto& c : k) {
        M cm = measureN(c, sz);
        m.w += cm.w;
        m.asc = std::max(m.asc, cm.asc);
        m.desc = std::max(m.desc, cm.desc);
    }
    return m;
}

float supRaise(const M& base, float sz, float ssz) {
    float r = 0.40f * sz;
    if (base.asc > 0.9f * sz) r = std::max(r, base.asc - 0.55f * ssz);
    return r;
}
float subDrop(const M& base, float sz) {
    float d = 0.16f * sz;
    if (base.desc > 0.3f * sz) d += base.desc - 0.2f * sz;
    return d;
}

M measureN(const N& n, float sz) {
    switch (n.t) {
        case N::Text: {
            float asc = 0.74f * sz, desc = 0.0f;
            bool hasDesc = false;
            for (char c : n.s) if (c == 'g' || c == 'p' || c == 'q' || c == 'y' || c == 'j' || c == ',' || (unsigned char)c >= 0xCE) hasDesc = true;
            if (hasDesc) desc = 0.22f * sz;
            if (n.s == "+" || n.s == "=" || n.s == "<" || n.s == ">" || n.s == "\xE2\x88\x92") asc = 0.62f * sz;
            if (n.s.empty()) return {0, 0, 0};
            return {textW(n.s, sz), asc, desc};
        }
        case N::Space: return {n.sp * sz, 0, 0};
        case N::Row: return measureRow(n.k, sz);
        case N::Script: {
            M b = measureN(n.k[0], sz);
            float ssz = sz * 0.7f;
            M sup = measureN(n.k[1], ssz), sb = measureN(n.k[2], ssz);
            float w = b.w + std::max(sup.w, sb.w) + 0.04f * sz;
            float asc = b.asc, desc = b.desc;
            if (!n.k[1].k.empty()) asc = std::max(asc, supRaise(b, sz, ssz) + sup.asc);
            if (!n.k[2].k.empty()) desc = std::max(desc, subDrop(b, sz) + sb.desc);
            return {w, asc, desc};
        }
        case N::Frac: {
            float fsz = sz * 0.92f;
            M a = measureN(n.k[0], fsz), b = measureN(n.k[1], fsz);
            float axis = 0.27f * sz, gap = 0.16f * sz;
            return {std::max(a.w, b.w) + 0.24f * sz, axis + gap + a.desc + a.asc, b.asc + b.desc + gap - axis};
        }
        case N::Sqrt: {
            M c = measureN(n.k[0], sz);
            M idx = n.k[1].k.empty() ? M{0, 0, 0} : measureN(n.k[1], sz * 0.55f);
            float lead = 0.42f * sz;
            return {std::max(lead, idx.w + 0.14f * sz) + c.w + 0.14f * sz, c.asc + 0.2f * sz, c.desc + 0.03f * sz};
        }
        case N::Accent: {
            M c = measureN(n.k[0], sz);
            return {c.w, c.asc + 0.2f * sz, c.desc};
        }
        case N::Paren: {
            M c = measureN(n.k[0], sz);
            float bw = 0.34f * sz;
            return {c.w + 2 * bw, std::max(c.asc, 0.74f * sz) + 0.05f * sz, std::max(c.desc, 0.2f * sz) + 0.05f * sz};
        }
    }
    return {0, 0, 0};
}

void drawBracket(ImDrawList* dl, const std::string& b, float x, float top, float bot, float sz, bool left, ImU32 col) {
    float th = std::max(1.0f, sz * 0.065f);
    float mid = 0.5f * (top + bot);
    float bw = 0.34f * sz;
    float xc = left ? x + bw * 0.62f : x + bw * 0.38f;
    float dir = left ? -1.f : 1.f;
    if (b == "." || b.empty()) return;
    if (b == "(" || b == ")") {
        float bulge = std::min(0.16f * sz + (bot - top) * 0.03f, bw * 0.55f);
        ImVec2 p0(xc - dir * bulge * 0.2f, top), p1(xc + dir * bulge, mid), p2(xc - dir * bulge * 0.2f, bot);
        dl->PathLineTo(p0);
        dl->PathBezierCubicCurveTo(ImVec2(xc + dir * bulge * 0.9f, top + (mid - top) * 0.35f),
                                   ImVec2(xc + dir * bulge * 1.0f, top + (mid - top) * 0.7f), p1);
        dl->PathBezierCubicCurveTo(ImVec2(xc + dir * bulge * 1.0f, mid + (bot - mid) * 0.3f),
                                   ImVec2(xc + dir * bulge * 0.9f, mid + (bot - mid) * 0.65f), p2);
        dl->PathStroke(col, 0, th);
    } else if (b == "[" || b == "]") {
        float wing = bw * 0.3f;
        dl->AddLine(ImVec2(xc, top), ImVec2(xc, bot), col, th);
        dl->AddLine(ImVec2(xc, top), ImVec2(xc - dir * wing, top), col, th);
        dl->AddLine(ImVec2(xc, bot), ImVec2(xc - dir * wing, bot), col, th);
    } else if (b == "|" || b == "\\|") {
        dl->AddLine(ImVec2(x + bw * 0.5f, top), ImVec2(x + bw * 0.5f, bot), col, th);
    } else if (b == "\\{" || b == "\\}" || b == "{" || b == "}") {
        float wing = bw * 0.28f;
        dl->PathLineTo(ImVec2(xc - dir * wing, top));
        dl->PathBezierCubicCurveTo(ImVec2(xc, top), ImVec2(xc, top + (mid - top) * 0.5f), ImVec2(xc, mid - (mid - top) * 0.2f));
        dl->PathLineTo(ImVec2(xc + dir * wing, mid));
        dl->PathStroke(col, 0, th);
        dl->PathLineTo(ImVec2(xc + dir * wing, mid));
        dl->PathLineTo(ImVec2(xc, mid + (bot - mid) * 0.2f));
        dl->PathBezierCubicCurveTo(ImVec2(xc, mid + (bot - mid) * 0.5f), ImVec2(xc, bot), ImVec2(xc - dir * wing, bot));
        dl->PathStroke(col, 0, th);
    } else {
        float bs;
        ImFont* f = ui::texFont(sz, &bs);
        dl->AddText(f, bs, ImVec2(std::floor(x + 0.5f), std::floor(mid - bs * 0.5f + 0.5f)), col, b.c_str());
    }
}

void drawN(ImDrawList* dl, const N& n, float x, float y, float sz, ImU32 col) {
    switch (n.t) {
        case N::Text:
            if (!n.s.empty()) {
                float bs;
                ImFont* f = ui::texFont(sz, &bs);
                float asc = f->Ascent;
                dl->AddText(f, bs, ImVec2(std::floor(x + 0.5f), std::floor(y - asc + 0.5f)), col, n.s.c_str());
            }
            break;
        case N::Space: break;
        case N::Row: {
            for (auto& c : n.k) {
                M m = measureN(c, sz);
                drawN(dl, c, x, y, sz, col);
                x += m.w;
            }
            break;
        }
        case N::Script: {
            M b = measureN(n.k[0], sz);
            drawN(dl, n.k[0], x, y, sz, col);
            float ssz = sz * 0.7f;
            float sx = x + b.w + 0.02f * sz;
            if (!n.k[1].k.empty()) drawN(dl, n.k[1], sx, y - supRaise(b, sz, ssz), ssz, col);
            if (!n.k[2].k.empty()) drawN(dl, n.k[2], sx, y + subDrop(b, sz), ssz, col);
            break;
        }
        case N::Frac: {
            float fsz = sz * 0.92f;
            M a = measureN(n.k[0], fsz), b = measureN(n.k[1], fsz);
            M all = measureN(n, sz);
            float axis = 0.27f * sz, gap = 0.16f * sz;
            float barY = y - axis;
            float th = std::max(1.0f, std::floor(sz * 0.06f + 0.5f));
            barY = ((int)th % 2) ? std::floor(barY) + 0.5f : std::floor(barY + 0.5f);
            dl->AddLine(ImVec2(std::floor(x + 0.04f * sz), barY), ImVec2(std::floor(x + all.w - 0.04f * sz), barY), col, th);
            drawN(dl, n.k[0], x + (all.w - a.w) * 0.5f, barY - gap - a.desc, fsz, col);
            drawN(dl, n.k[1], x + (all.w - b.w) * 0.5f, barY + gap + b.asc, fsz, col);
            break;
        }
        case N::Sqrt: {
            M c = measureN(n.k[0], sz);
            M idx = n.k[1].k.empty() ? M{0, 0, 0} : measureN(n.k[1], sz * 0.55f);
            float lead = std::max(0.42f * sz, idx.w + 0.14f * sz);
            float th = std::max(1.0f, sz * 0.06f);
            float top = y - c.asc - 0.14f * sz, bot = y + c.desc + 0.02f;
            float x0 = x + lead - 0.40f * sz;
            if (!n.k[1].k.empty()) drawN(dl, n.k[1], x, top + 0.55f * (bot - top) - 0.0f * sz, sz * 0.55f, col);
            dl->PathLineTo(ImVec2(x0, bot - (bot - top) * 0.38f));
            dl->PathLineTo(ImVec2(x0 + 0.1f * sz, bot - (bot - top) * 0.46f));
            dl->PathLineTo(ImVec2(x0 + 0.23f * sz, bot));
            dl->PathLineTo(ImVec2(x0 + 0.40f * sz, top));
            dl->PathLineTo(ImVec2(x + lead + c.w + 0.1f * sz, top));
            dl->PathStroke(col, 0, th);
            drawN(dl, n.k[0], x + lead + 0.04f * sz, y, sz, col);
            break;
        }
        case N::Accent: {
            M c = measureN(n.k[0], sz);
            drawN(dl, n.k[0], x, y, sz, col);
            float th = std::max(1.0f, sz * 0.06f);
            float ay = y - c.asc - 0.1f * sz;
            float x0 = x + 0.05f * sz, x1 = x + c.w - 0.02f * sz;
            if (n.s == "vec") {
                float xm = 0.5f * (x0 + x1) + 0.04f * sz;
                dl->AddLine(ImVec2(xm - 0.2f * sz, ay), ImVec2(xm + 0.2f * sz, ay), col, th);
                dl->AddLine(ImVec2(xm + 0.2f * sz, ay), ImVec2(xm + 0.1f * sz, ay - 0.06f * sz), col, th);
                dl->AddLine(ImVec2(xm + 0.2f * sz, ay), ImVec2(xm + 0.1f * sz, ay + 0.06f * sz), col, th);
            } else if (n.s == "hat") {
                float xm = 0.5f * (x0 + x1);
                dl->AddLine(ImVec2(xm - 0.1f * sz, ay + 0.05f * sz), ImVec2(xm, ay - 0.03f * sz), col, th);
                dl->AddLine(ImVec2(xm, ay - 0.03f * sz), ImVec2(xm + 0.1f * sz, ay + 0.05f * sz), col, th);
            } else if (n.s == "dot" || n.s == "ddot") {
                float xm = 0.5f * (x0 + x1);
                float r = std::max(1.0f, sz * 0.045f);
                if (n.s == "dot") dl->AddCircleFilled(ImVec2(xm, ay), r, col);
                else { dl->AddCircleFilled(ImVec2(xm - 0.07f * sz, ay), r, col); dl->AddCircleFilled(ImVec2(xm + 0.07f * sz, ay), r, col); }
            } else {  // bar / overline / tilde
                dl->AddLine(ImVec2(x0, ay), ImVec2(x1, ay), col, th);
            }
            break;
        }
        case N::Paren: {
            M c = measureN(n.k[0], sz);
            M all = measureN(n, sz);
            float bw = 0.34f * sz;
            float top = y - all.asc, bot = y + all.desc;
            drawBracket(dl, n.s, x, top, bot, sz, true, col);
            drawN(dl, n.k[0], x + bw, y, sz, col);
            drawBracket(dl, n.r, x + bw + c.w, top, bot, sz, false, col);
            break;
        }
    }
}

std::map<std::string, std::unique_ptr<N>>& cache() {
    static std::map<std::string, std::unique_ptr<N>> c;
    return c;
}
const N& parsed(const std::string& t) {
    auto& c = cache();
    auto it = c.find(t);
    if (it != c.end()) return *it->second;
    if (c.size() > 4000) c.clear();
    auto p = std::make_unique<N>(Parser::sub(t));
    const N& ref = *p;
    c[t] = std::move(p);
    return ref;
}

}  // namespace

Size measure(const std::string& t, float fs) {
    M m = measureN(parsed(t), fs);
    return {m.w, m.asc, m.desc};
}

Size draw(ImDrawList* dl, const std::string& t, ImVec2 pos, float fs, ImU32 col) {
    const N& n = parsed(t);
    M m = measureN(n, fs);
    // the font draws text with its top at y; baseline is ~0.74*fs below the top of the glyph box when the box top is
    // at (baseline - ascent). We pass the baseline to drawN and shift text by the font ascent there.
    drawN(dl, n, pos.x, pos.y + m.asc, fs, col);
    return {m.w, m.asc, m.desc};
}

Size widget(const std::string& t, float fs, ImU32 col, bool center) {
    Size s = measure(t, fs);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float avail = ImGui::GetContentRegionAvail().x;
    float off = (center && avail > s.w) ? (avail - s.w) * 0.5f : 0;
    ImGui::Dummy(ImVec2(std::max(s.w, 1.0f) + off, s.h() + 2));
    draw(ImGui::GetWindowDrawList(), t, ImVec2(p.x + off, p.y + 1), fs, col);
    return s;
}

}  // namespace tex
