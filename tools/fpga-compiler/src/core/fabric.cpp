#include "fabric.hpp"
#include <sstream>

namespace fpga {
// Emit an actual loadable RTL target for the selected geometry. Keeping the
// chain fields separate makes the scan order and each routing mux explicit.
string emit_fabric(Fabric f) {
    using std::to_string;
    std::ostringstream s,seq;
    auto range=[](unsigned w)->string {return "["+to_string(w-1)+":0] ";};
    unsigned bus=f.tracks();
    s<<"module generated_fabric (\n"
       "    input wire clk, begin_load, cfg_valid, cfg_bit, cfg_commit, step,\n";
    if(f.inputs) s<<"    input wire "<<range(f.inputs)<<"pins,\n";
    s<<"    output wire "<<range(f.outputs)<<"pads,\n"
       "    output logic active, fault\n"
       ");\n"
       "    logic [31:0] count;\n"
       "    wire load = !begin_load && !active && !fault && cfg_valid && !cfg_commit && count < "<<f.bits()<<";\n"
       "    wire commit_ok = cfg_commit && !cfg_valid && count == "<<f.bits()<<" && !active && !fault;\n"
       "    wire bad = (cfg_valid && !load) || (cfg_commit && !commit_ok);\n"
       "    wire execute = active && step && !begin_load && !bad;\n";
    if(f.registers) s<<"    logic "<<range(f.registers)<<"state;\n";
    for(unsigned b=0;b<f.banks;++b) {
        s<<"    logic "<<range(f.width)<<"ram"<<b<<" [0:"<<(1u<<f.address)-1<<"];\n";
        s<<"    logic "<<range(f.width)<<"q"<<b<<";\n";
    }
    string prev="cfg_bit";
    auto field=[&](string name,unsigned w) {
        s<<"    logic "<<range(w)<<name<<";\n";
        seq<<"        if (load) "<<name<<" <= ("<<name<<" << 1) | "<<prev<<";\n";
        prev=name+"["+to_string(w-1)+"]";
    };
    for(unsigned i=0;i<f.destinations();++i) field("sink"+to_string(i),f.select_bits());
    auto pack=[&](const string& name,const string& prefix,unsigned count,unsigned start) {
        s<<"    wire "<<range(count)<<name<<" = ";
        if(count>64) {
            s<<"{";
            for(unsigned i=count;i--;) s<<prefix<<start+i<<(i?", ":"}");
        } else {
            s<<"64'd0";
            for(unsigned i=0;i<count;++i) s<<" | ((64'd0 + "<<prefix<<start+i<<") << "<<i<<")";
        }
        s<<";\n";
    };
    for(unsigned r=0;r<=f.rows;++r) {
        string tracks="tracks"+to_string(r);
        s<<"    wire "<<range(bus)<<tracks<<" = ";
        if(bus>64) {
            s<<"{";
            for(unsigned b=f.banks;b--;) s<<"q"<<b<<", ";
            if(f.registers) s<<"state, ";
            if(f.inputs) s<<"pins, ";
            s<<(r?"row"+to_string(r-1):to_string(f.lanes)+"'d0")<<"}";
        } else {
            s<<(r?"row"+to_string(r-1):"64'd0");
            for(unsigned b=0;b<f.banks;++b)
                s<<" | ((64'd0 + q"<<b<<") << "<<f.lanes+f.inputs+f.registers+b*f.width<<")";
            if(f.inputs) s<<" | ((64'd0 + pins) << "<<f.lanes<<")";
            if(f.registers) s<<" | ((64'd0 + state) << "<<f.lanes+f.inputs<<")";
        }
        s<<";\n";
        if(r==f.rows) break;
        string prefix="y"+to_string(r)+"_";
        for(unsigned i=0;i<f.lanes;++i) {
            string id=prefix+to_string(i);
            for(unsigned j=0;j<f.k;++j) {
                string sel=id+"_sel"+to_string(j);
                field(sel,f.select_bits());
                s<<"    wire "<<id<<"_p"<<j<<" = "<<tracks<<" >> "<<sel<<";\n";
            }
            field(id+"_init",1u<<f.k);
            s<<"    wire "<<id<<" = "<<id<<"_init >> (32'd0";
            for(unsigned j=0;j<f.k;++j) s<<" | ("<<id<<"_p"<<j<<" << "<<j<<")";
            s<<");\n";
        }
        pack("row"+to_string(r),prefix,f.lanes,0);
    }
    for(unsigned i=0;i<f.destinations();++i)
        s<<"    wire d"<<i<<" = tracks"<<f.rows<<" >> sink"<<i<<";\n";
    for(unsigned b=0;b<f.banks;++b) {
        unsigned start=f.registers+f.outputs+b*f.port_count();
        auto id=to_string(b);
        pack("ra"+id,"d",f.address,start+1);
        pack("wa"+id,"d",f.address,start+2+f.address);
        pack("wd"+id,"d",f.width,start+2+2*f.address);
        seq<<"        if (execute && d"<<start<<") q"<<b<<" <= ram"<<b<<"[ra"<<b<<"];\n"
           <<"        if (execute && d"<<start+1+f.address<<") ram"<<b<<"[wa"<<b<<"] <= wd"<<b<<";\n";
    }
    pack("visible","d",f.outputs,f.registers);
    if(f.registers) {
        pack("next_state","d",f.registers,0);
        seq<<"        if (execute) state <= next_state;\n"
             "        if (begin_load) state <= 0;\n";
    }
    s<<"    assign pads = active ? visible : 0;\n"
       "    always_ff @(posedge clk) begin\n"<<seq.str()<<
       "        if (load) count <= count + 1;\n"
       "        if (commit_ok) active <= 1;\n"
       "        if (bad) active <= 0;\n"
       "        if (bad) fault <= 1;\n"
       "        if (begin_load) count <= 0;\n"
       "        if (begin_load) active <= 0;\n"
       "        if (begin_load) fault <= 0;\n"
       "    end\n"
       "endmodule\n";
    return s.str();
}
}
