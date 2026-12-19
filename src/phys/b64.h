// Tiny base64 helpers (header only) used to store binary arrays inside text save files.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace phys {
inline std::string b64enc(const void* data, size_t bytes) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const uint8_t* d = (const uint8_t*)data;
    std::string o;
    o.reserve((bytes + 2) / 3 * 4);
    for (size_t i = 0; i < bytes; i += 3) {
        uint32_t v = d[i] << 16 | (i + 1 < bytes ? d[i + 1] << 8 : 0) | (i + 2 < bytes ? d[i + 2] : 0);
        o += T[v >> 18 & 63]; o += T[v >> 12 & 63];
        o += i + 1 < bytes ? T[v >> 6 & 63] : '=';
        o += i + 2 < bytes ? T[v & 63] : '=';
    }
    return o.empty() ? "-" : o;
}
inline bool b64dec(const std::string& s, std::vector<uint8_t>& out) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    out.clear();
    if (s == "-") return true;
    if (s.size() % 4) return false;
    int inv[256];
    for (int& x : inv) x = -1;
    for (int i = 0; i < 64; i++) inv[(unsigned char)T[i]] = i;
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
template <class T> std::string b64vec(const std::vector<T>& v) { return b64enc(v.data(), v.size() * sizeof(T)); }
template <class T> bool b64unvec(const std::string& s, std::vector<T>& v, size_t expected, bool exact = true) {
    std::vector<uint8_t> raw;
    if (!b64dec(s, raw) || raw.size() % sizeof(T)) return false;
    size_t n = raw.size() / sizeof(T);
    if (exact ? n != expected : n > expected) return false;
    v.resize(n);
    if (n) std::memcpy(v.data(), raw.data(), raw.size());
    return true;
}
}  // namespace phys
