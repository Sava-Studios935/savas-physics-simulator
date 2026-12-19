// Interface between the shell (home screen, shortcuts, autosave) and the Physics Sandbox.
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace ui {
struct TemplateInfo { const char* key; int icon; unsigned color; };
const std::vector<TemplateInfo>& sandboxTemplates();    // for the home screen
void sandboxNew(int templateIdx);
bool sandboxOpen(const std::string& path);
bool sandboxLoadText(const std::string& text, const std::string& path);   // open a scene given as text
void sandboxSetSaved(const std::string& path);          // the project was written to `path`: mark the scene as saved              // returns false (and toasts) on failure
void sandboxSave(bool saveAs, std::function<void(bool)> done = nullptr);   // may show the file dialog; done(true) once written
bool sandboxDirty();
std::string sandboxName();
std::string sandboxPath();
std::string sandboxSnapshot();                          // scene text for autosave
bool sandboxRestore(const std::string& text, const std::string& originalPath);
int sandboxChangeCounter();                             // increases on every committed edit
bool sandboxCanUndo();
bool sandboxCanRedo();
void sandboxUndo();
void sandboxRedo();
void sandboxMarkSaved();
void sandboxEnsureInit();
}  // namespace ui
