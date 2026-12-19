// Guided tour overlay (one short tour per lab; opens by itself the first time a lab is visited).
#pragma once
#include "shell.h"
#include "imgui.h"

namespace ui {
bool tutorialHas(Screen s);
bool tutorialActive();
bool tutorialHovered();   // mouse is over the tour card
void tutorialStart(Screen s);
void tutorialStop();
// Called by shared widgets so the tour can spotlight them (cheap no-ops while no tour is showing).
void tutorialMark(const char* shownText, ImVec2 a, ImVec2 b, ImVec2 clipA, ImVec2 clipB, bool button = false);   // heading or button with this text
void tutorialMarkCanvas(ImVec2 a, ImVec2 b);
void tutorialMarkContent(ImVec2 a, ImVec2 b);
void tutorialFrame(Screen cur);   // call once per frame after the screen content
}  // namespace ui
