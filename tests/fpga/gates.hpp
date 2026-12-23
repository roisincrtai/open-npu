#pragma once
#include "read.hpp"
#include <cassert>
#include <iostream>
#include <vector>

// Event-driven test of the actual LUT tables, registers and RAM ports
// in an ONNET file. No instruction, tensor or UART semantics here.
class Gates {
    using Id=unsigned;
    fpga::Netlist g;
    struct Memory {
        fpga::Bank port;
        std::vector<uint64_t> data;
    };
    std::vector<Memory> mem;
    std::vector<unsigned char> levels,pending;
    std::vector<std::vector<Id>> consumers;
    std::vector<Id> queue;
    std::vector<std::pair<Id,unsigned>> commit;
    void change(Id id,unsigned value) {
        if(levels[id]==value) return;
        levels[id]=value;
        for(Id j:consumers[id]) if(!pending[j]) {
            queue.push_back(j);
            pending[j]=1;
        }
    }
    void settle() {
        for(size_t j=0;j<queue.size();++j) {
            Id id=queue[j];
            pending[id]=0;
            auto& lut=g.nodes[id];
            unsigned index=0,shift=0;
            for(Id i:lut.pins) index|=levels[i]<<(shift++);
            change(id,(lut.truth>>index)&1);
        }
        queue.clear();
    }
    uint64_t bits(const fpga::Bits& pins,unsigned offset,unsigned n) const {
        uint64_t x=0;
        for(unsigned j=0;j<n;++j) x|=uint64_t(levels[pins[offset+j]])<<j;
        return x;
    }
public:
    explicit Gates(const char* path):g(physical::read_netlist(path)),levels(g.nodes.size()),
        pending(g.nodes.size()),consumers(g.nodes.size()) {
        assert(g.inputs.size()==2 && (g.outputs.size()==1 || g.outputs.size()==9));
        if(g.outputs.size()==1) {
            assert(g.nodes[g.inputs[0]].name=="din[0]" && g.nodes[g.inputs[1]].name=="step[0]");
            assert(g.labels[0]=="dout[0]");
        } else {
            assert(g.nodes[g.inputs[0]].name=="reset_n[0]" && g.nodes[g.inputs[1]].name=="rx[0]");
            assert(g.labels[8]=="tx[0]" && g.state.size()>5000);
        }
        levels[1]=1;
        for(auto& ram:g.banks) mem.push_back({ram,std::vector<uint64_t>(1u<<ram.address)});
        for(Id id:g.order()) {
            for(auto p:g.nodes[id].pins) consumers[p].push_back(id);
            pending[id]=1;
            queue.push_back(id);
        }
        settle();
        std::cout<<"Testing "<<path<<" with "<<mem.size()<<" memories\n";
    }
    unsigned tick(bool pin0,bool pin1) {
        change(g.inputs[0],pin0);change(g.inputs[1],pin1);
        settle();
        for(unsigned i=0;i<g.state.size();++i)
            if(levels[g.state[i]]!=levels[g.next[i]]) commit.emplace_back(g.state[i],levels[g.next[i]]);
        for(auto& m:mem) {
            auto& p=m.port.ports;
            auto a=m.port.address;
            if(levels[p[0]]) {
                uint64_t v=m.data[bits(p,1,a)];
                for(unsigned j=0;j<m.port.width;++j)
                    if(((v>>j)&1)!=levels[m.port.q[j]]) commit.emplace_back(m.port.q[j],(v>>j)&1);
            }
            if(levels[p[1+a]]) m.data[bits(p,2+a,a)]=bits(p,2+2*a,m.port.width);
        }
        for(auto [id,v]:commit) change(id,v);
        commit.clear();
        settle();
        return bits(g.outputs,0,g.outputs.size());
    }
};
