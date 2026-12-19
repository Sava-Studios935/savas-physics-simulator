// In-app file open/save dialog. The native Windows dialog opens behind a borderless full-screen window, so this one
// is drawn by ImGui inside the application.
#include "app.h"
#include "glass.h"
#include "lang.h"
#include "platform.h"
#include <algorithm>
#include <cctype>
#include <ctime>

namespace ui {
namespace {

struct FD {
    bool open = false, requestOpen = false, save = false, allFiles = false, askReplace = false, failed = false;
    std::string desc, ext, dir, name, pathEdit, selected;
    std::function<void(const std::string&)> cb;
    std::vector<plat::DirEntry> entries;
    bool atRoot = false;   // showing the list of drives
    char nameBuf[512] = {0};
    char pathBuf[1024] = {0};
};
FD D;

std::string lower(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }
bool hasExt(const std::string& n, const std::string& ext) {
    std::string l = lower(n), e = "." + lower(ext);
    return l.size() >= e.size() && l.compare(l.size() - e.size(), e.size(), e) == 0;
}
std::string join(const std::string& d, const std::string& n) {
    if (d.empty()) return n;
    char last = d.back();
    return (last == '\\' || last == '/') ? d + n : d + "\\" + n;
}

void setDir(const std::string& dir) {
    D.failed = false;
    D.selected.clear();
    if (dir.empty()) {
        D.atRoot = true;
        D.dir.clear();
        D.entries.clear();
        for (auto& dr : plat::drives()) { plat::DirEntry e; e.name = dr; e.dir = true; D.entries.push_back(e); }
        std::snprintf(D.pathBuf, sizeof D.pathBuf, "%s", "");
        return;
    }
    std::vector<plat::DirEntry> list;
    if (!plat::listDir(dir, list)) { D.failed = true; return; }
    D.atRoot = false;
    D.dir = dir;
    D.entries = list;
    std::sort(D.entries.begin(), D.entries.end(), [](const plat::DirEntry& a, const plat::DirEntry& b) {
        if (a.dir != b.dir) return a.dir;
        return lower(a.name) < lower(b.name);
    });
    std::snprintf(D.pathBuf, sizeof D.pathBuf, "%s", dir.c_str());
}

void finish(const std::string& path) {
    auto cb = D.cb;
    D.cb = nullptr;
    D.open = false;
    ImGui::CloseCurrentPopup();
    if (cb) cb(path);
}

void accept() {
    std::string n = D.nameBuf;
    if (n.empty() || D.atRoot) return;
    if (D.save && !hasExt(n, D.ext)) n += "." + D.ext;
    std::string full = (n.find(':') != std::string::npos || n.find('\\') != std::string::npos || n.find('/') != std::string::npos) ? n : join(D.dir, n);
    if (!D.save) { if (!plat::fileExists(full)) return; finish(full); return; }
    if (plat::fileExists(full)) { D.askReplace = true; D.selected = full; return; }
    finish(full);
}

}  // namespace

void FileDialog(bool save, const char* filterDesc, const char* ext, const std::string& initialPath, std::function<void(const std::string&)> cb) {
    D.save = save;
    D.desc = filterDesc;
    D.ext = ext;
    D.cb = cb;
    D.allFiles = false;
    D.askReplace = false;
    D.requestOpen = true;
    D.open = true;
    std::string dir = plat::dirName(initialPath), nm = plat::baseName(initialPath);
    if (dir.empty() || !plat::isDirectory(dir)) dir = plat::knownFolder("Documents");
    if (dir.empty()) dir = plat::knownFolder("home");
    if (dir.empty() && !plat::drives().empty()) dir = plat::drives()[0];
    setDir(dir);
    std::snprintf(D.nameBuf, sizeof D.nameBuf, "%s", save ? nm.c_str() : "");
}

void fileDialogFrame() {
    if (!D.open) return;
    float s = dpiScale;
    if (D.requestOpen) { ImGui::OpenPopup("##filedlg"); D.requestOpen = false; }
    ImVec2 c = ImGui::GetMainViewport()->GetCenter();
    ImVec2 vs = ImGui::GetMainViewport()->Size;
    ImGui::SetNextWindowPos(c, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(900 * s, vs.x - 40 * s), std::min(600 * s, vs.y - 40 * s)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 18 * s);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18 * s, 14 * s));
    bool opened = ImGui::BeginPopupModal("##filedlg", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
    if (opened) {
        ImGui::PushFont(fonts.title);
        ImGui::TextUnformatted(D.save ? TR("Save file") : TR("Open file"));
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(1, 4 * s));
        // path bar
        std::string wantDir;
        bool nav = false;
        bool hasParent = !D.atRoot;
        ImGui::BeginDisabled(!hasParent);
        if (ImGui::Button(TR("Up"), ImVec2(54 * s, 0))) { wantDir = plat::parentDir(D.dir); nav = true; }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputText("##path", D.pathBuf, sizeof D.pathBuf, ImGuiInputTextFlags_EnterReturnsTrue)) {
            std::string p = D.pathBuf;
            if (plat::isDirectory(p)) { wantDir = p; nav = true; } else D.failed = true;
        }
        if (nav) setDir(wantDir);
        if (D.failed) { ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(215, 55, 50, 255)); ImGui::TextUnformatted(TR("Cannot open this folder")); ImGui::PopStyleColor(); }
        else ImGui::Dummy(ImVec2(1, ImGui::GetTextLineHeight()));

        float bottomH = 94 * s;
        float sideW = 170 * s;
        ImGui::BeginChild("##places", ImVec2(sideW, -bottomH), true);
        TextDim("%s", TR("Places"));
        struct P { const char* label; const char* key; };
        static const P pl[] = {{"Home", "home"}, {"Desktop", "Desktop"}, {"Documents", "Documents"}, {"Downloads", "Downloads"}};
        for (auto& p : pl) {
            std::string d = plat::knownFolder(p.key);
            if (d.empty()) continue;
            if (ImGui::Selectable(TR(p.label), D.dir == d, 0, ImVec2(0, 24 * s))) setDir(d);
        }
        ImGui::Dummy(ImVec2(1, 6 * s));
        if (ImGui::Selectable(TR("This PC"), D.atRoot, 0, ImVec2(0, 24 * s))) setDir("");
        for (auto& dr : plat::drives())
            if (ImGui::Selectable(dr.c_str(), D.dir == dr, 0, ImVec2(0, 24 * s))) setDir(dr);
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("##files", ImVec2(0, -bottomH), true);
        if (ImGui::BeginTable("##ft", 3, ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn(TR("Name"), ImGuiTableColumnFlags_WidthStretch, 3.0f);
            ImGui::TableSetupColumn(TR("Modified"), ImGuiTableColumnFlags_WidthFixed, 130 * s);
            ImGui::TableSetupColumn(TR("Size"), ImGuiTableColumnFlags_WidthFixed, 80 * s);
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableHeadersRow();
            std::string goDir;
            int shown = 0;
            for (size_t i = 0; i < D.entries.size(); i++) {
                const auto& e = D.entries[i];
                if (!e.dir && !D.allFiles && !hasExt(e.name, D.ext)) continue;
                shown++;
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                std::string label = (e.dir ? "[+] " : "    ") + e.name;
                bool sel = !e.dir && D.selected == join(D.dir, e.name);
                ImGui::PushID((int)i);
                if (ImGui::Selectable(label.c_str(), sel, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick)) {
                    if (e.dir) { if (ImGui::IsMouseDoubleClicked(0)) goDir = D.atRoot ? e.name : join(D.dir, e.name); }
                    else {
                        D.selected = join(D.dir, e.name);
                        std::snprintf(D.nameBuf, sizeof D.nameBuf, "%s", e.name.c_str());
                        if (ImGui::IsMouseDoubleClicked(0)) accept();
                    }
                }
                ImGui::PopID();
                ImGui::TableNextColumn();
                if (e.mtime > 0 && !e.dir) {
                    std::time_t t = (std::time_t)e.mtime;
                    char b[40];
                    std::strftime(b, sizeof b, "%Y-%m-%d %H:%M", std::localtime(&t));
                    TextDim("%s", b);
                } else ImGui::TextUnformatted("");
                ImGui::TableNextColumn();
                if (!e.dir) {
                    char b[32];
                    if (e.size >= 1048576) std::snprintf(b, sizeof b, "%.1f MB", e.size / 1048576.0);
                    else std::snprintf(b, sizeof b, "%.1f kB", e.size / 1024.0);
                    TextDim("%s", b);
                }
            }
            if (shown == 0 && !D.failed) { ImGui::TableNextRow(); ImGui::TableNextColumn(); TextDim("%s", TR("Empty folder")); }
            ImGui::EndTable();
            if (!goDir.empty()) setDir(goDir);
        }
        ImGui::EndChild();

        ImGui::TextUnformatted(TR("File name"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-250 * s);
        if (ImGui::InputText("##fname", D.nameBuf, sizeof D.nameBuf, ImGuiInputTextFlags_EnterReturnsTrue)) accept();
        ImGui::SameLine();
        std::string filterLabel = D.desc + " (*." + D.ext + ")";
        if (ImGui::Checkbox(D.allFiles ? TR("All files") : filterLabel.c_str(), &D.allFiles)) {}
        ImGui::Dummy(ImVec2(1, 4 * s));
        float bw = 130 * s;
        ImGui::SetCursorPosX(ImGui::GetContentRegionMax().x - bw * 2 - 10 * s);
        if (ImGui::Button(TR("Cancel"), ImVec2(bw, 38 * s)) || (!D.askReplace && ImGui::IsKeyPressed(ImGuiKey_Escape))) finish("");
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(10, 132, 255, 255));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(40, 150, 255, 255));
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 255, 255, 255));
        if (ImGui::Button(D.save ? TR("Save") : TR("Open"), ImVec2(bw, 38 * s))) accept();
        ImGui::PopStyleColor(3);

        if (D.askReplace) ImGui::OpenPopup("##replace");
        ImGui::SetNextWindowPos(ImVec2(ImGui::GetWindowPos().x + ImGui::GetWindowSize().x * 0.5f, ImGui::GetWindowPos().y + ImGui::GetWindowSize().y * 0.5f), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal("##replace", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted(TR("A file with this name already exists. Replace it?"));
            ImGui::Spacing();
            if (ImGui::Button(TR("Replace"), ImVec2(120 * s, 34 * s))) { std::string p = D.selected; D.askReplace = false; ImGui::CloseCurrentPopup(); finish(p); }
            ImGui::SameLine();
            if (ImGui::Button(TR("Cancel"), ImVec2(120 * s, 34 * s)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) { D.askReplace = false; ImGui::CloseCurrentPopup(); }
            ImGui::EndPopup();
        } else if (D.askReplace && !ImGui::IsPopupOpen("##replace")) {}
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
    if (!opened && D.open && !D.requestOpen) { auto cb = D.cb; D.cb = nullptr; D.open = false; if (cb) cb(""); }
}

}  // namespace ui
