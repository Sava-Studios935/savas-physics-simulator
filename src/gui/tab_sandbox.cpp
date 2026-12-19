// Physics Sandbox tab: scene editing, Box2D simulation, force vectors, inspector and graphs.
#include "app.h"
#include "tutorial.h"
#include "glass.h"
#include "icons.h"
#include "lang.h"
#include "platform.h"
#include "sandbox_api.h"
#include "shell.h"
#include "phys/circuit.h"
#include "phys/geom.h"
#include "phys/presets.h"
#include "phys/sim.h"
#include "plotutil.h"
#include "typeset.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ui {
void electronicsImport(const std::vector<phys::CircuitPart>& ps, const std::vector<phys::CircuitWire>& ws);   // tab_electronics.cpp
namespace {

using namespace phys;
const double DEG = 3.14159265358979323846 / 180.0;

enum class Tool { Select, Place, DrawSurface, DrawFree, Joint, PlacePart, Wire };
enum PlaceKind { PBall, PBox, PTriangle, PRightTri, PPolygon, PFloor, PRamp, PWall, PHalfPipe, PHills,
                 PSector, PCapsule, PEllipse, PStar, PBomb, PTnt, PMagnet, PIron };
// every tile of the Add panel
enum Item { IBall, IBox, ITriangle, IWedge, IPolygon, ISector, ICapsule, IEllipse, IStar, IFreehand,
            IFloor, IRamp, IWall, IHalfPipe, IHills, IDrawSurface,
            IPivot, IRod, IRope, ISpring, IPulley, IWeld,
            IBattery, IResistor, IBulb, ISwitch, ICapacitor, IAmmeter, IVoltmeter, IWire,
            IDiode, ILed, IInductor, IAcSource, IRheostat, IFuse, ICurrentSource,
            IBomb, ITnt, IMagnet, IIron, ICount };

struct VecKind {
    const char* key;
    const char* name;
    const char* unit;
    ImU32 color;
    bool show;
    bool comp;
};

struct Sandbox {
    Scene scene;
    Simulation sim;
    bool inited = false;
    bool playing = false;
    float speed = 1.0f;
    double maxTime = 0;
    int selected = -1;
    int presetIdx = 1;
    int envIdx = 0;
    PView view;
    bool fitPending = true;
    bool follow = false;

    Tool tool = Tool::Select;
    PlaceKind placeKind = PBall;
    std::vector<Vec2> drawPts;
    JointType jointKind = JointType::Rod;
    PartType partKind = PartType::Resistor;
    int addTab = 0;
    // joint creation (first click)
    bool jointPending = false;
    int jointA = -1;
    Vec2 jointAnchorA;       // world
    // wire creation
    bool wirePending = false;
    int wirePart = -1, wireTerm = 0;
    int selPart = -1, selJoint = -1;
    bool showMore = false;
    bool showTorque = false;
    bool fluidOn = false;
    double circPhase = 0;
    float flash = 0;

    // display options
    bool showGrid = true, showTrails = true, showLabels = true, showContacts = true, showNames = false;
    bool allVectors = false;
    bool showE = false, showV = false, showMag = true;
    int compFrame = 1;  // 0 = world x/y, 1 = along the surface
    float vecScale = 1.0f;
    bool showGraphs = true;
    int graphKind = 0;
    VecKind kinds[13] = {
        {"W", "Weight", "N", IM_COL32(214, 70, 70, 255), true, false},
        {"N", "Normal force", "N", IM_COL32(30, 150, 85, 255), true, false},
        {"f", "Friction", "N", IM_COL32(232, 140, 20, 255), true, false},
        {"Fd", "Air drag", "N", IM_COL32(130, 90, 200, 255), true, false},
        {"Fa", "Applied force", "N", IM_COL32(20, 150, 200, 255), true, false},
        {"Fe", "Electric force", "N", IM_COL32(200, 55, 170, 255), true, false},
        {"Fg", "Gravitational pull", "N", IM_COL32(110, 70, 160, 255), true, false},
        {"Fb", "Buoyancy", "N", IM_COL32(40, 160, 220, 255), true, false},
        {"T", "Rope / rod / spring", "N", IM_COL32(150, 110, 60, 255), true, false},
        {"\xCE\xA3" "F", "Net force", "N", IM_COL32(25, 25, 30, 255), true, false},
        {"v", "Velocity", "m/s", IM_COL32(47, 107, 230, 255), true, false},
        {"a", "Acceleration", "m/s\xC2\xB2", IM_COL32(0, 150, 150, 255), false, false},
        {"p", "Momentum", "kg\xC2\xB7m/s", IM_COL32(120, 120, 40, 255), false, false},
    };
    double refForce = 1, refVel = 1, refAcc = 1, refMom = 1;  // peak-hold references for auto scaling

    // interaction state
    enum Drag { None, Move, SetVel, SetForce, Pan, Grab, Band, MovePart } drag = None;
    Vec2 dragOffset;
    bool needRebuild = false, needSync = false;
    std::string toast;
    double toastUntil = 0;
    std::string filePath;
    int addedCount = 0;

    // selection (selected = primary object shown in the inspector)
    std::vector<int> multi;
    bool rubber = false;
    ImVec2 rubberStart;
    std::vector<std::pair<int, Vec2>> dragOffsets;   // group move

    // history (text snapshots of the scene, committed when the user lets go of the mouse / leaves a field)
    std::vector<std::string> undoStack, redoStack;
    std::string committed, savedText;
    int changeCounter = 0;
    bool historyInit = false;
};
Sandbox S;

ImU32 toU32(const Color4& c, float a = 1.0f) { return IM_COL32((int)(c.r * 255), (int)(c.g * 255), (int)(c.b * 255), (int)(c.a * a * 255)); }
ImU32 darker(const Color4& c, float k = 0.65f) { return IM_COL32((int)(c.r * 255 * k), (int)(c.g * 255 * k), (int)(c.b * 255 * k), 255); }
ImU32 withAlpha(ImU32 c, int a) { return (c & 0x00FFFFFF) | ((ImU32)a << 24); }

void say(const std::string& s) {
    S.toast = s;
    S.toastUntil = ImGui::GetTime() + 4.0;
}

bool isSel(int id) {
    if (id == S.selected) return true;
    return std::find(S.multi.begin(), S.multi.end(), id) != S.multi.end();
}
void selectOnly(int id) {
    if (id >= 0) { S.selPart = -1; S.selJoint = -1; }
    S.selected = id;
    S.multi.clear();
    if (id >= 0) S.multi.push_back(id);
}
void toggleSel(int id) {
    auto it = std::find(S.multi.begin(), S.multi.end(), id);
    if (it != S.multi.end()) {
        S.multi.erase(it);
        if (S.selected == id) S.selected = S.multi.empty() ? -1 : S.multi.back();
    } else {
        S.multi.push_back(id);
        S.selected = id;
    }
}
void pruneSel() {
    S.multi.erase(std::remove_if(S.multi.begin(), S.multi.end(), [](int id) { return !S.scene.find(id); }), S.multi.end());
    if (S.selected >= 0 && !S.scene.find(S.selected)) S.selected = S.multi.empty() ? -1 : S.multi.back();
    if (S.selected >= 0 && !isSel(S.selected)) S.multi.push_back(S.selected);
}

void rebuild() {
    S.sim.load(S.scene);
    S.playing = S.playing && false;
    S.maxTime = 0;
    S.needRebuild = false;
}
void sync() {
    S.sim.syncParams(S.scene);
    S.sim.setEnvironment(S.scene.env);
    S.needSync = false;
}

void seek(double t) {
    S.sim.reset();
    long n = (long)std::llround(t / S.scene.env.timeStep);
    for (long i = 0; i < n; i++) S.sim.step();
}

void resetRefs() { S.refForce = S.refVel = S.refAcc = S.refMom = 1e-9; }

void fitView() {
    double x0 = 1e30, x1 = -1e30, y0 = 1e30, y1 = -1e30;
    for (auto& o : S.scene.objects) {
        double r = 0.5;
        std::vector<Vec2> pts;
        if (o.shape == ShapeType::Circle) { pts = {{-o.radius, -o.radius}, {o.radius, o.radius}}; }
        else if (o.shape == ShapeType::Chain) pts = o.points;
        else pts = localPolygon(o);
        (void)r;
        double ext = 0;
        for (auto& p : pts) ext = std::max(ext, p.len());
        if (ext > 40) continue;  // huge floors / walls do not drive the fit
        for (auto& p : pts) {
            Vec2 w = o.shape == ShapeType::Chain ? p : o.pos + p.rot(o.angle);
            if (o.shape == ShapeType::Chain) w = o.pos + p;
            x0 = std::min(x0, w.x); x1 = std::max(x1, w.x);
            y0 = std::min(y0, w.y); y1 = std::max(y1, w.y);
        }
    }
    if (x0 > x1) { x0 = -6; x1 = 6; y0 = -2; y1 = 6; }
    double w = std::max(x1 - x0, 4.0), h = std::max(y1 - y0, 3.0);
    double cx = 0.5 * (x0 + x1), cy = 0.5 * (y0 + y1);
    float pw = std::max(10.f, S.view.b.x - S.view.a.x), ph = std::max(10.f, S.view.b.y - S.view.a.y);
    double s = std::min(pw / (w * 1.35), ph / (h * 1.45));
    S.view.cx = cx; S.view.cy = cy; S.view.sx = S.view.sy = s;
}

void selectFirstDynamic() {
    selectOnly(-1);
    for (auto& o : S.scene.objects)
        if (o.type == BodyType::Dynamic) { selectOnly(o.id); break; }
}

// circuits now live in the Electronics Lab: move parts found in an old scene over there
void migrateCircuits() {
    if (S.scene.parts.empty()) return;
    electronicsImport(S.scene.parts, S.scene.wires);
    S.scene.parts.clear(); S.scene.wires.clear();
    S.selPart = -1;
    say(TR("The circuit of this file was moved to the Electronics Lab."));
}
void resetHistory();
void loadPreset(int idx) {
    S.scene = makeScenePreset(idx);
    migrateCircuits();
    S.presetIdx = idx;
    S.envIdx = (int)envPresetNames().size() - 1;
    auto names = envPresetNames();
    for (size_t i = 0; i < names.size(); i++)
        if (names[i] == S.scene.env.presetName) S.envIdx = (int)i;
    rebuild();
    S.playing = false;
    selectFirstDynamic();
    S.fitPending = true;
    resetRefs();
    bool ramp = false;
    for (auto& o : S.scene.objects) if (o.type == BodyType::Static && o.shape == ShapeType::RightTriangle) ramp = true;
    S.kinds[0].comp = ramp;
    S.compFrame = ramp ? 1 : S.compFrame;
    S.filePath.clear();
    resetHistory();
}

Color4 nextColor() {
    static const float pal[][3] = {{0.31f, 0.55f, 0.95f}, {0.95f, 0.50f, 0.25f}, {0.30f, 0.75f, 0.50f}, {0.80f, 0.40f, 0.80f}, {0.95f, 0.78f, 0.25f}, {0.40f, 0.78f, 0.88f}};
    Color4 c;
    int i = S.addedCount++ % 6;
    c.r = pal[i][0]; c.g = pal[i][1]; c.b = pal[i][2];
    return c;
}

void addObject(PlaceKind k, Vec2 p) {
    ObjectDesc o;
    Color4 c = nextColor();
    switch (k) {
        case PBall: o = makeBall(p, 0.5, 10, c); o.name = "Ball"; break;
        case PBox: o = makeBlock(p, 1.0, 1.0, 10, c); o.name = "Box"; break;
        case PTriangle: o = makeBlock(p, 1.2, 1.0, 10, c); o.shape = ShapeType::Triangle; o.name = "Triangle"; break;
        case PRightTri: o = makeBlock(p, 1.2, 1.0, 10, c); o.shape = ShapeType::RightTriangle; o.name = "Wedge"; break;
        case PPolygon: o = makeBlock(p, 1.0, 1.0, 10, c); o.shape = ShapeType::Polygon; o.sides = 6; o.radius = 0.6; o.name = "Polygon"; break;
        case PFloor: o = makeFloor(p.y, 20, 0.5); o.pos.x = p.x; o.name = "Floor"; break;
        case PRamp: o = makeRamp(30, 8, p, false); o.name = "Ramp"; break;
        case PWall: o = makeBlock(p, 0.4, 6, 1, c); o.type = BodyType::Static; o.color = Color4(); o.color.r = 0.38f; o.color.g = 0.42f; o.color.b = 0.5f; o.name = "Wall"; break;
        case PHalfPipe: o = makeChain(halfPipePoints(p + Vec2(0, 3), 3.0)); o.name = "Half-pipe"; break;
        case PHills: o = makeChain(sinePoints(p - Vec2(6, 0), 12, 0.6, 6)); o.name = "Hills"; break;
        case PSector: o = makeBlock(p, 1.0, 1.0, 10, c); o.shape = ShapeType::Sector; o.radius = 1.0; o.sweepDeg = 90; o.name = "Sector"; break;
        case PCapsule: o = makeBlock(p, 1.6, 0.5, 10, c); o.shape = ShapeType::Capsule; o.name = "Capsule"; break;
        case PEllipse: o = makeBlock(p, 1.6, 0.9, 10, c); o.shape = ShapeType::Ellipse; o.name = "Ellipse"; break;
        case PStar: o = makeBlock(p, 1.0, 1.0, 10, c); o.shape = ShapeType::Star; o.radius = 0.7; o.sides = 5; o.innerRatio = 0.45; o.name = "Star"; break;
        case PBomb:
            o = makeBall(p, 0.3, 5, Color4()); o.color.r = 0.25f; o.color.g = 0.25f; o.color.b = 0.28f; o.name = "Bomb";
            o.explosive = true; o.blastEnergy = 0.1 * kTNT; o.fuse = 2.0; o.fragments = 14; o.restitution = 0.1;
            break;
        case PMagnet:
            o = makeBlock(p, 1.2, 0.4, 5, Color4()); o.color.r = 0.75f; o.color.g = 0.75f; o.color.b = 0.78f; o.name = "Magnet";
            o.magnet = 1000; o.restitution = 0.1;
            break;
        case PIron:
            o = makeBall(p, 0.3, 2, Color4()); o.color.r = 0.45f; o.color.g = 0.47f; o.color.b = 0.52f; o.name = "Iron ball";
            o.ferro = true; o.ferroAlpha = 2e6;
            break;
        case PTnt:
            o = makeBlock(p, 0.6, 0.6, 5, Color4()); o.color.r = 0.85f; o.color.g = 0.25f; o.color.b = 0.2f; o.name = "TNT";
            o.explosive = true; o.blastEnergy = 0.1 * kTNT; o.fuse = 2.0; o.fragments = 16;
            break;
    }

    ObjectDesc& n = S.scene.add(o);
    selectOnly(n.id);
    rebuild();
}

ObjectDesc* sel() { return S.selected >= 0 ? S.scene.find(S.selected) : nullptr; }

Vec2 toV(ImVec2 p) { return Vec2(S.view.wx(p.x), S.view.wy(p.y)); }

// ---------------------------------------------------------------- drawing
std::vector<Vec2> worldPoly(const ObjectDesc& o, const BodyState& st) {
    std::vector<Vec2> out;
    if (o.shape == ShapeType::Chain) {
        for (auto& p : o.points) out.push_back(st.pos + p.rot(st.angle));
        return out;
    }
    for (auto& p : localPolygon(o)) out.push_back(st.pos + p.rot(st.angle));
    return out;
}

void fillOutline(ImDrawList* dl, const std::vector<Vec2>& w, ImU32 fill) {
    std::vector<ImVec2> sp;
    sp.reserve(w.size());
    for (auto& p : w) sp.push_back(S.view.toScreen(p.x, p.y));
    if (sp.size() < 3) return;
    if (isConvex(w)) { dl->AddConvexPolyFilled(sp.data(), (int)sp.size(), fill); return; }
    auto tris = triangulate(w);
    if (tris.empty()) { dl->AddConvexPolyFilled(sp.data(), (int)sp.size(), fill); return; }
    for (auto& t : tris) dl->AddTriangleFilled(sp[t[0]], sp[t[1]], sp[t[2]], fill);
}

void drawObject(ImDrawList* dl, const ObjectDesc& o, const BodyState& st, bool selected) {
    ImU32 fill = toU32(o.color, o.type == BodyType::Static ? 0.9f : 0.92f);
    ImU32 line = darker(o.color);
    float th = selected ? 3.0f : 1.8f;
    if (selected) {
        // soft selection halo
        ImU32 halo = withAlpha(col::accent, 70);
        if (o.shape == ShapeType::Circle) dl->AddCircle(S.view.toScreen(st.pos.x, st.pos.y), (float)(o.radius * S.view.sx) + 5, halo, 0, 6);
        else if (o.shape == ShapeType::Chain) {
            auto pts = worldPoly(o, st);
            for (size_t i = 0; i + 1 < pts.size(); i++) dl->AddLine(S.view.toScreen(pts[i].x, pts[i].y), S.view.toScreen(pts[i + 1].x, pts[i + 1].y), halo, 10);
        } else {
            auto pts = worldPoly(o, st);
            std::vector<ImVec2> sp;
            for (auto& p : pts) sp.push_back(S.view.toScreen(p.x, p.y));
            dl->AddPolyline(sp.data(), (int)sp.size(), halo, ImDrawFlags_Closed, 9);
        }
    }
    if (o.shape == ShapeType::Circle) {
        ImVec2 c = S.view.toScreen(st.pos.x, st.pos.y);
        float r = (float)(o.radius * S.view.sx);
        dl->AddCircleFilled(c, r, fill, 48);
        dl->AddCircle(c, r, line, 48, th);
        // rotation marker
        ImVec2 tip(c.x + r * (float)std::cos(st.angle), c.y - r * (float)std::sin(st.angle));
        dl->AddLine(c, tip, line, 2.0f);
        dl->AddCircleFilled(c, 2.5f, line);
        if (o.explosive) dl->AddCircle(c, r * 0.55f, IM_COL32(255, 120, 0, 255), 0, 2.5f);
    } else if (o.shape == ShapeType::Chain) {
        auto pts = worldPoly(o, st);
        std::vector<ImVec2> sp;
        for (auto& p : pts) sp.push_back(S.view.toScreen(p.x, p.y));
        dl->AddPolyline(sp.data(), (int)sp.size(), IM_COL32(110, 118, 135, 70), 0, 9);
        dl->AddPolyline(sp.data(), (int)sp.size(), IM_COL32(88, 96, 114, 255), 0, 3.5f);
    } else {
        auto pts = worldPoly(o, st);
        std::vector<ImVec2> sp;
        for (auto& p : pts) sp.push_back(S.view.toScreen(p.x, p.y));
        if (sp.size() >= 3) {
            fillOutline(dl, pts, fill);
            dl->AddPolyline(sp.data(), (int)sp.size(), line, ImDrawFlags_Closed, th);
            if (o.explosive) {
                ImVec2 c = S.view.toScreen(st.pos.x, st.pos.y);
                dl->AddCircle(c, 9.0f * dpiScale, IM_COL32(255, 120, 0, 255), 0, 2.5f);
            }
        }
        if (o.type == BodyType::Dynamic) {
            ImVec2 c = S.view.toScreen(st.pos.x, st.pos.y);
            dl->AddCircleFilled(c, 2.5f, line);
        }
    }
    // magnet marking: red north half, blue south half along the local x axis
    if (o.magnet != 0) {
        ImVec2 c = S.view.toScreen(st.pos.x, st.pos.y);
        float hx = (float)((o.shape == ShapeType::Circle ? o.radius * 0.9 : o.width * 0.5) * S.view.sx);
        float hy = std::max(hx * 0.32f, 5.0f * dpiScale);
        float ca = std::cos((float)st.angle), sa = std::sin((float)st.angle);
        auto Pt = [&](float u, float v) { return ImVec2(c.x + u * ca + v * sa, c.y - u * sa + v * ca); };
        float sg = o.magnet > 0 ? 1.0f : -1.0f;
        ImVec2 n[4] = {Pt(0, -hy), Pt(sg * hx, -hy), Pt(sg * hx, hy), Pt(0, hy)};
        ImVec2 sS[4] = {Pt(0, -hy), Pt(-sg * hx, -hy), Pt(-sg * hx, hy), Pt(0, hy)};
        dl->AddConvexPolyFilled(n, 4, IM_COL32(215, 55, 55, 235));
        dl->AddConvexPolyFilled(sS, 4, IM_COL32(60, 95, 215, 235));
        ImFont* f = fonts.bold;
        ImVec2 tn = Pt(sg * hx * 0.5f, 0), ts2 = Pt(-sg * hx * 0.5f, 0);
        ImVec2 a = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, "N"), b = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, "S");
        if (hx > 14 * dpiScale) {
            dl->AddText(f, f->FontSize, ImVec2(tn.x - a.x * 0.5f, tn.y - a.y * 0.5f), IM_COL32(255, 255, 255, 255), "N");
            dl->AddText(f, f->FontSize, ImVec2(ts2.x - b.x * 0.5f, ts2.y - b.y * 0.5f), IM_COL32(255, 255, 255, 255), "S");
        }
    } else if (o.ferro) {
        ImVec2 c = S.view.toScreen(st.pos.x, st.pos.y);
        ImFont* f = fonts.small;
        ImVec2 t = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, "Fe");
        dl->AddText(f, f->FontSize, ImVec2(c.x - t.x * 0.5f, c.y - t.y * 0.5f), IM_COL32(255, 255, 255, 230), "Fe");
    }
    // charge marking
    if (o.charge != 0 && o.shape == ShapeType::Circle) {
        ImVec2 c = S.view.toScreen(st.pos.x, st.pos.y);
        float r = (float)(o.radius * S.view.sx);
        ImFont* f = fonts.bold;
        const char* s = o.charge > 0 ? "+" : "\xE2\x88\x92";
        ImVec2 ts = f->CalcTextSizeA(f->FontSize * 1.3f, FLT_MAX, 0, s);
        dl->AddText(f, f->FontSize * 1.3f, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), IM_COL32(255, 255, 255, 255), s);
        dl->AddCircle(c, r + 3, o.charge > 0 ? IM_COL32(220, 60, 60, 255) : IM_COL32(60, 90, 220, 255), 0, 2);
    }
    if (S.showNames) {
        ImVec2 c = S.view.toScreen(st.pos.x, st.pos.y);
        ImVec2 ts = fonts.small->CalcTextSizeA(fonts.small->FontSize, FLT_MAX, 0, o.name.c_str());
        dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(c.x - ts.x * 0.5f, c.y + 6 + (float)(o.radius * S.view.sx)), col::text, o.name.c_str());
    }
}

