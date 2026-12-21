// Application shell: borderless window handling, top bar, home screen, settings, exit dialog, autosave.
#pragma once
#include <string>
#include <vector>
struct GLFWwindow;

namespace ui {

enum class Screen { Home = 0, Sandbox, Formulas, Solver, Grapher, Vectors, Optics, Space, Nuclear, Acoustics, Quantum, Electronics, Help, Count };

constexpr const char* kAppVersion = "1.0";   // shown on the splash, Home and in Settings

struct Settings {
    int language = 0;            // lang::Id
    bool windowed = false;       // false = borderless full-monitor window
    bool autosave = true;
    bool confirmExit = true;     // Alt+F4 / Close asks first
    float uiScale = 1.0f;
    int msaa = 4;                // 0 / 2 / 4 / 8 samples (restart)
    bool sharpText = true;       // pixel-aligned, non-oversampled text (crisper) - restart
    int dpiPercent = 100;        // default 100 %; 0 = follow the system display scaling, otherwise force 100..200 %
    int fontQuality = 2;         // glyph oversampling 1..3 (restart)
    bool smoothShapes = true;    // anti-aliased lines / fills in the UI and canvases
    int shapeDetail = 1;         // 0 low, 1 normal, 2 high: segments of circles and curves
    int simPrecision = 1;        // 0 fast, 1 normal, 2 precise: solver iterations
    int maxFragments = 400;      // explosion fragments kept alive (0 = unlimited)
    bool fragCollide = false;    // fragments collide with each other
    bool ccdAll = false;         // continuous collision for every body
    unsigned tutSeen = 0;        // bit per Screen: the guided tour of that lab was already shown
    std::vector<std::string> recent;
};
Settings& settings();
void loadSettings();
void saveSettings();
void applyQualitySettings();      // push graphics / simulation quality settings into ImGui and the physics engine
void addRecent(const std::string& path);

void shellInit(GLFWwindow* w);
void shellFrame(GLFWwindow* w);
bool shellQuit();                         // true when the app should terminate
void shellRequestClose();                 // Alt+F4 / window close request: opens the exit dialog
void shellOpenPath(const std::string& p); // open a .sps file (command line / double click)
void applyWindowMode(GLFWwindow* w, bool windowed);
void goTo(Screen s);
unsigned toolColorRgb(Screen s);                  // 0xRRGGBB accent colour of a lab / tool
void shellRequestNew();                   // opens the new-simulation template gallery

// Which labs the top bar shows a pill for (besides Sandbox, always shown) - tracks what the
// current project actually uses, saved/restored with the .sps project file.
void usedLabsClear();                     // fresh project: nothing used yet
void usedLabsSetAll();                    // older project file with no saved list: show everything
std::string usedLabsEncode();             // comma-separated Screen ints, for projectText()
void usedLabsDecode(const std::string& s);// restore from a saved project
bool usedLabsOpen(int screen);            // is this tool currently an open tab (only open tabs are written to the .sps)

}  // namespace ui
