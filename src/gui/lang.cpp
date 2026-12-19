#include "lang.h"
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace lang {

static const unsigned char kEmbedded[] = {
#include "lang_embedded.inc"
    0};

static const Info kInfo[COUNT] = {
    {"en", "English"}, {"sr", "Srpski"},
    {"es", "Espa\xC3\xB1ol"}, {"fr", "Fran\xC3\xA7""ais"}, {"de", "Deutsch"}, {"zh", "Chinese (Simplified)"}};

const Info& info(int id) { return kInfo[id]; }

using Table = std::unordered_map<std::string, std::string>;
static Table g_tab[COUNT];
static int g_cur = EN;
static std::unordered_map<std::string, std::string> g_cache;  // key -> resolved for current lang

static int colOf(const std::string& code) {
    if (code == "en") return EN;
    if (code == "sr") return SR;
    if (code == "es") return ES;
    if (code == "fr") return FR;
    if (code == "de") return DE;
    if (code == "zh") return ZH;
    return -1;
}

static void parse(const std::string& text) {
    std::istringstream in(text);
    std::string line, key;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (line[0] == '[') {
            size_t e = line.find(']');
            if (e != std::string::npos) key = line.substr(1, e - 1);
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos || key.empty()) continue;
        std::string code = line.substr(0, eq), val = line.substr(eq + 1);
        while (!code.empty() && code.back() == ' ') code.pop_back();
        if (!val.empty() && val[0] == ' ') val.erase(0, 1);
        int c = colOf(code);
        if (c < 0) continue;
        std::string out;
        for (size_t i = 0; i < val.size(); i++) {
            if (val[i] == '\\' && i + 1 < val.size() && val[i + 1] == 'n') { out += '\n'; i++; }
            else out += val[i];
        }
        g_tab[c][key] = out;
    }
}

static bool readFile(const std::string& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

void init() {
    parse(std::string((const char*)kEmbedded));
    std::string ext;
    if (const char* ad = std::getenv("APPDATA"))
        if (readFile(std::string(ad) + "\\SavasPhysicsSimulator\\lang.txt", ext)) parse(ext);
    if (readFile("lang.txt", ext)) parse(ext);
}

void set(int id) { g_cur = id; g_cache.clear(); }
int current() { return g_cur; }

bool has(const char* key) {
    int col = g_cur;
    return g_tab[col].count(key) || g_tab[EN].count(key);
}

const char* T(const char* key) {
    auto c = g_cache.find(key);
    if (c != g_cache.end()) return c->second.c_str();
    std::string v;
    int col = g_cur;
    auto it = g_tab[col].find(key);
    if (it != g_tab[col].end()) v = it->second;
    else {
        auto e = g_tab[EN].find(key);
        v = e != g_tab[EN].end() ? e->second : std::string(key);
    }
    for (size_t q; (q = v.find("\xE2\x80\xB9")) != std::string::npos;) v.erase(q, 3);
    for (size_t q; (q = v.find("\xE2\x80\xBA")) != std::string::npos;) v.erase(q, 3);
    return (g_cache[key] = v).c_str();
}

std::string subst(const std::string& fmt, const std::vector<std::string>& args) {
    std::string out;
    for (size_t i = 0; i < fmt.size(); i++) {
        if (fmt[i] == '{' && i + 2 < fmt.size() + 0 && std::isdigit((unsigned char)fmt[i + 1]) && fmt[i + 2] == '}') {
            size_t k = fmt[i + 1] - '0';
            if (k < args.size()) out += args[k];
            i += 2;
        } else out += fmt[i];
    }
    return out;
}
std::string Tf(const char* key, const std::vector<std::string>& args) { return subst(T(key), args); }

}  // namespace lang