void drawLabel(ImDrawList* dl, ImVec2 at, const std::string& txt, ImU32 c) {
    ImFont* f = fonts.small;
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, txt.c_str());
    ImVec2 p(at.x + 4, at.y - ts.y - 2);
    dl->AddRectFilled(ImVec2(p.x - 3, p.y - 1), ImVec2(p.x + ts.x + 3, p.y + ts.y + 1), IM_COL32(255, 255, 255, 215), 4);
    dl->AddText(f, f->FontSize, p, c, txt.c_str());
}

std::string fmtVal(double v) { return num(v, 4); }

// draw a vector from `origin` (screen) with value `v` (world vector) scaled by pxPerUnit
void drawVector(ImDrawList* dl, ImVec2 origin, Vec2 v, double pxPerUnit, const VecKind& k, bool label, double mag) {
    float len = (float)(mag * pxPerUnit);
    if (mag <= 1e-12) return;
    Vec2 u = v.unit();
    ImVec2 tip(origin.x + (float)u.x * len, origin.y - (float)u.y * len);
    float th = (k.key[0] == '\xCE') ? 3.2f : 2.6f;
    if (len < 3) {
        dl->AddCircleFilled(tip, 2.5f, k.color);
        return;
    }
    drawArrow(dl, origin, tip, k.color, th, std::min(11.0f * dpiScale, len * 0.6f + 4));
    if (label) {
        std::string t = std::string(k.key) + " = " + fmtVal(mag) + " " + k.unit;
        drawLabel(dl, ImVec2(tip.x + (u.x >= 0 ? 2 : -(fonts.small->CalcTextSizeA(fonts.small->FontSize, FLT_MAX, 0, t.c_str()).x + 12)), tip.y), t, k.color);
    }
}

Vec2 vecOf(const BodyState& st, int i) {
    switch (i) {
        case 0: return st.f.weight;
        case 1: return st.f.normal;
        case 2: return st.f.friction;
        case 3: return st.f.drag;
        case 4: return st.f.applied;
        case 5: return st.f.electric;
        case 6: return st.f.gravity;
        case 7: return st.f.buoyancy;
        case 8: return st.f.constraint;
        case 9: return st.f.net;
        case 10: return st.vel;
        case 11: return st.accel;
        default: return st.momentum;
    }
}

void drawVectorsFor(ImDrawList* dl, const ObjectDesc& o, const BodyState& st) {
    ImVec2 c = S.view.toScreen(st.pos.x, st.pos.y);
    // peak-hold reference values (keep arrow lengths stable)
    double fmax = 0;
    for (int i = 0; i < 10; i++) fmax = std::max(fmax, vecOf(st, i).len());
    S.refForce = std::max({S.refForce * 0.9995, fmax, 1e-9});
    S.refVel = std::max(S.refVel * 0.9995, st.vel.len());
    S.refAcc = std::max(S.refAcc * 0.9995, st.accel.len());
    S.refMom = std::max(S.refMom * 0.9995, st.momentum.len());
    // keep the weight as the anchor for forces so that the picture is comparable between moments
    double wRef = std::max(st.f.weight.len(), 1e-9);
    double fRef = std::max(S.refForce, wRef * 0.5);
    double basePx = 105.0 * dpiScale * S.vecScale;
    for (int i = 0; i < 13; i++) {
        VecKind& k = S.kinds[i];
        if (!k.show && !k.comp) continue;
        Vec2 v = vecOf(st, i);
        double mag = v.len();
        double ref = i < 10 ? fRef : (i == 10 ? S.refVel : i == 11 ? S.refAcc : S.refMom);
        double px = basePx / std::max(ref, 1e-12);
        if (k.show) drawVector(dl, c, v, px, k, S.showLabels, mag);
        if (k.comp && mag > 1e-9) {
            // components along the chosen frame
            Vec2 e1(1, 0), e2(0, 1);
            const char *n1 = "x", *n2 = "y";
            if (S.compFrame == 1 && st.f.inContact && st.f.surfaceNormal.len() > 0.5) {
                e2 = st.f.surfaceNormal.unit();
                e1 = Vec2(e2.y, -e2.x);                 // tangent
                if (e1.y > 0 || (std::fabs(e1.y) < 1e-9 && e1.x < 0)) e1 = -e1;  // point down-slope (or +x)
                n1 = "\xE2\x88\xA5";  // ∥
                n2 = "\xE2\x8A\xA5";  // ⊥
            }
            double c1 = v.dot(e1), c2 = v.dot(e2);
            VecKind ck = k;
            ck.color = withAlpha(k.color, 170);
            auto drawComp = [&](Vec2 dir, double val, const char* nm) {
                if (std::fabs(val) < 1e-9) return;
                Vec2 vv = dir * val;
                ImVec2 tip(c.x + (float)(vv.x * px), c.y - (float)(vv.y * px));
                drawArrow(dl, c, tip, ck.color, 1.8f, 8.0f * dpiScale);
                if (S.showLabels) {
                    std::string t = std::string(k.key) + nm + " = " + fmtVal(std::fabs(val)) + " " + k.unit;
                    drawLabel(dl, tip, t, k.color);
                }
            };
            drawComp(e1, c1, n1);
            drawComp(e2, c2, n2);
            // dotted rectangle closure
            ImVec2 p1(c.x + (float)(e1.x * c1 * px), c.y - (float)(e1.y * c1 * px));
            ImVec2 tipv(c.x + (float)(v.x * px), c.y - (float)(v.y * px));
            drawDashedLine(dl, p1, tipv, withAlpha(k.color, 150), 1.2f, 5);
            ImVec2 p2(c.x + (float)(e2.x * c2 * px), c.y - (float)(e2.y * c2 * px));
            drawDashedLine(dl, p2, tipv, withAlpha(k.color, 150), 1.2f, 5);
        }
    }
    (void)o;
}

// ---------------------------------------------------------------- joints
const char* jointName(JointType t) {
    switch (t) {
        case JointType::Pivot: return "joint.pivot";
        case JointType::Rod: return "joint.rod";
        case JointType::Rope: return "joint.rope";
        case JointType::Spring: return "joint.spring";
        case JointType::Pulley: return "joint.pulley";
        case JointType::Weld: return "joint.weld";
        default: return "joint.slider";
    }
}

void drawZigzag(ImDrawList* dl, ImVec2 a, ImVec2 b, int coils, float amp, ImU32 col, float th) {
    float dx = b.x - a.x, dy = b.y - a.y;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 2) return;
    float ux = dx / len, uy = dy / len, nx = -uy, ny = ux;
    float lead = std::min(len * 0.12f, 14.0f * dpiScale);
    std::vector<ImVec2> pts;
    pts.push_back(a);
    pts.push_back(ImVec2(a.x + ux * lead, a.y + uy * lead));
    int n = coils * 2;
    float body = len - 2 * lead;
    for (int i = 0; i < n; i++) {
        float t = lead + body * (i + 0.5f) / n;
        float sgn = (i % 2) ? -1.0f : 1.0f;
        pts.push_back(ImVec2(a.x + ux * t + nx * amp * sgn, a.y + uy * t + ny * amp * sgn));
    }
    pts.push_back(ImVec2(b.x - ux * lead, b.y - uy * lead));
    pts.push_back(b);
    dl->AddPolyline(pts.data(), (int)pts.size(), col, 0, th);
}

void drawRope(ImDrawList* dl, ImVec2 a, ImVec2 b, bool taut, double slack, ImU32 col, float th) {
    if (taut || slack <= 1e-4) { dl->AddLine(a, b, col, th); return; }
    float dx = b.x - a.x, dy = b.y - a.y;
    float len = std::sqrt(dx * dx + dy * dy);
    float sag = (float)std::min(slack * S.view.sx * 0.5, (double)len * 0.6);
    ImVec2 m((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f + sag);
    ImVec2 c1(a.x + (m.x - a.x) * 0.2f, a.y + (m.y - a.y) * 1.1f), c2(b.x + (m.x - b.x) * 0.2f, b.y + (m.y - b.y) * 1.1f);
    dl->AddBezierCubic(a, c1, c2, b, col, th);
}

void drawJoints(ImDrawList* dl) {
    auto views = S.sim.jointViews();
    float d = dpiScale;
    for (auto& jv : views) {
        ImVec2 a = S.view.toScreen(jv.pA.x, jv.pA.y), b = S.view.toScreen(jv.pB.x, jv.pB.y);
        bool selected = jv.id == S.selJoint;
        ImU32 halo = withAlpha(col::accent, 90);
        switch (jv.type) {
            case JointType::Pivot: {
                if (selected) dl->AddCircleFilled(a, 12 * d, halo);
                dl->AddCircleFilled(a, 7 * d, IM_COL32(255, 255, 255, 255));
                dl->AddCircle(a, 7 * d, IM_COL32(60, 66, 80, 255), 0, 2.4f);
                dl->AddCircleFilled(a, 2.5f * d, IM_COL32(60, 66, 80, 255));
                break;
            }
            case JointType::Weld: {
                if (selected) dl->AddCircleFilled(a, 12 * d, halo);
                dl->AddRectFilled(ImVec2(a.x - 5 * d, a.y - 5 * d), ImVec2(a.x + 5 * d, a.y + 5 * d), IM_COL32(60, 66, 80, 255), 2);
                break;
            }
            case JointType::Rod:
                if (selected) dl->AddLine(a, b, halo, 11 * d);
                dl->AddLine(a, b, IM_COL32(90, 98, 115, 255), 5.0f * d);
                dl->AddLine(a, b, IM_COL32(185, 192, 208, 255), 2.2f * d);
                dl->AddCircleFilled(a, 4 * d, IM_COL32(60, 66, 80, 255));
                dl->AddCircleFilled(b, 4 * d, IM_COL32(60, 66, 80, 255));
                break;
            case JointType::Rope:
                if (selected) dl->AddLine(a, b, halo, 11 * d);
                drawRope(dl, a, b, jv.taut, jv.restLength - jv.length, IM_COL32(150, 105, 55, 255), 3.0f * d);
                dl->AddCircleFilled(a, 3.5f * d, IM_COL32(110, 75, 35, 255));
                dl->AddCircleFilled(b, 3.5f * d, IM_COL32(110, 75, 35, 255));
                break;
            case JointType::Spring: {
                if (selected) dl->AddLine(a, b, halo, 13 * d);
                float len = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
                float amp = std::clamp(7.0f * d * (float)std::sqrt(std::max(0.05, jv.restLength / std::max(jv.length, 0.05))), 3.0f * d, 12.0f * d);
                (void)len;
                drawZigzag(dl, a, b, 9, amp, IM_COL32(70, 80, 100, 255), 2.2f * d);
                dl->AddCircleFilled(a, 3.5f * d, IM_COL32(60, 66, 80, 255));
                dl->AddCircleFilled(b, 3.5f * d, IM_COL32(60, 66, 80, 255));
                break;
            }
            case JointType::Pulley: {
                ImVec2 ga = S.view.toScreen(jv.groundA.x, jv.groundA.y), gb = S.view.toScreen(jv.groundB.x, jv.groundB.y);
                ImU32 rc = IM_COL32(150, 105, 55, 255);
                if (selected) { dl->AddLine(a, ga, halo, 11 * d); dl->AddLine(ga, gb, halo, 11 * d); dl->AddLine(gb, b, halo, 11 * d); }
                dl->AddLine(a, ga, rc, 3.0f * d);
                dl->AddLine(ga, gb, rc, 3.0f * d);
                dl->AddLine(gb, b, rc, 3.0f * d);
                for (ImVec2 g : {ga, gb}) {
                    dl->AddCircleFilled(g, 9 * d, IM_COL32(235, 238, 245, 255));
                    dl->AddCircle(g, 9 * d, IM_COL32(60, 66, 80, 255), 0, 2.4f);
                    dl->AddCircleFilled(g, 2.5f * d, IM_COL32(60, 66, 80, 255));
                }
                break;
            }
            default:
                dl->AddLine(a, b, IM_COL32(60, 66, 80, 255), 3.0f * d);
                break;
        }
        if (selected || S.showLabels) {
            if ((jv.type == JointType::Rod || jv.type == JointType::Rope || jv.type == JointType::Spring || jv.type == JointType::Pulley) && jv.tension > 1e-6 && (selected || S.sim.time() > 0)) {
                ImVec2 m((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
                drawLabel(dl, m, std::string("T = ") + fmtVal(jv.tension) + " N", IM_COL32(110, 75, 35, 255));
            }
        }
    }
}

// ---------------------------------------------------------------- circuit
ImVec2 partPt(const CircuitPart& p, double u, double v) {
    Vec2 t0 = partTerminal(p, 0), t1 = partTerminal(p, 1);
    Vec2 a = (t1 - t0).unit(), n = a.perp();
    Vec2 w = p.pos + a * u + n * v;
    return S.view.toScreen(w.x, w.y);
}

std::vector<Vec2> wirePath(const CircuitWire& w) {
    const CircuitPart* pa = S.scene.findPart(w.a);
    const CircuitPart* pb = S.scene.findPart(w.b);
    std::vector<Vec2> out;
    if (!pa || !pb) return out;
    Vec2 A = partTerminal(*pa, w.termA), B = partTerminal(*pb, w.termB);
    out.push_back(A);
    if (std::fabs(A.x - B.x) < 1e-6 || std::fabs(A.y - B.y) < 1e-6) { out.push_back(B); return out; }
    if (std::fabs(B.x - A.x) >= std::fabs(B.y - A.y)) {
        double mx = 0.5 * (A.x + B.x);
        out.push_back(Vec2(mx, A.y)); out.push_back(Vec2(mx, B.y));
    } else {
        double my = 0.5 * (A.y + B.y);
        out.push_back(Vec2(A.x, my)); out.push_back(Vec2(B.x, my));
    }
    out.push_back(B);
    return out;
}

double wireCurrent(const CircuitWire& w) {
    auto count = [&](int part, int term) {
        int c = 0;
        for (auto& x : S.scene.wires) if ((x.a == part && x.termA == term) || (x.b == part && x.termB == term)) c++;
        return std::max(c, 1);
    };
    auto flowOut = [&](int part, int term) {
        const PartState* ps = S.sim.circuit().state(part);
        if (!ps) return 0.0;
        return (term == 1 ? ps->i : -ps->i) / count(part, term);
    };
    if (count(w.a, w.termA) == 1) return flowOut(w.a, w.termA);
    if (count(w.b, w.termB) == 1) return -flowOut(w.b, w.termB);
    return flowOut(w.a, w.termA);
}

const char* partUnit(PartType t) {
    switch (t) {
        case PartType::Battery: return " V";
        case PartType::Resistor: case PartType::Bulb: return " \xCE\xA9";
        case PartType::Capacitor: return " F";
        case PartType::Diode: case PartType::LED: case PartType::ACSource: return " V";
        case PartType::Inductor: return " H";
        case PartType::Rheostat: return " \xCE\xA9";
        case PartType::Fuse: case PartType::CurrentSource: return " A";
        default: return "";
    }
}

void drawPart(ImDrawList* dl, const CircuitPart& p) {
    const PartState* ps = S.sim.circuit().state(p.id);
    float d = dpiScale;
    ImU32 ink = IM_COL32(50, 56, 72, 255);
    float th = 2.6f * d;
    bool selected = p.id == S.selPart;
    auto L = [&](double u0, double v0, double u1, double v1, ImU32 c = 0, float t = 0) { dl->AddLine(partPt(p, u0, v0), partPt(p, u1, v1), c ? c : ink, t > 0 ? t : th); };
    float pxm = (float)S.view.sx;
    if (selected) {
        ImVec2 poly[4] = {partPt(p, -0.66, 0.4), partPt(p, 0.66, 0.4), partPt(p, 0.66, -0.4), partPt(p, -0.66, -0.4)};
        dl->AddConvexPolyFilled(poly, 4, withAlpha(col::accent, 45));
        dl->AddPolyline(poly, 4, withAlpha(col::accent, 200), ImDrawFlags_Closed, 2.0f);
    }
    std::string above = p.type == PartType::Switch || p.type == PartType::Ammeter || p.type == PartType::Voltmeter ? "" : num(p.value, 4) + partUnit(p.type);
    std::string below;
    switch (p.type) {
        case PartType::Resistor: {
            ImVec2 q[4] = {partPt(p, -0.3, 0.12), partPt(p, 0.3, 0.12), partPt(p, 0.3, -0.12), partPt(p, -0.3, -0.12)};
            dl->AddConvexPolyFilled(q, 4, IM_COL32(255, 244, 225, 255));
            dl->AddPolyline(q, 4, ink, ImDrawFlags_Closed, th);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            break;
        }
        case PartType::Battery: {
            L(-0.6, 0, -0.07, 0); L(0.07, 0, 0.6, 0);
            L(-0.07, -0.11, -0.07, 0.11, ink, 4.0f * d);
            L(0.07, -0.24, 0.07, 0.24, ink, 3.0f * d);
            ImVec2 pl = partPt(p, 0.34, 0.2), mi = partPt(p, -0.34, 0.2);
            dl->AddText(fonts.bold, fonts.bold->FontSize, ImVec2(pl.x - 4, pl.y - 8), IM_COL32(210, 60, 60, 255), "+");
            dl->AddText(fonts.bold, fonts.bold->FontSize, ImVec2(mi.x - 4, mi.y - 8), IM_COL32(60, 90, 210, 255), "\xE2\x88\x92");
            break;
        }
        case PartType::Bulb: {
            ImVec2 c = partPt(p, 0, 0);
            float r = 0.3f * pxm;
            double br = (ps && !ps->burned) ? std::min(1.0, ps->brightness) : 0.0;
            if (br > 0.01) {
                for (int k = 3; k >= 1; k--) dl->AddCircleFilled(c, r * (1.0f + 0.55f * k * (float)br), IM_COL32(255, 220, 80, (int)(40 * br)), 40);
            }
            ImU32 fill = (ps && ps->burned) ? IM_COL32(120, 120, 125, 255) : IM_COL32((int)(250), (int)(250 - 10 * br), (int)(245 - 165 * br), 255);
            dl->AddCircleFilled(c, r, fill, 40);
            dl->AddCircle(c, r, ink, 40, th);
            ImVec2 a1 = partPt(p, -0.21, 0.21), a2 = partPt(p, 0.21, -0.21), b1 = partPt(p, -0.21, -0.21), b2 = partPt(p, 0.21, 0.21);
            dl->AddLine(a1, a2, ink, th * 0.7f);
            dl->AddLine(b1, b2, ink, th * 0.7f);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            if (ps && ps->burned) below = TR("circ.burned");
            else if (ps) below = num(ps->power, 3) + " W";
            break;
        }
        case PartType::Switch: {
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            dl->AddCircleFilled(partPt(p, -0.3, 0), 4 * d, ink);
            dl->AddCircleFilled(partPt(p, 0.3, 0), 4 * d, ink);
            if (p.closed) L(-0.3, 0, 0.3, 0, IM_COL32(40, 160, 80, 255), 3.6f * d);
            else L(-0.3, 0, 0.22, 0.26, IM_COL32(210, 80, 60, 255), 3.6f * d);
            above = p.closed ? TR("circ.closed") : TR("circ.open");
            break;
        }
        case PartType::Capacitor: {
            L(-0.6, 0, -0.06, 0); L(0.06, 0, 0.6, 0);
            L(-0.06, -0.24, -0.06, 0.24, ink, 3.6f * d);
            L(0.06, -0.24, 0.06, 0.24, ink, 3.6f * d);
            if (ps) below = num(ps->v, 3) + " V";
            break;
        }
        case PartType::Ammeter:
        case PartType::Voltmeter: {
            ImVec2 c = partPt(p, 0, 0);
            float r = 0.3f * pxm;
            dl->AddCircleFilled(c, r, IM_COL32(240, 248, 255, 255), 40);
            dl->AddCircle(c, r, ink, 40, th);
            const char* ch = p.type == PartType::Ammeter ? "A" : "V";
            ImVec2 ts = fonts.bold->CalcTextSizeA(fonts.bold->FontSize, FLT_MAX, 0, ch);
            dl->AddText(fonts.bold, fonts.bold->FontSize, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), ink, ch);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            if (ps) below = p.type == PartType::Ammeter ? num(std::fabs(ps->i), 4) + " A" : num(std::fabs(ps->v), 4) + " V";
            break;
        }
    }
    switch (p.type) {
        case PartType::Diode: case PartType::LED: {
            bool led = p.type == PartType::LED;
            bool burnt = ps && ps->burned;
            ImU32 lc = p.value < 2.3 ? IM_COL32(255, 70, 50, 255) : p.value < 2.7 ? IM_COL32(60, 210, 90, 255) : IM_COL32(70, 120, 255, 255);
            double br = (led && ps && !burnt) ? std::min(1.0, ps->brightness) : 0.0;
            if (br > 0.02) { ImVec2 c = partPt(p, 0, 0); for (int k = 3; k >= 1; k--) dl->AddCircleFilled(c, 0.3f * pxm * (1.0f + 0.55f * k * (float)br), withAlpha(lc, (int)(50 * br)), 40); }
            ImVec2 tri[3] = {partPt(p, -0.17, 0.2), partPt(p, -0.17, -0.2), partPt(p, 0.17, 0)};
            dl->AddConvexPolyFilled(tri, 3, burnt ? IM_COL32(120, 120, 125, 255) : led ? withAlpha(lc, (int)(90 + 165 * br)) : IM_COL32(235, 238, 245, 255));
            dl->AddPolyline(tri, 3, ink, ImDrawFlags_Closed, th);
            L(0.17, -0.22, 0.17, 0.22); L(-0.6, 0, -0.17, 0); L(0.17, 0, 0.6, 0);
            if (led) { L(-0.02, 0.26, 0.1, 0.4, lc, 2.2f * d); L(0.1, 0.22, 0.22, 0.36, lc, 2.2f * d); }
            if (burnt) below = TR("circ.burned");
            else if (ps) below = num(std::fabs(ps->i) * 1000, 3) + " mA";
            break;
        }
        case PartType::Inductor: {
            L(-0.6, 0, -0.36, 0); L(0.36, 0, 0.6, 0);
            for (int k = 0; k < 4; k++) {
                ImVec2 pts[17];
                for (int i = 0; i <= 16; i++) { double a = 3.14159265 - 3.14159265 * i / 16; pts[i] = partPt(p, -0.27 + 0.18 * k + 0.09 + 0.09 * std::cos(a), 0.14 * std::sin(a)); }
                dl->AddPolyline(pts, 17, ink, 0, th);
            }
            if (ps) below = num(std::fabs(ps->i), 3) + " A";
            break;
        }
        case PartType::ACSource: {
            ImVec2 c = partPt(p, 0, 0); float r = 0.3f * pxm;
            dl->AddCircleFilled(c, r, IM_COL32(255, 250, 235, 255), 40); dl->AddCircle(c, r, ink, 40, th);
            ImVec2 pts[25];
            for (int i = 0; i <= 24; i++) pts[i] = partPt(p, -0.2 + 0.4 * i / 24, 0.1 * std::sin(2 * 3.14159265 * i / 24));
            dl->AddPolyline(pts, 25, ink, 0, th * 0.8f);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            above = num(p.value, 4) + " V, " + num(p.value2, 4) + " Hz";
            if (ps) below = num(ps->i, 3) + " A";
            break;
        }
        case PartType::Rheostat: {
            ImVec2 q[4] = {partPt(p, -0.3, 0.1), partPt(p, 0.3, 0.1), partPt(p, 0.3, -0.1), partPt(p, -0.3, -0.1)};
            dl->AddConvexPolyFilled(q, 4, IM_COL32(255, 244, 225, 255));
            dl->AddPolyline(q, 4, ink, ImDrawFlags_Closed, th);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            double w = std::clamp(p.value2, 0.0, 1.0);
            L(-0.34, -0.3, 0.34, 0.3, IM_COL32(210, 80, 60, 255), 2.4f * d);
            dl->AddCircleFilled(partPt(p, -0.3 + 0.6 * w, 0.1), 3.5f * d, IM_COL32(210, 80, 60, 255));
            above = num(p.value * w, 4) + " \xCE\xA9";
            if (ps) below = num(std::fabs(ps->i), 3) + " A";
            break;
        }
        case PartType::Fuse: {
            ImVec2 q[4] = {partPt(p, -0.3, 0.1), partPt(p, 0.3, 0.1), partPt(p, 0.3, -0.1), partPt(p, -0.3, -0.1)};
            dl->AddConvexPolyFilled(q, 4, IM_COL32(240, 240, 235, 255));
            dl->AddPolyline(q, 4, ink, ImDrawFlags_Closed, th);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            if (ps && ps->burned) { L(-0.3, 0, -0.08, 0, IM_COL32(210, 80, 60, 255), 2.0f * d); L(0.08, 0, 0.3, 0, IM_COL32(210, 80, 60, 255), 2.0f * d); below = TR("circ.burned"); }
            else { L(-0.3, 0, 0.3, 0, ink, 1.6f * d); if (ps) below = num(std::fabs(ps->i), 3) + " A"; }
            break;
        }
        case PartType::CurrentSource: {
            ImVec2 c = partPt(p, 0, 0); float r = 0.3f * pxm;
            dl->AddCircleFilled(c, r, IM_COL32(240, 248, 255, 255), 40); dl->AddCircle(c, r, ink, 40, th);
            L(-0.18, 0, 0.18, 0, ink, 2.4f * d); L(0.06, 0.1, 0.18, 0, ink, 2.4f * d); L(0.06, -0.1, 0.18, 0, ink, 2.4f * d);
            L(-0.6, 0, -0.3, 0); L(0.3, 0, 0.6, 0);
            if (ps) below = num(std::fabs(ps->v), 3) + " V";
            break;
        }
        default: break;
    }
    if (p.type == PartType::Resistor && ps) below = num(std::fabs(ps->i), 3) + " A,  " + num(std::fabs(ps->v), 3) + " V";
    if (p.type == PartType::Battery && ps) below = num(ps->i, 3) + " A";
    // terminals
    for (int t = 0; t < 2; t++) {
        Vec2 w = partTerminal(p, t);
        ImVec2 sp = S.view.toScreen(w.x, w.y);
        bool hot = S.tool == Tool::Wire && S.view.sx > 0 && (ImGui::GetIO().MousePos.x - sp.x) * (ImGui::GetIO().MousePos.x - sp.x) + (ImGui::GetIO().MousePos.y - sp.y) * (ImGui::GetIO().MousePos.y - sp.y) < 14 * 14 * d * d;
        dl->AddCircleFilled(sp, (hot ? 7.0f : 4.5f) * d, hot ? col::accent : IM_COL32(255, 255, 255, 255));
        dl->AddCircle(sp, (hot ? 7.0f : 4.5f) * d, ink, 0, 1.8f);
    }
    ImFont* f = fonts.small;
    if (!above.empty()) {
        ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, above.c_str());
        ImVec2 q = partPt(p, 0, 0.42);
        dl->AddText(f, f->FontSize, ImVec2(q.x - ts.x * 0.5f, q.y - ts.y), ink, above.c_str());
    }
    if (!below.empty()) {
        ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, below.c_str());
        ImVec2 q = partPt(p, 0, -0.42);
        dl->AddText(f, f->FontSize, ImVec2(q.x - ts.x * 0.5f, q.y + 2), IM_COL32(20, 110, 70, 255), below.c_str());
    }
}

