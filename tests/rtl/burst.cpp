#include "chip.h"
#include <cassert>
#include <random>
#include <iostream>

int main() {
    rtl_burst_channel d{};
    auto eval=[&]{rtl_burst_channel_eval(&d);};
    auto edge=[&]{eval(); rtl_burst_channel_edge(&d); eval();};
    auto reset=[&]{d.reset=1;edge();d.reset=0;eval();assert(!d.fault && !d.active);};
    auto start=[&](unsigned addr,unsigned size,bool write){
        d.base=addr;d.length=size;d.write_mode=write;d.start=1;
        edge();d.start=0;
        d.base=0;d.length=0;d.write_mode=!write;
    };
    reset();
    std::mt19937 rng(483);
    auto data=[](unsigned i){return (i*37u ^ (i>>2) ^ (i>>10)) & 255;};
    auto run=[&](unsigned base,unsigned n,bool write){
        start(base,n,write);
        unsigned i=0;
        for(unsigned t=0;t<5*n+100 && d.active;++t) {
            assert(!d.fault);
            d.write_byte=data(base+i);
            d.advance=(rng()%4)!=0;
            eval();
            bool accepted=d.beat_valid && d.advance;
            if(d.beat_valid && !write) assert(d.read_byte==data(base+i));
            assert(bool(d.last)==(accepted && i+1==n));
            edge();
            i+=accepted;
        }
        assert(i==n && !d.active && !d.fault);
    };
    run(0,131072,true);
    reset();
    run(0,131072,false);
    for(unsigned i=0;i<127;i++) run(i*17+1,333,false);
    d.setup_addr=131068;
    d.setup_write=1;d.setup_data=0xdeadbeef;d.setup_mask=15;edge();
    d.setup_data=0x12345678;d.setup_mask=5;edge();
    d.setup_write=0;d.setup_read=1;edge();
    assert(d.setup_q==0xde34be78);
    d.setup_read=0;
    for(unsigned n:{0u,2u,131073u,~0u}) {
        start(131071,n,true);assert(d.fault && !d.active);reset();
    }
    start(7,15,false);edge();reset();
    assert(!d.beat_valid);
    std::cout<<"PASS 128 KiB SRAM sweep, unaligned bursts, masked writes, stalls, reset and overflow\n";
}
