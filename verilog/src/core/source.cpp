#include "module.hpp"
#include <regex>

namespace hdl {
static string trim(string s) {
    auto p=s.find_first_not_of(" \t\r");
    return p==string::npos ? "" : s.substr(p,s.find_last_not_of(" \t\r")-p+1);
}

// Normalize ANSI port lists and compact combinational statements. Keep source
// lines intact in diagnostics. The clocked dialect uses explicit guards.
void Module::source(string line) {
    static const std::regex whitespace(R"(\s+)");
    line=regex_replace(trim(line),whitespace," ");
    static const std::regex instance(R"(^\w+ \w+ *\()");
    if (!pending_instance.empty()) {
        line=pending_instance+line;
        pending_instance.clear();
    }
    while (!line.empty()) {
        if (phase==header) {
            auto pos=line.find('(');
            if (pos==string::npos) throw std::invalid_argument("expected module header");
            parse(line.substr(0,pos+1));
            line=trim(line.substr(pos+1));
        } else if (phase==ports) {
            auto pos=line.find_first_of(",)");
            auto item=trim(line.substr(0,pos));
            if (!item.empty()) {
                if (item.rfind("input ",0)==0 || item.rfind("output ",0)==0) {
                    if (item.rfind("input logic ",0)==0) item.replace(0,12,"input wire ");
                    if (item.rfind("output reg ",0)==0) item.replace(0,11,"output logic ");
                    if (item.rfind("input wire ",0)!=0 && item.rfind("output wire ",0)!=0 &&
                        item.rfind("output logic ",0)!=0)
                        item.insert(item.find(' ')," wire");
                    port_prefix=item.substr(0,item.find_last_of(' ')+1);
                } else item=port_prefix+item;
                parse(item);
            }
            if (pos==string::npos) return;
            if (line[pos]==')') {
                if (line.substr(pos,2)!=");") throw std::invalid_argument("expected );");
                parse(");");
                ++pos;
            }
            line=trim(line.substr(pos+1));
        } else {
            auto pos=line.find(';');
            if (phase==logic && pos==string::npos && std::regex_search(line,instance)) {
                pending_instance=line;
                return;
            }
            string part=trim(line.substr(0,pos==string::npos ? pos : pos+1));
            if (part=="always @(posedge clk) begin") part="always_ff @(posedge clk) begin";
            if (part.rfind("reg ",0)==0) part.replace(0,4,"logic ");
            if (part.rfind("assign ",0)==0) {
                auto split=part.find('=');
                if (split!=string::npos)
                    part=trim(part.substr(0,split))+" = "+trim(part.substr(split+1));
            }
            static const std::regex group(R"(((?:wire|logic) (?:\[\d+:0\] )?)(\w+(?: *, *\w+)+);)");
            std::smatch m;
            if (phase==logic && std::regex_match(part,m,group)) {
                string rest=m[2];
                for (;;) {
                    auto comma=rest.find(',');
                    parse(m[1].str()+trim(rest.substr(0,comma))+";");
                    if (comma==string::npos) break;
                    rest.erase(0,comma+1);
                }
            } else parse(part);
            if (pos==string::npos) return;
            line=trim(line.substr(pos+1));
        }
    }
}
}
