#include "check.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <random>
#include <vector>

template<class Circuit> void tick(Circuit& d) {
    d.eval();
    d.edge();
    d.eval();
}
template<class Circuit> void program(Circuit& d,const char* path,unsigned length) {
    std::ifstream in(path,std::ios::binary);
    std::vector<unsigned char> bytes((length+7)/8);
    assert(in.read(reinterpret_cast<char*>(bytes.data()),bytes.size()) && in.peek()==EOF);
    auto reset=[&] {
        d.cfg_commit=d.cfg_valid=0;
        d.begin_load=1;
        tick(d);
        d.begin_load=0;
        assert(!d.active && !d.fault);
    };
    auto shift=[&] {
        for(unsigned i=0;i<length;++i) {
            if(i%37==0) {
                d.cfg_valid=0;
                tick(d);
            }
            d.cfg_valid=1;
            d.cfg_bit=(bytes[i/8]>>(7-i%8))&1;
            tick(d);
            assert(!d.active && !d.fault);
        }
    };
    reset();
    d.cfg_commit=1;
    tick(d);
    assert(!d.active && d.fault);
    reset();
    shift();
    tick(d); // One extra bit must invalidate the chain.
    assert(!d.active && d.fault);
    reset();
    shift();
    d.cfg_valid=0;
    d.cfg_commit=1;
    tick(d);
    d.cfg_commit=0;
    assert(d.active && !d.fault);
}
static void check_gpio() {
    vpk180_gpio board{};
    generated_fabric compact{};
    accumulate src{};
    mapped_accumulate mapped{};
    program(board,"build/fpga/test_gpio.onbits",5664);
    program(compact,"build/fpga/test_compact.onbits",1568);
    unsigned expected=0;
    auto run=[&](unsigned sw,bool advance) {
        board.GPIO_DIP_SW0=sw&1;
        board.GPIO_DIP_SW1=(sw>>1)&1;
        board.GPIO_DIP_SW2=(sw>>2)&1;
        board.GPIO_DIP_SW3=sw>>3;
        compact.pins=mapped.switches=src.switches=sw;
        compact.step=board.step=advance;
        tick(board);
        tick(compact);
        if(advance) {
            tick(src);
            tick(mapped);
            expected=(expected+(sw&3)*(sw>>2))&15;
        }
        unsigned leds=board.GPIO_LED_0_LS | board.GPIO_LED_1_LS<<1 |
                      board.GPIO_LED_2_LS<<2 | board.GPIO_LED_3_LS<<3;
        assert(expected==leds && expected==compact.pads);
        assert(expected==src.leds && expected==mapped.leds);
    };
    for(unsigned prev=0;prev<16;++prev) for(unsigned sw=0;sw<16;++sw) {
        while(expected!=prev) run(5,true);
        run(sw,false);
        run(sw,true);
    }
    board.cfg_valid=1;
    tick(board);
    assert(!board.active && board.fault);
    std::cout<<"PASS serial loading, errors, recovery and 256 state/input pairs on LUT4 and LUT6 RTL\n";
}
static void check_tensor() {
    tensor_lane lane{};
    mapped_tensor_lane mapped{};
    mapped_configuration decoded{};
    std::mt19937 rnd(0x71a1);
    int a=0,b=0;
    uint32_t acc=0;
    for(unsigned i=0;i<4096;++i) {
        lane.accept_a=mapped.accept_a=rnd()&1;
        lane.accept_b=mapped.accept_b=rnd()&1;
        lane.clear=mapped.clear=i%97==0;
        lane.data=mapped.data=rnd()&255;
        lane.enable=mapped.enable=rnd()&1;
        decoded.pins=lane.accept_a | lane.accept_b<<1 | lane.clear<<2 | lane.data<<3 | lane.enable<<11;
        if(lane.enable) acc+=a*b;
        if(lane.clear) acc=0;
        if(lane.accept_a) a=int(lane.data^128)-128;
        if(lane.accept_b) b=int(lane.data^128)-128;
        tick(lane);
        tick(mapped);
        tick(decoded);
        assert(acc==lane.acc && acc==mapped.acc && acc==decoded.pads);
    }
    std::cout<<"PASS 4096 tensor_lane cycles against source, mapped and unpacked RTL\n";
}
int main() {
    check_gpio();
    check_tensor();
}
