#include "graph.hpp"
#include "netlist.hpp"
#include <filesystem>
#include <sstream>

namespace physical {
fpga::Netlist read_netlist(const string& path) {
    std::ifstream in(path);
    string line;
    if(!getline(in,line) || line!="ONNET 1") throw runtime_error("expected ONNET 1 input");
    fpga::Netlist g;
    std::set<Id> declared{0,1};
    vector<Id> references;
    auto declare=[&](Id id)->fpga::Node& {
        if(id>=3000000 || !declared.insert(id).second) throw runtime_error("invalid net ID");
        if(g.nodes.size()<=id) g.nodes.resize(id+1);
        return g.nodes.at(id);
    };
    while(getline(in,line)) {
        std::istringstream row(line);
        string kind,label;
        Id id=0,b=0;
        if(!(row>>kind>>id)) throw runtime_error("invalid record");
        if(kind=="CONST") {
            if(!(row>>b) || id>1 || b!=id) throw runtime_error("invalid constant");
        } else if(kind=="INPUT") {
            row>>declare(id).name;
            g.inputs.push_back(id);
        } else if(kind=="DFF") {
            row>>b>>declare(id).name;
            g.state.push_back(id);g.next.push_back(b);references.push_back(b);
        } else if(kind=="OUTPUT") {
            row>>label;
            g.outputs.push_back(id);g.labels.push_back(label);references.push_back(id);
        } else if(kind=="RAM") {
            if(!(row>>b) || !id || id>20 || !b || b>64) throw runtime_error("bad memory");
            fpga::Bank bank{id,b,{},{}};
            for(unsigned i=0;i<b;++i) {
                Id q;
                if(!(row>>q)) throw runtime_error("missing memory output");
                declare(q);bank.q.push_back(q);
            }
            if(!(row>>label) || label!="PORTS") throw runtime_error("missing memory ports");
            for(unsigned i=0;i<2+2*id+b;++i) {
                Id pin;
                if(!(row>>pin)) throw runtime_error("missing memory input");
                bank.ports.push_back(pin);references.push_back(pin);
            }
            g.banks.push_back(bank);
        } else if(kind.rfind("LUT",0)==0) {
            if(kind.size()!=4) throw runtime_error("invalid LUT size");
            unsigned k=kind[3]-'0';
            auto& gate=declare(id);
            if(!(row>>std::hex>>gate.truth>>std::dec) || k>6 || k<3) throw runtime_error("invalid LUT");
            while(row>>b) {
                if(!declared.count(b) || b==id || gate.pins.size()>=k) throw runtime_error("unordered LUT input");
                gate.pins.push_back(b);
            }
            if(!row.eof() || gate.pins.empty()) throw runtime_error("invalid LUT inputs");
            for(unsigned bit=1u<<gate.pins.size();bit<64;++bit)
                if(((gate.truth>>bit)^(gate.truth>>(bit%(1u<<gate.pins.size()))))&1)
                    throw runtime_error("LUT depends on an unconnected input");
            continue;
        } else throw runtime_error("unknown record "+kind);
        if(!row || (row>>label)) throw runtime_error("malformed "+kind);
    }
    for(auto id:references) if(!declared.count(id)) throw runtime_error("undriven net");
    if(g.outputs.empty()) throw runtime_error("no outputs");
    g.clock=!g.banks.empty() || !g.state.empty();
    return g;
}
}
