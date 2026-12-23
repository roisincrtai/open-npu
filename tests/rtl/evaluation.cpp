// The root supplies only commands, memory responses and backpressure.
// Check each accepted bus beat without consulting a single internal register.
#include "chip.h"
#include <cassert>
#include <array>
#include <iostream>

static void check(uint64_t capacity,unsigned mode) {
    rtl_evaluation d{};
    auto eval=[&]{rtl_evaluation_eval(&d);};
    auto clock=[&]{eval();rtl_evaluation_edge(&d);eval();};
    d.reset=1;clock();d.reset=0;
    d.capacity=capacity;
    d.window_base=capacity-(mode==1?1:25);
    auto command=[&](unsigned op,unsigned dst,unsigned a,unsigned b,unsigned len,bool last) {
        d.cmd_valid=1;d.cmd_last=last;
        d.cmd_op=op;d.cmd_dst=dst;d.cmd_a=a;d.cmd_b=b;d.cmd_m=len;
        d.cmd_n=d.cmd_k=op==3;
        eval();assert(d.cmd_ready);clock();
    };
    command(1,0,0,0,2,false);
    command(3,4,0,1,1,false);
    command(2,8,4,0,4,true);
    d.cmd_valid=0;
    unsigned beat=0,wait=0;
    for(int tick=0;tick<1000;tick++) {
        eval();
        if(d.fault) {
            assert((mode==1 && !beat) || (mode==2 && beat==1));
            return;
        }
        if(d.finished) {
            assert(mode==0 && beat==4 && !d.rsp_ready && d.mac_steps==1 && d.dma_bytes==6);
            return;
        }
        d.req_ready=0;d.rsp_valid=0;
        if(d.req_valid) {
            assert(beat<4 && mode!=1);
            // The input and result each cross a 64-bit beat boundary.
            assert(d.req_addr==capacity-32+(beat==0?0:beat==3?16:8));
            assert(d.req_write==(beat>=2));
            if(d.req_write) {
                assert(d.req_mask==(beat==2?128:7));
                assert(d.req_data==(beat==2?0xfa00000000000000ull:0xffffffull));
            }
            if(++wait==4) {d.req_ready=1;wait=0;++beat;}
        } else if(d.rsp_ready && ++wait==3) {
            d.rsp_valid=1;d.rsp_error=mode==2;
            d.rsp_data=beat==1?0xfe00000000000000ull:3;
            wait=0;
        }
        clock();
    }
    throw std::runtime_error("memory handshake timeout");
}
int main() {
    for(uint64_t capacity:{12ull<<30,32ull<<30,80000000000ull,160000000000ull}) {
        for(unsigned mode=0;mode<3;mode++) check(capacity,mode);
        std::cout<<"PASS external DMA window "<<capacity<<" bytes, stalled split reads/writes, bounds and bus error\n";
    }
}
