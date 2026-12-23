#include "rtl.hpp"
#include <cassert>
#include <iostream>

int main() {
    float_cast unit;
    for (unsigned hi=0;hi<65536;++hi) for (unsigned lo:{0u,1u,32767u,32768u,32769u,65535u}) {
        unit.fp32=hi*65536+lo;
        unit.bf16=hi;
        unit.eval();
        bool nan=(unit.fp32&0x7fffffffu)>0x7f800000u;
        uint16_t expected=nan ? (hi|64u) : hi+(lo>32768 || (lo==32768 && (hi&1)));
        assert(unit.narrowed==expected && unit.widened==hi*65536);
    }
    std::cout << "393216 FP32/BF16 conversions passed\n";
}
