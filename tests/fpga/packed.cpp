#include "packed.hpp"
#include <cassert>
#include <iostream>
#include <random>

int main() {
    product src{};
    mapped_configuration hw{};
    std::mt19937 rng(421);
    for(unsigned i=0;i<1024;++i) {
        src.a=rng();
        src.b=rng();
        if(i%3==0) {src.a%=243;src.b%=243;}
        if(i%3==1) {src.a&=0x3fffffff;src.b&=0x3fffffff;}
        src.enable=i%7!=0;
        src.clear=i%97==0;
        hw.pins_0000=src.a | uint64_t(src.b)<<32;
        hw.pins_0001=src.clear | src.enable<<1;
        src.eval();
        hw.eval();
        assert(hw.pads_0001==src.invalid);
        src.edge();
        hw.edge();
        hw.eval();
        assert(hw.pads_0000==src.acc);
    }
    std::cout<<"PASS packed product, 1024 cycles through decoded RTL\n";
}
