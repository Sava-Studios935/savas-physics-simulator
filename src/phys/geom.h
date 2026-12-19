// 2D polygon geometry: area/inertia, triangulation, convex decomposition, clipping, shape outlines.
#pragma once
#include "scene.h"
#include <array>
#include <vector>

namespace phys {

using Poly = std::vector<Vec2>;

double polyArea(const Poly& p);            // signed area, CCW positive
Vec2 polyCentroid(const Poly& p);
double polyPolarMoment(const Poly& p);     // integral of r^2 dA about the origin (CCW polygon)
void makeCCW(Poly& p);
bool isConvex(const Poly& p);
bool isSimple(const Poly& p);              // no self intersections
Poly convexHull(Poly pts);
std::vector<std::array<int, 3>> triangulate(const Poly& ccw);        // ear clipping, empty on failure
std::vector<Poly> convexDecompose(const Poly& ccw, int maxVerts = 24);  // Hertel-Mehlhorn; falls back to the hull
Poly clipY(const Poly& convex, double level, bool keepBelow);       // clip a convex polygon by the line y = level

Poly ellipseOutline(double a, double b, int n = 40);                  // semi-axes a, b
Poly sectorOutline(double R, double sweepRad, int n = 36);            // pie slice (apex at origin, symmetric about +x)
Poly starOutline(double R, double innerRatio, int k);
Poly capsuleOutline(double length, double diameter, int nCap = 10);   // total length incl. caps

}  // namespace phys
