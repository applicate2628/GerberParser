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
};

// Strict subset. Throws std::invalid_argument with line number on invalid or
// unsupported artwork. No partially decoded layer escapes on failure.
std::vector<GerberMark> ReadGerberArtwork(const std::string &source);
