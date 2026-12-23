#include "fabric.hpp"

namespace fpga {
// Reconstruct the configured circuit from the scan chain alone. Read fields
// from the tail so producers are available before their consumers.
Netlist decode(Fabric f,std::istream& in) {
    std::vector<uint8_t> data((f.bits()+7)/8);
    if(!in.read(reinterpret_cast<char*>(data.data()),data.size()) || in.peek()!=EOF)
        throw std::invalid_argument("wrong configuration length");
    if(f.bits()%8 && (data.back() & (255u>>(f.bits()%8))))
        throw std::invalid_argument("nonzero configuration padding");
    size_t cursor=f.bits();
    auto field=[&](unsigned width) {
        uint64_t value=0;
        for(unsigned j=0;j<width;++j) {
            --cursor;
            value|=uint64_t((data.at(cursor/8)>>(7-cursor%8))&1)<<j;
        }
        return value;
    };
    auto selector=[&]() {
        unsigned sel=field(f.select_bits());
        if(sel>=f.tracks())
            throw std::invalid_argument("invalid routing selector");
        return sel;
    };
    Bits sinks(f.destinations());
    for(auto& s:sinks) s=selector();
    Netlist g;
    g.arity=f.k;
    g.clock=f.registers || f.banks;
    Bits tracks(f.lanes);
    auto label=[](const string& port,unsigned i){return port+"["+std::to_string(i)+"]";};
    // Split wide readback buses into 64-bit words for npu-vlog. Zero padding
    // on word names keeps the lexical order equal to the physical order.
    auto bus=[&](string name,unsigned i,unsigned width) {
        if(width>64) name+="_"+std::to_string(10000+i/64).substr(1);
        return label(name,i%64);
    };
    for(unsigned i=0;i<f.inputs;++i) g.inputs.push_back(g.source(bus("pins",i,f.inputs)));
    for(unsigned i=0;i<f.registers;++i) g.state.push_back(g.source(label("state",i)));
    tracks.insert(tracks.end(),g.inputs.begin(),g.inputs.end());
    tracks.insert(tracks.end(),g.state.begin(),g.state.end());
    for(unsigned b=0;b<f.banks;++b) {
        Bank bank{f.address,f.width,{},{}};
        for(unsigned j=0;j<f.width;++j) {
            unsigned id=g.source(label("ram"+std::to_string(b),j));
            bank.q.push_back(id);
            tracks.push_back(id);
        }
        g.banks.push_back(bank);
    }
    for(unsigned r=0;r<f.rows;++r) {
        Bits row(f.lanes);
        for(auto& id:row) {
            Bits pins(f.k);
            for(auto& p:pins) p=tracks.at(selector());
            uint64_t truth=field(1u<<f.k);
            for(unsigned n=1u<<f.k;n<64;n*=2) truth|=truth<<n;
            if(truth==0 || truth==~0ull) id=truth&1;
            else if(truth==0xaaaaaaaaaaaaaaaaull) id=pins[0];
            else {
                id=g.nodes.size();
                g.nodes.push_back({pins,truth,{}});
            }
        }
        std::copy(row.begin(),row.end(),tracks.begin());
    }
    for(unsigned i=0;i<f.registers;++i) g.next.push_back(tracks.at(sinks[i]));
    for(unsigned i=0;i<f.outputs;++i) {
        g.outputs.push_back(tracks.at(sinks[f.registers+i]));
        g.labels.push_back(bus("pads",i,f.outputs));
    }
    unsigned pin=f.registers+f.outputs;
    for(auto& ram:g.banks) for(unsigned j=0;j<f.port_count();++j)
        ram.ports.push_back(tracks.at(sinks.at(pin++)));
    if(cursor) throw std::logic_error("unread configuration bits");
    return g;
}
}
