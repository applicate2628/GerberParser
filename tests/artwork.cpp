#include <gerberparser/GerberArtwork.h>
#include <gerberparser/GerberParser.h>
#include <cmath>
#include <iostream>
#include <stdexcept>

int main() {
    try {
        CGerberParser legacy;
        legacy.Parse("G04 unfinished");
        return 3;
    } catch (const char *why) {
        if (std::string(why)!="Unterminated G04 comment") return 4;
    }
    const std::string header="%FSLAX46Y46*%\n%MOMM*%\n%ADD10O,1.2X1.8*%\nD10*\n";
    const std::string region="G36*\nX0Y0D02*\nX1Y0D01*\nX1Y1D01*\nX0Y0D01*\nG37*\n";
    auto marks=ReadGerberArtwork(header+"X1000000Y-2000000D03*\n%LPC*%\n"+region+"M02*\n");
    if(marks.size()!=2 || marks[0].kind!=GerberMark::Obround ||
       std::abs(marks[0].points[0].y+2)>1e-10 || std::abs(marks[0].height-1.8)>1e-10 ||
       !marks[0].dark || marks[1].dark || marks[1].kind!=GerberMark::Region ||
       marks[1].points.size()!=4) return 1;
    for(auto bad : {"G04 unfinished","G36*\nM02*","X1Y1D03*\nG02*\nM02*","X1D03*\nM02*"}) {
        try { ReadGerberArtwork(header+bad); return 2; } catch(const std::invalid_argument &) {}
    }
    std::cout<<"Artwork polarity, obround, region, negative coordinates and unsupported input passed\n";
}
