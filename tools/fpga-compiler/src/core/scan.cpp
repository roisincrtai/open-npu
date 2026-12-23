#include "netlist.hpp"
#include <sstream>

namespace fpga {
// Synchronous pin adapter. Shift the input vector MSB last. STEP samples
// every output before advancing all state and memory ports by one edge.
string scan(Netlist& g) {
    std::ostringstream pins;
    for(auto id:g.inputs) pins<<"in "<<g.nodes[id].name<<"\n";
    for(auto& label:g.labels) pins<<"out "<<label<<"\n";
    unsigned data=g.source("din[0]"),step=g.source("step[0]");
    for(unsigned j=0;j<g.state.size();++j)
        g.next[j]=g.mux(step,g.next[j],g.state[j]);
    for(auto& ram:g.banks) {
        auto& p=ram.ports;
        p[0]=g.binary(step,p[0],8);
        p[ram.address+1]=g.binary(step,p[ram.address+1],8);
    }
    unsigned chain=data;
    for(auto it=g.inputs.rbegin();it!=g.inputs.rend();++it) {
        g.state.push_back(*it);
        g.next.push_back(g.mux(step,*it,chain));
        chain=*it;
    }
    chain=0;
    for(auto it=g.outputs.rbegin();it!=g.outputs.rend();++it) {
        auto reg=g.source("capture");
        g.state.push_back(reg);
        g.next.push_back(g.mux(step,*it,chain));
        chain=reg;
    }
    g.inputs={data,step};
    g.outputs={chain};
    g.labels={"dout[0]"};
    g.clock=true;
    return pins.str();
}
}
