// Only drive the public pins. Never read or modify internal chip state.
#include "chip.h"
#include <array>
#include <cassert>
#include <iostream>

using Cmd = std::array<unsigned,8>;
struct Board {
    rtl_opennpu pins{};
    std::array<unsigned char,32> memory{};
    void eval() {
        rtl_opennpu_eval(&pins);
        if (pins.read_host) {
            pins.host_byte=memory.at(pins.host_addr);
            rtl_opennpu_eval(&pins);
        }
    }
    void edge() {
        if(pins.store_host) memory.at(pins.host_addr)=pins.byte_out;
        rtl_opennpu_edge(&pins);
    }
    void reset(unsigned id,unsigned other,unsigned width) {
        pins.local_id=id; pins.remote_id=other; pins.tx_lanes=width;
        pins.reset=1; eval(); edge(); pins.reset=0;
        pins.cmd_valid=pins.rx_valid=0;
    }
    void command(Cmd c,bool last=false) {
        auto [op,d,a,b,m,n,k,s]=c;
        pins.cmd_op=op; pins.cmd_dst=d; pins.cmd_a=a; pins.cmd_b=b;
        pins.cmd_m=m; pins.cmd_n=n; pins.cmd_k=k; pins.cmd_shift=s;
        pins.cmd_valid=1; pins.cmd_last=last;
        eval(); assert(pins.cmd_ready); edge();
        pins.cmd_valid=0; eval();
    }
};

static void transfer(unsigned width,bool wrong_peer) {
    Board a,b;
    a.reset(7,9,width); b.reset(9,wrong_peer?6:7,width);
    // Signed packed INT8 dot = -1 + 4 + 9 + 16 + 5 = 33.
    // The following two array outputs are -6 and 12.
    a.memory={255,2,3,4,5,0,0,0,1,2,3,4,1,0,0,0,254,3,250};
    a.command({1,0,0,0,19});
    a.command({6,20,0,8,2});
    a.command({3,28,16,17,1,2,1});
    a.command({7,0,20,0,16},true);
    b.command({8,0,64,0,16});
    b.command({2,0,64,0,16},true);
    unsigned symbols=0;
    for(unsigned t=0;t<4096;++t) {
        a.pins.host_ready=t%7!=2;
        b.pins.host_ready=t%5!=1;
        a.eval(); b.eval();
        bool gate=t%3!=0;
        a.pins.tx_ready=gate && b.pins.rx_ready;
        b.pins.rx_valid=gate && a.pins.tx_valid;
        b.pins.rx_width=a.pins.tx_width;
        b.pins.rx_symbols=a.pins.tx_symbols;
        a.eval(); b.eval();
        assert(!a.pins.trap && !a.pins.fault && !b.pins.trap);
        if(b.pins.fault) {
            assert(wrong_peer && !b.pins.consumed && !b.pins.store_host);
            return;
        }
        if(a.pins.finished && b.pins.finished) {
            assert(!wrong_peer && a.pins.sent==4 && b.pins.consumed==4);
            assert(symbols==256/width && a.pins.mac_steps==3);
            assert(a.pins.dma_bytes==19 && b.pins.dma_bytes==16);
            assert(a.pins.stall_cycles && b.pins.stall_cycles);
            const decltype(b.memory) expected={33,0,0,0,0,0,0,0,250,255,255,255,12};
            assert(b.memory==expected);
            std::cout<<"PASS two OpenNPU chips, DMA -> DOT + GEMM -> SerDes -> DMA, lanes="
                     <<width<<" symbols="<<symbols<<" cycles="<<t<<"\n";
            return;
        }
        symbols+=a.pins.tx_ready && a.pins.tx_valid;
        a.edge(); b.edge();
    }
    throw std::runtime_error("peer DMA timed out");
}
int main() {
    for(unsigned lanes:{1,2,4,8}) {
        transfer(lanes,false);
        transfer(lanes,true);
    }
    Board b;
    for(Cmd bad:{Cmd{1,131071,0,0,2},Cmd{2,~0u,0,0,2},Cmd{3,8,0,4,0xffffffff,0xffffffff,2},
                 Cmd{3,4,0,4,1,1,1},Cmd{4,5,0,8,1,1},Cmd{5,0,0,0,4},Cmd{6,0,0,4,1},Cmd{6,4,0,4,32769},Cmd{7,0,0,0,2},Cmd{8,0,131071,0,4}}) {
        b.reset(1,2,4); b.command(bad,true);
        assert(b.pins.fault && !b.pins.finished);
    }
    std::cout<<"PASS misrouted frames and illegal DOT / peer spans rejected\n";
}
