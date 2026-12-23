#include "fabric.hpp"
#include <sstream>

namespace fpga {
static std::map<unsigned,unsigned> globals(const Netlist& g,const Fabric& f) {
    std::map<unsigned,unsigned> tracks;
    for(unsigned i=0;i<g.inputs.size();++i) tracks[g.inputs[i]]=f.lanes+i;
    for(unsigned i=0;i<g.state.size();++i) tracks[g.state[i]]=f.lanes+f.inputs+i;
    unsigned slot=f.lanes+f.inputs+f.registers;
    for(auto& ram:g.banks) for(auto id:ram.q) tracks[id]=slot++;
    return tracks;
}
Route route(const Netlist& g,const Layout& plan) {
    Route out{plan.fabric,plan.rows,plan.sinks};
    auto base=globals(g,plan.fabric),tracks=base;
    for(auto& row:out.rows) {
        auto next=base;
        for(unsigned i=0;i<row.size();++i) {
            auto& site=row[i];
            for(auto& pin:site.pins) pin=tracks.at(pin);
            if(!next.emplace(site.net,i).second) throw std::logic_error("duplicate driver");
        }
        tracks=next;
    }
    for(auto& sink:out.sinks) sink=tracks.at(sink);
    out.verify(g);
    return out;
}

// Trace every selector back to the original net, including relay sites.
// Check every physical LUT truth table and all register/output connections.
void Route::verify(const Netlist& g) const {
    auto f=fabric;
    if(rows.size()!=f.rows || sinks.size()!=f.destinations())
        throw std::logic_error("incomplete routing");
    std::map<unsigned,unsigned> base;
    for(auto [net,wire]:globals(g,f)) base.emplace(wire,net);
    auto tracks=base;
    std::set<unsigned> placed;
    for(auto& row:rows) {
        auto next=base;
        if(row.size()>f.lanes) throw std::logic_error("lane overflow");
        for(unsigned i=0;i<row.size();++i) {
            const auto& site=row[i];
            Bits actual;
            for(auto pin:site.pins) actual.push_back(tracks.at(pin));
            const auto& n=g.nodes.at(site.net);
            if(site.relay) {
                if(actual!=Bits{site.net} || site.truth!=0xaaaaaaaaaaaaaaaaull)
                    throw std::logic_error("invalid relay");
            } else if(!placed.insert(site.net).second || actual!=n.pins ||
                      actual.size()>f.k || n.truth!=site.truth)
                throw std::logic_error("incorrect LUT mapping");
            next.emplace(i,site.net);
        }
        tracks=next;
    }
    for(unsigned i=0;i<sinks.size();++i) {
        unsigned expected=0;
        if(i<g.next.size()) expected=g.next[i];
        else if(i>=f.registers && i-f.registers<g.outputs.size()) expected=g.outputs[i-f.registers];
        else if(i>=f.registers+f.outputs) {
            unsigned pin=i-f.registers-f.outputs;
            if(pin/f.port_count()<g.banks.size())
                expected=g.banks.at(pin/f.port_count()).ports.at(pin%f.port_count());
        }
        if(tracks.at(sinks[i])!=expected) throw std::logic_error("incorrect output route");
    }
}
string Route::report() const {
    std::ostringstream s;
    for(unsigned r=0;r<rows.size();++r) for(unsigned i=0;i<rows[r].size();++i) {
        auto& site=rows[r][i];
        s<<"row "<<r<<" lane "<<i<<" init "<<std::hex<<site.truth<<std::dec<<" select";
        for(auto p:site.pins) s<<" "<<p;
        s<<"\n";
    }
    s<<"sinks";
    for(auto p:sinks) s<<" "<<p;
    s<<"\n";
    return s.str();
}
}
