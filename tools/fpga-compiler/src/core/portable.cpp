#include "netlist.hpp"
#include <sstream>

namespace fpga {
static string base(const string& label) {return label.substr(0,label.find('['));}
string portable(const Netlist& g,const string& name) {
    std::ostringstream s;
    std::map<string,unsigned> inputs,outputs;
    for(auto id:g.inputs) ++inputs[base(g.nodes[id].name)];
    for(auto& label:g.labels) ++outputs[base(label)];
    string p="on_";
    while(std::any_of(inputs.begin(),inputs.end(),[&](auto& it){return it.first.find(p)==0;}) ||
          std::any_of(outputs.begin(),outputs.end(),[&](auto& it){return it.first.find(p)==0;})) p+="_";
    s<<"module mapped_"<<name<<" (\n";
    string sep;
    auto port=[&](string kind,string label,unsigned n){
        s<<sep<<"    "<<kind;
        if(n>1) s<<" ["<<n-1<<":0]";
        s<<" "<<label;
        sep=",\n";
    };
    if(g.clock) port("input wire","clk",1);
    for(auto& [label,n]:inputs) port("input wire",label,n);
    for(auto& [label,n]:outputs) port("output wire",label,n);
    s<<"\n);\n";
    auto net=[&](unsigned id){return p+std::to_string(id);};
    s<<"    wire "<<net(0)<<" = 0;\n    wire "<<net(1)<<" = 1;\n";
    for(auto id:g.inputs) {
        auto label=g.nodes[id].name;
        s<<"    wire "<<net(id)<<" = "<<(inputs.at(base(label))==1?base(label):label)<<";\n";
    }
    for(auto id:g.state) s<<"    logic "<<net(id)<<";\n";
    std::ostringstream seq;
    auto packed=[&](const Bits& ids,unsigned start,unsigned n) {
        std::ostringstream v;
        if(n>64) {
            v<<"{";
            for(unsigned j=n;j--;) v<<net(ids.at(start+j))<<(j?", ":"}");
        } else {
            v<<"64'd0";
            for(unsigned j=0;j<n;++j) v<<" | ((64'd0 + "<<net(ids.at(start+j))<<") << "<<j<<")";
        }
        return v.str();
    };
    for(auto& ram:g.banks) {
        string id=p+"ram"+std::to_string(ram.q[0]);
        s<<"    logic ["<<ram.width-1<<":0] "<<id<<" [0:"<<(1u<<ram.address)-1<<"];\n";
        s<<"    logic ["<<ram.width-1<<":0] "<<id<<"_q;\n";
        for(unsigned j=0;j<ram.width;++j)
            s<<"    wire "<<net(ram.q[j])<<" = "<<id<<"_q["<<j<<"];\n";
    }
    for(auto id:g.order()) {
        auto& gate=g.nodes[id];
        unsigned count=1u<<gate.pins.size();
        uint64_t bits=count==64?gate.truth:gate.truth&((1ull<<count)-1);
        s<<"    wire ["<<count-1<<":0] "<<net(id)<<"_init = "<<count<<"'h"<<std::hex<<bits<<std::dec<<";\n";
        s<<"    wire "<<net(id)<<" = "<<net(id)<<"_init >> (32'd0";
        for(unsigned j=0;j<gate.pins.size();++j) s<<" | ("<<net(gate.pins[j])<<" << "<<j<<")";
        s<<");\n";
    }
    for(auto& ram:g.banks) {
        string id=p+"ram"+std::to_string(ram.q[0]);
        unsigned a=ram.address;
        s<<"    wire ["<<a-1<<":0] "<<id<<"_ra = "<<packed(ram.ports,1,a)<<";\n"
          <<"    wire ["<<a-1<<":0] "<<id<<"_wa = "<<packed(ram.ports,a+2,a)<<";\n"
          <<"    wire ["<<ram.width-1<<":0] "<<id<<"_data = "<<packed(ram.ports,2*a+2,ram.width)<<";\n";
        seq<<"        if ("<<net(ram.ports[0])<<") "<<id<<"_q <= "<<id<<"["<<id<<"_ra];\n"
            <<"        if ("<<net(ram.ports[a+1])<<") "<<id<<"["<<id<<"_wa] <= "<<id<<"_data;\n";
    }
    unsigned offset=0;
    for(auto& [label,width]:outputs) {
        s<<"    assign "<<label<<" = "<<packed(g.outputs,offset,width)<<";\n";
        offset+=width;
    }
    if(!g.state.empty() || !g.banks.empty()) {
        s<<"    always_ff @(posedge clk) begin\n"<<seq.str();
        for(unsigned i=0;i<g.state.size();++i)
            s<<"        if (1) "<<net(g.state[i])<<" <= "<<net(g.next[i])<<";\n";
        s<<"    end\n";
    }
    s<<"endmodule\n";
    return s.str();
}
}
