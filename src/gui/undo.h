// Snapshot based undo / redo shared by the lab sandboxes. A "state" is any text that fully describes the editable model.
#pragma once
#include <string>
#include <vector>

namespace ui {
struct UndoStack {
    std::vector<std::string> u, r;
    std::string cur;
    bool started = false;
    size_t limit = 100;
    void reset(const std::string& s) { u.clear(); r.clear(); cur = s; started = true; }
    // call whenever no gesture is in progress; records a step if the model changed
    void commit(const std::string& s) {
        if (!started) { reset(s); return; }
        if (s == cur) return;
        u.push_back(cur);
        if (u.size() > limit) u.erase(u.begin());
        r.clear();
        cur = s;
    }
    bool canUndo() const { return !u.empty(); }
    bool canRedo() const { return !r.empty(); }
    bool undo(std::string& out) { if (u.empty()) return false; r.push_back(cur); cur = u.back(); u.pop_back(); out = cur; return true; }
    bool redo(std::string& out) { if (r.empty()) return false; u.push_back(cur); cur = r.back(); r.pop_back(); out = cur; return true; }
};
}  // namespace ui