void drawCircuit(ImDrawList* dl) {
    if (S.scene.parts.empty()) return;
    float d = dpiScale;
    for (auto& w : S.scene.wires) {
        auto path = wirePath(w);
        if (path.size() < 2) continue;
        std::vector<ImVec2> sp;
        for (auto& q : path) sp.push_back(S.view.toScreen(q.x, q.y));
        dl->AddPolyline(sp.data(), (int)sp.size(), IM_COL32(50, 56, 72, 255), 0, 2.6f * d);
        double I = wireCurrent(w);
        if (std::fabs(I) < 1e-7) continue;
        // moving charge dots along the wire (the direction of the conventional current)
        float total = 0;
        std::vector<float> cum{0};
        for (size_t i = 0; i + 1 < sp.size(); i++) {
            total += std::sqrt((sp[i + 1].x - sp[i].x) * (sp[i + 1].x - sp[i].x) + (sp[i + 1].y - sp[i].y) * (sp[i + 1].y - sp[i].y));
            cum.push_back(total);
        }
        float gap = 26.0f * d;
        float off = std::fmod((float)(S.circPhase * (I > 0 ? 1 : -1)), gap);
        if (off < 0) off += gap;
        ImU32 dc = IM_COL32(255, 150, 20, 255);
        for (float s = off; s < total; s += gap) {
            size_t i = 0;
            while (i + 2 < cum.size() && cum[i + 1] < s) i++;
            float segLen = std::max(cum[i + 1] - cum[i], 1e-3f);
            float t = (s - cum[i]) / segLen;
            ImVec2 q(sp[i].x + (sp[i + 1].x - sp[i].x) * t, sp[i].y + (sp[i + 1].y - sp[i].y) * t);
            dl->AddCircleFilled(q, 3.4f * d, dc);
        }
    }
    for (auto& p : S.scene.parts) drawPart(dl, p);
    if (S.tool == Tool::Wire && S.wirePending) {
        if (const CircuitPart* pp = S.scene.findPart(S.wirePart)) {
            Vec2 w = partTerminal(*pp, S.wireTerm);
            dl->AddLine(S.view.toScreen(w.x, w.y), ImGui::GetIO().MousePos, withAlpha(col::accent, 200), 2.5f * d);
        }
    }
}

// ---------------------------------------------------------------- explosions
void drawExplosions(ImDrawList* dl) {
    double t = S.sim.time();
    for (auto& ev : S.sim.explosions()) {
        double age = t - ev.time;
        if (age < 0 || age > 0.9) continue;
        double k = age / 0.9;
        double R0 = 0.4 + 0.22 * std::cbrt(ev.energy / 1e5);
        ImVec2 c = S.view.toScreen(ev.pos.x, ev.pos.y);
        float r = (float)(R0 * (0.25 + 1.6 * std::sqrt(k)) * S.view.sx);
        int a = (int)(255 * (1.0 - k) * (1.0 - k));
        dl->AddCircleFilled(c, r, IM_COL32(255, 200, 60, a / 3), 48);
        dl->AddCircleFilled(c, r * 0.6f, IM_COL32(255, 240, 160, a / 2), 48);
        dl->AddCircle(c, r * 1.25f, IM_COL32(255, 120, 30, a), 64, 3.5f * dpiScale);
        dl->AddCircle(c, r * 1.55f, IM_COL32(255, 160, 80, a / 2), 64, 2.0f * dpiScale);
        // sparks
        for (int i = 0; i < 16; i++) {
            double ang = i * 0.3927 + 0.3 * std::sin(i * 12.9898);
            float rr = r * (1.0f + 0.4f * (float)std::fabs(std::sin(i * 3.7)));
            dl->AddLine(ImVec2(c.x + (float)std::cos(ang) * r * 0.8f, c.y - (float)std::sin(ang) * r * 0.8f),
                        ImVec2(c.x + (float)std::cos(ang) * rr, c.y - (float)std::sin(ang) * rr), IM_COL32(255, 230, 120, a), 2.0f);
        }
    }
}

// ---------------------------------------------------------------- torque overlay
void drawTorqueOverlay(ImDrawList* dl) {
    if (!S.showTorque || S.selected < 0) return;
    const BodyState* st = S.sim.state(S.selected);
    if (!st || !st->dynamic) return;
    Vec2 pivot = st->pos;
    for (auto& jv : S.sim.jointViews()) {
        const JointDesc* jd = nullptr;
        for (auto& j : S.scene.joints) if (j.id == jv.id) jd = &j;
        if (jd && jd->type == JointType::Pivot && (jd->a == S.selected || jd->b == S.selected)) { pivot = jv.pA; break; }
    }
    auto terms = S.sim.torqueTerms(S.selected, pivot);
    ImVec2 pc = S.view.toScreen(pivot.x, pivot.y);
    dl->AddCircle(pc, 9 * dpiScale, IM_COL32(40, 40, 60, 255), 0, 2.5f);
    double wref = std::max(st->f.weight.len(), 1e-9);
    double px = 70.0 * dpiScale * S.vecScale / wref;
    double sum = 0;
    float y = S.view.a.y + 14;
    for (auto& tm : terms) {
        sum += tm.torque;
        if (std::fabs(tm.torque) < 1e-9) continue;
        ImVec2 pt = S.view.toScreen(tm.point.x, tm.point.y);
        ImU32 c = tm.torque > 0 ? IM_COL32(220, 70, 60, 255) : IM_COL32(50, 100, 220, 255);
        drawDashedLine(dl, pc, pt, withAlpha(c, 150), 1.4f, 5);
        ImVec2 tip(pt.x + (float)(tm.force.x * px), pt.y - (float)(tm.force.y * px));
        drawArrow(dl, pt, tip, c, 2.4f, 9 * dpiScale);
        drawLabel(dl, tip, std::string("\xCF\x84 = ") + fmtVal(tm.torque) + " N\xC2\xB7m", c);
    }
    char buf[96];
    std::snprintf(buf, sizeof buf, "%s = %s N\xC2\xB7m", TR("torque.sum"), fmtVal(sum).c_str());
    ImVec2 ts = ImGui::CalcTextSize(buf);
    dl->AddRectFilled(ImVec2(S.view.a.x + 10, y - 4), ImVec2(S.view.a.x + 22 + ts.x, y + ts.y + 4), IM_COL32(35, 40, 55, 225), 8);
    dl->AddText(ImVec2(S.view.a.x + 16, y), IM_COL32(255, 255, 255, 255), buf);
}

// magnetic field lines of every magnet (dipole field), plus the symbols of a uniform B field
void drawMagneticOverlay(ImDrawList* dl) {
    const Environment& env = S.sim.environment();
    float d = dpiScale;
    if (env.bField != 0) {
        float step = 64.0f * d;
        bool out = env.bField > 0;
        for (float y = S.view.a.y + step * 0.5f; y < S.view.b.y; y += step)
            for (float x = S.view.a.x + step * 0.5f; x < S.view.b.x; x += step) {
                ImVec2 c(x, y);
                float r = 6.0f * d;
                ImU32 cc = IM_COL32(40, 120, 90, 120);
                dl->AddCircle(c, r, cc, 16, 1.4f);
                if (out) dl->AddCircleFilled(c, 1.8f * d, cc);
                else { dl->AddLine(ImVec2(c.x - r * 0.6f, c.y - r * 0.6f), ImVec2(c.x + r * 0.6f, c.y + r * 0.6f), cc, 1.4f); dl->AddLine(ImVec2(c.x - r * 0.6f, c.y + r * 0.6f), ImVec2(c.x + r * 0.6f, c.y - r * 0.6f), cc, 1.4f); }
            }
    }
    struct Mg { Vec2 p; double r; double mag; };
    std::vector<Mg> mags;
    for (auto& o : S.scene.objects) {
        if (o.magnet == 0) continue;
        const BodyState* st = S.sim.state(o.id);
        if (!st) continue;
        double r = o.shape == ShapeType::Circle ? o.radius : std::max(o.width, o.height) * 0.5;
        mags.push_back({st->pos, std::max(r, 0.05), o.magnet});
    }
    if (mags.empty()) return;
    int perMagnet = mags.size() > 10 ? 6 : mags.size() > 4 ? 10 : 16;
    double h = 7.0 / S.view.sx;
    ImU32 lc = IM_COL32(150, 60, 120, 150);
    for (auto& mg : mags) {
        for (int k = 0; k < perMagnet; k++) {
            double a0 = 2 * 3.14159265358979 * (k + 0.5) / perMagnet;
            for (int dir = 0; dir < 2; dir++) {
                Vec2 p = mg.p + Vec2(std::cos(a0), std::sin(a0)) * (mg.r * 0.9);
                std::vector<ImVec2> pts;
                pts.push_back(S.view.toScreen(p.x, p.y));
                for (int i = 0; i < 700; i++) {
                    Vec2 b1 = S.sim.magneticFieldAt(p);
                    double m1 = b1.len();
                    if (m1 < 1e-13) break;
                    double sg = dir == 0 ? 1.0 : -1.0;
                    Vec2 mid = p + b1 * (sg * 0.5 * h / m1);
                    Vec2 b2 = S.sim.magneticFieldAt(mid);
                    double m2 = b2.len();
                    if (m2 < 1e-13) break;
                    p = p + b2 * (sg * h / m2);
                    ImVec2 q = S.view.toScreen(p.x, p.y);
                    pts.push_back(q);
                    bool stop = q.x < S.view.a.x - 200 || q.x > S.view.b.x + 200 || q.y < S.view.a.y - 200 || q.y > S.view.b.y + 200;
                    for (auto& o : mags) if (i > 3 && (p - o.p).len() < o.r * 0.7) stop = true;
                    if (stop) break;
                }
                if (pts.size() > 1) {
                    dl->AddPolyline(pts.data(), (int)pts.size(), lc, 0, 1.3f * d);
                    size_t m = pts.size() / 2;   // arrow showing the direction (north to south outside the magnet)
                    if (m >= 1 && m + 1 < pts.size()) {
                        ImVec2 a = pts[m - 1], b = pts[m + 1];
                        if (dir == 1) std::swap(a, b);
                        drawArrow(dl, a, b, lc, 1.3f * d, 6.0f * d);
                    }
                }
            }
        }
    }
}

void drawElectricOverlay(ImDrawList* dl) {
    const Environment& env = S.sim.environment();
    (void)env;
    float step = 30.0f * dpiScale;
    if (S.showV) {
        float cell = 14.0f * dpiScale;
        std::vector<double> vals;
        int nx = (int)((S.view.b.x - S.view.a.x) / cell) + 1, ny = (int)((S.view.b.y - S.view.a.y) / cell) + 1;
        vals.reserve(nx * ny);
        for (int j = 0; j < ny; j++)
            for (int i = 0; i < nx; i++) {
                Vec2 w = toV(ImVec2(S.view.a.x + (i + 0.5f) * cell, S.view.a.y + (j + 0.5f) * cell));
                vals.push_back(S.sim.potentialAt(w));
            }
        std::vector<double> mags;
        for (double v : vals) if (std::isfinite(v)) mags.push_back(std::fabs(v));
        double ref = 1;
        if (!mags.empty()) {
            std::sort(mags.begin(), mags.end());
            ref = std::max(mags[mags.size() * 85 / 100], 1e-9);
        }
        for (int j = 0; j < ny; j++)
            for (int i = 0; i < nx; i++) {
                double v = vals[j * nx + i];
                if (!std::isfinite(v)) continue;
                double t = std::tanh(v / ref);
                ImU32 c = t > 0 ? IM_COL32(235, 80, 70, (int)(110 * std::fabs(t))) : IM_COL32(60, 100, 235, (int)(110 * std::fabs(t)));
                ImVec2 p(S.view.a.x + i * cell, S.view.a.y + j * cell);
                dl->AddRectFilled(p, ImVec2(std::min(p.x + cell, S.view.b.x), std::min(p.y + cell, S.view.b.y)), c);
            }
    }
    if (S.showE) {
        for (float y = S.view.a.y + step * 0.5f; y < S.view.b.y; y += step)
            for (float x = S.view.a.x + step * 0.5f; x < S.view.b.x; x += step) {
                Vec2 e = S.sim.electricFieldAt(toV(ImVec2(x, y)));
                double m = e.len();
                if (m < 1e-12) continue;
                Vec2 u = e.unit();
                float L = std::min(step * 0.8f, step * 0.3f + (float)std::log10(1 + m) * 3.0f * dpiScale);
                ImVec2 a(x - (float)u.x * L * 0.5f, y + (float)u.y * L * 0.5f), b(x + (float)u.x * L * 0.5f, y - (float)u.y * L * 0.5f);
                drawArrow(dl, a, b, IM_COL32(150, 60, 160, 150), 1.4f, 5.0f * dpiScale);
            }
    }
}

// ---------------------------------------------------------------- mouse
// ---- helpers for editing
void limitVel(ObjectDesc& o) {
    if (o.vel.len() >= kC * (1.0 - 1e-9)) {
        clampSpeed(o);
        say(TR("sb.cmax"));
    }
}

double distToSeg(Vec2 p, Vec2 a, Vec2 b) {
    Vec2 ab = b - a;
    double l2 = ab.len2();
    double t = l2 > 1e-12 ? std::clamp((p - a).dot(ab) / l2, 0.0, 1.0) : 0.0;
    return (p - (a + ab * t)).len();
}

int hitPart(Vec2 w, double tol) {
    int best = -1;
    double bd = 1e30;
    for (auto& p : S.scene.parts) {
        double d = distToSeg(w, partTerminal(p, 0), partTerminal(p, 1));
        if (d < std::max(tol, 0.3) && d < bd) { bd = d; best = p.id; }
    }
    return best;
}

bool hitTerminal(Vec2 w, double tol, int& part, int& term) {
    double bd = std::max(tol, 0.25);
    bool found = false;
    for (auto& p : S.scene.parts)
        for (int t = 0; t < 2; t++) {
            double d = (w - partTerminal(p, t)).len();
            if (d < bd) { bd = d; part = p.id; term = t; found = true; }
        }
    return found;
}

int hitJoint(Vec2 w, double tol) {
    int best = -1;
    double bd = tol * 1.8;
    for (auto& jv : S.sim.jointViews()) {
        double d = (w - jv.pA).len();
        if (jv.type == JointType::Pivot || jv.type == JointType::Weld) {
            // handled by distance to the anchor only
        } else if (jv.type == JointType::Pulley) {
            d = std::min({distToSeg(w, jv.pA, jv.groundA), distToSeg(w, jv.groundA, jv.groundB), distToSeg(w, jv.groundB, jv.pB)});
        } else d = distToSeg(w, jv.pA, jv.pB);
        if (d < bd) { bd = d; best = jv.id; }
    }
    return best;
}

std::vector<Vec2> simplifyRDP(const std::vector<Vec2>& pts, double eps) {
    if (pts.size() < 3) return pts;
    std::vector<char> keep(pts.size(), 0);
    keep.front() = keep.back() = 1;
    std::vector<std::pair<int, int>> st{{0, (int)pts.size() - 1}};
    while (!st.empty()) {
        auto [a, b] = st.back();
        st.pop_back();
        double dm = 0;
        int im = -1;
        for (int i = a + 1; i < b; i++) {
            double d = distToSeg(pts[i], pts[a], pts[b]);
            if (d > dm) { dm = d; im = i; }
        }
        if (im >= 0 && dm > eps) { keep[im] = 1; st.push_back({a, im}); st.push_back({im, b}); }
    }
    std::vector<Vec2> out;
    for (size_t i = 0; i < pts.size(); i++) if (keep[i]) out.push_back(pts[i]);
    return out;
}

void finishFreehand() {
    auto pts = simplifyRDP(S.drawPts, 3.0 / S.view.sx);
    S.drawPts.clear();
    if (pts.size() > 2 && (pts.front() - pts.back()).len() < 1e-6) pts.pop_back();
    if (pts.size() < 3) { say(TR("sb.free.small")); return; }
    if (pts.size() > 60) pts.resize(60);
    makeCCW(pts);
    if (!isSimple(pts)) { say(TR("sb.free.cross")); return; }
    double area = polyArea(pts);
    if (area < 0.01) { say(TR("sb.free.small")); return; }
    Vec2 c = polyCentroid(pts);
    ObjectDesc o = makeBlock(c, 1, 1, std::max(0.1, area * 10.0), nextColor());
    o.shape = ShapeType::Freehand;
    o.points.clear();
    for (auto& p : pts) o.points.push_back(p - c);
    o.name = TR("shape.freehand");
    ObjectDesc& n = S.scene.add(o);
    selectOnly(n.id);
    rebuild();
}

