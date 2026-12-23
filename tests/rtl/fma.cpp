// Independent arithmetic oracle. The DUT is the generated hardware object.
#include "chip.h"
#include "rtl.hpp"
#include "system.hpp"
#include <cassert>
#include <cmath>
#include <cstring>
#include <random>
#include <iostream>

template<class T,class U> T bits(U word) {
    static_assert(sizeof(T)==sizeof(U));
    T val;
    std::memcpy(&val,&word,sizeof(T));
    return val;
}
float decode(uint32_t x,unsigned fmt) {
    if(fmt==1) {
        float magnitude;
        unsigned exp=x>>10&31,frac=x&1023;
        if(exp==31) magnitude=frac?NAN:INFINITY;
        else magnitude=std::ldexp(float(frac+(exp?1024:0)),int(exp?exp:1)-25);
        return (x&32768)?-magnitude:magnitude;
    }
    if(fmt==2) x<<=16;
    if(fmt==3 && (x&0x7f800000)!=0x7f800000) {
        unsigned rem=x&8191;
        x=(x&~8191u)+((rem>4096 || (rem==4096 && (x&8192)))?8192:0);
    }
    return bits<float>(x);
}
uint64_t reference(unsigned fmt,uint64_t a,uint64_t b,uint64_t c) {
    if(fmt==6) return a*b+c;
    if(fmt==5) {
        auto y=std::fma(bits<double>(a),bits<double>(b),bits<double>(c));
        return std::isnan(y)?0x7ff8000000000000ull:bits<uint64_t>(y);
    }
    float y=std::fma(decode(a,fmt),decode(b,fmt),bits<float>(uint32_t(c)));
    return std::isnan(y)?0x7fc00000:bits<uint32_t>(y);
}
int main() {
    std::mt19937_64 random(667);
    const char* names[]={"","FP16","BF16","TF32","FP32","FP64","INT64"};
    for(unsigned fmt=1;fmt<=6;++fmt) {
        rtl_fp_fma native{};
        fp_fma header{};
        auto check=[&](uint64_t a,uint64_t b,uint64_t c) {
            native.fmt=header.fmt=fmt;
            native.a=header.a=a; native.b=header.b=b; native.c=header.c=c;
            rtl_fp_fma_eval(&native);
            header.eval();
            auto expected=reference(fmt,a,b,c);
            if(native.result!=expected || header.result!=expected) {
                std::cerr<<names[fmt]<<std::hex<<" "<<a<<" * "<<b<<" + "<<c
                         <<" expected "<<expected<<" got "<<native.result<<" / "<<header.result<<"\n";
                std::abort();
            }
        };
        uint64_t one[]={0,0x3c00,0x3f80,0x3f800000,0x3f800000,0x3ff0000000000000,1};
        uint64_t inf[]={0,0x7c00,0x7f80,0x7f800000,0x7f800000,0x7ff0000000000000,~0ull};
        uint64_t sign=fmt<=2?1ull<<15:fmt<=4?1ull<<31:1ull<<63;
        for(uint64_t a:std::array<uint64_t,10>{0,1,sign,sign|1,one[fmt],one[fmt]+1,inf[fmt],inf[fmt]+1,inf[fmt]-1,~0ull}) {
            check(a,one[fmt],0);
            check(a,0,1);
            check(a,inf[fmt],0);
            check(a,one[fmt],reference(fmt,a^sign,one[fmt],0));
        }
        if(fmt==5) check(0x5c6bbcd7a323f467,0xd73ad9c4823714dd,0x73b74632205f3450);
        for(unsigned i=0;i<65536;i++) {
            uint64_t a=random(), b=random(), c=random();
            check(a,b,c);
            if(i%8==0) check(a,b,reference(fmt,a^sign,b,0));
        }
        // Three back-to-back products on the command interface, with stalls.
        npu::Image image(48);
        uint64_t expected=0;
        for(unsigned i=0;i<3;i++) {
            uint64_t a=one[fmt]+i,b=one[fmt];
            expected=reference(fmt,a,b,expected);
            std::memcpy(image.data()+8*i,&a,8);
            std::memcpy(image.data()+24+8*i,&b,8);
        }
        npu::Device chip;
        chip.run({{1,0,0,0,48},{9,48,0,24,3,fmt},{2,0,48,0,8}},image,3);
        assert(!std::memcmp(&expected,image.data(),8) && chip.steps==3 && chip.stalls);
        std::cout<<"PASS "<<names[fmt]<<" 65536 random triples, cancellation, boundaries and stalled WDOT\n";
    }
}
