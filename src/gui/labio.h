// Saving and opening the lab sandboxes (Optics, Acoustics, Nuclear, Quantum 2D) as .sps files.
// A lab file is a text file whose first line is "SPS-LAB 1 <kind>"; the rest is written by the lab itself.
// The Physics Sandbox keeps its own scene format; shellOpenPath() tells the two apart by that first line.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ui {

// ---- helpers for the lab snapshot formats
std::string rleEncode(const std::vector<uint8_t>& v);                 // "v*n,v*n,..."
bool rleDecode(const std::string& s, std::vector<uint8_t>& out, size_t expected);
std::string rleEncodeF(const std::vector<float>& v);
bool rleDecodeF(const std::string& s, std::vector<float>& out, size_t expected);
std::string b64Encode(const void* data, size_t bytes);
bool b64Decode(const std::string& s, std::vector<uint8_t>& out);

struct LabText {                                    // parsed "key tok tok ..." lines
    std::vector<std::vector<std::string>> lines;
    explicit LabText(const std::string& body);
    const std::vector<std::string>* get(const char* key) const;                     // first line with that key
    std::vector<const std::vector<std::string>*> all(const char* key) const;
    double num(const char* key, double def, size_t idx = 1) const;
    std::string str(const char* key, const std::string& def = "") const;
};
std::string labLine(const char* key, std::initializer_list<double> nums);          // "key n n n\n"

std::string labEnc(const std::string& s);                          // text -> one token without spaces
std::string labDec(const std::string& t);

// ---- registry (each lab registers snapshot / restore functions)
struct LabKind {
    const char* kind;
    int screen;                                     // ui::Screen as int
    std::string (*snapshot)();
    bool (*restore)(const std::string& body);
};
const std::vector<LabKind>& labKinds();

// ---- project file: one .sps with the sandbox scene and every lab (File menu, Ctrl+S / Ctrl+O)
std::string projectText(int screen);
void projectSave(bool saveAs, int screen, std::function<void(bool)> done = nullptr);
void projectOpenDialog();
std::string projectPath();
std::string projectName();
bool projectDirty();                                // sandbox edited, or a lab was used since the last save
void projectTouched();                              // the user did something in a lab
void projectSetPath(const std::string& p);
void projectForgetPath();
// Opens a .sps (project or single-lab file). Returns -1 if `text` is neither, otherwise the screen to go to (or -2 when it failed to load).
int labOpenText(const std::string& path, const std::string& text);
void labToast(const std::string& s);
// Lab reset (used when a tab is closed, and for labs a project file does not contain): every lab/sandbox is put
// back to the state it had when the app started. labCapturePristine() must run once, before the user touches anything.
void labCapturePristine();
void labResetScreen(int screen);                    // Screen as int; Sandbox = a blank scene
bool labIsPristine(int screen);                     // nothing worth saving in that lab/sandbox
// Emergency save: the autosave file holds the whole project (every open tab), not just the sandbox.
std::string projectRecoveryText(int screen, const std::string& path);   // header + project text
bool projectRecover(const std::string& file, int& screen, std::string& path);  // false if it can't be read
void labSelfTest();
void labToastDraw();                                // call once per frame

}  // namespace ui