// anchor for joint creation: body under the point (local coordinates) or the world (id -1)
void anchorAt(Vec2 w, double tol, int& id, Vec2& local) {
    int hit = S.sim.pick(w, tol);
    const ObjectDesc* o = hit >= 0 ? S.scene.find(hit) : nullptr;
    if (o && o->type == BodyType::Dynamic) { id = hit; local = (w - S.sim.state(hit)->pos).rot(-S.sim.state(hit)->angle); }
    else if (o) { id = hit; local = (w - o->pos).rot(-o->angle); }
    else { id = -1; local = w; }
}

void createJoint(JointType t, int ida, Vec2 la, int idb, Vec2 lb, Vec2 worldA, Vec2 worldB) {
    if (ida == idb && ida != -1) { say(TR("sb.joint.same")); return; }
    if (ida == -1 && idb == -1 && t != JointType::Pulley) { say(TR("sb.joint.none")); return; }
    JointDesc j;
    j.type = t;
    j.a = ida; j.b = idb;
    j.anchorA = la; j.anchorB = lb;
    if (t == JointType::Pivot || t == JointType::Weld) { j.anchorB = idb >= 0 ? (worldA - S.scene.find(idb)->pos).rot(-S.scene.find(idb)->angle) : worldA; if (ida < 0 && idb < 0) return; }
    if (j.a < 0 && j.b >= 0) {   // keep the body in slot a for rods/ropes when possible
        std::swap(j.a, j.b);
        std::swap(j.anchorA, j.anchorB);
    }
    if (t == JointType::Pulley) {
        double top = std::max(worldA.y, worldB.y) + 2.5;
        j.groundA = Vec2(worldA.x, top);
        j.groundB = Vec2(worldB.x, top);
        j.length = 0;
    }
    if (t == JointType::Spring) { j.stiffness = 150; j.damping = 2; }
    JointDesc& n = S.scene.addJoint(j);
    S.selJoint = n.id;
    S.sim.load(S.scene);
    S.needRebuild = false;
}

CircuitPart defaultPart(PartType t, Vec2 pos) {
    CircuitPart p;
    p.type = t;
    p.pos = pos;
    switch (t) {
        case PartType::Battery: p.value = 9; p.value2 = 0.2; p.name = "Battery"; break;
        case PartType::Resistor: p.value = 10; p.name = "Resistor"; break;
        case PartType::Bulb: p.value = 12; p.value2 = 6; p.name = "Bulb"; break;
        case PartType::Switch: p.closed = true; p.name = "Switch"; break;
        case PartType::Capacitor: p.value = 1e-3; p.value2 = 0; p.name = "Capacitor"; break;
        case PartType::Ammeter: p.name = "Ammeter"; break;
        case PartType::Voltmeter: p.name = "Voltmeter"; break;
        case PartType::Diode: p.value = 0.7; p.name = "Diode"; break;
        case PartType::LED: p.value = 2.0; p.value2 = 0.05; p.name = "LED"; break;
        case PartType::Inductor: p.value = 0.1; p.value2 = 0; p.name = "Inductor"; break;
        case PartType::ACSource: p.value = 10; p.value2 = 1; p.name = "AC source"; break;
        case PartType::Rheostat: p.value = 100; p.value2 = 0.5; p.name = "Rheostat"; break;
        case PartType::Fuse: p.value = 0.5; p.name = "Fuse"; break;
        case PartType::CurrentSource: p.value = 0.01; p.name = "Current source"; break;
    }
    return p;
}

void handleCanvasInput(ImDrawList* dl, bool hovered, bool active) {
    ImGuiIO& io = ImGui::GetIO();
    plotInteract(S.view, hovered, true, false);
    ImVec2 mp = io.MousePos;
    Vec2 mw = toV(mp);
    bool atStart = S.sim.time() == 0;
    double tol = 7.0 / S.view.sx;
    bool rightClick = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right);

    if (S.tool == Tool::DrawSurface && hovered) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) S.drawPts.push_back(mw);
        if (rightClick || ImGui::IsKeyPressed(ImGuiKey_Enter)) {
            if (S.drawPts.size() >= 2) {
                ObjectDesc o = makeChain(S.drawPts);
                o.name = TR("shape.surface");
                ObjectDesc& n = S.scene.add(o);
                selectOnly(n.id);
                rebuild();
            }
            S.drawPts.clear();
            S.tool = Tool::Select;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { S.drawPts.clear(); S.tool = Tool::Select; }
        return;
    }
    if (S.tool == Tool::DrawFree) {
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) { S.drawPts.clear(); S.drawPts.push_back(mw); S.rubber = true; }
        if (S.rubber && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            if (S.drawPts.empty() || (S.view.toScreen(S.drawPts.back().x, S.drawPts.back().y).x - mp.x) * (S.view.toScreen(S.drawPts.back().x, S.drawPts.back().y).x - mp.x) +
                                          (S.view.toScreen(S.drawPts.back().x, S.drawPts.back().y).y - mp.y) * (S.view.toScreen(S.drawPts.back().x, S.drawPts.back().y).y - mp.y) > 36 * dpiScale * dpiScale)
                S.drawPts.push_back(mw);
        }
        if (S.rubber && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) { S.rubber = false; finishFreehand(); S.tool = Tool::Select; }
        if (rightClick || ImGui::IsKeyPressed(ImGuiKey_Escape)) { S.drawPts.clear(); S.rubber = false; S.tool = Tool::Select; }
        return;
    }
    if (S.tool == Tool::Place && hovered) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            Vec2 p(std::round(mw.x * 20) / 20, std::round(mw.y * 20) / 20);
            addObject(S.placeKind, p);
            if (!io.KeyShift) S.tool = Tool::Select;
        }
        if (rightClick || ImGui::IsKeyPressed(ImGuiKey_Escape)) S.tool = Tool::Select;
        return;
    }
    if (S.tool == Tool::PlacePart && hovered) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            Vec2 p(std::round(mw.x * 10) / 10, std::round(mw.y * 10) / 10);
            CircuitPart& n = S.scene.addPart(defaultPart(S.partKind, p));
            S.selPart = n.id;
            S.selected = -1; S.multi.clear(); S.selJoint = -1;
            S.sim.load(S.scene);
        }
        if (rightClick || ImGui::IsKeyPressed(ImGuiKey_Escape)) S.tool = Tool::Select;
        return;
    }
    if (S.tool == Tool::Wire && hovered) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            int part, term;
            if (hitTerminal(mw, 12.0 / S.view.sx, part, term)) {
                if (!S.wirePending) { S.wirePending = true; S.wirePart = part; S.wireTerm = term; }
                else {
                    if (!(part == S.wirePart && term == S.wireTerm)) {
                        bool dup = false;
                        for (auto& w : S.scene.wires)
                            if ((w.a == S.wirePart && w.termA == S.wireTerm && w.b == part && w.termB == term) || (w.b == S.wirePart && w.termB == S.wireTerm && w.a == part && w.termA == term)) dup = true;
                        if (!dup) {
                            CircuitWire w;
                            w.a = S.wirePart; w.termA = S.wireTerm; w.b = part; w.termB = term;
                            S.scene.wires.push_back(w);
                            S.sim.load(S.scene);
                        }
                    }
                    S.wirePending = false;
                }
            } else S.wirePending = false;
        }
        if (rightClick || ImGui::IsKeyPressed(ImGuiKey_Escape)) { if (S.wirePending) S.wirePending = false; else S.tool = Tool::Select; }
        return;
    }
    if (S.tool == Tool::Joint && hovered) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            int id; Vec2 local;
            anchorAt(mw, tol * 1.5, id, local);
            if (!S.jointPending) {
                S.jointPending = true;
                S.jointA = id;
                S.jointAnchorA = mw;
                if (S.jointKind == JointType::Pivot || S.jointKind == JointType::Weld) {
                    // single click on a body pins it to the world; a second click on another body joins the two
                }
            } else {
                int ida; Vec2 la;
                // first anchor was stored in world coordinates
                anchorAt(S.jointAnchorA, tol * 1.5, ida, la);
                if (S.jointKind == JointType::Pivot || S.jointKind == JointType::Weld) {
                    createJoint(S.jointKind, ida, la, id, local, S.jointAnchorA, mw);
                } else createJoint(S.jointKind, ida, la, id, local, S.jointAnchorA, mw);
                S.jointPending = false;
                if (!io.KeyShift) S.tool = Tool::Select;
            }
        }
        if (rightClick || ImGui::IsKeyPressed(ImGuiKey_Escape)) { if (S.jointPending) S.jointPending = false; else S.tool = Tool::Select; }
        return;
    }

    ObjectDesc* so = sel();
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        S.drag = Sandbox::None;
        int hit = S.sim.pick(mw, tol);
        bool shift = io.KeyShift, ctrl = io.KeyCtrl;
        int hp = hit < 0 ? hitPart(mw, tol) : -1;
        int hj = (hit < 0 && hp < 0) ? hitJoint(mw, tol) : -1;
        if (hp >= 0) {
            selectOnly(-1);
            S.selPart = hp;
            S.selJoint = -1;
            CircuitPart* cp = S.scene.findPart(hp);
            if (cp && cp->type == PartType::Switch) { cp->closed = !cp->closed; S.needSync = true; }
            else if (cp) { S.drag = Sandbox::MovePart; S.dragOffset = cp->pos - mw; }
        } else if (hj >= 0) {
            selectOnly(-1);
            S.selPart = -1;
            S.selJoint = hj;
        } else if (so && (shift || ctrl) && (hit == so->id) && so->type == BodyType::Dynamic) {
            S.drag = shift ? Sandbox::SetVel : Sandbox::SetForce;
            if (shift && !atStart) { S.drag = Sandbox::None; say(TR("sb.vel.t0")); }
        } else if (so && so->type == BodyType::Dynamic && atStart && hit < 0) {
            // velocity handle
            ImVec2 c = S.view.toScreen(so->pos.x, so->pos.y);
            ImVec2 tip(c.x + (float)(so->vel.x * 12 * dpiScale), c.y - (float)(so->vel.y * 12 * dpiScale));
            float dx = mp.x - tip.x, dy = mp.y - tip.y;
            float cdx = tip.x - c.x, cdy = tip.y - c.y;
            if (std::sqrt(cdx * cdx + cdy * cdy) > 18 * dpiScale && dx * dx + dy * dy < 100 * dpiScale * dpiScale) S.drag = Sandbox::SetVel;
        }
        if (S.drag == Sandbox::None && hp < 0 && hj < 0) {
            if (hit >= 0) {
                S.selPart = -1; S.selJoint = -1;
                bool add = io.KeyShift || io.KeyCtrl;
                if (add) toggleSel(hit);
                else if (!isSel(hit)) selectOnly(hit);
                else S.selected = hit;
                ObjectDesc* o = S.scene.find(hit);
                if (o && add) {
                    S.drag = Sandbox::None;
                } else if (o) {
                    if (atStart) {
                        S.drag = Sandbox::Move;
                        S.dragOffset = o->pos - mw;
                        S.dragOffsets.clear();
                        for (int id : S.multi)
                            if (ObjectDesc* m = S.scene.find(id)) S.dragOffsets.push_back({id, m->pos - mw});
                    } else if (o->type == BodyType::Dynamic) {
                        if (S.playing) { S.sim.grabBegin(hit, mw); S.drag = Sandbox::Grab; }
                        else say(TR("sb.paused"));
                    } else say(TR("sb.static.t0"));
                }
            } else {
                if (!(io.KeyShift || io.KeyCtrl)) { selectOnly(-1); S.selPart = -1; S.selJoint = -1; }
                S.drag = Sandbox::Band;
                S.rubberStart = mp;
            }
        }
    }
    if (S.drag != Sandbox::None && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        ObjectDesc* o = sel();
        switch (S.drag) {
            case Sandbox::Move:
                if (S.dragOffsets.size() > 1) {
                    for (auto& d : S.dragOffsets)
                        if (ObjectDesc* m = S.scene.find(d.first)) m->pos = mw + d.second;
                    S.sim.load(S.scene);
                } else if (o) { o->pos = mw + S.dragOffset; S.sim.load(S.scene); }
                break;
            case Sandbox::MovePart:
                if (CircuitPart* cp = S.scene.findPart(S.selPart)) cp->pos = Vec2(std::round((mw.x + S.dragOffset.x) * 10) / 10, std::round((mw.y + S.dragOffset.y) * 10) / 10);
                break;
            case Sandbox::Band: {
                ImVec2 a(std::min(S.rubberStart.x, mp.x), std::min(S.rubberStart.y, mp.y)), b(std::max(S.rubberStart.x, mp.x), std::max(S.rubberStart.y, mp.y));
                dl->AddRectFilled(a, b, withAlpha(col::accent, 40));
                dl->AddRect(a, b, col::accent, 2, 0, 1.5f);
                break;
            }
            case Sandbox::SetVel:
                if (o) {
                    Vec2 d = (mw - o->pos);
                    o->vel = Vec2(std::round(d.x * S.view.sx / (12 * dpiScale) * 10) / 10, std::round(d.y * S.view.sy / (12 * dpiScale) * 10) / 10);
                    limitVel(*o);
                    S.sim.load(S.scene);
                }
                break;
            case Sandbox::SetForce:
                if (o) {
                    Vec2 d = (mw - o->pos);
                    double ref = std::max(o->mass * S.scene.env.g, 1.0);
                    double k = ref / (105.0 * dpiScale * S.vecScale);   // N per pixel
                    o->force = Vec2(std::round(d.x * S.view.sx * k), std::round(d.y * S.view.sy * k));
                    S.needSync = true;
                }
                break;
            case Sandbox::Pan:
                S.view.cx -= io.MouseDelta.x / S.view.sx;
                S.view.cy += io.MouseDelta.y / S.view.sy;
                S.follow = false;
                break;
            case Sandbox::Grab: S.sim.grabMove(mw); break;
            default: break;
        }
    }
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        if (S.drag == Sandbox::Band) {
            float x0 = std::min(S.rubberStart.x, mp.x), x1 = std::max(S.rubberStart.x, mp.x), y0 = std::min(S.rubberStart.y, mp.y), y1 = std::max(S.rubberStart.y, mp.y);
            if (x1 - x0 > 4 || y1 - y0 > 4) {
                for (auto& o : S.scene.objects) {
                    bool in = false;
                    auto inside = [&](Vec2 w) { ImVec2 q = S.view.toScreen(w.x, w.y); return q.x >= x0 && q.x <= x1 && q.y >= y0 && q.y <= y1; };
                    if (o.shape == ShapeType::Chain) { for (auto& p : o.points) if (inside(o.pos + p)) { in = true; break; } }
                    else in = inside(o.pos);
                    if (in && !isSel(o.id)) { S.multi.push_back(o.id); S.selected = o.id; }
                }
            }
        }
        if (S.drag == Sandbox::Grab) S.sim.grabEnd();
        S.drag = Sandbox::None;
    }
    (void)dl;
    (void)active;
}

// ---------------------------------------------------------------- graphs
void drawGraphs(ImVec2 size) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::Dummy(size);
    dl->AddRectFilled(p0, ImVec2(p0.x + size.x, p0.y + size.y), col::canvas, 8);
    dl->AddRect(p0, ImVec2(p0.x + size.x, p0.y + size.y), col::border, 8);
    const std::vector<HistorySample>* h = S.selected >= 0 ? &S.sim.history(S.selected) : nullptr;
    if (!h || h->size() < 2) {
        dl->AddText(ImVec2(p0.x + 14, p0.y + 12), col::textDim, TR("graph.hint"));
        return;
    }
    struct Ser { const char* name; ImU32 c; float HistorySample::*f; };
    std::vector<Ser> sers;
    const char* yl = "";
    switch (S.graphKind) {
        case 0: sers = {{"speed", IM_COL32(47, 107, 230, 255), &HistorySample::speed}, {"vx", IM_COL32(230, 110, 40, 255), &HistorySample::vx}, {"vy", IM_COL32(30, 150, 85, 255), &HistorySample::vy}}; yl = "velocity (m/s)"; break;
        case 1: sers = {{"x", IM_COL32(230, 110, 40, 255), &HistorySample::x}, {"y", IM_COL32(30, 150, 85, 255), &HistorySample::y}}; yl = "position (m)"; break;
        case 2: sers = {{"ax", IM_COL32(230, 110, 40, 255), &HistorySample::ax}, {"ay", IM_COL32(30, 150, 85, 255), &HistorySample::ay}}; yl = "acceleration (m/s\xC2\xB2)"; break;
        case 3: sers = {{"kinetic", IM_COL32(47, 107, 230, 255), &HistorySample::ke}, {"potential", IM_COL32(230, 110, 40, 255), &HistorySample::pe}}; yl = "energy (J)"; break;
        default: sers = {{"net", IM_COL32(30, 30, 40, 255), &HistorySample::fnet}, {"normal", IM_COL32(30, 150, 85, 255), &HistorySample::fnormal}, {"friction", IM_COL32(232, 140, 20, 255), &HistorySample::ffric}, {"drag", IM_COL32(130, 90, 200, 255), &HistorySample::fdrag}}; yl = "force magnitude (N)"; break;
    }
    float t0 = h->front().t, t1 = std::max(h->back().t, t0 + 0.5f);
    double ymin = 1e300, ymax = -1e300;
    std::vector<std::vector<float>> data;
    for (auto& s : sers) {
        for (auto& smp : *h) {
            double v = smp.*(s.f);
            ymin = std::min(ymin, v); ymax = std::max(ymax, v);
        }
    }
    if (S.graphKind == 3) {
        // total energy as an extra dashed series is drawn below
        for (auto& smp : *h) { ymin = std::min<double>(ymin, smp.ke + smp.pe); ymax = std::max<double>(ymax, smp.ke + smp.pe); }
    }
    if (ymax - ymin < 1e-9) { ymax += 1; ymin -= 1; }
    double pad = (ymax - ymin) * 0.1;
    ymin -= pad; ymax += pad;
    ImVec2 a(p0.x + 56 * dpiScale, p0.y + 10), b(p0.x + size.x - 12, p0.y + size.y - 24 * dpiScale);
    auto X = [&](float t) { return a.x + (t - t0) / (t1 - t0) * (b.x - a.x); };
    auto Y = [&](double v) { return (float)(b.y - (v - ymin) / (ymax - ymin) * (b.y - a.y)); };
    // grid
    double sy = niceStep((ymax - ymin) / 4);
    for (double y = std::ceil(ymin / sy) * sy; y <= ymax; y += sy) {
        dl->AddLine(ImVec2(a.x, Y(y)), ImVec2(b.x, Y(y)), col::grid, 1);
        std::string t = tickLabel(y, sy);
        dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(a.x - 6 - fonts.small->CalcTextSizeA(fonts.small->FontSize, FLT_MAX, 0, t.c_str()).x, Y(y) - 8), col::textDim, t.c_str());
    }
    double sx = niceStep((t1 - t0) / 6);
    for (double t = std::ceil(t0 / sx) * sx; t <= t1; t += sx) {
        dl->AddLine(ImVec2(X((float)t), a.y), ImVec2(X((float)t), b.y), col::grid, 1);
        std::string s = tickLabel(t, sx);
        dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(X((float)t) - 8, b.y + 3), col::textDim, s.c_str());
    }
    if (ymin < 0 && ymax > 0) dl->AddLine(ImVec2(a.x, Y(0)), ImVec2(b.x, Y(0)), col::gridMajor, 1.5f);
    dl->PushClipRect(a, b, true);
    for (auto& s : sers) {
        std::vector<ImVec2> pts;
        pts.reserve(h->size());
        for (auto& smp : *h) pts.push_back(ImVec2(X(smp.t), Y(smp.*(s.f))));
        dl->AddPolyline(pts.data(), (int)pts.size(), s.c, 0, 2.2f);
    }
    if (S.graphKind == 3) {
        std::vector<ImVec2> pts;
        for (auto& smp : *h) pts.push_back(ImVec2(X(smp.t), Y(smp.ke + smp.pe)));
        dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(120, 120, 130, 255), 0, 1.4f);
    }
    float tx = X((float)S.sim.time());
    dl->AddLine(ImVec2(tx, a.y), ImVec2(tx, b.y), IM_COL32(60, 60, 80, 120), 1.2f);
    dl->PopClipRect();
    // legend
    float lx = a.x + 8;
    for (auto& s : sers) {
        dl->AddLine(ImVec2(lx, a.y + 10), ImVec2(lx + 18, a.y + 10), s.c, 3);
        dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(lx + 22, a.y + 2), col::text, s.name);
        lx += 30 + fonts.small->CalcTextSizeA(fonts.small->FontSize, FLT_MAX, 0, s.name).x;
    }
    if (S.graphKind == 3) {
        dl->AddLine(ImVec2(lx, a.y + 10), ImVec2(lx + 18, a.y + 10), IM_COL32(120, 120, 130, 255), 2);
        dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(lx + 22, a.y + 2), col::text, "total");
    }
    dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(p0.x + 8, p0.y + size.y - 18 * dpiScale), col::textDim, "t (s)");
    dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(b.x - 180 * dpiScale, a.y + 2), col::textDim, yl);
}

