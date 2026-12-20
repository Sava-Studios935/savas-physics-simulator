// Shared GUI declarations: fonts, theme, small widgets, tab entry points.
#pragma once
#include <functional>
#include "imgui.h"
#include "icons.h"
#include <string>

namespace ui {

struct Fonts {
    ImFont* regular = nullptr;
    ImFont* bold = nullptr;
    ImFont* small = nullptr;
    ImFont* title = nullptr;
    ImFont* big = nullptr;
};
extern Fonts fonts;
extern float dpiScale;

// Palette (light theme)
namespace col {
inline ImU32 rgb(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }
extern ImU32 text, textDim, accent, accentSoft, panel, bg, border, grid, gridMajor, canvas, good, bad, warn;
}

void loadFonts(float scale);
void requestRescale();   // Settings changed the interface size: main rebuilds fonts + theme on the next frame
bool takeRescale();
void syncFonts();   // per frame, before NewFrame: reload fonts if the language needs CJK glyphs
// Font baked at (nearly) exactly this pixel size; *bakedSize receives the real size. Used by the formula typesetter for crisp glyphs.
ImFont* texFont(float px, float* bakedSize);
void setupTheme(float scale);

// Widgets
bool DragD(const char* label, double* v, float speed, double mn, double mx, const char* fmt = "%.3f");
bool InputD(const char* label, double* v, const char* fmt = "%.4g");
void SectionTitle(const char* text);
bool PillButton(const char* label, bool active = false, ImVec2 size = ImVec2(0, 0));
// Same, with a small icon before the label: use for anything with a well-known glyph (play/pause, reset, fit view...).
bool PillButton(Icon ic, const char* label, bool active = false, ImVec2 size = ImVec2(0, 0));
// Full-width row button with a small icon chip on the left: for lists of named items (examples, presets) that would
// otherwise be bare text in a plain button.
bool ListButton(Icon ic, const char* label, ImVec2 size = ImVec2(-1, 0));
void HelpMarker(const char* text);
void TextDim(const char* fmt, ...);
bool BeginCard(const char* id, ImVec2 size = ImVec2(0, 0), bool border = true);
void EndCard();
std::string num(double v, int sig = 5);   // compact number formatting
// Native open/save dialog (Windows common dialog). Returns true when a path was chosen.
// In-app file dialog (works in the borderless window). The callback gets the chosen UTF-8 path, or "" when cancelled.
void FileDialog(bool save, const char* filterDesc, const char* ext, const std::string& initialPath, std::function<void(const std::string&)> cb);
void fileDialogFrame();   // call once per frame from the shell
bool CopyButton(const char* label, const std::string& text);

// Tabs (each draws into the current window)
void tabSandbox();
void tabFormulas();
void tabSolver();
void tabGrapher();
void tabVectors();
void tabHelp();
void tabOptics();
void tabSpace();
void tabQuantum();
void tabNuclear();
void tabAcoustics();
void tabElectronics();

// Edit menu (top bar): every lab answers these commands. The function returns whether the command is available right now;
// with run = true it also performs it. The same actions are bound to the keyboard shortcuts inside each lab.
enum class EditCmd { Undo, Redo, Cut, Copy, Paste, Delete, SelectAll };
bool sandboxEdit(EditCmd c, bool run);
bool opticsEdit(EditCmd c, bool run);
bool spaceEdit(EditCmd c, bool run);
bool acousticsEdit(EditCmd c, bool run);
bool electronicsEdit(EditCmd c, bool run);
bool vectorsEdit(EditCmd c, bool run);
bool nuclearEdit(EditCmd c, bool run);
bool quantumEdit(EditCmd c, bool run);

// Cross-tab hooks
struct SandboxLink {
    bool has = false;              // an object is selected in the sandbox
    double mass = 1, speed = 0, height = 0, radius = 0, charge = 0, g = 9.81, angleDeg = 0, accel = 0, force = 0;
    double ke = 0, pe = 0, vx = 0, vy = 0, rho = 0, area = 0, mu = 0, momentum = 0;
};
SandboxLink sandboxLink();

}  // namespace ui
