#include "platform.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

namespace fs = std::filesystem;
namespace plat {

#ifdef _WIN32
static std::wstring W(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
static std::string U(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static fs::path P(const std::string& s) { return fs::path(W(s)); }
#else
static fs::path P(const std::string& s) { return fs::path(s); }
#endif

std::string appDataDir() {
    std::string d;
#ifdef _WIN32
    wchar_t* a = _wgetenv(L"APPDATA");
    d = a ? U(a) + "\\SavasPhysicsSimulator" : ".\\data";
#else
    const char* h = std::getenv("HOME");
    d = std::string(h ? h : ".") + "/.savas-physics-simulator";
#endif
    std::error_code ec;
    fs::create_directories(P(d), ec);
    return d;
}

bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(P(path), std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

bool writeFile(const std::string& path, const std::string& data) {
    fs::path p = P(path), tmp = p;
    tmp += ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f.write(data.data(), (std::streamsize)data.size());
        f.flush();
        if (!f) return false;
    }
    std::error_code ec;
    fs::rename(tmp, p, ec);
    if (ec) {   // rename over an existing file can fail on some systems
        fs::remove(p, ec);
        fs::rename(tmp, p, ec);
        if (ec) return false;
    }
    return true;
}

bool fileExists(const std::string& path) { std::error_code ec; return fs::exists(P(path), ec); }
bool removeFile(const std::string& path) { std::error_code ec; return fs::remove(P(path), ec); }
long long fileTime(const std::string& path) {
    std::error_code ec;
    auto t = fs::last_write_time(P(path), ec);
    if (ec) return 0;
    return (long long)std::chrono::duration_cast<std::chrono::seconds>(t.time_since_epoch()).count();
}
std::string baseName(const std::string& p) {
    size_t i = p.find_last_of("/\\");
    return i == std::string::npos ? p : p.substr(i + 1);
}
std::string dirName(const std::string& p) {
    size_t i = p.find_last_of("/\\");
    return i == std::string::npos ? "" : p.substr(0, i);
}

#ifdef _WIN32
void setWindowIcon(GLFWwindow* w) {
    HWND h = glfwGetWin32Window(w);
    HINSTANCE inst = GetModuleHandleW(nullptr);
    HICON big = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    HICON small = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    if (big) SendMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)big);
    if (small) SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)small);
}

std::vector<std::string> commandLineFiles() {
    std::vector<std::string> out;
    int n = 0;
    LPWSTR* a = CommandLineToArgvW(GetCommandLineW(), &n);
    for (int i = 1; i < n; i++)
        if (a[i][0] != L'-' && a[i][0] != L'/') out.push_back(U(a[i]));
    LocalFree(a);
    return out;
}
#else
void setWindowIcon(GLFWwindow*) {}
std::vector<std::string> commandLineFiles() {
    std::vector<std::string> out;
    std::ifstream in("/proc/self/cmdline", std::ios::binary);
    std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    size_t pos = 0;
    int idx = 0;
    while (pos < all.size()) {
        size_t e = all.find('\0', pos);
        if (e == std::string::npos) e = all.size();
        if (idx++ > 0 && e > pos && all[pos] != '-') out.push_back(all.substr(pos, e - pos));
        pos = e + 1;
    }
    return out;
}
#endif

bool listDir(const std::string& dir, std::vector<DirEntry>& out) {
    out.clear();
    std::error_code ec;
    fs::directory_iterator it(P(dir), fs::directory_options::skip_permission_denied, ec);
    if (ec) return false;
    for (; it != fs::directory_iterator(); it.increment(ec)) {
        if (ec) break;
        std::error_code e2;
        DirEntry d;
#ifdef _WIN32
        d.name = U(it->path().filename().wstring());
#else
        d.name = it->path().filename().string();
#endif
        d.dir = it->is_directory(e2);
        if (!d.dir) { auto sz = it->file_size(e2); d.size = e2 ? 0 : (long long)sz; }
        auto t = it->last_write_time(e2);
        if (!e2) d.mtime = (long long)std::chrono::duration_cast<std::chrono::seconds>(t.time_since_epoch()).count();
#ifdef _WIN32
        DWORD at = GetFileAttributesW(it->path().c_str());
        if (at != INVALID_FILE_ATTRIBUTES && (at & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) continue;
#else
        if (!d.name.empty() && d.name[0] == '.') continue;
#endif
        out.push_back(d);
    }
    return true;
}

std::vector<std::string> drives() {
    std::vector<std::string> v;
#ifdef _WIN32
    DWORD m = GetLogicalDrives();
    for (int i = 0; i < 26; i++)
        if (m & (1u << i)) v.push_back(std::string(1, (char)('A' + i)) + ":\\");
#else
    v.push_back("/");
#endif
    return v;
}

bool isDirectory(const std::string& path) { std::error_code ec; return fs::is_directory(P(path), ec); }

std::string knownFolder(const char* which) {
    std::string w = which;
#ifdef _WIN32
    wchar_t* up = _wgetenv(L"USERPROFILE");
    std::string home = up ? U(up) : "";
    if (w == "home") return home;
    if (home.empty()) return "";
    std::string d = home + "\\" + w;
    return isDirectory(d) ? d : "";
#else
    const char* h = std::getenv("HOME");
    std::string home = h ? h : "/";
    if (w == "home") return home;
    std::string d = home + "/" + w;
    return isDirectory(d) ? d : "";
#endif
}

std::string parentDir(const std::string& dir) {
    std::string d = dir;
    while (d.size() > 3 && (d.back() == '\\' || d.back() == '/')) d.pop_back();
    if (d.size() == 2 && d[1] == ':') d += "\\";
    if (d.size() == 3 && d[1] == ':') return "";            // drive root: back to the list of drives
    if (d == "/") return "";
    size_t i = d.find_last_of("/\\");
    if (i == std::string::npos) return "";
    if (i == 0) return "/";
    if (i == 2 && d[1] == ':') return d.substr(0, 3);
    return d.substr(0, i);
}

}  // namespace plat

