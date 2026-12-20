// Vector icons drawn with ImDrawList (no icon font needed, scale cleanly at any DPI).
#pragma once
#include "imgui.h"

namespace ui {
enum class Icon {
    Home, Sandbox, Formulas, Solver, Grapher, Vectors, Optics, Space, Nuclear, Acoustics, Quantum,
    Gear, Minimize, Close, Plus, Folder, Clock, Save, Book, Info, Undo, Redo, Play, Pause, Step, Reset,
    Ramp, Lever, Collision, Pendulum, Circuit, Blank, Trash, Copy, Check, Explosion, Help, Magnet, Fit,
    OptRay, OptBeam, OptFan, OptPoint, OptMirror, OptCurved, OptConvexM, OptConcave, OptLens, OptScreen, OptSplitter, OptPrism, OptBall,
    OptTelescope, OptPeriscope, OptTIR, OptCorner, OptFibre, OptMagnifier
};
// draw icon centred at c, fitting a square of side `size`
void drawIcon(ImDrawList* dl, Icon ic, ImVec2 c, float size, ImU32 col);
// icon on a rounded coloured tile
void drawTile(ImDrawList* dl, Icon ic, ImVec2 c, float size, ImU32 bg, ImU32 fg);
// Clickable round/rounded icon button. Returns true when clicked.
bool IconButton(const char* id, Icon ic, float size, ImU32 fg, ImU32 hoverBg, const char* tooltip = nullptr, bool active = false);
}  // namespace ui
