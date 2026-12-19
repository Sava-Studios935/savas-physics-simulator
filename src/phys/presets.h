// Environment presets, scene presets and small object builders.
#pragma once
#include "scene.h"
#include <string>
#include <utility>
#include <vector>

namespace phys {

std::vector<std::string> envPresetNames();
Environment envPreset(const std::string& name);  // "Custom" returns Earth defaults

struct ScenePresetInfo {
    std::string name;
    std::string description;
};
std::vector<ScenePresetInfo> scenePresets();
Scene makeScenePreset(int index);

// ---- builders
ObjectDesc makeBall(Vec2 pos, double radius, double mass, Color4 c = Color4());
ObjectDesc makeBlock(Vec2 pos, double w, double h, double mass, Color4 c = Color4());
ObjectDesc makeFloor(double y = 0, double halfWidth = 100, double thickness = 1.0);
// Static right-triangle ramp. angleDeg = slope angle, hyp = length of the slope surface.
// risesToRight=false: high end on the left, slope goes down to the right. bottom = lowest point of the slope surface.
ObjectDesc makeRamp(double angleDeg, double hyp, Vec2 bottom, bool risesToRight = false);
// Point on the ramp surface at distance s from its lower end (towards the top), pushed `offset` along the outward normal.
Vec2 rampPoint(const ObjectDesc& ramp, double s, double offset);
Vec2 rampDown(const ObjectDesc& ramp);    // unit vector pointing down the slope
Vec2 rampNormal(const ObjectDesc& ramp);  // outward unit normal of the slope
// Static chain surface helpers (points are relative to `origin`)
ObjectDesc makeChain(const std::vector<Vec2>& worldPoints);
std::vector<Vec2> halfPipePoints(Vec2 centre, double radius, int segments = 48);
std::vector<Vec2> sinePoints(Vec2 start, double length, double amplitude, double wavelength, int segments = 200);

}  // namespace phys