// ---- simple sound output (waveOut), used by the Acoustics Lab
#ifdef _WIN32
#include <mmsystem.h>
namespace plat {
namespace {
HWAVEOUT g_wo = nullptr;
WAVEHDR g_hdr;
std::vector<short> g_buf;
bool g_prepared = false;
}
void stopSound() {
    if (g_wo) {
        waveOutReset(g_wo);
        if (g_prepared) waveOutUnprepareHeader(g_wo, &g_hdr, sizeof g_hdr);
        waveOutClose(g_wo);
    }
    g_wo = nullptr;
    g_prepared = false;
}
bool playPcm(const short* data, size_t n, int rate) {
    stopSound();
    g_buf.assign(data, data + n);
    WAVEFORMATEX fmt = {};
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 1;
    fmt.nSamplesPerSec = rate;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = 2;
    fmt.nAvgBytesPerSec = rate * 2;
    if (waveOutOpen(&g_wo, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) { g_wo = nullptr; return false; }
    std::memset(&g_hdr, 0, sizeof g_hdr);
    g_hdr.lpData = (LPSTR)g_buf.data();
    g_hdr.dwBufferLength = (DWORD)(g_buf.size() * 2);
    if (waveOutPrepareHeader(g_wo, &g_hdr, sizeof g_hdr) != MMSYSERR_NOERROR) { stopSound(); return false; }
    g_prepared = true;
    if (waveOutWrite(g_wo, &g_hdr, sizeof g_hdr) != MMSYSERR_NOERROR) { stopSound(); return false; }
    return true;
}
bool soundPlaying() { return g_wo && g_prepared && !(g_hdr.dwFlags & WHDR_DONE); }
}  // namespace plat
#elif defined(__linux__) && __has_include(<alsa/asoundlib.h>)
// ALSA playback for the Acoustics Lab tone generator. Mirrors the Windows waveOut semantics:
// playPcm() starts playback on a background thread and returns at once; soundPlaying() polls
// whether that thread is still writing; stopSound() cancels it and waits for it to exit.
#include <alsa/asoundlib.h>
#include <atomic>
#include <thread>
namespace plat {
namespace {
std::thread g_thread;
std::atomic<bool> g_playing{false};
std::atomic<bool> g_cancel{false};
}
void stopSound() {
    if (g_thread.joinable()) {
        g_cancel = true;
        g_thread.join();
    }
    g_playing = false;
    g_cancel = false;
}
bool playPcm(const short* data, size_t n, int rate) {
    stopSound();
    if (!data || n == 0) return false;
    std::vector<short> buf(data, data + n);
    g_playing = true;
    g_thread = std::thread([buf = std::move(buf), rate]() mutable {
        snd_pcm_t* h = nullptr;
        if (snd_pcm_open(&h, "default", SND_PCM_STREAM_PLAYBACK, 0) == 0) {
            // A tone is played after a button press, so latency does not matter but gaps do:
            // a small buffer underruns whenever this thread is descheduled, and every underrun
            // is an audible click. Ask for a half-second buffer, and fall back if it is refused.
            int ok = snd_pcm_set_params(h, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 1, rate, 1, 500000);
            if (ok != 0) ok = snd_pcm_set_params(h, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 1, rate, 1, 100000);
            if (ok == 0) {
                snd_pcm_uframes_t pos = 0;
                const snd_pcm_uframes_t chunk = 4096;
                while (pos < buf.size() && !g_cancel.load()) {
                    snd_pcm_uframes_t n2 = std::min(chunk, (snd_pcm_uframes_t)buf.size() - pos);
                    snd_pcm_sframes_t wrote = snd_pcm_writei(h, buf.data() + pos, n2);
                    if (wrote < 0) { if (snd_pcm_recover(h, (int)wrote, 1) < 0) break; continue; }
                    pos += (snd_pcm_uframes_t)wrote;
                }
                if (!g_cancel.load()) snd_pcm_drain(h); else snd_pcm_drop(h);
            }
            snd_pcm_close(h);
        }
        g_playing = false;
    });
    return true;
}
bool soundPlaying() { return g_playing.load(); }
}  // namespace plat
#else
namespace plat {
bool playPcm(const short*, size_t, int) { return false; }
void stopSound() {}
bool soundPlaying() { return false; }
}
#endif
