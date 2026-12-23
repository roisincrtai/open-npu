#include "timing.hpp"
#include <fstream>
#include <iostream>
#include <limits>

namespace physical {
namespace {
using namespace std;
using Ps=int64_t;
struct Corner {
    map<string,Ps> values;
    explicit Corner(const string& path) {
        ifstream file(path);
        if(!file) throw runtime_error("cannot open delay budget "+path);
        string name;
        Ps v;
        while(file>>name) {
            if(!(file>>v) || v<0 || v>1000000000 || !values.emplace(name,v).second)
                throw runtime_error("invalid delay budget field "+name);
        }
        if(!file.eof()) throw runtime_error("invalid delay budget");
        for(string key:{"ff","ram","pad","lut","switch"})
            if(get(key+"_min")>get(key+"_max")) throw runtime_error("reversed delay interval "+key);
        for(string key:{"ff","ram","pad"}) {get(key+"_setup");get(key+"_hold");}
        get("uncertainty");
        if(!get("period") || values.size()!=18) throw runtime_error("invalid period or extra budget field");
    }
    Ps get(const string& key) const {
        if(!values.count(key)) throw runtime_error("missing delay budget field "+key);
        return values.at(key);
    }
};
struct Path {
    Ps time=0;
    unsigned src=0,luts=0;
    uint64_t switches=0;
    void consider(Path candidate,bool late) {
        if(candidate.src && (!src || (late?candidate.time>time:candidate.time<time))) *this=candidate;
    }
};
string label(Timing::Kind k) {
    return k==Timing::Kind::ff?"ff":k==Timing::Kind::ram?"ram":"pad";
}
}
bool Timing::analyze(const fpga::Netlist& g,const string& path) const {
    Corner c(path);
    auto order=g.order();
    bool met=true;
    cout<<"Scenario only, user-supplied delays in ps, ideal clock, period "<<c.get("period")<<'\n';
    for(bool late:{true,false}) {
        string suffix=late?"_max":"_min";
        auto lut=c.get("lut"+suffix),sw=c.get("switch"+suffix);
        vector<Path> arrival(g.nodes.size());
        for(auto id:g.inputs) arrival[id]={c.get("pad"+suffix),id};
        for(auto id:g.state) arrival[id]={c.get("ff"+suffix),id};
        for(auto& ram:g.banks) for(auto id:ram.q) arrival[id]={c.get("ram"+suffix),id};
        for(auto id:order) {
            auto& gate=g.nodes.at(id);
            auto& hops=routes.at(id);
            for(unsigned j=0;j<gate.pins.size();++j) {
                // A duplicated or unused truth-table dimension contributes no arc.
                unsigned shift=1u<<j;
                bool depends=false;
                for(unsigned bit=0;bit<64;++bit)
                    if(((gate.truth>>bit)^(gate.truth>>(bit^shift)))&1) {depends=true;break;}
                if(!depends) continue;
                auto p=arrival.at(gate.pins[j]);
                p.time+=lut+sw*hops.at(j);
                p.switches+=hops[j];
                ++p.luts;
                arrival[id].consider(p,late);
            }
        }
        Ps worst=numeric_limits<Ps>::max();
        Path critical;
        string endpoint;
        unsigned reached=0,violations=0;
        for(auto& sink:sinks) {
            auto p=arrival.at(sink.id);
            if(!p.src) continue;
            ++reached;
            p.time+=sw*sink.switches;
            p.switches+=sink.switches;
            auto key=label(sink.kind);
            auto slack=(late?c.get("period")-c.get(key+"_setup")-p.time:
                             p.time-c.get(key+"_hold"))-c.get("uncertainty");
            if(slack<0) ++violations;
            if(slack<worst) {worst=slack;critical=p;endpoint=sink.name;}
        }
        if(!reached) throw runtime_error("no timed paths");
        cout<<(late?"setup":"hold")<<" endpoints="<<reached<<" violations="<<violations
            <<" slack_ps="<<worst<<" delay_ps="<<critical.time<<" luts="<<critical.luts
            <<" switches="<<critical.switches<<" from="<<g.nodes.at(critical.src).name
            <<"["<<critical.src<<"] to="<<endpoint<<'\n';
        if(violations) met=false;
    }
    return met;
}
}
