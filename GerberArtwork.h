#pragma once
#include <string>
#include <vector>

// Linear, absolute RS-274X artwork. Positions and full aperture sizes in mm.
// A region has an explicit closing vertex. Operations retain exposure order.
struct GerberMark {
    enum Kind { Circle, Rectangle, Obround, Stroke, Region };
    struct Point { double x, y; };
    Kind kind;
    bool dark;
    double width, height;
    std::vector<Point> points;
    double rotation_degrees{}; // Counterclockwise around the rectangle centre.
    // One explicit .N value in UTF-8. Missing, empty, N/C or multiple nets give an empty string.
    std::string netName{};
};

// Strict subset. Throws std::invalid_argument with line number on invalid or
// unsupported artwork. No partially decoded layer escapes on failure.
std::vector<GerberMark> ReadGerberArtwork(const std::string &source);

// Absolute decimal Excellon/XNC, in mm. A drill has one centre, a routed
// straight slot has two endpoints. No plating or electrical role is inferred.
struct DrillMark {
    unsigned tool;
    double diameter;
    GerberMark::Point start, end;
    bool slot;
};
std::vector<DrillMark> ReadDrillArtwork(const std::string &source);
