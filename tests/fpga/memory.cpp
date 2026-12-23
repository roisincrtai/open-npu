#include "memory.hpp"
#include <cassert>
#include <fstream>
#include <iostream>

template<class Circuit> void tick(Circuit& d) {
    d.eval();
    d.edge();
    d.eval();
}
int main() {
    generated_fabric hw{};
    mapped_configuration decoded{};
    mapped_staging_ram mapped{};
    staging_ram src{};
    hw.begin_load=1;
    tick(hw);
    hw.begin_load=0;
    hw.cfg_valid=1;
    std::ifstream in("build/fpga/test_ram.onbits",std::ios::binary);
    for(unsigned i=0,byte=0;i<620;++i) {
        if(i%8==0) byte=in.get();
        assert(in);
        hw.cfg_bit=byte>>(7-i%8)&1;
        tick(hw);
    }
    hw.cfg_valid=0;
    hw.cfg_commit=1;
    tick(hw);
    assert(hw.active && !hw.fault);
    hw.cfg_commit=0;
    auto access=[&](unsigned addr,unsigned data,bool write,bool step=true) {
        hw.step=step;
        hw.pins=decoded.pins=addr | (data<<16) | (unsigned(write)<<24);
        src.data=mapped.data=data;
        src.addr=mapped.addr=addr;
        src.write_en=mapped.write_en=write;
        tick(hw);
        if(step) {
            tick(src);
            tick(mapped);
            tick(decoded);
        }
        assert(src.q==mapped.q && src.q==decoded.pads && src.q==hw.pads);
    };
    auto pattern=[](unsigned i){return (i*37+(i>>8))&255;};
    for(unsigned i=0;i<65536;++i) access(i,pattern(i),true);
    for(unsigned i=65536;i--;) {
        access(i,pattern(i)^255,true,false);
        access(i,0,false);
        assert(src.q==pattern(i));
    }
    std::cout<<"PASS 65536 staging RAM addresses, stalled writes and registered reads through loaded RTL\n";
}