// ---------------------------------------------------------------- history, selection ops, clipboard
void resetHistory() {
    S.committed = S.savedText = sceneToText(S.scene);
    S.undoStack.clear();
    S.redoStack.clear();
    S.historyInit = true;
    ++S.changeCounter;
}
void historyTick() {
    if (!S.historyInit) { resetHistory(); return; }
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsAnyItemActive()) return;
    std::string t = sceneToText(S.scene);
    if (t != S.committed) {
        S.undoStack.push_back(S.committed);
        if (S.undoStack.size() > 300) S.undoStack.erase(S.undoStack.begin());
        S.redoStack.clear();
        S.committed = t;
        ++S.changeCounter;
    }
}
void applyText(const std::string& t) {
    Scene sc;
    if (!sceneFromText(sc, t)) return;
    S.scene = sc;
    rebuild();
    pruneSel();
    S.committed = t;
    ++S.changeCounter;
    resetRefs();
}
void doUndo() {
    if (S.undoStack.empty()) return;
    S.redoStack.push_back(S.committed);
    std::string t = S.undoStack.back();
    S.undoStack.pop_back();
    applyText(t);
}
void doRedo() {
    if (S.redoStack.empty()) return;
    S.undoStack.push_back(S.committed);
    std::string t = S.redoStack.back();
    S.redoStack.pop_back();
    applyText(t);
}

void deleteSelection() {
    if (S.selPart >= 0) { S.scene.removePart(S.selPart); S.selPart = -1; rebuild(); return; }
    if (S.selJoint >= 0) {
        for (size_t i = 0; i < S.scene.joints.size(); i++) if (S.scene.joints[i].id == S.selJoint) { S.scene.joints.erase(S.scene.joints.begin() + i); break; }
        S.selJoint = -1; rebuild(); return;
    }
    pruneSel();
    if (S.multi.empty()) return;
    for (int id : S.multi) S.scene.remove(id);
    selectOnly(-1);
    rebuild();
}
void selectAll() {
    S.multi.clear();
    for (auto& o : S.scene.objects) { S.multi.push_back(o.id); S.selected = o.id; }
}
std::string selectionText() {
    pruneSel();
    Scene tmp;
    tmp.name = "clipboard";
    for (int id : S.multi)
        if (const ObjectDesc* o = S.scene.find(id)) tmp.objects.push_back(*o);
    return sceneToText(tmp);
}
void pasteText(const std::string& txt, const Vec2* at) {
    Scene tmp;
    if (txt.compare(0, 9, "sps-scene") != 0 || !sceneFromText(tmp, txt) || tmp.objects.empty()) return;
    Vec2 c;
    for (auto& o : tmp.objects) c += o.pos;
    c = c / (double)tmp.objects.size();
    Vec2 off = at ? (*at - c) : Vec2(0.6, -0.6);
    S.multi.clear();
    for (auto o : tmp.objects) {
        o.pos += off;
        ObjectDesc& n = S.scene.add(o);
        S.multi.push_back(n.id);
        S.selected = n.id;
    }
    rebuild();
}
void copySelection(bool cut) {
    pruneSel();
    if (S.multi.empty()) return;
    ImGui::SetClipboardText(selectionText().c_str());
    say(lang::Tf(cut ? "sb.cut" : "sb.copied", {std::to_string(S.multi.size())}));
    if (cut) deleteSelection();
}
void duplicateSelection() {
    pruneSel();
    if (S.multi.empty()) return;
    pasteText(selectionText(), nullptr);
}

// ---------------------------------------------------------------- panels
bool Check(const char* l, bool* v) { return ImGui::Checkbox(l, v); }

bool Section(const char* title, bool open = true) {
    ImGui::PushFont(fonts.bold);
    ImGui::PushStyleColor(ImGuiCol_Text, col::accent);
    bool r = ImGui::CollapsingHeader(title, open ? ImGuiTreeNodeFlags_DefaultOpen : 0);
    ImGui::PopStyleColor();
    ImGui::PopFont();
    return r;
}

int customEnvIdx() { return (int)envPresetNames().size() - 1; }

std::string envLabel(int i) {
    auto names = envPresetNames();
    std::string k = "env." + std::to_string(i);
    return lang::has(k.c_str()) ? std::string(TR(k.c_str())) : names[i];
}

bool rowD(const char* labelKey, double* v, float speed, double mn, double mx, const char* fmt, const char* tipKey = nullptr) {
    ImGui::TextUnformatted(TR(labelKey));
    if (tipKey) HelpMarker(TR(tipKey));
    ImGui::PushID(labelKey);
    bool c = DragD("##v", v, speed, mn, mx, fmt);
    ImGui::PopID();
    return c;
}
// numeric text entry (for huge or tiny numbers)
bool rowIn(const char* labelKey, double* v, const char* fmt = "%.6g", const char* tipKey = nullptr) {
    ImGui::TextUnformatted(TR(labelKey));
    if (tipKey) HelpMarker(TR(tipKey));
    ImGui::PushID(labelKey);
    bool c = InputD("##v", v, fmt);
    ImGui::PopID();
    return c;
}

// ---- tiles of the Add panel
struct ItemInfo { const char* key; unsigned color; };
const ItemInfo kItems[ICount] = {
    {"add.ball", 0x0A84FF}, {"add.box", 0x0A84FF}, {"add.triangle", 0x0A84FF}, {"add.wedge", 0x0A84FF}, {"add.polygon", 0x0A84FF},
    {"add.sector", 0x0A84FF}, {"add.capsule", 0x0A84FF}, {"add.ellipse", 0x0A84FF}, {"add.star", 0x0A84FF}, {"add.freehand", 0x30B94D},
    {"add.floor", 0x8E8E93}, {"add.ramp", 0x8E8E93}, {"add.wall", 0x8E8E93}, {"add.halfpipe", 0x8E8E93}, {"add.hills", 0x8E8E93}, {"add.drawsurface", 0x30B94D},
    {"joint.pivot", 0xFF9F0A}, {"joint.rod", 0xFF9F0A}, {"joint.rope", 0xFF9F0A}, {"joint.spring", 0xFF9F0A}, {"joint.pulley", 0xFF9F0A}, {"joint.weld", 0xFF9F0A},
    {"part.battery", 0x5E5CE6}, {"part.resistor", 0x5E5CE6}, {"part.bulb", 0x5E5CE6}, {"part.switch", 0x5E5CE6}, {"part.capacitor", 0x5E5CE6},
    {"part.ammeter", 0x5E5CE6}, {"part.voltmeter", 0x5E5CE6}, {"part.wire", 0x5E5CE6},
    {"Diode", 0x5E5CE6}, {"LED", 0xFF453A}, {"Inductor", 0x5E5CE6}, {"AC source", 0x5E5CE6}, {"Rheostat", 0x5E5CE6}, {"Fuse", 0x5E5CE6}, {"Current source", 0x5E5CE6},
    {"add.bomb", 0xFF453A}, {"add.tnt", 0xFF453A}, {"add.magnet", 0xC2185B}, {"add.iron", 0x6B7280},
};

void drawGlyph(ImDrawList* dl, Item it, ImVec2 c, float size, ImU32 col) {
    float u = size / 24.0f, th = std::max(1.6f, 1.9f * u);
    auto P = [&](float x, float y) { return ImVec2(c.x + (x - 12) * u, c.y + (y - 12) * u); };
    auto line = [&](float x1, float y1, float x2, float y2) { dl->AddLine(P(x1, y1), P(x2, y2), col, th); };
    auto poly = [&](std::vector<ImVec2> pts, bool closed) {
        for (auto& p : pts) p = P(p.x, p.y);
        dl->AddPolyline(pts.data(), (int)pts.size(), col, closed ? ImDrawFlags_Closed : 0, th);
    };
    const float PI_ = 3.14159265f;
    switch (it) {
        case IBall: dl->AddCircle(P(12, 12), 8 * u, col, 32, th); dl->AddCircleFilled(P(9.5f, 9.5f), 1.6f * u, col); break;
        case IBox: dl->AddRect(P(4, 4), P(20, 20), col, 3 * u, 0, th); break;
        case ITriangle: poly({{12, 3.5f}, {21, 19.5f}, {3, 19.5f}}, true); break;
        case IWedge: poly({{4, 19}, {20, 19}, {4, 6}}, true); break;
        case IPolygon: {
            std::vector<ImVec2> v;
            for (int k = 0; k < 6; k++) v.push_back(ImVec2(12 + 9 * std::cos(PI_ / 6 + k * PI_ / 3), 12 + 9 * std::sin(PI_ / 6 + k * PI_ / 3)));
            poly(v, true);
            break;
        }
        case ISector: {
            std::vector<ImVec2> v{{5, 19}};
            for (int k = 0; k <= 10; k++) { float a = -PI_ * 0.5f * k / 10; v.push_back(ImVec2(5 + 16 * std::cos(a), 19 + 16 * std::sin(a))); }
            poly(v, true);
            break;
        }
        case ICapsule: dl->AddRect(P(2.5f, 8), P(21.5f, 16), col, 4 * u, 0, th); break;
        case IEllipse: dl->AddEllipse(P(12, 12), ImVec2(10 * u, 6 * u), col, 0, 40, th); break;
        case IStar: {
            std::vector<ImVec2> v;
            for (int k = 0; k < 10; k++) { float r = (k % 2) ? 4.0f : 9.5f, a = -PI_ / 2 + k * PI_ / 5; v.push_back(ImVec2(12 + r * std::cos(a), 12.5f + r * std::sin(a))); }
            poly(v, true);
            break;
        }
        case IFreehand: poly({{4, 14}, {6, 7}, {11, 5}, {14, 9}, {19, 6}, {20, 13}, {16, 19}, {9, 18}}, true); break;
        case IFloor: line(2, 15, 22, 15); for (int k = 0; k < 6; k++) line(3.5f + k * 3.5f, 15, 1.5f + k * 3.5f, 19); break;
        case IRamp: poly({{3, 19}, {21, 19}, {21, 6}}, true); break;
        case IWall: dl->AddRect(P(9, 3), P(15, 21), col, 1.5f * u, 0, th); line(9, 8, 15, 5); line(9, 13, 15, 10); line(9, 18, 15, 15); break;
        case IHalfPipe: {
            std::vector<ImVec2> v;
            for (int k = 0; k <= 12; k++) { float a = PI_ * k / 12; v.push_back(ImVec2(12 - 9 * std::cos(a), 6 + 12 * std::sin(a))); }
            poly(v, false);
            break;
        }
        case IHills: {
            std::vector<ImVec2> v;
            for (int k = 0; k <= 16; k++) v.push_back(ImVec2(2 + 20.0f * k / 16, 13 - 5 * std::sin(k * 0.5f * PI_ * 0.5f * 2)));
            poly(v, false);
            break;
        }
        case IDrawSurface: poly({{4, 18}, {9, 11}, {13, 15}, {20, 6}}, false); dl->AddCircleFilled(P(20, 6), 2 * u, col); break;
        case IPivot: dl->AddCircle(P(12, 12), 4.5f * u, col, 24, th); dl->AddCircleFilled(P(12, 12), 1.6f * u, col); line(12, 16.5f, 6, 21); line(12, 16.5f, 18, 21); line(4, 21, 20, 21); break;
        case IRod: line(5, 19, 19, 5); dl->AddCircleFilled(P(5, 19), 2.4f * u, col); dl->AddCircleFilled(P(19, 5), 2.4f * u, col); break;
        case IRope: dl->AddBezierCubic(P(4, 6), P(8, 22), P(16, 22), P(20, 6), col, th); dl->AddCircleFilled(P(4, 6), 2 * u, col); dl->AddCircleFilled(P(20, 6), 2 * u, col); break;
        case ISpring: poly({{12, 2}, {12, 5}, {17, 7}, {7, 10}, {17, 13}, {7, 16}, {12, 18}, {12, 22}}, false); break;
        case IPulley: dl->AddCircle(P(12, 8), 5 * u, col, 28, th); dl->AddCircleFilled(P(12, 8), 1.5f * u, col); line(7, 8, 7, 21); line(17, 8, 17, 18); break;
        case IWeld: dl->AddRect(P(4, 4), P(20, 20), col, 2 * u, 0, th); line(4, 4, 20, 20); line(20, 4, 4, 20); break;
        case IBattery: line(2, 12, 9, 12); line(15, 12, 22, 12); line(9, 6, 9, 18); line(15, 3, 15, 21); break;
        case IResistor: line(2, 12, 6, 12); line(18, 12, 22, 12); dl->AddRect(P(6, 8), P(18, 16), col, 1.5f * u, 0, th); break;
        case IBulb: dl->AddCircle(P(12, 12), 7 * u, col, 28, th); line(7, 7, 17, 17); line(17, 7, 7, 17); line(1.5f, 12, 5, 12); line(19, 12, 22.5f, 12); break;
        case ISwitch: dl->AddCircleFilled(P(5, 15), 1.8f * u, col); dl->AddCircleFilled(P(19, 15), 1.8f * u, col); line(5, 15, 17, 7); line(2, 15, 3.5f, 15); line(20.5f, 15, 22, 15); break;
        case ICapacitor: line(2, 12, 10, 12); line(14, 12, 22, 12); line(10, 5, 10, 19); line(14, 5, 14, 19); break;
        case IAmmeter: case IVoltmeter: {
            dl->AddCircle(P(12, 12), 8 * u, col, 28, th);
            if (it == IAmmeter) { line(8.5f, 17, 12, 7); line(12, 7, 15.5f, 17); line(9.8f, 14, 14.2f, 14); }
            else { line(8, 7.5f, 12, 17); line(12, 17, 16, 7.5f); }
            break;
        }
        case IDiode: case ILed: {
            line(2, 12, 8, 12); line(16, 12, 22, 12);
            poly({{8, 6}, {8, 18}, {16, 12}}, true); line(16, 6, 16, 18);
            if (it == ILed) { line(12, 4, 16, 0.5f); line(16, 3.5f, 20, 0); }
            break;
        }
        case IInductor: {
            line(2, 14, 4, 14); line(20, 14, 22, 14);
            for (int k = 0; k < 4; k++) {
                std::vector<ImVec2> v;
                for (int i = 0; i <= 8; i++) { float a = PI_ - PI_ * i / 8; v.push_back(ImVec2(7 + 3.3f * k + 1.65f + 1.65f * std::cos(a), 14 - 5 * std::sin(a))); }
                poly(v, false);
            }
            break;
        }
        case IAcSource: {
            dl->AddCircle(P(12, 12), 8 * u, col, 28, th); line(1.5f, 12, 4, 12); line(20, 12, 22.5f, 12);
            std::vector<ImVec2> v;
            for (int i = 0; i <= 16; i++) v.push_back(ImVec2(7.5f + 9.0f * i / 16, 12 - 3.5f * std::sin(2 * PI_ * i / 16)));
            poly(v, false);
            break;
        }
        case IRheostat: line(2, 12, 6, 12); line(18, 12, 22, 12); dl->AddRect(P(6, 9), P(18, 15), col, 1.5f * u, 0, th); line(7, 20, 17, 4); line(14, 4, 17, 4); line(17, 4, 17, 7); break;
        case IFuse: line(2, 12, 5, 12); line(19, 12, 22, 12); dl->AddRect(P(5, 9), P(19, 15), col, 1.5f * u, 0, th); line(5, 12, 19, 12); break;
        case ICurrentSource: dl->AddCircle(P(12, 12), 8 * u, col, 28, th); line(1.5f, 12, 4, 12); line(20, 12, 22.5f, 12); line(7.5f, 12, 16.5f, 12); line(13.5f, 9, 16.5f, 12); line(13.5f, 15, 16.5f, 12); break;
        case IWire: line(3, 17, 21, 7); dl->AddCircleFilled(P(3, 17), 2.4f * u, col); dl->AddCircleFilled(P(21, 7), 2.4f * u, col); break;
        case IMagnet: {
            std::vector<ImVec2> v;
            for (int i = 0; i <= 12; i++) { float a = PI_ * i / 12; v.push_back(ImVec2(12 - 6.5f * std::cos(a), 13 + 6.5f * std::sin(a))); }
            poly(v, false);
            line(5.5f, 13, 5.5f, 4); line(18.5f, 13, 18.5f, 4);
            dl->AddRectFilled(P(3.5f, 3), P(7.5f, 7), IM_COL32(220, 60, 60, 255)); dl->AddRectFilled(P(16.5f, 3), P(20.5f, 7), IM_COL32(60, 100, 220, 255));
            break;
        }
        case IIron: dl->AddCircleFilled(P(12, 12), 7.5f * u, withAlpha(col, 140), 28); dl->AddCircle(P(12, 12), 7.5f * u, col, 28, th); line(8, 9, 11, 7); break;
        case IBomb: dl->AddCircleFilled(P(11, 14), 7 * u, col, 28); line(15, 8.5f, 18, 5); for (int k = 0; k < 4; k++) { float a = k * PI_ / 2 + 0.4f; line(20 + 2.4f * std::cos(a), 4 + 2.4f * std::sin(a), 20 + 4.2f * std::cos(a), 4 + 4.2f * std::sin(a)); } break;
        case ITnt: dl->AddRect(P(3.5f, 7), P(20.5f, 19), col, 2 * u, 0, th); line(8, 7, 8, 3.5f); line(14, 7, 14, 3.5f); line(7, 13, 17, 13); break;
        default: break;
    }
}

bool itemActive(Item it) {
    switch (it) {
        case IBall: return S.tool == Tool::Place && S.placeKind == PBall;
        case IBox: return S.tool == Tool::Place && S.placeKind == PBox;
        case ITriangle: return S.tool == Tool::Place && S.placeKind == PTriangle;
        case IWedge: return S.tool == Tool::Place && S.placeKind == PRightTri;
        case IPolygon: return S.tool == Tool::Place && S.placeKind == PPolygon;
        case ISector: return S.tool == Tool::Place && S.placeKind == PSector;
        case ICapsule: return S.tool == Tool::Place && S.placeKind == PCapsule;
        case IEllipse: return S.tool == Tool::Place && S.placeKind == PEllipse;
        case IStar: return S.tool == Tool::Place && S.placeKind == PStar;
        case IFreehand: return S.tool == Tool::DrawFree;
        case IFloor: return S.tool == Tool::Place && S.placeKind == PFloor;
        case IRamp: return S.tool == Tool::Place && S.placeKind == PRamp;
        case IWall: return S.tool == Tool::Place && S.placeKind == PWall;
        case IHalfPipe: return S.tool == Tool::Place && S.placeKind == PHalfPipe;
        case IHills: return S.tool == Tool::Place && S.placeKind == PHills;
        case IDrawSurface: return S.tool == Tool::DrawSurface;
        case IPivot: return S.tool == Tool::Joint && S.jointKind == JointType::Pivot;
        case IRod: return S.tool == Tool::Joint && S.jointKind == JointType::Rod;
        case IRope: return S.tool == Tool::Joint && S.jointKind == JointType::Rope;
        case ISpring: return S.tool == Tool::Joint && S.jointKind == JointType::Spring;
        case IPulley: return S.tool == Tool::Joint && S.jointKind == JointType::Pulley;
        case IWeld: return S.tool == Tool::Joint && S.jointKind == JointType::Weld;
        case IBattery: return S.tool == Tool::PlacePart && S.partKind == PartType::Battery;
        case IResistor: return S.tool == Tool::PlacePart && S.partKind == PartType::Resistor;
        case IBulb: return S.tool == Tool::PlacePart && S.partKind == PartType::Bulb;
        case ISwitch: return S.tool == Tool::PlacePart && S.partKind == PartType::Switch;
        case ICapacitor: return S.tool == Tool::PlacePart && S.partKind == PartType::Capacitor;
        case IAmmeter: return S.tool == Tool::PlacePart && S.partKind == PartType::Ammeter;
        case IVoltmeter: return S.tool == Tool::PlacePart && S.partKind == PartType::Voltmeter;
        case IDiode: return S.tool == Tool::PlacePart && S.partKind == PartType::Diode;
        case ILed: return S.tool == Tool::PlacePart && S.partKind == PartType::LED;
        case IInductor: return S.tool == Tool::PlacePart && S.partKind == PartType::Inductor;
        case IAcSource: return S.tool == Tool::PlacePart && S.partKind == PartType::ACSource;
        case IRheostat: return S.tool == Tool::PlacePart && S.partKind == PartType::Rheostat;
        case IFuse: return S.tool == Tool::PlacePart && S.partKind == PartType::Fuse;
        case ICurrentSource: return S.tool == Tool::PlacePart && S.partKind == PartType::CurrentSource;
        case IWire: return S.tool == Tool::Wire;
        case IBomb: return S.tool == Tool::Place && S.placeKind == PBomb;
        case IMagnet: return S.tool == Tool::Place && S.placeKind == PMagnet;
        case IIron: return S.tool == Tool::Place && S.placeKind == PIron;
        case ITnt: return S.tool == Tool::Place && S.placeKind == PTnt;
        default: return false;
    }
}

void activateItem(Item it) {
    S.jointPending = false; S.wirePending = false; S.drawPts.clear();
    auto place = [&](PlaceKind k) { S.tool = Tool::Place; S.placeKind = k; };
    auto joint = [&](JointType t) { S.tool = Tool::Joint; S.jointKind = t; };
    auto part = [&](PartType t) { S.tool = Tool::PlacePart; S.partKind = t; };
    switch (it) {
        case IBall: place(PBall); break;
        case IBox: place(PBox); break;
        case ITriangle: place(PTriangle); break;
        case IWedge: place(PRightTri); break;
        case IPolygon: place(PPolygon); break;
        case ISector: place(PSector); break;
        case ICapsule: place(PCapsule); break;
        case IEllipse: place(PEllipse); break;
        case IStar: place(PStar); break;
        case IFreehand: S.tool = Tool::DrawFree; break;
        case IFloor: place(PFloor); break;
        case IRamp: place(PRamp); break;
        case IWall: place(PWall); break;
        case IHalfPipe: place(PHalfPipe); break;
        case IHills: place(PHills); break;
        case IDrawSurface: S.tool = Tool::DrawSurface; break;
        case IPivot: joint(JointType::Pivot); break;
        case IRod: joint(JointType::Rod); break;
        case IRope: joint(JointType::Rope); break;
        case ISpring: joint(JointType::Spring); break;
        case IPulley: joint(JointType::Pulley); break;
        case IWeld: joint(JointType::Weld); break;
        case IBattery: part(PartType::Battery); break;
        case IResistor: part(PartType::Resistor); break;
        case IBulb: part(PartType::Bulb); break;
        case ISwitch: part(PartType::Switch); break;
        case ICapacitor: part(PartType::Capacitor); break;
        case IAmmeter: part(PartType::Ammeter); break;
        case IVoltmeter: part(PartType::Voltmeter); break;
        case IDiode: part(PartType::Diode); break;
        case ILed: part(PartType::LED); break;
        case IInductor: part(PartType::Inductor); break;
        case IAcSource: part(PartType::ACSource); break;
        case IRheostat: part(PartType::Rheostat); break;
        case IFuse: part(PartType::Fuse); break;
        case ICurrentSource: part(PartType::CurrentSource); break;
        case IWire: S.tool = Tool::Wire; break;
        case IBomb: place(PBomb); break;
        case IMagnet: place(PMagnet); break;
        case IIron: place(PIron); break;
        case ITnt: place(PTnt); break;
        default: break;
    }
}

