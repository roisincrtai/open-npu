#include "row.hpp"
#include <cassert>
#include <iostream>
#include <random>

int main() {
    array_row src{};
    mapped_configuration hw{};
    std::mt19937 rng(95);
    for(unsigned i=0;i<1024;++i) {
        src.column=i%8;
        src.clear=i%113==0;
        src.data=rng()&255;
        src.accept_a=rng()&1;
        src.load_b=rng()&1;
        src.step=rng()&1;
        hw.pins=src.accept_a | src.clear<<1 | src.column<<2 | src.data<<5 |
                src.load_b<<13 | src.step<<14;
        src.eval();
        hw.eval();
        assert(src.result==hw.pads);
        src.edge();
        hw.edge();
        src.eval();
        hw.eval();
        assert(src.result==hw.pads);
    }
    std::cout<<"PASS eight-lane tensor row, 1024 cycles through decoded RTL\n";
}
