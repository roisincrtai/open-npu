#include "scratch.hpp"
#include <cassert>
#include <iostream>
#include <random>

int main() {
    scratch_bram src{};
    mapped_configuration hw{};
    std::mt19937 rng(37);
    for(unsigned i=0;i<4096;++i) {
        src.accept=i%4==3;
        src.request=i%4==2;
        src.reset=i%257==0;
        src.put_byte=i%4==1;
        src.put_word=i%4==0;
        src.value=rng();
        src.waddr=(i*127)&131071;
        src.raddr=(i*127-127)&131071;
        hw.pins_0000=src.accept | src.put_byte<<1 | src.put_word<<2 | src.raddr<<3 |
                     src.request<<20 | src.reset<<21 | uint64_t(src.value)<<22 | uint64_t(src.waddr)<<54;
        hw.pins_0001=src.waddr>>10;
        src.eval();
        hw.eval();
        src.edge();
        hw.edge();
        src.eval();
        hw.eval();
        assert(hw.pads==(src.byte_out | src.valid<<8 | uint64_t(src.word_out)<<9));
    }
    std::cout<<"PASS four scratchpad banks, 4096 cycles through decoded RTL\n";
}
