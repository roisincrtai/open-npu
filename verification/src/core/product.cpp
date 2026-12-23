#include "product.hpp"
#include "native.h"
#include <cassert>
#include <random>
#include <iostream>

constexpr int bits=PRECISION_BITS; // zero denotes five ternary symbols
static int64_t unpack(uint32_t& word) {
    if constexpr (!bits) {
        int value=int(word%3)-1;
        word/=3;
        return value;
    }
    uint64_t scale=1ull<<bits;
    int64_t value=word%scale;
    word=uint64_t(word)/scale;
    if (bits==1) return value ? 1 : -1;
    return value>=int64_t(scale/2) ? value-int64_t(scale) : value;
}

int main() {
    product unit;
    rtl_product native{};
    native.enable=unit.enable=1;
    std::mt19937 rng(43);
    uint64_t expected=0;
    constexpr int lanes=bits ? 32/(bits ? bits : 1) : 5;
    for (int i=0;i<65536;++i) {
        uint32_t a=bits ? rng() : i/256, b=bits ? rng() : i%256;
        if(bits==3 && (i%2)) {a&=0x3fffffff; b&=0x3fffffff;}
        native.a=unit.a=a; native.b=unit.b=b;
        rtl_product_eval(&native);
        unit.eval();
        bool invalid=(!bits && (a>=243 || b>=243)) || (bits==3 && ((a|b)>>30));
        assert(unit.invalid==invalid && native.invalid==invalid);
        if (!invalid) for (int j=0;j<lanes;++j) expected+=unpack(a)*unpack(b);
        unit.edge();
        rtl_product_edge(&native);
        assert(unit.acc==expected && native.acc==expected);
    }
    unit.clear=1; unit.eval(); unit.edge(); assert(unit.acc==0);
    native.clear=1; rtl_product_eval(&native); rtl_product_edge(&native); assert(native.acc==0);
    std::cout << "Native and header packed " << lanes << "-lane product passed 65536 operand pairs\n";
}
