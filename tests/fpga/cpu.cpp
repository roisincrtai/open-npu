#include "cpu.hpp"
#include <cassert>
#include <iostream>

int main() {
    rv32 src{};
    mapped_configuration hw{};
    monitor_rom rom{};
    auto step=[&](uint32_t insn,uint32_t data=0,bool ready=true,bool reset=false) {
        src.insn=insn;
        src.rdata=data;
        src.ready=ready;
        src.reset=reset;
        hw.pins_0000=insn | uint64_t(data)<<32;
        hw.pins_0001=ready | unsigned(reset)<<1;
        auto compare=[&] {
            hw.eval();
            src.eval();
            assert(hw.pads_0000==(src.address | uint64_t(src.pc)<<32));
            assert(hw.pads_0001==(src.reading | src.strobes<<1 | src.trap<<5 | uint64_t(src.wdata)<<6));
        };
        compare();
        src.edge();
        hw.edge();
        compare();
    };
    step(0,0,false,true);
    unsigned stores=0,loads=0;
    for(unsigned i=0;i<64;++i) {
        rom.pc=uint32_t(hw.pads_0000>>32);
        rom.eval();
        bool ready=i%7!=2;
        step(rom.code,i%4==0,ready);
        stores+=ready && rom.pc==0;
        loads+=ready && rom.pc==4;
    }
    assert(stores>1 && loads>1);
    for(auto x:{0u,1u,7u,0x80000000u,0xffffffffu,0xfffedcbau}) {
        for(auto y:{0u,1u,3u,0x80000000u,0xffffffffu}) {
            step(0x00002083,x); // lw x1,0(x0)
            step(0x00002103,y);
            for(unsigned f=0;f<8;++f) {
                step(0x022081b3 | f<<12);
                step(0x00302023); // sw x3,0(x0)
                assert(hw.pads_0001>>6==src.regs[3]);
            }
        }
    }
    std::cout<<"PASS RV32 decoded RTL, assembled monitor, stalls and 240 multiply/divide cases\n";
}
