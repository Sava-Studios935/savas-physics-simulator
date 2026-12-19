#include "solver_tr.h"
#include "lang.h"
#include <cctype>
#include <unordered_map>
#include <vector>

namespace ui {

namespace {
const char* kFrags[] = {
#include "solver_frags.inc"
};
struct Frag { std::string en, tr; bool endAlpha, startAlpha; };
struct Table {
    int lang = -1;
    std::vector<Frag> all;                                   // longest first
    std::unordered_map<unsigned char, std::vector<int>> byFirst;
    std::unordered_map<std::string, std::string> cache;
};
Table g_t;

bool isLetter(unsigned char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }

void build() {
    g_t = Table();
    g_t.lang = lang::current();
    for (const char* f : kFrags) {
        std::string en = f, key = "sv:" + en;
        std::string tr = lang::has(key.c_str()) ? lang::T(key.c_str()) : en;
        if (tr == "\xE2\x88\x85") tr.clear();                // "∅" marks an intentionally empty translation
        for (size_t p; (p = tr.find("\\s")) != std::string::npos;) tr.replace(p, 2, " ");
        Frag fr{en, tr, isLetter((unsigned char)en.back()), isLetter((unsigned char)en.front())};
        g_t.all.push_back(fr);
    }
    for (int i = 0; i < (int)g_t.all.size(); i++) g_t.byFirst[(unsigned char)g_t.all[i].en[0]].push_back(i);
}
}  // namespace

std::string svTr(const std::string& s) {
    if (s.empty() || lang::current() == lang::EN) return s;
    if (g_t.lang != lang::current()) build();
    auto it = g_t.cache.find(s);
    if (it != g_t.cache.end()) return it->second;
    std::string out;
    size_t i = 0;
    while (i < s.size()) {
        bool done = false;
        auto bf = g_t.byFirst.find((unsigned char)s[i]);
        if (bf != g_t.byFirst.end() && !(i > 0 && isLetter((unsigned char)s[i - 1]) && isLetter((unsigned char)s[i]))) {
            for (int idx : bf->second) {
                const Frag& f = g_t.all[idx];
                if (s.compare(i, f.en.size(), f.en) != 0) continue;
                size_t e = i + f.en.size();
                if (f.endAlpha && f.en.size() < 12 && e < s.size() && isLetter((unsigned char)s[e])) continue;
                out += f.tr; i = e; done = true; break;
            }
        }
        if (!done) out += s[i++];
    }
    // tidy: a fragment translated to "" or ending a sentence can leave " ." / " ,"
    for (size_t p = 0; (p = out.find(" .", p)) != std::string::npos;) {
        if (p + 2 < out.size() && std::isdigit((unsigned char)out[p + 2])) { p += 2; continue; }
        out.erase(p, 1);
    }
    for (size_t p; (p = out.find(" ,")) != std::string::npos;) out.erase(p, 1);
    if (g_t.cache.size() > 4000) g_t.cache.clear();
    g_t.cache[s] = out;
    return out;
}

SolveResult svLocalize(const SolveResult& r) {
    if (lang::current() == lang::EN) return r;
    SolveResult o = r;
    o.error = svTr(o.error);
    o.typeLabel = svTr(o.typeLabel);
    for (auto& st : o.steps) {
        st.title = svTr(st.title);
        st.text = svTr(st.text);
        for (auto& l : st.lines) l = svTr(l);
    }
    for (auto& l : o.answerLines) l = svTr(l);
    o.answerSummary = svTr(o.answerSummary);
    return o;
}

}  // namespace ui
