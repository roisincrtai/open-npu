#include "chip.h"
#include <cassert>
#include <cstdint>
#include <iostream>

static void scratch() {
    rtl_scratch_bram d{};
    auto eval=[&]{rtl_scratch_bram_eval(&d);};
    auto clock=[&]{eval();rtl_scratch_bram_edge(&d);eval();};
    d.reset=1;clock();d.reset=0;
    for(unsigned base:{0,4,8192,65536,131068}) {
        d.waddr=base;d.put_word=1;d.value=0xdeadbeef;clock();d.put_word=0;
        uint32_t expected=d.value;
        for(unsigned i=0;i<4;i++) {
            d.put_byte=1; d.waddr=base+i; d.value=17+i; clock(); d.put_byte=0;
            expected=(expected&~(255u<<(8*i)))|(d.value<<(8*i));
            d.raddr=base+i;d.request=1;clock();
            d.raddr^=0x10000;
            for(int stall=0;stall<4;stall++) {
                assert(d.valid && d.word_out==expected && d.byte_out==17+i);
                clock();
            }
            d.accept=1;clock();assert(!d.valid);d.accept=0;d.request=0;
        }
    }
    d.request=1;d.raddr=131071;clock();
    d.reset=1;clock();assert(!d.valid);
    d.reset=0;clock();assert(d.valid && d.byte_out==20);
}

static void wide(unsigned mode,uint64_t one,uint64_t two) {
    rtl_opennpu d{};
    d.bram=1;
    auto eval=[&]{rtl_opennpu_eval(&d);};
    auto clock=[&]{eval();rtl_opennpu_edge(&d);eval();};
    d.reset=1;clock();d.reset=0;
    auto command=[&](unsigned op,unsigned dst,unsigned a,unsigned b,unsigned len,unsigned format) {
        d.cmd_valid=1; d.cmd_last=op==2;
        d.cmd_op=op;d.cmd_dst=dst;d.cmd_a=a;d.cmd_b=b;d.cmd_m=len;d.cmd_n=format;
        eval();assert(d.cmd_ready);clock();
    };
    command(1,0,0,0,32,0);
    command(9,131064,0,16,2,mode);
    command(2,0,131064,0,8,0);
    d.cmd_valid=0;
    uint64_t result=0;
    unsigned written=0;
    for(unsigned i=0;i<500 && !d.finished;++i) {
        d.host_ready=i%5<2;eval();
        d.host_byte=(one>>(8*(d.host_addr%8)))&255;eval();
        assert(!d.fault && !d.trap);
        if(d.store_host) {
            assert(d.host_addr==written && written<8);
            result|=uint64_t(d.byte_out)<<(8*written++);
        }
        clock();
    }
    assert(d.finished && d.mac_steps==2 && d.dma_bytes==40 && d.stall_cycles);
    assert(written==8 && result==two);
}
int main() {
    scratch();
    wide(1,0x3c00,0x40000000);
    wide(2,0x3f80,0x40000000);
    wide(3,0x3f800000,0x40000000);
    wide(4,0x3f800000,0x40000000);
    wide(5,0x3ff0000000000000,0x4000000000000000);
    wide(6,1,2);
    std::cout<<"PASS FPGA byte enables, registered reads, reset, all six WDOT modes and final scratch address\n";
}
