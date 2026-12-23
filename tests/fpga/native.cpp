#include "chip.h"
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
        assert(g.inputs.size()==2 && g.outputs.size()==9 && g.state.size()>5000);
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
    unsigned tick(bool reset_n,bool rx) {
        change(g.inputs[0],reset_n);change(g.inputs[1],rx);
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
        return bits(g.outputs,0,9);
    }
};
int main(int argc,char** argv) {
    assert(argc==2);
    Gates gates(argv[1]);
    rtl_opennpu_board src{};
    unsigned count=0;
    auto ticks=[&](unsigned rx,unsigned n) {
        src.rx=rx;
        while(n--) {
            ++count;
            rtl_opennpu_board_eval(&src);
            rtl_opennpu_board_edge(&src);
            rtl_opennpu_board_eval(&src);
            unsigned pins=gates.tick(src.reset_n,rx);
            if(pins!=(src.led|(src.tx<<8))) {
                std::cerr<<"Mismatch at cycle "<<count<<" gates="<<pins
                         <<" RTL="<<(src.led|(src.tx<<8))<<"\n";
                std::abort();
            }
        }
    };
    ticks(1,4);src.reset_n=1;ticks(1,4);
    auto send=[&](unsigned v) {
        ticks(0,217);
        for(unsigned i=0;i<8;++i) ticks((v>>i)&1,217);
        ticks(1,217);
    };
    auto receive=[&]() {
        assert(!src.tx);
        unsigned v=0;
        for(unsigned j=0;j<8;++j) {ticks(1,217);v|=src.tx<<j;}
        ticks(1,217);assert(src.tx);ticks(1,217);
        return v;
    };
    auto put=[&](unsigned address,unsigned data) {
        send('W');send(address>>8);send(address);send(data);assert(receive()==6);
    };
    auto run=[&](unsigned status) {
        send('G');assert(receive()==6);
        send('S');assert(receive()==status);
    };
    auto result=[&]() {
        uint32_t v=0;
        for(unsigned i=0;i<4;++i) {send('R');send(32);send(i+1);v|=receive()<<(8*i);}
        return v;
    };
    uint32_t commands[]={1,0,0,0,2,0,0,0, 3,4,0,1,1,1,1,0, 2,0,4,0,4,0,0,0};
    for(unsigned i=0;i<sizeof(commands);++i) put(i,commands[i/4]>>(8*(i%4)));
    put(8192,2);put(8193,254);put(8194,3);
    run(0xa5);assert(result()==uint32_t(-6));
    put(32,99);run(0xe1);
    put(32,3);put(8193,7);put(8194,6);
    run(0xa5);assert(result()==42);
    std::cout<<"PASS full-chip LUT/RTL comparison, UART GEMM -6, rejected opcode, recovery 42, "
             <<count<<" cycles\n";
}
