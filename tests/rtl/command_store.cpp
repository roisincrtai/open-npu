#include "chip.h"
#include <cassert>
#include <iostream>

int main() {
    rtl_chip c{};
    auto step=[&]{rtl_chip_eval(&c);rtl_chip_edge(&c);rtl_chip_eval(&c);};
    auto reset=[&]{
        c.reset=1;
        step();
        c.reset=0;
        rtl_chip_eval(&c);
        assert(c.cmd_ready && !c.fault && !c.finished && !c.tick && !c.dma_bytes);
    };
    reset();
    c.cmd_valid=c.cmd_op=c.cmd_m=1;
    for(unsigned i=0;i<255;++i) {
        c.cmd_dst=i;
        step();
        assert(c.cmd_ready && !c.fault && !c.tick);
    }
    step();
    assert(c.fault && !c.cmd_ready);
    reset();
    c.cmd_op=99;
    step();
    assert(c.fault && !c.cmd_ready);
    reset();
    c.cmd_op=1;
    for(unsigned i=0;i<256;++i) {
        c.cmd_dst=i;
        c.cmd_a=i;
        c.cmd_last=i==255;
        step();
    }
    assert(!c.cmd_ready && !c.fault && !c.finished);
    c.cmd_op=99; // A producer presenting a late beat cannot modify a sealed queue.
    for(int i=0;i<10;++i) step();
    assert(!c.dma_bytes && c.stall_cycles && c.tick==10);
    c.host_ready=1;
    unsigned address=0;
    for(int i=0;i<10000 && !c.finished;++i) {
        rtl_chip_eval(&c);
        if(c.read_host) {assert(c.host_addr==address);++address;}
        step();
    }
    assert(address==256);
    assert(c.finished && c.index==256 && c.dma_bytes==256 && !c.fault && !c.mac_steps);
    unsigned cycles=c.tick;
    step();
    assert(c.tick==cycles && !c.cmd_ready);
    reset();
    std::cout<<"PASS RTL command store, full queue, overflow, sealed input, stalls and counters\n";
}
