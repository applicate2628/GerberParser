#include <gerberparser/GerberArtwork.h>
#include <gerberparser/GerberParser.h>
#include <cmath>
#include <fstream>
#include <iterator>
#include <iostream>
#include <stdexcept>

static bool drills() {
    const std::string header="M48\r\n; example\r\nFMAT,2\r\nINCH\r\nT01C0.0236\r\n%\r\nG90\nG05\nT1\n";
    const std::string slot="G00X5.5083Y-4.4164\nM15\nG01X5.5083Y-4.44\nM16\nG05\n";
    const auto a=ReadDrillArtwork(header+"X1.0Y-2.0\n"+slot+"T0\nM30");
    if (a.size()!=2 || a[0].slot || !a[1].slot || a[1].tool!=1 ||
        std::abs(a[0].start.y+50.8)>1e-9 || std::abs(a[1].diameter-0.59944)>1e-9 ||
        std::abs(a[1].start.y+4.4164*25.4)>1e-9 || std::abs(a[1].end.y+4.44*25.4)>1e-9)
        return false;
    const auto b=ReadDrillArtwork("M48\nMETRIC\nT01C0.300000\n%\nG05\nT01\nX0.000000Y1.000000\nM30\n");
    if (b.size()!=1 || b[0].start.y!=1 || std::abs(b[0].diameter-.3)>1e-9) return false;
    for (auto bad : {"T0\nX0.0Y0.0","T2","G91","X0Y1","G00X1.0Y2.0\nM15\nG01X1.0Y2.0\nM16\nG05",
                     "G00X1.0Y2.0\nM15\nG01X1.0Y3.0","G00X1.0Y2.0\nM15\nG02X1.0Y3.0","M30\nT1"}) {
        try { ReadDrillArtwork(header+"X0.0Y1.0\n"+bad+"\nM30"); return false; }
        catch (const std::invalid_argument &) {}
    }
    return true;
}

static bool objectNets() {
    const std::string header="%FSLAX46Y46*%\n%MOMM*%\n%ADD10C,0.2*%\nD10*\n";
    const auto marks=ReadGerberArtwork(header+
        "%TO.N,A\\u005CB\\u002C1*%\n%TO.P,R1,1*%\nX1Y1D03*\n%TD.P*%\nX2Y2D01*\n"
        "%TO.N,\\u042F\\U0001F600*%\n%TD.AperFunction*%\n"
        "G36*\nX0Y0D02*\nX1Y0D01*\nX1Y1D01*\nX0Y0D01*\nG37*\n"
        "%TD.N*%\nX3Y3D03*\n%TO.N,B*%\nX4Y4D03*\n%TD*%\nX5Y5D03*\nM02*\n");
    if (marks.size()!=6 || marks[0].netName!="A\\B,1" || marks[1].netName!=marks[0].netName ||
        marks[2].netName!="\xD0\xAF\xF0\x9F\x98\x80" || !marks[3].netName.empty() ||
        marks[4].netName!="B" || !marks[5].netName.empty()) return false;
    const auto named=header+"%TO.N,A*%\nX0Y0D03*\n";
    for (auto reset:{"%TO.N,*%", "%TO.N*%", "%TO.N,N/C*%", "%TO.N,N\\u002FC*%", "%TO.N,A,B*%",
                     "G04 #@! TD*", "G04 #@! TD.N*"}) {
        const auto pair=ReadGerberArtwork(named+reset+"\nX1Y1D03*\nM02*\n");
        if (pair.size()!=2 || pair[0].netName!="A" || !pair[1].netName.empty()) return false;
    }
    const auto legacy=ReadGerberArtwork(header+"G04 #@! TO.N, \xD0\xAF *\nG04 TD*\nX1Y1D03*\nM02*\n");
    if (legacy.size()!=1 || legacy[0].netName!=" \xD0\xAF ") return false;
    for (auto bad:{"%TO.N,\\u12*%", "%TO.N,\\uD800*%", "%TO.N,\\U00110000*%", "%TO.N,\\u0G00*%",
                  "%TO.N,\\u0000*%", "%TO.N,\\uFEFF*%", "%TO.N,\xE0\x80\x80*%", "%TD.N,A*%",
                  "G36*\nX0Y0D02*\n%TO.N,B*%\nX1Y0D01*\nX1Y1D01*\nX0Y0D01*\nG37*"}) {
        try { ReadGerberArtwork(named+bad+"\nX1Y1D03*\nM02*\n"); return false; }
        catch (const std::invalid_argument &) {}
    }
    return true;
}

int main(int argc, char **argv) {
    if (!drills()) return 5;
    if (!objectNets()) return 12;
    if (argc==6) {
        for (int i=1;i<=5;++i) {
            std::ifstream file(argv[i],std::ios::binary);
            if (!file) return 6;
            const std::string s((std::istreambuf_iterator<char>(file)),{});
            if (i<=3) {
                const unsigned expected[]={8,4085,2356};
                if (ReadGerberArtwork(s).size()!=expected[i-1]) return 7;
            } else {
                auto marks=ReadDrillArtwork(s);
                unsigned slots=0;
                for (auto &m:marks) slots+=m.slot;
                if (slots!=(i==4?4u:0u) || marks.size()-slots!=(i==4?157u:4u)) return 8;
            }
        }
        std::cout<<"DevKit: 8 profile, 4085 top, 2356 bottom, 157 plated hits, 4 slots, 4 non-plated hits\n";
    } else if (argc!=1) return 9;
    try {
        CGerberParser legacy;
        legacy.Parse("G04 unfinished");
        return 3;
    } catch (const char *why) {
        if (std::string(why)!="Unterminated G04 comment") return 4;
    }
    const std::string header="%FSLAX46Y46*%\n%MOMM*%\n%ADD10O,1.2X1.8*%\nD10*\n";
    const std::string region="G36*\nX0Y0D02*\nX1Y0D01*\nX1Y1D01*\nX0Y0D01*\nG37*\n";
    const std::string macro="%AMRotRect*\n0 Rectangle*\n21,1,$1,$2,0,0,$3*%\n";
    const std::string flash="%ADD34RotRect,0.500000X0.550000X315.000000*%\nD34*\nX0Y0D03*\nM02*\n";
    const auto rotated=ReadGerberArtwork("%TF.FileFunction,Copper,L2,Inr*%\n"+header+macro+flash);
    if (rotated.size()!=1 || rotated[0].kind!=GerberMark::Rectangle ||
        rotated[0].rotation_degrees!=315 || rotated[0].width!=0.5 ||
        std::abs(rotated[0].height-.55)>1e-10) return 10;
    for (const auto &bad:{std::string("%TF.FilePolarity,Negative*%\n")+macro,std::string{},
                          std::string("%AMRotRect*\n21,0,$1,$2,0,0,$3*%\n")}) {
        try { ReadGerberArtwork(header+bad+flash); return 11; }
        catch(const std::invalid_argument &) {}
    }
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
