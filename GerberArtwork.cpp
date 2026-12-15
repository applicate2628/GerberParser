#include "GerberArtwork.h"
#include "GerberParser.h"
#include "GerberState.h"
#include <locale>
#include <memory>
#include <sstream>
#include <stdexcept>

std::vector<GerberMark> ReadGerberArtwork(const std::string &source)
{
    using Mark = GerberMark;
    using Point = Mark::Point;
    if (source.size() > 4*1024*1024 || source.find('\0') != std::string::npos)
        throw std::invalid_argument("Invalid or oversized Gerber file");
    // Validate one bounded record at a time before entering the legacy decoder.
    // In particular, omitted axes, arcs, transformations and macros may not
    // silently degrade to linear geometry or a zero coordinate.
    static const std::regex format(R"(%FSLAX([1-6])([1-6])Y\1\2\*%)");
    static const std::regex define(R"(%ADD([1-9][0-9]{1,3})(C|R|O),[0-9]{1,4}(\.[0-9]{1,8})?(X[0-9]{1,4}(\.[0-9]{1,8})?)?\*%)");
    static const std::regex select(R"(D[1-9][0-9]{1,3}\*)");
    static const std::regex coord(R"(X[+-]?([0-9]{1,12})Y[+-]?([0-9]{1,12})D0[123]\*)");
    static const std::regex rotated(R"(%ADD([1-9][0-9]{1,3})RotRect,([0-9]{1,4}(?:\.[0-9]{1,8})?)X([0-9]{1,4}(?:\.[0-9]{1,8})?)X([+-]?[0-9]{1,3}(?:\.[0-9]{1,8})?)\*%)");
    bool rotRect=false;
    struct Aperture { std::unique_ptr<CGerberAperature> owner; Mark::Kind kind; double rotation{}; };
    std::map<unsigned, Aperture> apertures;
    CGerberParser parser;
    CGerberState state;
    std::vector<Mark> marks;
    std::vector<Point> contour;
    Point current{};
    bool havePosition=false, units=false, region=false, ended=false;
    int digits=0;
    unsigned tool=0, number=0;
    std::istringstream input(source);
    std::string line;
    auto fail = [&](const std::string &why) {
        throw std::invalid_argument("Gerber line " + std::to_string(number) + ": " + why);
    };
    auto decode = [&]() {
        auto *stream = parser.Stream();
        stream->SetRecord(line.c_str());
        GerberCoordinates result;
        try {
            std::unique_ptr<CGerberCommand> command(CGerberCommand::Create(&parser,&state,&result));
            if (command) fail("unexpected command");
        } catch (const char *why) { fail(why); }
        return result;
    };
    while (std::getline(input,line)) {
        ++number;
        if (!line.empty() && line.back()=='\r') line.pop_back();
        if (line.empty()) continue;
        if (line.size()>1024 || ended || number>100000) fail("unexpected or excessive data");
        if (line.compare(0,3,"G04")==0) {
            if (line.find('*')!=line.size()-1 || line.find("TF.FilePolarity,Negative")!=std::string::npos)
                fail("invalid comment or negative file polarity");
            continue;
        }
        // Attributes are metadata. Reject unknown functions that may change exposure.
        if (line.compare(0,2,"%T")==0) {
            if (line.size()<5 || line.find('*')!=line.size()-2 ||
                line.find('%',1)!=line.size()-1) fail("invalid X2 record");
            if (line=="%TF.FilePolarity,Positive*%" || line=="%TD*%" ||
                line.compare(0,4,"%TD.")==0) continue;
            const auto key=line.substr(0,line.find(','));
            if (key=="%TF.GenerationSoftware" || key=="%TF.CreationDate" ||
                key=="%TF.SameCoordinates" || key=="%TF.ProjectId" ||
                key=="%TF.FileFunction" || key=="%TA.AperFunction" ||
                key=="%TO.P" || key=="%TO.N" || key=="%TO.C") continue;
            fail("unsupported X2 attribute or polarity");
        }
        std::smatch match;
        if (std::regex_match(line,match,format)) {
            if (digits || units) fail("unexpected coordinate format");
            digits=std::stoi(match[1])+std::stoi(match[2]);
            decode();
            continue;
        }
        if (!digits) fail("expected absolute leading-zero format");
        if (line=="%MOMM*%" || line=="%MOIN*%") {
            if (units) fail("unit change");
            units=true;
            decode();
            continue;
        }
        if (!units) fail("missing units");
        if (line=="G01*") { decode(); continue; }
        if (line=="G36*") {
            if (region) fail("nested region");
            region=true;
            continue;
        }
        if (line=="G37*") {
            if (!region || contour.size()<4 || contour.front().x!=contour.back().x ||
                contour.front().y!=contour.back().y) fail("expected one closed contour");
            marks.push_back({Mark::Region,state.GetDark(),0,0,std::move(contour)});
            contour.clear();
            region=false;
            continue;
        }
        if (std::regex_match(line,match,coord)) {
            if (match[1].length()>digits || match[2].length()>digits) fail("coordinate width");
            const auto op=decode();
            const Point end{op.x,op.y};
            if (op.operation==1 && !havePosition) fail("missing start point");
            if (region) {
                if ((op.operation==2)!=contour.empty() || op.operation==3)
                    fail("expected one linear region");
                contour.push_back(end);
            } else if (op.operation!=2) {
                if (!tool) fail("missing aperture");
                const auto &ap=apertures.at(tool);
                const auto &args=ap.owner->Arguments();
                if (op.operation==1) {
                    if (ap.kind!=Mark::Circle) fail("unsupported stroke aperture");
                    marks.push_back({Mark::Stroke,state.GetDark(),args[0],args[0],{current,end}});
                } else if (op.operation==3) {
                    marks.push_back({ap.kind,state.GetDark(),args[0],args.back(),{end},ap.rotation});
                } else fail("missing operation");
            }
            current=end;
            havePosition=true;
            continue;
        }
        if (region) fail("invalid region command");
        if (line=="M02*") { ended=true; continue; }
        if (line=="%LPD*%" || line=="%LPC*%") { decode(); continue; }
        if (line=="%AMRotRect*") {
            if (rotRect) fail("redefined rectangle macro");
            // Only one dark, centred primitive 21. Do not trust the macro name.
            while (std::getline(input,line)) {
                if (!line.empty() && line.back()=='\r') line.pop_back();
                if (++number>100000 || line.size()>1024) fail("excessive macro");
                if (line.compare(0,2,"0 ")==0 && line.find('*')==line.size()-1 &&
                    line.find('%')==std::string::npos) continue;
                if (line!="21,1,$1,$2,0,0,$3*%") fail("unsupported rectangle macro");
                rotRect=true;
                break;
            }
            if (!rotRect) fail("unterminated rectangle macro");
            continue;
        }
        double rotation=0;
        if (std::regex_match(line,match,rotated)) {
            if (!rotRect) fail("undefined rectangle macro");
            std::istringstream value(match[4].str());
            value.imbue(std::locale::classic());
            if (!(value>>rotation) || rotation< -360 || rotation>360) fail("invalid rotation");
            // Reuse rectangle decoding for dimensions and unit conversion.
            line="%ADD"+match[1].str()+"R,"+match[2].str()+"X"+match[3].str()+"*%";
        }
        if (std::regex_match(line,match,define)) {
            const unsigned id=std::stoul(match[1]);
            if (apertures.count(id)) fail("redefined aperture");
            decode();
            auto &ap=apertures[id];
            ap.rotation=rotation;
            ap.owner.reset(parser.GetAperature(id));
            if (!ap.owner) fail("missing aperture definition");
            ap.kind=match[2]=="C" ? Mark::Circle : match[2]=="R" ? Mark::Rectangle : Mark::Obround;
            const auto &args=ap.owner->Arguments();
            if (args.size()!=(ap.kind==Mark::Circle?1u:2u)) fail("unsupported aperture parameters");
            for (double arg:args) if (!(arg>0 && arg<=1000)) fail("invalid aperture size");
            continue;
        }
        if (std::regex_match(line,select)) {
            tool=std::stoul(line.substr(1));
            if (!apertures.count(tool)) fail("undefined aperture");
            decode();
            continue;
        }
        fail("unsupported or invalid command");
    }
    if (!ended || region || marks.empty()) fail("incomplete or empty artwork");
    return marks;
}
