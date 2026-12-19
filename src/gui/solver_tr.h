// Translates the English explanation text produced by the solver engine (src/core) into the UI language.
// The engine builds sentences from fixed English fragments; each fragment has a translation under the key "sv:<fragment>".
#pragma once
#include "core/solver.h"
#include <string>

namespace ui {
std::string svTr(const std::string& s);               // text with fragments replaced (English: returned unchanged)
SolveResult svLocalize(const SolveResult& r);         // copy of r with all prose translated
}
