// Free-form 2D ray optics for the Optics sandbox: mirrors (flat and curved), ideal thin lenses, glass prisms / blocks / balls
// with Snell refraction, total internal reflection, Fresnel reflection and colour dispersion, beam splitters and screens.
// Non-paraxial: every ray is traced exactly (vector form of Snell's law).
#pragma once
#include <cstddef>
#include <vector>

namespace phys {
namespace rt {

struct V2 { double x = 0, y = 0; };

enum class Kind { Mirror, CurvedMirror, Lens, Screen, Splitter, Polygon, Ball };

struct Element {
    Kind kind = Kind::Mirror;
    V2 pos;                    // centre (mirror/lens/screen/splitter/polygon/ball) or vertex (curved mirror)
    double angle = 0;          // rotation, radians (CurvedMirror: direction from the vertex towards the centre of curvature)
    double size = 4.0;         // length (segments), aperture (curved mirror, lens), circumradius (polygon), radius (ball)
    double n = 1.5;            // refractive index at 589 nm (polygon, ball)
    double dispersion = 1.0;   // multiplier of the Cauchy coefficient (0 = no dispersion)
    double f = 3.0;            // focal length (lens; negative = diverging)
    double R = 8.0;            // radius of curvature (curved mirror)
    int sides = 3;             // polygon: number of sides (4 = rectangle with `aspect`)
    double aspect = 1.0;       // polygon: stretch along the local x axis
};

enum class SourceType { Ray, Beam, Fan, Point };

struct Source {
    SourceType type = SourceType::Beam;
    V2 pos;
    double angle = 0;          // direction, radians
    int count = 5;             // number of rays
    double width = 2.0;        // Beam: width of the parallel bundle
    double spread = 0.5;       // Fan: full opening angle, radians
    double wavelength = 550;   // nm
    bool white = false;        // white light = 7 wavelengths from 400 to 700 nm
    double intensity = 1.0;
};

struct Options {
    bool fresnel = true;       // partial reflection at glass surfaces
    bool dispersion = true;
    int maxDepth = 12;         // surfaces per ray
    double minIntensity = 0.01;
    size_t maxSegments = 60000;
    double range = 120.0;      // free rays are drawn this far
};

struct Segment { V2 a, b; double wavelength = 550, intensity = 1; };

struct Interaction {           // what happened to the probe ray (the middle ray of the first source) at each surface
    int element = -1;
    V2 p;
    const char* what = "";     // "reflection", "refraction", "total internal reflection", "lens", "absorbed", "split"
    double thetaI = 0, thetaT = 0;   // angles from the normal, radians (thetaT = reflection angle for mirrors)
    double n1 = 1, n2 = 1;
};

struct Result {
    std::vector<Segment> segments;
    std::vector<Interaction> probe;
    std::vector<std::vector<double>> screenBins;   // per element, 48 bins along the screen (0 for non-screens)
    std::vector<double> screenTotal;
    bool truncated = false;
};

double refractiveIndex(const Element& e, double wavelengthNm, bool dispersion);
// Corners of a polygon element in world coordinates.
std::vector<V2> polygonCorners(const Element& e);
Result trace(const std::vector<Source>& sources, const std::vector<Element>& elements, const Options& opt);

}  // namespace rt
}  // namespace phys