// rounded colourful tile with a glyph and a caption (iPhone-app-icon style)
bool addTile(Item it, float w) {
    const ItemInfo& info = kItems[it];
    float h = w * 0.95f;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::PushID((int)it);
    bool clicked = ImGui::InvisibleButton("##t", ImVec2(w, h));
    bool hov = ImGui::IsItemHovered();
    ImGuiID id = ImGui::GetItemID();
    ImGui::PopID();
    bool act = itemActive(it);
    float ht = animTo(id, hov ? 1.0f : 0.0f);
    float at = animTo(id + 7, act ? 1.0f : 0.0f, 12.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float lift = ht * 2.0f * dpiScale;
    ImVec2 a(p.x, p.y - lift), b(p.x + w, p.y + h - lift);
    ImU32 colr = IM_COL32((info.color >> 16) & 255, (info.color >> 8) & 255, info.color & 255, 255);
    drawGlass(dl, a, b, 14 * dpiScale, colr, std::max(ht, at), ImGui::IsItemActive() ? 1.0f : 0.0f, 1.0f, false);
    float gs = w * 0.46f;
    ImVec2 gc(a.x + w * 0.5f, a.y + h * 0.40f);
    if (at > 0.01f) dl->AddCircleFilled(gc, gs * 0.78f, withAlpha(colr, (int)(50 * at)));
    drawGlyph(dl, it, gc, gs, mixColor(withAlpha(colr, 235), IM_COL32(255, 255, 255, 255), 0.0f));
    const char* label = TR(info.key);
    ImFont* f = fonts.small;
    ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, label);
    dl->PushClipRect(ImVec2(a.x + 2, a.y), ImVec2(b.x - 2, b.y), true);
    dl->AddText(f, f->FontSize, ImVec2(a.x + (w - std::min(ts.x, w - 4)) * 0.5f, a.y + h * 0.76f), col::text, label);
    dl->PopClipRect();
    if (clicked) { if (act) { S.tool = Tool::Select; S.jointPending = S.wirePending = false; } else activateItem(it); }
    return clicked;
}

void tileGrid(std::initializer_list<Item> items) {
    float sp = ImGui::GetStyle().ItemSpacing.x;
    int cols = 3;
    float w = (ImGui::GetContentRegionAvail().x - sp * (cols - 1)) / cols;
    int i = 0;
    for (Item it : items) {
        if (i % cols) ImGui::SameLine(0, sp);
        addTile(it, w);
        i++;
    }
}

