#include "GerberArtwork.h"
#include "InputStream.h"
#include <map>
#include <regex>
#include <sstream>
#include <stdexcept>

std::vector<DrillMark> ReadDrillArtwork(const std::string &source)
{
    if (source.size() > 4*1024*1024 || source.find('\0') != std::string::npos)
        throw std::invalid_argument("Invalid or oversized drill file");

    // Keep the legacy renderer out of project import. Use the same coordinate
    // and tool-size reader, after checking each complete, explicit record.
    static const std::regex toolDef(R"(T([0-9]{1,4})C[0-9]{1,5}\.[0-9]{1,8})");
    static const std::regex select(R"(T([0-9]{1,4}))");
    static const std::regex xy(R"(X[+-]?[0-9]{1,6}\.[0-9]{1,8}Y[+-]?[0-9]{1,6}\.[0-9]{1,8})");
    enum class Mode { Start, Header, Drill, Lower, Cut, Raise, Return, End };
    Mode mode=Mode::Start;
    std::map<unsigned,double> tools;
    unsigned tool=0, number=0;
    bool units=false;
    CInputStream stream;
    GerberMark::Point start{};
    std::vector<DrillMark> marks;
    auto fail=[&](const char *why) {
        throw std::invalid_argument("Drill line "+std::to_string(number)+": "+why);
    };
    auto position=[&](const std::string &record) {
        if (!std::regex_match(record,xy)) fail("expected explicit decimal X and Y");
        stream.SetRecord(record.c_str()+1);
        const double x=stream.GetXCoordinate();
        if (stream.GetChar()!='Y') fail("missing Y");
        return GerberMark::Point{x,stream.GetYCoordinate()};
    };
    std::istringstream input(source);
    std::string line;
    while (std::getline(input,line)) {
        if (++number>100000 || line.size()>1024) fail("record limit");
        if (!line.empty() && line.back()=='\r') line.pop_back();
        if (line.empty() || line[0]==';') continue;
        std::smatch match;
        switch (mode) {
        case Mode::Start:
            if (line!="M48") fail("missing header");
            mode=Mode::Header;
            break;
        case Mode::Header:
            if (line=="FMAT,2") break;
            if (line=="INCH" || line=="METRIC") {
                if (units) fail("unit change");
                units=true;
                stream.SetUnits(line=="INCH" ? 25.4 : 1.0);
                break;
            }
            if (!units) fail("missing units");
            if (line=="%" && !tools.empty()) {
                mode=Mode::Drill;
                break;
            }
            if (!std::regex_match(line,match,toolDef)) fail("unsupported header");
            stream.SetRecord(line.c_str()+1);
            {
                const unsigned id=stream.GetInt();
                if (!id || stream.GetChar()!='C') fail("invalid tool");
                const double size=stream.GetSize();
                if (!(size>0 && size<=1000) || !tools.emplace(id,size).second)
                    fail("invalid diameter or duplicate tool");
            }
            break;
        case Mode::Drill:
            if (line=="G90" || line=="G05") break;
            if (line=="M30") { mode=Mode::End; break; }
            if (std::regex_match(line,match,select)) {
                tool=static_cast<unsigned>(std::stoul(match[1]));
                if (tool && !tools.count(tool)) fail("undefined tool");
                break;
            }
            if (!tool) fail("no active tool");
            if (line.compare(0,3,"G00")==0) {
                start=position(line.substr(3));
                mode=Mode::Lower;
            } else {
                const auto p=position(line);
                marks.push_back({tool,tools.at(tool),p,p,false});
            }
            break;
        case Mode::Lower:
            if (line!="M15") fail("expected M15");
            mode=Mode::Cut;
            break;
        case Mode::Cut: {
            if (line.compare(0,3,"G01")!=0) fail("expected straight slot");
            const auto end=position(line.substr(3));
            if (start.x==end.x && start.y==end.y) fail("zero length slot");
            marks.push_back({tool,tools.at(tool),start,end,true});
            mode=Mode::Raise;
            break;
        }
        case Mode::Raise:
            if (line!="M16") fail("expected M16");
            mode=Mode::Return;
            break;
        case Mode::Return:
            if (line!="G05") fail("expected drill mode");
            mode=Mode::Drill;
            break;
        case Mode::End:
            fail("data after end");
        }
    }
    if (mode!=Mode::End || marks.empty()) fail("incomplete or empty drill file");
    return marks;
}