void panelScene() {
    auto presets = scenePresets();
    SectionTitle(TR("sb.scene"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    std::string curName = TR(("pre." + std::to_string(S.presetIdx) + ".name").c_str());
    if (!lang::has(("pre." + std::to_string(S.presetIdx) + ".name").c_str())) curName = presets[S.presetIdx].name;
    if (ImGui::BeginCombo("##preset", curName.c_str())) {
        for (int i = 0; i < (int)presets.size(); i++) {
            if (i == 18 || i == 19 || i == 25) continue;   // circuit scenes live in the Electronics Lab now
            std::string k = "pre." + std::to_string(i) + ".name";
            std::string nm = lang::has(k.c_str()) ? std::string(TR(k.c_str())) : presets[i].name;
            if (ImGui::Selectable(nm.c_str(), i == S.presetIdx)) loadPreset(i);
        }
        ImGui::EndCombo();
    }
    std::string dk = "pre." + std::to_string(S.presetIdx) + ".desc";
    ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(lang::has(dk.c_str()) ? TR(dk.c_str()) : presets[S.presetIdx].description.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    if (ImGui::Button(TR("New\xE2\x80\xA6"))) shellRequestNew();
    ImGui::SameLine();
    if (ImGui::Button(TR("sb.clear"))) {
        S.scene.objects.clear();
        S.scene.joints.clear();
        S.scene.parts.clear();
        S.scene.wires.clear();
        selectOnly(-1);
        rebuild();
    }
}

void panelEnvironment() {
    Environment& e = S.scene.env;
    auto names = envPresetNames();
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##env", envLabel(S.envIdx).c_str())) {
        for (int i = 0; i < (int)names.size(); i++)
            if (ImGui::Selectable(envLabel(i).c_str(), i == S.envIdx)) {
                S.envIdx = i;
                if (i != customEnvIdx()) {
                    Environment n = envPreset(names[i]);
                    n.timeStep = e.timeStep;
                    n.electricField = e.electricField;  // keep a user-defined field
                    n.coulomb = e.coulomb;
                    e = n;
                } else e.presetName = "Custom";
                S.needSync = true;
            }
        ImGui::EndCombo();
    }
    bool ch = false;
    ch |= rowD("env.g", &e.g, 0.05f, 0, 1e5, "%.3f", "env.g.tip");
    ch |= rowD("env.gdir", &e.gDirDeg, 1.0f, -360, 360, "%.1f", "env.gdir.tip");
    ch |= rowD("env.air", &e.airDensity, 0.01f, 0, 2000, "%.3f", "env.air.tip");
    double windSpeed = e.wind.len(), windDir = std::atan2(e.wind.y, e.wind.x) / DEG;
    if (windSpeed < 1e-9) windDir = 180;
    bool w1 = rowD("env.wind", &windSpeed, 0.1f, 0, 300, "%.2f", "env.wind.tip");
    bool w2 = rowD("env.winddir", &windDir, 1.0f, -360, 360, "%.1f", "env.winddir.tip");
    if (w1 || w2) { e.wind = Vec2(windSpeed * std::cos(windDir * DEG), windSpeed * std::sin(windDir * DEG)); ch = true; }
    ch |= ImGui::Checkbox(TR("env.mutual"), &e.mutualGravity);
    ImGui::SameLine(); HelpMarker(TR("env.mutual.tip"));
    if (e.mutualGravity && e.g > 0.5) { ImGui::PushStyleColor(ImGuiCol_Text, col::textDim); ImGui::TextWrapped("%s", TR("env.mutual.hint")); ImGui::PopStyleColor(); }
    ch |= ImGui::Checkbox(TR("env.fluid.on"), &S.fluidOn);
    if (S.fluidOn) {
        if (e.fluidDensity <= 0) { e.fluidDensity = 1000; e.fluidViscosity = 0.001; e.fluidKind = 1; ch = true; }
        const auto& L = phys::liquids();
        int kind = std::clamp(e.fluidKind, 0, (int)L.size() - 1);
        ImGui::TextUnformatted(TR("Liquid"));
        if (ImGui::BeginCombo("##liquid", TR(L[kind].name))) {
            for (int i = 0; i < (int)L.size(); i++)
                if (ImGui::Selectable(TR(L[i].name), i == kind)) {
                    e.fluidKind = i;
                    if (i > 0) { e.fluidDensity = L[i].density; e.fluidViscosity = L[i].viscosity; }
                    ch = true;
                }
            ImGui::EndCombo();
        }
        if (rowD("env.fluid.rho", &e.fluidDensity, 1.0f, 1, 20000, "%.1f", "env.fluid.tip")) { e.fluidKind = 0; ch = true; }
        if (rowIn("Viscosity (Pa\xC2\xB7s)", &e.fluidViscosity, "%.6g", "Water 0.001, olive oil 0.08, glycerol 1.4, honey about 10. Slows every body moving in the liquid (Stokes drag) and damps its spin.")) { e.fluidKind = 0; e.fluidViscosity = std::max(0.0, e.fluidViscosity); ch = true; }
        ch |= rowD("env.fluid.level", &e.fluidLevel, 0.05f, -1000, 1000, "%.2f");
    } else if (e.fluidDensity > 0) { e.fluidDensity = 0; ch = true; }
    if (S.showMore) {
        ch |= rowD("env.lin", &e.linearDrag, 0.01f, 0, 1000, "%.3f", "env.lin.tip");
        ch |= rowD("env.fric", &e.frictionScale, 0.01f, 0, 10, "%.2f", "env.fric.tip");
        ch |= rowD("env.bounce", &e.restitutionScale, 0.01f, 0, 1.5, "%.2f", "env.bounce.tip");
        if (e.mutualGravity) ch |= rowIn("env.bigG", &e.bigG, "%.5g", "env.bigG.tip");
        ImGui::TextUnformatted(TR("env.efield"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        float ef[2] = {(float)e.electricField.x, (float)e.electricField.y};
        if (ImGui::DragFloat2("##ef", ef, 1.0f, -1e6f, 1e6f, "%.1f")) { e.electricField = Vec2(ef[0], ef[1]); ch = true; }
        ch |= ImGui::Checkbox(TR("env.coulomb"), &e.coulomb);
        ch |= rowD("env.bz", &e.bField, 0.01f, -1e6, 1e6, "%.4g", "env.bz.tip");
    }
    if (ch) {
        S.envIdx = customEnvIdx();
        e.presetName = "Custom";
        S.needSync = true;
    }
}

void panelAdd() {
    SectionTitle(TR("add.title"));
    if (Section(TR("add.shapes"), true)) tileGrid({IBall, IBox, ITriangle, IWedge, IPolygon, ISector, ICapsule, IEllipse, IStar, IFreehand});
    if (Section(TR("add.surfaces"), false)) tileGrid({IFloor, IRamp, IWall, IHalfPipe, IHills, IDrawSurface});
    if (Section(TR("add.joints"), false)) tileGrid({IPivot, IRod, IRope, ISpring, IPulley, IWeld});
    if (Section(TR("add.magnets"), false)) tileGrid({IMagnet, IIron});
    if (Section(TR("add.boom"), false)) tileGrid({IBomb, ITnt});
    const char* hint = nullptr;
    switch (S.tool) {
        case Tool::Place: hint = "hint.place"; break;
        case Tool::DrawSurface: hint = "hint.surface"; break;
        case Tool::DrawFree: hint = "hint.free"; break;
        case Tool::Joint: hint = S.jointKind == JointType::Pivot || S.jointKind == JointType::Weld ? "hint.joint1" : "hint.joint2"; break;
        case Tool::PlacePart: hint = "hint.part"; break;
        case Tool::Wire: hint = "hint.wire"; break;
        default: break;
    }
    if (hint) { ImGui::PushTextWrapPos(0); TextDim("%s", TR(hint)); ImGui::PopTextWrapPos(); }
}

void panelObjects() {
    SectionTitle(TR("sb.objects"));
    size_t rows = S.scene.objects.size() + S.scene.joints.size() + S.scene.parts.size();
    ImGui::BeginChild("##objlist", ImVec2(0, std::min(190.0f * dpiScale, ImGui::GetTextLineHeightWithSpacing() * (rows + 0.5f) + 6)), false);
    for (auto& o : S.scene.objects) {
        ImGui::PushID(o.id);
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool s = isSel(o.id);
        if (ImGui::Selectable(("      " + o.name).c_str(), s, 0, ImVec2(0, 0))) { if (ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeyShift) toggleSel(o.id); else selectOnly(o.id); }
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x + 4, p.y + 3), ImVec2(p.x + 4 + ImGui::GetTextLineHeight() - 6, p.y + ImGui::GetTextLineHeight() - 3), toU32(o.color), 3);
        ImGui::PopID();
    }
    for (auto& j : S.scene.joints) {
        ImGui::PushID(100000 + j.id);
        std::string nm = std::string("\xE2\x80\xA2 ") + TR(jointName(j.type)) + " " + std::to_string(j.id);
        if (ImGui::Selectable(nm.c_str(), S.selJoint == j.id)) { selectOnly(-1); S.selPart = -1; S.selJoint = j.id; }
        ImGui::PopID();
    }
    for (auto& p : S.scene.parts) {
        ImGui::PushID(200000 + p.id);
        std::string nm = std::string("\xE2\x80\xA2 ") + (p.name.empty() ? "Part" : p.name) + " " + std::to_string(p.id);
        if (ImGui::Selectable(nm.c_str(), S.selPart == p.id)) { selectOnly(-1); S.selJoint = -1; S.selPart = p.id; }
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void panelDisplay() {
    Check(TR("disp.grid"), &S.showGrid);
    ImGui::SameLine(); Check(TR("disp.trails"), &S.showTrails);
    Check(TR("disp.labels"), &S.showLabels);
    ImGui::SameLine(); Check(TR("disp.contacts"), &S.showContacts);
    Check(TR("disp.names"), &S.showNames);
    ImGui::SameLine(); Check(TR("disp.follow"), &S.follow);
    Check(TR("disp.allvec"), &S.allVectors);
    Check(TR("disp.torque"), &S.showTorque);
    ImGui::TextUnformatted(TR("disp.veclen"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::SliderFloat("##vs", &S.vecScale, 0.3f, 3.0f, "\xC3\x97 %.2f");
    ImGui::TextUnformatted(TR("disp.comp"));
    ImGui::SetNextItemWidth(-FLT_MIN);
    std::string f0 = TR("disp.frame.world"), f1 = TR("disp.frame.surface");
    const char* frames[] = {f0.c_str(), f1.c_str()};
    ImGui::Combo("##frame", &S.compFrame, frames, 2);
    Check(TR("disp.efield"), &S.showE);
    Check(TR("disp.epot"), &S.showV);
    Check(TR("disp.magfield"), &S.showMag);
}

void panelJointInspector(JointDesc* j) {
    ImGui::PushID(j->id + 5000);
    SectionTitle(TR(jointName(j->type)));
    bool rebuildNeeded = false, live = false;
    if (j->type == JointType::Rod || j->type == JointType::Rope || j->type == JointType::Spring) {
        double L = j->length;
        if (rowD("joint.length", &L, 0.02f, 0, 1000, "%.3f", "joint.length.tip")) { j->length = L; rebuildNeeded = true; }
    }
    if (j->type == JointType::Spring) {
        live |= rowD("joint.k", &j->stiffness, 1.0f, 0.1, 1e7, "%.2f", "joint.k.tip");
        live |= rowD("joint.c", &j->damping, 0.05f, 0, 1e5, "%.2f");
    }
    if (j->type == JointType::Pulley) {
        rebuildNeeded |= rowD("joint.ratio", &j->ratio, 0.01f, 0.1, 10, "%.2f");
        TextDim("%s", TR("joint.pulley.tip"));
        float g[4] = {(float)j->groundA.x, (float)j->groundA.y, (float)j->groundB.x, (float)j->groundB.y};
        ImGui::TextUnformatted(TR("joint.wheelA"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::DragFloat2("##ga", g, 0.05f)) { j->groundA = Vec2(g[0], g[1]); rebuildNeeded = true; }
        ImGui::TextUnformatted(TR("joint.wheelB"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::DragFloat2("##gb", g + 2, 0.05f)) { j->groundB = Vec2(g[2], g[3]); rebuildNeeded = true; }
    }
    if (j->type == JointType::Pivot) {
        if (ImGui::Checkbox(TR("joint.motor"), &j->motor)) rebuildNeeded = true;
        if (j->motor) {
            rebuildNeeded |= rowD("joint.motor.speed", &j->motorSpeed, 0.05f, -1000, 1000, "%.3f");
            rebuildNeeded |= rowD("joint.motor.torque", &j->motorTorque, 1.0f, 0, 1e7, "%.1f");
        }
        if (ImGui::Checkbox(TR("joint.limit"), &j->limit)) rebuildNeeded = true;
        if (j->limit) {
            rebuildNeeded |= rowD("joint.lower", &j->lowerDeg, 0.5f, -360, 360, "%.1f");
            rebuildNeeded |= rowD("joint.upper", &j->upperDeg, 0.5f, -360, 360, "%.1f");
        }
    }
    for (auto& jv : S.sim.jointViews())
        if (jv.id == j->id) {
            if (j->type == JointType::Pivot) {
                ImGui::Text("%s %s\xC2\xB0", TR("joint.angle"), num(jv.angleDeg, 4).c_str());
                ImGui::Text("%s %s rad/s", TR("joint.angspeed"), num(jv.angularSpeed, 4).c_str());
                ImGui::Text("%s %s N", TR("joint.reaction"), num(jv.reaction.len(), 4).c_str());
            } else ImGui::Text("%s %s N", TR("joint.tension"), num(jv.tension, 5).c_str());
        }
    if (ImGui::Button(TR("sb.delete"))) {
        int id = j->id;
        ImGui::PopID();
        for (size_t i = 0; i < S.scene.joints.size(); i++) if (S.scene.joints[i].id == id) { S.scene.joints.erase(S.scene.joints.begin() + i); break; }
        S.selJoint = -1;
        rebuild();
        return;
    }
    ImGui::PopID();
    if (rebuildNeeded) S.needRebuild = true;
    else if (live) S.needSync = true;
}

void panelPartInspector(CircuitPart* p) {
    ImGui::PushID(p->id + 7000);
    SectionTitle(p->name.empty() ? "Part" : p->name.c_str());
    bool live = false;
    switch (p->type) {
        case PartType::Battery:
            live |= rowD("part.volt", &p->value, 0.05f, 0, 1e6, "%.3f");
            live |= rowD("part.rint", &p->value2, 0.01f, 0, 1e4, "%.3f", "part.rint.tip");
            break;
        case PartType::Resistor: live |= rowD("part.ohm", &p->value, 0.1f, 1e-6, 1e9, "%.4g"); break;
        case PartType::Bulb:
            live |= rowD("part.ohm", &p->value, 0.1f, 0.01, 1e6, "%.4g");
            live |= rowD("part.rated", &p->value2, 0.05f, 0.01, 1e5, "%.3f", "part.rated.tip");
            break;
        case PartType::Switch:
            if (ImGui::Checkbox(TR("part.closed"), &p->closed)) live = true;
            break;
        case PartType::Capacitor: {
            double uf = p->value * 1e6;
            if (rowD("part.cap", &uf, 1.0f, 0.001, 1e9, "%.4g")) { p->value = uf * 1e-6; S.needRebuild = true; }
            if (rowD("part.v0", &p->value2, 0.05f, -1e6, 1e6, "%.3f", "part.v0.tip")) S.needRebuild = true;
            break;
        }
        case PartType::Diode: live |= rowD("Forward voltage (V)", &p->value, 0.01f, 0.1, 10, "%.3f", "Voltage across the diode at 10 mA. Silicon about 0.7 V."); break;
        case PartType::LED:
            live |= rowD("Forward voltage (V)", &p->value, 0.01f, 0.5, 10, "%.3f", "Red about 1.8 V, green about 2.2 V, blue about 3.0 V. The colour of the glow follows it.");
            live |= rowD("Maximum current (A)", &p->value2, 0.001f, 0.001, 10, "%.4g", "An LED without a series resistor draws far more than this and burns out.");
            break;
        case PartType::Inductor: {
            double mh = p->value * 1e3;
            if (rowD("Inductance (mH)", &mh, 1.0f, 1e-6, 1e9, "%.4g")) { p->value = mh * 1e-3; live = true; }
            if (rowD("Initial current (A)", &p->value2, 0.01f, -1e4, 1e4, "%.4g", "Current in the coil when the simulation is reset.")) S.needRebuild = true;
            break;
        }
        case PartType::ACSource:
            live |= rowD("Amplitude (V)", &p->value, 0.05f, 0, 1e6, "%.3f");
            live |= rowD("Frequency (Hz)", &p->value2, 0.05f, 0.01, 200, "%.4g", "Above about 50 Hz the 1/240 s time step is too coarse to show the waveform.");
            ImGui::Text("%s = %s V", TR("RMS value"), num(p->value / std::sqrt(2.0), 4).c_str());
            break;
        case PartType::Rheostat:
            live |= rowD("Maximum resistance (\xCE\xA9)", &p->value, 0.5f, 0.01, 1e9, "%.4g");
            live |= rowD("Wiper position (0-1)", &p->value2, 0.005f, 0, 1, "%.3f");
            break;
        case PartType::Fuse: live |= rowD("Fuse rating (A)", &p->value, 0.01f, 1e-4, 1e4, "%.4g", "The fuse blows for good when the current exceeds this. Reset the simulation to replace it."); break;
        case PartType::CurrentSource: live |= rowD("Current (A)", &p->value, 0.001f, -1e4, 1e4, "%.4g"); break;
        default: break;
    }
    if (ImGui::Button(TR("part.rotate"))) { p->rot = (p->rot + 1) & 3; live = true; }
    ImGui::SameLine();
    if (ImGui::Button(TR("sb.delete"))) {
        int id = p->id;
        ImGui::PopID();
        S.scene.removePart(id);
        S.selPart = -1;
        rebuild();
        return;
    }
    if (const PartState* ps = S.sim.circuit().state(p->id)) {
        ImGui::SeparatorText(TR("part.now"));
        ImGui::Text("%s = %s V", TR("part.u"), num(ps->v, 5).c_str());
        if (p->type != PartType::Voltmeter) ImGui::Text("%s = %s A", TR("part.i"), num(ps->i, 5).c_str());
        if (p->type == PartType::Resistor || p->type == PartType::Bulb || p->type == PartType::Battery || p->type == PartType::Diode || p->type == PartType::LED || p->type == PartType::Rheostat || p->type == PartType::ACSource) ImGui::Text("%s = %s W", TR("part.p"), num(ps->power, 5).c_str());
        if (p->type == PartType::Inductor) ImGui::Text("%s = %s J", TR("part.e"), num(ps->energy, 4).c_str());
        if (p->type == PartType::Capacitor) ImGui::Text("%s = %s C,  %s = %s J", TR("part.q"), num(ps->charge, 4).c_str(), TR("part.e"), num(ps->energy, 4).c_str());
    }
    ImGui::PopID();
    if (live) S.needSync = true;
}

void panelInspector() {
    if (S.selJoint >= 0) { if (JointDesc* j = S.scene.findJoint(S.selJoint)) { panelJointInspector(j); return; } }
    if (S.selPart >= 0) { if (CircuitPart* p = S.scene.findPart(S.selPart)) { panelPartInspector(p); return; } }
    ObjectDesc* o = sel();
    SectionTitle(TR("insp.title"));
    if (!o) { TextDim("%s", TR("insp.none")); return; }
    bool structural = false, live = false;
    ImGui::PushID(o->id);
    char name[64];
    std::snprintf(name, sizeof name, "%s", o->name.c_str());
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputText("##name", name, sizeof name)) o->name = name;
    {
        float w = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        if (PillButton(TR("insp.dynamic"), o->type == BodyType::Dynamic, ImVec2(w, 0))) { o->type = BodyType::Dynamic; structural = true; }
        ImGui::SameLine();
        if (PillButton(TR("insp.static"), o->type == BodyType::Static, ImVec2(w, 0))) { o->type = BodyType::Static; structural = true; }
    }
    ImGui::SeparatorText(TR("insp.size"));
    switch (o->shape) {
        case ShapeType::Circle: structural |= rowD("insp.radius", &o->radius, 0.01f, 0.02, 1e4, "%.3f"); break;
        case ShapeType::Polygon: {
            structural |= rowD("insp.circumr", &o->radius, 0.01f, 0.05, 1e4, "%.3f");
            int sd = o->sides;
            ImGui::TextUnformatted(TR("insp.sides"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::SliderInt("##sides", &sd, 3, 8)) { o->sides = sd; structural = true; }
            break;
        }
        case ShapeType::Sector:
            structural |= rowD("insp.radius", &o->radius, 0.01f, 0.05, 1e4, "%.3f");
            structural |= rowD("insp.sweep", &o->sweepDeg, 0.5f, 5, 350, "%.1f");
            break;
        case ShapeType::Star: {
            structural |= rowD("insp.outerr", &o->radius, 0.01f, 0.05, 1e4, "%.3f");
            int sd = o->sides;
            ImGui::TextUnformatted(TR("insp.points"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::SliderInt("##pts", &sd, 3, 12)) { o->sides = sd; structural = true; }
            structural |= rowD("insp.inner", &o->innerRatio, 0.005f, 0.1, 0.95, "%.2f");
            break;
        }
        case ShapeType::Capsule:
            structural |= rowD("insp.length", &o->width, 0.01f, 0.05, 1e4, "%.3f");
            structural |= rowD("insp.diameter", &o->height, 0.01f, 0.05, 1e4, "%.3f");
            break;
        case ShapeType::Ellipse:
            structural |= rowD("insp.axisx", &o->width, 0.01f, 0.05, 1e4, "%.3f");
            structural |= rowD("insp.axisy", &o->height, 0.01f, 0.05, 1e4, "%.3f");
            break;
        case ShapeType::RightTriangle:
            if (o->type == BodyType::Static) {
                double hyp = std::sqrt(o->width * o->width + o->height * o->height);
                double ang = std::atan2(o->height, o->width) / DEG;
                bool chg = false;
                chg |= rowD("insp.slope", &ang, 0.1f, 1, 89, "%.3f", "insp.slope.tip");
                chg |= rowD("insp.slopelen", &hyp, 0.05f, 0.2, 1e4, "%.3f");
                if (chg) { o->width = hyp * std::cos(ang * DEG); o->height = hyp * std::sin(ang * DEG); structural = true; }
                if (ImGui::Checkbox(TR("insp.mirror"), &o->flip)) structural = true;
                break;
            }
            [[fallthrough]];
        case ShapeType::Box:
        case ShapeType::Triangle:
            structural |= rowD("insp.width", &o->width, 0.01f, 0.02, 1e4, "%.3f");
            structural |= rowD("insp.height", &o->height, 0.01f, 0.02, 1e4, "%.3f");
            if (o->shape == ShapeType::RightTriangle && ImGui::Checkbox(TR("insp.mirror"), &o->flip)) structural = true;
            break;
        case ShapeType::Chain: TextDim(TR("insp.chain"), (int)o->points.size()); break;
        case ShapeType::Freehand: TextDim(TR("insp.free"), shapeArea(*o)); break;
    }
    ImGui::SeparatorText(TR("insp.start"));
    if (o->shape != ShapeType::Chain) {
        ImGui::TextUnformatted(TR("insp.pos"));
        ImGui::SetNextItemWidth(-FLT_MIN);
        float pv[2] = {(float)o->pos.x, (float)o->pos.y};
        if (ImGui::DragFloat2("##pos", pv, 0.02f, -1e6f, 1e6f, "%.3f")) { o->pos = Vec2(pv[0], pv[1]); structural = true; }
    }
    if (o->type == BodyType::Dynamic) {
        double sp = o->vel.len(), dir = std::atan2(o->vel.y, o->vel.x) / DEG;
        bool c2 = rowIn("insp.speed", &sp, "%.6g", "insp.speed.tip");
        bool c3 = rowD("insp.dir", &dir, 0.5f, -360, 360, "%.1f");
        if (c2 || c3) {
            if (sp < 0) sp = 0;
            o->vel = Vec2(sp * std::cos(dir * DEG), sp * std::sin(dir * DEG));
            limitVel(*o);
            structural = true;
        }
        if (o->vel.len() > 1e5) {
            double g = 1.0 / std::sqrt(std::max(1e-18, 1.0 - o->vel.len2() / (kC * kC)));
            ImGui::PushStyleColor(ImGuiCol_Text, col::warn);
            ImGui::Text("v = %s c,   \xCE\xB3 = %s", num(o->vel.len() / kC, 6).c_str(), num(g, 6).c_str());
            ImGui::PopStyleColor();
        }
        structural |= rowD("insp.mass", &o->mass, 0.1f, 1e-6, 1e30, "%.4g", "insp.mass.tip");
    }
    ImGui::SeparatorText(TR("insp.look"));
    float cc4[4] = {o->color.r, o->color.g, o->color.b, o->color.a};
    if (ImGui::ColorEdit3("##color", cc4, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_PickerHueBar)) { o->color.r = cc4[0]; o->color.g = cc4[1]; o->color.b = cc4[2]; }
    ImGui::SameLine();
    if (ImGui::Button(TR("sb.duplicate"))) {
        ObjectDesc d = *o;
        d.name += " copy";
        d.pos += Vec2(0.6, 0.6);
        ObjectDesc& n = S.scene.add(d);
        selectOnly(n.id);
        structural = true;
    }
    ImGui::SameLine();
    if (ImGui::Button(TR("sb.delete"))) {
        int id = o->id;
        ImGui::PopID();
        S.scene.remove(id);
        selectOnly(-1);
        rebuild();
        return;
    }
    // ---- progressive disclosure
    ImGui::Spacing();
    if (PillButton(S.showMore ? TR("insp.less") : TR("insp.more"), S.showMore, ImVec2(-FLT_MIN, 0))) S.showMore = !S.showMore;
    if (S.showMore) {
        ImGui::SeparatorText(TR("insp.pose"));
        if (o->shape != ShapeType::Chain) {
            double ad = o->angle / DEG;
            if (rowD("insp.rot", &ad, 0.5f, -360, 360, "%.2f")) { o->angle = ad * DEG; structural = true; }
        }
        if (o->type == BodyType::Dynamic) {
            ImGui::TextUnformatted(TR("insp.vxy"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            double vx = o->vel.x, vy = o->vel.y;
            ImGui::PushID("vxy");
            bool a = InputD("##vx", &vx, "%.6g");
            bool b = InputD("##vy", &vy, "%.6g");
            ImGui::PopID();
            if (a || b) { o->vel = Vec2(vx, vy); limitVel(*o); structural = true; }
            structural |= rowD("insp.spin", &o->angVel, 0.02f, -1e4, 1e4, "%.3f", "insp.spin.tip");
            ImGui::SeparatorText(TR("insp.material"));
            if (o->shape == ShapeType::Circle) {
                std::string m0 = TR("inertia.disk"), m1 = TR("inertia.solid"), m2 = TR("inertia.hollow"), m3 = TR("inertia.ring"), m4 = TR("inertia.custom");
                const char* models[] = {m0.c_str(), m1.c_str(), m2.c_str(), m3.c_str(), m4.c_str()};
                int mi = (int)o->inertia;
                ImGui::TextUnformatted(TR("inertia.title"));
                HelpMarker(TR("inertia.tip"));
                ImGui::SetNextItemWidth(-FLT_MIN);
                if (ImGui::Combo("##inertia", &mi, models, 5)) { o->inertia = (InertiaModel)mi; live = true; }
                if (o->inertia == InertiaModel::Custom) live |= rowD("inertia.k", &o->inertiaCustom, 0.005f, 0.01, 5, "%.3f");
            }
            if (ImGui::Checkbox(TR("insp.fixrot"), &o->fixedRotation)) structural = true;
        }
        live |= rowD("insp.mus", &o->muStatic, 0.005f, 0, 5, "%.3f", "insp.mus.tip");
        live |= rowD("insp.muk", &o->muKinetic, 0.005f, 0, 5, "%.3f", "insp.muk.tip");
        live |= rowD("insp.bounce", &o->restitution, 0.005f, 0, 1, "%.3f", "insp.bounce.tip");
        if (o->type == BodyType::Dynamic) {
            ImGui::SeparatorText(TR("insp.air"));
            live |= rowD("insp.cd", &o->dragCd, 0.005f, 0, 5, "%.3f", "insp.cd.tip");
            live |= rowD("insp.area", &o->refArea, 0.005f, 0, 1e4, "%.4f");
            double uc = o->charge * 1e6;
            if (rowD("insp.charge", &uc, 0.05f, -1e9, 1e9, "%.4f", "insp.charge.tip")) { o->charge = uc * 1e-6; live = true; }
            ImGui::SeparatorText(TR("insp.magnetism"));
            live |= rowD("insp.magnet", &o->magnet, 5.0f, -1e9, 1e9, "%.4g", "insp.magnet.tip");
            if (o->magnet == 0) {
                live |= ImGui::Checkbox(TR("insp.ferro"), &o->ferro);
                if (o->ferro) live |= rowD("insp.ferroalpha", &o->ferroAlpha, 10.0f, 0, 1e9, "%.4g", "insp.ferroalpha.tip");
            }
            if (!S.scene.env.mutualGravity && o->mass >= 1e5) { ImGui::PushStyleColor(ImGuiCol_Text, col::textDim); ImGui::TextWrapped("%s", TR("insp.heavytip")); ImGui::PopStyleColor(); }
            ImGui::SeparatorText(TR("insp.force"));
            ImGui::TextUnformatted(TR("insp.fxy"));
            HelpMarker(TR("insp.fxy.tip"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            float fv[2] = {(float)o->force.x, (float)o->force.y};
            if (ImGui::DragFloat2("##force", fv, 1.0f, -1e9f, 1e9f, "%.2f")) { o->force = Vec2(fv[0], fv[1]); live = true; }
            live |= rowD("insp.torque", &o->torque, 0.5f, -1e9, 1e9, "%.2f");
        }
        ImGui::SeparatorText(TR("insp.explosive"));
        if (ImGui::Checkbox(TR("insp.explosive.on"), &o->explosive)) live = true;
        if (o->explosive) {
            double kg = o->blastEnergy / kTNT;
            if (rowD("insp.tnt", &kg, 0.001f, 1e-6, 1e9, "%.5g", "insp.tnt.tip")) { o->blastEnergy = kg * kTNT; live = true; }
            ImGui::Text("= %s J", num(o->blastEnergy, 5).c_str());
            live |= rowD("insp.fuse", &o->fuse, 0.05f, -1, 1e5, "%.2f", "insp.fuse.tip");
            int nf = o->fragments;
            ImGui::TextUnformatted(TR("insp.frags"));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::SliderInt("##frags", &nf, 3, 40)) { o->fragments = nf; live = true; }
            double fk = o->fragKinetic * 100, bs = o->blastShare * 100;
            if (rowD("insp.fragke", &fk, 0.5f, 0, 100, "%.0f %%")) { o->fragKinetic = fk / 100; if (o->fragKinetic + o->blastShare > 1) o->blastShare = 1 - o->fragKinetic; live = true; }
            if (rowD("insp.blast", &bs, 0.5f, 0, 100, "%.0f %%", "insp.blast.tip")) { o->blastShare = bs / 100; if (o->fragKinetic + o->blastShare > 1) o->fragKinetic = 1 - o->blastShare; live = true; }
            ImGui::Text("%s %.0f %%", TR("insp.heat"), std::max(0.0, 100.0 - fk - bs));
            if (ImGui::Button(TR("insp.detonate"))) { o->fuse = S.sim.time() + 1e-3; live = true; S.playing = true; }
        }
    }
    ImGui::PopID();
    if (structural) S.needRebuild = true;
    else if (live) S.needSync = true;
}

void panelForces() {
    SectionTitle(TR("forces.title"));
    // explosions in this run
    for (auto& ev : S.sim.explosions()) {
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(220, 90, 20, 255));
        ImGui::Text("%s  t = %s s", TR("forces.boom"), num(ev.time, 4).c_str());
        ImGui::PopStyleColor();
        ImGui::Text("  E = %s J,  %d %s", num(ev.energy, 5).c_str(), ev.fragments, TR("forces.frags"));
        ImGui::Text("  %s %s J", TR("forces.fragke"), num(ev.fragKinetic, 4).c_str());
        ImGui::Text("  %s %s J", TR("forces.blastE"), num(ev.blast, 4).c_str());
        ImGui::Text("  %s %s J", TR("forces.heat"), num(ev.heat, 4).c_str());
    }
    if (S.selected < 0) { TextDim("%s", TR("forces.select")); return; }
    const BodyState* st = S.sim.state(S.selected);
    if (!st || !st->dynamic) { TextDim("%s", TR("forces.static")); return; }
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(4, 3));
    if (ImGui::BeginTable("##forces", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("show", ImGuiTableColumnFlags_WidthFixed, 24 * dpiScale);
        ImGui::TableSetupColumn("comp", ImGuiTableColumnFlags_WidthFixed, 24 * dpiScale);
        ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("mag", ImGuiTableColumnFlags_WidthFixed, 66 * dpiScale);
        ImGui::TableSetupColumn("x", ImGuiTableColumnFlags_WidthFixed, 56 * dpiScale);
        ImGui::TableSetupColumn("y", ImGuiTableColumnFlags_WidthFixed, 56 * dpiScale);
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        ImGui::TableNextColumn(); ImGui::TextDisabled("%s", TR("forces.show"));
        ImGui::TableNextColumn(); ImGui::TextDisabled("xy");
        ImGui::TableNextColumn(); ImGui::TextDisabled("%s", TR("forces.vector"));
        ImGui::TableNextColumn(); ImGui::TextDisabled("|v|");
        ImGui::TableNextColumn(); ImGui::TextDisabled("x");
        ImGui::TableNextColumn(); ImGui::TextDisabled("y");
        static const char* kindKey[13] = {"vec.weight", "vec.normal", "vec.friction", "vec.drag", "vec.applied", "vec.electric", "vec.gravity", "vec.buoyancy", "vec.constraint", "vec.net", "vec.vel", "vec.acc", "vec.mom"};
        for (int i = 0; i < 13; i++) {
            VecKind& k = S.kinds[i];
            Vec2 v = vecOf(*st, i);
            if ((i == 6 || i == 7 || i == 8) && v.len() < 1e-12 && !k.show) continue;
            ImGui::TableNextRow();
            ImGui::PushID(i);
            ImGui::TableNextColumn();
            ImGui::PushStyleColor(ImGuiCol_CheckMark, k.color);
            ImGui::Checkbox("##s", &k.show);
            ImGui::PopStyleColor();
            ImGui::TableNextColumn();
            ImGui::PushStyleColor(ImGuiCol_CheckMark, k.color);
            ImGui::Checkbox("##c", &k.comp);
            ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", TR("forces.comp.tip"));
            ImGui::TableNextColumn();
            ImGui::PushStyleColor(ImGuiCol_Text, k.color);
            ImGui::PushFont(fonts.bold);
            ImGui::Text("%s", k.key);
            ImGui::PopFont();
            ImGui::PopStyleColor();
            ImGui::SameLine();
            ImGui::TextUnformatted(TR(kindKey[i]));
            ImGui::TableNextColumn(); ImGui::Text("%s", num(v.len(), 4).c_str());
            ImGui::TableNextColumn(); ImGui::Text("%s", num(v.x, 4).c_str());
            ImGui::TableNextColumn(); ImGui::Text("%s", num(v.y, 4).c_str());
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::PopStyleVar();
    TextDim("%s", TR("forces.units"));
    ImGui::Spacing();
    ImGui::SeparatorText(TR("forces.numbers"));
    ImGui::Text("%s  m = %s kg", TR("forces.mass"), num(st->mass, 6).c_str());
    ImGui::Text("%s |v| = %s m/s", TR("forces.speed"), num(st->vel.len(), 9).c_str());
    if (st->vel.len() > 1e5) {
        ImGui::PushStyleColor(ImGuiCol_Text, col::warn);
        ImGui::Text("v / c = %s,   \xCE\xB3 = %s", num(st->vel.len() / kC, 9).c_str(), num(st->gamma, 9).c_str());
        ImGui::PopStyleColor();
    }
    ImGui::Text("%s |a| = %s m/s\xC2\xB2", TR("forces.acc"), num(st->accel.len(), 5).c_str());
    ImGui::Text("%s \xCF\x89 = %s rad/s", TR("forces.spin"), num(st->angVel, 4).c_str());
    ImGui::Text("%s %s J", TR("forces.ketrans"), num(st->keTrans, 5).c_str());
    ImGui::Text("%s %s J", TR("forces.kerot"), num(st->keRot, 5).c_str());
    ImGui::Text("%s %s J", TR("forces.pe"), num(st->pe, 5).c_str());
    ImGui::Text("%s %s J", TR("forces.etotal"), num(st->keTrans + st->keRot + st->pe, 6).c_str());
    ImGui::Text("%s L = %s kg\xC2\xB7m\xC2\xB2/s", TR("forces.angmom"), num(st->angMomentum, 5).c_str());
    if (st->f.inContact) {
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, st->f.frictionStatic ? col::good : col::warn);
        ImGui::Text("%s: %s", TR("forces.friction"), st->f.frictionStatic ? TR("forces.fric.static") : TR("forces.fric.kinetic"));
        ImGui::PopStyleColor();
        ImGui::Text("%s \xCE\xBC\xC2\xB7N = %s N", TR("forces.maxfric"), num(st->f.frictionLimit, 5).c_str());
    }
    double ma = st->mass * st->accel.len();
    ImGui::Text("\xCE\xA3" "F = %s N,   m\xC2\xB7" "a = %s N", num(st->f.net.len(), 5).c_str(), num(ma, 5).c_str());
    if (std::fabs(st->f.torque) > 1e-12) ImGui::Text("%s \xCF\x84 = %s N\xC2\xB7m", TR("forces.torque"), num(st->f.torque, 5).c_str());
}

// ---------------------------------------------------------------- toolbar / canvas
// translucent liquid with an animated surface; drawn over the bodies so submerged parts look submerged
void drawLiquid(ImDrawList* dl) {
    const Environment& e = S.sim.environment();
    if (e.fluidDensity <= 0) return;
    const auto& L = phys::liquids();
    const auto& li = L[std::clamp(e.fluidKind, 0, (int)L.size() - 1)];
    float y0 = S.view.toScreen(0, e.fluidLevel).y;
    if (y0 > S.view.b.y) return;
    float top = std::max(y0, S.view.a.y);
    double t = ImGui::GetTime();
    float visc = (float)std::clamp(std::log10(std::max(1e-4, e.fluidViscosity) * 1000.0) / 5.0, 0.0, 1.0);   // thick liquids ripple slowly
    float amp = (3.0f - 2.2f * visc) * dpiScale, spd = 1.8f - 1.3f * visc;
    std::vector<ImVec2> top_pts;
    float x0 = S.view.a.x, x1 = S.view.b.x, step = 10 * dpiScale;
    for (float x = x0; x <= x1 + step; x += step)
        top_pts.push_back(ImVec2(x, y0 + amp * (std::sin(x * 0.020f + (float)t * spd) + 0.5f * std::sin(x * 0.047f - (float)t * spd * 1.3f))));
    if (y0 < S.view.a.y) { top_pts.clear(); top_pts.push_back(ImVec2(x0, top)); top_pts.push_back(ImVec2(x1, top)); }
    ImU32 body = IM_COL32(li.r, li.g, li.b, (int)(li.a * 0.55f));
    ImU32 deep = IM_COL32(li.r * 3 / 4, li.g * 3 / 4, li.b * 3 / 4, li.a);
    // body of the liquid: vertical gradient quad strips
    for (size_t i = 0; i + 1 < top_pts.size(); i++) {
        ImVec2 a = top_pts[i], b = top_pts[i + 1];
        dl->AddRectFilledMultiColor(ImVec2(a.x, a.y), ImVec2(b.x + 1, S.view.b.y), body, body, deep, deep);
    }
    // glassy surface highlight
    if (top_pts.size() >= 2) {
        dl->AddPolyline(top_pts.data(), (int)top_pts.size(), IM_COL32(255, 255, 255, 190), 0, 2.0f * dpiScale);
        for (auto& p : top_pts) p.y += 3.5f * dpiScale;
        dl->AddPolyline(top_pts.data(), (int)top_pts.size(), IM_COL32(255, 255, 255, 55), 0, 5.0f * dpiScale);
    }
}

void drawCanvas(ImVec2 size) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##canvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
    S.view.a = p0;
    S.view.b = ImVec2(p0.x + size.x, p0.y + size.y);
    if (S.fitPending) { fitView(); S.fitPending = false; }
    if (S.follow && S.selected >= 0) {
        if (const BodyState* st = S.sim.state(S.selected)) { S.view.cx = st->pos.x; S.view.cy = st->pos.y; }
    }
    dl->AddRectFilled(S.view.a, S.view.b, col::canvas, 8);
    if (S.showGrid) drawGrid(dl, S.view, true, true);
    dl->PushClipRect(S.view.a, S.view.b, true);
    if (S.showE || S.showV) drawElectricOverlay(dl);
    if (S.showMag) drawMagneticOverlay(dl);

    // trails
    if (S.showTrails) {
        for (int id : S.sim.ids()) {
            const auto& tr = S.sim.trail(id);
            if (tr.size() < 2) continue;
            const ObjectDesc* o = S.sim.desc(id);
            if (!o) continue;
            std::vector<ImVec2> pts;
            pts.reserve(tr.size());
            for (auto& p : tr) pts.push_back(S.view.toScreen(p.x, p.y));
            dl->AddPolyline(pts.data(), (int)pts.size(), toU32(o->color, 0.55f), 0, 2.0f);
        }
    }
    // static first, then dynamic
    {
        auto ids = S.sim.ids();
        for (int pass = 0; pass < 2; pass++)
            for (int id : ids) {
                const ObjectDesc* o = S.sim.desc(id);
                const BodyState* st = S.sim.state(id);
                if (!o || !st) continue;
                if ((o->type == BodyType::Static) != (pass == 0)) continue;
                drawObject(dl, *o, *st, isSel(id));
            }
    }
    drawLiquid(dl);
    drawJoints(dl);
    drawCircuit(dl);
    drawExplosions(dl);
    // contacts
    if (S.showContacts) {
        for (int id : S.sim.ids())
            for (auto& c : S.sim.contacts(id)) {
                ImVec2 p = S.view.toScreen(c.point.x, c.point.y);
                dl->AddCircleFilled(p, 3.5f * dpiScale, c.slipping ? IM_COL32(232, 140, 20, 255) : IM_COL32(30, 150, 85, 255));
                dl->AddCircle(p, 3.5f * dpiScale, IM_COL32(255, 255, 255, 255), 0, 1.2f);
            }
    }
    // vectors
    for (auto& o : S.scene.objects) {
        if (o.type != BodyType::Dynamic) continue;
        if (!S.allVectors && o.id != S.selected) continue;
        const BodyState* st = S.sim.state(o.id);
        if (st) drawVectorsFor(dl, o, *st);
    }
    drawTorqueOverlay(dl);
    // edit-time handles for the selected body
    if (ObjectDesc* so = sel()) {
        if (so->type == BodyType::Dynamic && S.sim.time() == 0 && S.tool == Tool::Select) {
            ImVec2 c = S.view.toScreen(so->pos.x, so->pos.y);
            ImVec2 tip(c.x + (float)(so->vel.x * 12 * dpiScale), c.y - (float)(so->vel.y * 12 * dpiScale));
            float len = std::sqrt((tip.x - c.x) * (tip.x - c.x) + (tip.y - c.y) * (tip.y - c.y));
            if (len > 18 * dpiScale) {
                drawArrow(dl, c, tip, IM_COL32(47, 107, 230, 200), 2.0f, 10 * dpiScale);
                dl->AddCircleFilled(tip, 6 * dpiScale, IM_COL32(255, 255, 255, 255));
                dl->AddCircle(tip, 6 * dpiScale, IM_COL32(47, 107, 230, 255), 0, 2.2f);
            }
        }
    }
    // drawing in progress
    if (S.tool == Tool::DrawSurface) {
        std::vector<ImVec2> pts;
        for (auto& p : S.drawPts) pts.push_back(S.view.toScreen(p.x, p.y));
        if (hovered) pts.push_back(ImGui::GetIO().MousePos);
        if (pts.size() >= 2) dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(88, 96, 114, 255), 0, 3.5f);
        for (auto& p : S.drawPts) dl->AddCircleFilled(S.view.toScreen(p.x, p.y), 4, col::accent);
    }
    if (S.tool == Tool::DrawFree && S.drawPts.size() >= 2) {
        std::vector<ImVec2> pts;
        for (auto& p : S.drawPts) pts.push_back(S.view.toScreen(p.x, p.y));
        dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(40, 120, 230, 255), 0, 3.0f);
        dl->AddLine(pts.back(), pts.front(), IM_COL32(40, 120, 230, 120), 1.5f);
    }
    if (S.tool == Tool::Joint && S.jointPending) {
        ImVec2 a = S.view.toScreen(S.jointAnchorA.x, S.jointAnchorA.y);
        dl->AddCircleFilled(a, 6 * dpiScale, col::accent);
        dl->AddLine(a, ImGui::GetIO().MousePos, withAlpha(col::accent, 200), 2.5f * dpiScale);
    }
    if (S.tool == Tool::PlacePart && hovered) {
        CircuitPart gp = defaultPart(S.partKind, Vec2(std::round(toV(ImGui::GetIO().MousePos).x * 10) / 10, std::round(toV(ImGui::GetIO().MousePos).y * 10) / 10));
        dl->PushClipRect(S.view.a, S.view.b, true);
        drawPart(dl, gp);
        dl->PopClipRect();
    }
    if ((S.tool == Tool::Place || S.tool == Tool::Joint) && hovered) {
        ImVec2 m = ImGui::GetIO().MousePos;
        dl->AddCircle(m, 10, col::accent, 0, 2);
        dl->AddLine(ImVec2(m.x - 14, m.y), ImVec2(m.x + 14, m.y), col::accent, 1.5f);
        dl->AddLine(ImVec2(m.x, m.y - 14), ImVec2(m.x, m.y + 14), col::accent, 1.5f);
    }
    dl->PopClipRect();
    dl->AddRect(S.view.a, S.view.b, col::border, 8, 0, 1.5f);

    // scale bar and cursor coordinates
    {
        double step = niceStep(110.0 * dpiScale / S.view.sx);
        float len = (float)(step * S.view.sx);
        ImVec2 b(S.view.a.x + 14, S.view.b.y - 18 * dpiScale);
        dl->AddLine(b, ImVec2(b.x + len, b.y), col::text, 2);
        dl->AddLine(ImVec2(b.x, b.y - 4), ImVec2(b.x, b.y + 4), col::text, 2);
        dl->AddLine(ImVec2(b.x + len, b.y - 4), ImVec2(b.x + len, b.y + 4), col::text, 2);
        char t[48];
        std::snprintf(t, sizeof t, "%s m", tickLabel(step, step).c_str());
        dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(b.x + len + 8, b.y - 8), col::text, t);
        if (hovered) {
            Vec2 m = toV(ImGui::GetIO().MousePos);
            char cb[64];
            std::snprintf(cb, sizeof cb, "x = %.2f m   y = %.2f m", m.x, m.y);
            ImVec2 ts = fonts.small->CalcTextSizeA(fonts.small->FontSize, FLT_MAX, 0, cb);
            dl->AddText(fonts.small, fonts.small->FontSize, ImVec2(S.view.b.x - ts.x - 12, S.view.b.y - ts.y - 8), col::textDim, cb);
        }
    }
    // toast
    if (ImGui::GetTime() < S.toastUntil) {
        ImVec2 ts = ImGui::CalcTextSize(S.toast.c_str());
        ImVec2 p(S.view.a.x + (size.x - ts.x) * 0.5f, S.view.a.y + 12);
        dl->AddRectFilled(ImVec2(p.x - 12, p.y - 6), ImVec2(p.x + ts.x + 12, p.y + ts.y + 6), IM_COL32(35, 40, 55, 235), 8);
        dl->AddText(p, IM_COL32(255, 255, 255, 255), S.toast.c_str());
    }
    handleCanvasInput(dl, hovered, active);
}

void toolbar() {
    bool atStart = S.sim.time() == 0;
    ImVec2 bsz(0, 0);
    if (PillButton(S.playing ? Icon::Pause : Icon::Play, S.playing ? TR("tb.pause") : TR("tb.play"), S.playing, ImVec2(86 * dpiScale, 0))) S.playing = !S.playing;
    ImGui::SameLine();
    if (ImGui::Button(TR("tb.step"))) { S.playing = false; S.sim.step(); }
    ImGui::SameLine();
    if (ImGui::Button(TR("tb.reset"))) { S.sim.reset(); S.playing = false; resetRefs(); }
    ImGui::SameLine();
    if (ImGui::Button(TR("tb.fit"))) S.fitPending = true;
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    ImGui::TextUnformatted(TR("tb.speed"));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(120 * dpiScale);
    ImGui::SliderFloat("##speed", &S.speed, 0.05f, 4.0f, "\xC3\x97 %.2f", ImGuiSliderFlags_Logarithmic);
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    double tcur = S.sim.time();
    S.maxTime = std::max(S.maxTime, tcur);
    ImGui::TextUnformatted(TR("tb.time"));
    ImGui::SameLine();
    float tf = (float)tcur;
    ImGui::SetNextItemWidth(std::max(160.0f * dpiScale, ImGui::GetContentRegionAvail().x - 230 * dpiScale));
    float tmax = (float)std::max(S.maxTime, 1.0);
    if (ImGui::SliderFloat("##time", &tf, 0, tmax, "%.2f s")) {
        S.playing = false;
        seek(tf);
        resetRefs();
    }
    ImGui::SameLine();
    TextDim("%s", atStart ? TR("tb.edit") : TR("tb.running"));
    (void)bsz;
}

}  // namespace

SandboxLink sandboxLink() {
    SandboxLink l;
    if (!S.inited || S.selected < 0) return l;
    const BodyState* st = S.sim.state(S.selected);
    const ObjectDesc* o = S.scene.find(S.selected);
    if (!st || !o || !st->dynamic) return l;
    l.has = true;
    l.mass = st->mass;
    l.speed = st->vel.len();
    l.vx = st->vel.x; l.vy = st->vel.y;
    l.height = st->pos.y;
    l.radius = o->radius;
    l.charge = o->charge;
    l.g = S.scene.env.g;
    l.accel = st->accel.len();
    l.force = st->f.net.len();
    l.ke = st->keTrans + st->keRot;
    l.pe = st->pe;
    l.rho = S.scene.env.airDensity;
    l.area = o->refArea > 0 ? o->refArea : autoRefArea(*o);
    l.mu = o->muKinetic;
    l.momentum = st->momentum.len();
    if (st->f.inContact && st->f.surfaceNormal.len() > 0.5) {
        Vec2 n = st->f.surfaceNormal.unit();
        double c = std::clamp(std::fabs(n.dot(S.scene.env.gravityVec().unit() * -1.0)), 0.0, 1.0);
        l.angleDeg = std::acos(c) / DEG;
    }
    return l;
}

// ---------------------------------------------------------------- shell API
const std::vector<TemplateInfo>& sandboxTemplates() {
    static const std::vector<TemplateInfo> t = {
        {"blank", (int)Icon::Blank, 0x8E8E93},   {"ramp", (int)Icon::Ramp, 0x0A84FF},        {"lever", (int)Icon::Lever, 0xFF9F0A},
        {"collision", (int)Icon::Collision, 0xFF453A}, {"pendulum", (int)Icon::Pendulum, 0x30B94D}, {"magnets", (int)Icon::Magnet, 0xC2185B},
        {"explosion", (int)Icon::Explosion, 0xFF6A00}, {"gravity", (int)Icon::Space, 0xAF52DE}};
    return t;
}
void sandboxEnsureInit() {
    if (S.inited) return;
    S.inited = true;
    loadPreset(std::getenv("FIZLAB_PRESET") ? std::atoi(std::getenv("FIZLAB_PRESET")) : 1);
    resetRefs();
}
void sandboxNew(int idx) {
    sandboxEnsureInit();
    static const int map[] = {0, 1, 14, 7, 15, 26, 20, 21};
    loadPreset(map[std::clamp(idx, 0, 7)]);
    if (idx == 0) { S.scene.name = "Untitled"; resetHistory(); }
    resetRefs();
}
bool sandboxLoadText(const std::string& text, const std::string& path) {
    sandboxEnsureInit();
    Scene sc;
    std::string err;
    if (!sceneFromText(sc, text, &err)) {
        say(lang::Tf("toast.openfail", {plat::baseName(path)}));
        return false;
    }
    S.scene = sc;
    migrateCircuits();
    S.filePath = path;
    rebuild();
    S.playing = false;
    selectFirstDynamic();
    S.fitPending = true;
    resetRefs();
    S.envIdx = (int)envPresetNames().size() - 1;
    auto names = envPresetNames();
    for (size_t i = 0; i < names.size(); i++)
        if (names[i] == S.scene.env.presetName) S.envIdx = (int)i;
    resetHistory();
    return true;
}
bool sandboxOpen(const std::string& path) {
    std::string text;
    if (!plat::readFile(path, text)) {
        sandboxEnsureInit();
        say(lang::Tf("toast.openfail", {plat::baseName(path)}));
        return false;
    }
    return sandboxLoadText(text, path);
}
void sandboxSetSaved(const std::string& path) {
    sandboxEnsureInit();
    S.filePath = path;
    S.committed = S.savedText = sceneToText(S.scene);
}
static bool writeScene(const std::string& path) {
    std::string text = sceneToText(S.scene);
    if (!plat::writeFile(path, text)) {
        say(lang::Tf("toast.savefail", {plat::baseName(path)}));
        return false;
    }
    S.filePath = path;
    S.committed = S.savedText = text;
    addRecent(path);
    say(lang::Tf("toast.saved", {plat::baseName(path)}));
    return true;
}
void sandboxSave(bool saveAs, std::function<void(bool)> done) {
    sandboxEnsureInit();
    if (S.filePath.empty() || saveAs) {
        std::string start = S.filePath.empty() ? (S.scene.name.empty() ? std::string("simulation") : S.scene.name) + ".sps" : S.filePath;
        FileDialog(true, "Sava's Physics Simulator", "sps", start, [done](const std::string& path) {
            bool ok = !path.empty() && writeScene(path);
            if (done) done(ok);
        });
        return;
    }
    bool ok = writeScene(S.filePath);
    if (done) done(ok);
}
bool sandboxDirty() { return S.inited && S.historyInit && S.committed != S.savedText; }
std::string sandboxName() {
    if (!S.filePath.empty()) return plat::baseName(S.filePath);
    return S.scene.name.empty() ? "Untitled" : S.scene.name;
}
std::string sandboxPath() { return S.filePath; }
std::string sandboxSnapshot() { return sceneToText(S.scene); }
bool sandboxRestore(const std::string& text, const std::string& originalPath) {
    sandboxEnsureInit();
    Scene sc;
    if (!sceneFromText(sc, text)) return false;
    S.scene = sc;
    migrateCircuits();
    S.filePath = originalPath;
    rebuild();
    selectFirstDynamic();
    S.fitPending = true;
    resetRefs();
    resetHistory();
    S.savedText = "\x01recovered";   // keeps the document marked as unsaved
    return true;
}
int sandboxChangeCounter() { return S.changeCounter; }
bool sandboxCanUndo() { return !S.undoStack.empty(); }
bool sandboxCanRedo() { return !S.redoStack.empty(); }
void sandboxUndo() { doUndo(); }
void sandboxRedo() { doRedo(); }
bool sandboxEdit(EditCmd c, bool run) {
    pruneSel();
    bool hasSel = !S.multi.empty() || S.selPart >= 0 || S.selJoint >= 0;
    switch (c) {
        case EditCmd::Undo: if (run) doUndo(); return !S.undoStack.empty();
        case EditCmd::Redo: if (run) doRedo(); return !S.redoStack.empty();
        case EditCmd::Cut: if (run) copySelection(true); return !S.multi.empty();
        case EditCmd::Copy: if (run) copySelection(false); return !S.multi.empty();
        case EditCmd::Paste: { const char* cb = ImGui::GetClipboardText(); bool ok = cb && std::strncmp(cb, "sps-scene", 9) == 0; if (run && ok) pasteText(cb, nullptr); return ok; }
        case EditCmd::Delete: if (run) deleteSelection(); return hasSel;
        case EditCmd::SelectAll: if (run) selectAll(); return !S.scene.objects.empty();
    }
    return false;
}
void sandboxMarkSaved() { S.savedText = S.committed; }

void tabSandbox() {
    sandboxEnsureInit();
    ImGuiIO& io = ImGui::GetIO();
    // keyboard shortcuts
    historyTick();
    if (!io.WantTextInput && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
        bool ctrl = io.KeyCtrl;
        if (ctrl) {
            if (ImGui::IsKeyPressed(ImGuiKey_C, false)) copySelection(false);
            if (ImGui::IsKeyPressed(ImGuiKey_X, false)) copySelection(true);
            if (ImGui::IsKeyPressed(ImGuiKey_V, false)) {
                const char* cb = ImGui::GetClipboardText();
                Vec2 m = toV(io.MousePos);
                bool over = io.MousePos.x >= S.view.a.x && io.MousePos.x <= S.view.b.x && io.MousePos.y >= S.view.a.y && io.MousePos.y <= S.view.b.y;
                if (cb) pasteText(cb, over ? &m : nullptr);
            }
            if (ImGui::IsKeyPressed(ImGuiKey_A, false)) selectAll();
            if (ImGui::IsKeyPressed(ImGuiKey_D, false)) duplicateSelection();
        } else {
            if (ImGui::IsKeyPressed(ImGuiKey_Space, false)) S.playing = !S.playing;
            if (ImGui::IsKeyPressed(ImGuiKey_R, false)) { S.sim.reset(); S.playing = false; resetRefs(); }
            if (ImGui::IsKeyPressed(ImGuiKey_Period)) { S.playing = false; S.sim.step(); }
            if (ImGui::IsKeyPressed(ImGuiKey_Home, false)) S.fitPending = true;
            // camera: WASD / arrows pan, Q/E (or -/+) zoom
            float dt = std::min(io.DeltaTime, 0.05f);
            double worldH = (S.view.b.y - S.view.a.y) / S.view.sy;
            double v = worldH * 0.8 * (io.KeyShift ? 3.0 : 1.0) * dt;
            if (ui::tutorialActive()) v = 0;
            double dx = 0, dy = 0;
            if (ImGui::IsKeyDown(ImGuiKey_A) || ImGui::IsKeyDown(ImGuiKey_LeftArrow)) dx -= v;
            if (ImGui::IsKeyDown(ImGuiKey_D) || ImGui::IsKeyDown(ImGuiKey_RightArrow)) dx += v;
            if (ImGui::IsKeyDown(ImGuiKey_W) || ImGui::IsKeyDown(ImGuiKey_UpArrow)) dy += v;
            if (ImGui::IsKeyDown(ImGuiKey_S) || ImGui::IsKeyDown(ImGuiKey_DownArrow)) dy -= v;
            if (dx != 0 || dy != 0) { S.view.cx += dx; S.view.cy += dy; S.follow = false; }
            double z = 1.0;
            if (ImGui::IsKeyDown(ImGuiKey_E) || ImGui::IsKeyDown(ImGuiKey_Equal) || ImGui::IsKeyDown(ImGuiKey_KeypadAdd)) z *= std::pow(2.2, dt);
            if (ImGui::IsKeyDown(ImGuiKey_Q) || ImGui::IsKeyDown(ImGuiKey_Minus) || ImGui::IsKeyDown(ImGuiKey_KeypadSubtract)) z /= std::pow(2.2, dt);
            if (z != 1.0) { S.view.sx *= z; S.view.sy *= z; }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace)) deleteSelection();
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) { S.tool = Tool::Select; S.drawPts.clear(); selectOnly(-1); }
    }
    // advance the simulation
    if (S.playing) {
        S.sim.advance(std::min<double>(io.DeltaTime, 0.05), S.speed);
        S.maxTime = std::max(S.maxTime, S.sim.time());
    }

    ImVec2 avail = ImGui::GetContentRegionAvail();
    float leftW = 300 * dpiScale, rightW = 380 * dpiScale;
    float centerW = avail.x - leftW - rightW - 2 * ImGui::GetStyle().ItemSpacing.x;

    ImGui::BeginChild("##left", ImVec2(leftW, avail.y), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    panelScene();
    ImGui::Spacing();
    panelAdd();
    ImGui::Spacing();
    panelObjects();
    ImGui::Spacing();
    if (Section("Environment")) panelEnvironment();
    if (Section("Display", false)) panelDisplay();
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("##center", ImVec2(centerW, avail.y), false);
    toolbar();
    float gh = S.showGraphs ? 215.0f * dpiScale : 0;
    ImVec2 ca = ImGui::GetContentRegionAvail();
    float hintH = ImGui::GetTextLineHeightWithSpacing() * 1.2f;
    drawCanvas(ImVec2(ca.x, std::max(120.0f, ca.y - gh - hintH - (S.showGraphs ? 38.0f * dpiScale : 30.0f * dpiScale))));
    ImGui::PushStyleColor(ImGuiCol_Text, col::textDim);
    ImGui::PushFont(fonts.small);
    ImGui::TextUnformatted(TR("sb.helpline"));
    ImGui::PopFont();
    ImGui::PopStyleColor();
    ImGui::Checkbox(TR("graph.show"), &S.showGraphs);
    if (S.showGraphs) {
        ImGui::SameLine();
        std::string k0 = TR("graph.vel"), k1 = TR("graph.pos"), k2 = TR("graph.acc"), k3 = TR("graph.energy"), k4 = TR("graph.forces");
        const char* kinds[] = {k0.c_str(), k1.c_str(), k2.c_str(), k3.c_str(), k4.c_str()};
        ImGui::SetNextItemWidth(150 * dpiScale);
        ImGui::Combo("##gk", &S.graphKind, kinds, 5);
        drawGraphs(ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y - 2));
    }
    ImGui::EndChild();
    ImGui::SameLine();

    ImGui::BeginChild("##right", ImVec2(rightW, avail.y), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    panelInspector();
    ImGui::Spacing();
    panelForces();
    ImGui::EndChild();

    if (S.needRebuild) {
        bool was = S.playing;
        (void)was;
        rebuild();
        resetRefs();
    } else if (S.needSync) sync();
}

}  // namespace ui
