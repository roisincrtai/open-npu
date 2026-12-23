#include "chip.h"
#include "gates.hpp"
int main(int argc,char** argv) {
    assert(argc==2);
    Gates gates(argv[1]);
    static rtl_opennpu_board src{};
    unsigned count=0;
    auto ticks=[&](unsigned rx,unsigned n) {
        src.rx=rx;
        while(n--) {
            ++count;
            rtl_opennpu_board_eval(&src);
            rtl_opennpu_board_edge(&src);
            rtl_opennpu_board_eval(&src);
            unsigned pins=gates.tick(src.reset_n,rx);
            if(pins!=(src.led|(src.tx<<8))) {
                std::cerr<<"Mismatch at cycle "<<count<<" gates="<<pins
                         <<" RTL="<<(src.led|(src.tx<<8))<<"\n";
                std::abort();
            }
        }
    };
    ticks(1,4);src.reset_n=1;ticks(1,4);
    auto send=[&](unsigned v) {
        ticks(0,217);
        for(unsigned i=0;i<8;++i) ticks((v>>i)&1,217);
        ticks(1,217);
    };
    auto receive=[&]() {
        assert(!src.tx);
        unsigned v=0;
        for(unsigned j=0;j<8;++j) {ticks(1,217);v|=src.tx<<j;}
        ticks(1,217);assert(src.tx);ticks(1,217);
        return v;
    };
    auto put=[&](unsigned address,unsigned data) {
        send('W');send(address>>8);send(address);send(data);assert(receive()==6);
    };
    auto run=[&](unsigned status) {
        send('G');assert(receive()==6);
        send('S');assert(receive()==status);
    };
    auto result=[&]() {
        uint32_t v=0;
        for(unsigned i=0;i<4;++i) {send('R');send(32);send(i+1);v|=receive()<<(8*i);}
        return v;
    };
    auto query=[&](unsigned op,unsigned expected) {
        send(op);assert(receive()==expected);
    };
    rtl_chip_profile profile{};
    rtl_chip_profile_eval(&profile);
    query(192,profile.cores);query(193,profile.contexts);
    query(194,profile.packed_bits);query(195,profile.hbm_gb);
    query(196,profile.pci&255);query(197,profile.pci>>8);
    query(198,profile.chips);query(199,profile.mhz&255);
    if(profile.cores<32) query(128+profile.cores,21);
    if(profile.contexts<16) query(160+profile.contexts,21);
    query(207,0);
    uint32_t commands[]={1,0,0,0,2,0,0,0, 3,4,0,1,1,1,1,0, 2,0,4,0,4,0,0,0};
    for(unsigned i=0;i<sizeof(commands);++i) put(i,commands[i/4]>>(8*(i%4)));
    put(8192,2);put(8193,254);put(8194,3);
    run(0xa5);assert(result()==uint32_t(-6));
    put(32,99);run(0xe1);
    put(32,3);put(8193,7);put(8194,6);
    run(0xa5);assert(result()==42);
    if(profile.cores>1 && profile.contexts>1) {
        query(129,6);query(207,1);
        query(161,6);
        for(unsigned i=0;i<sizeof(commands);++i) put(i,commands[i/4]>>(8*(i%4)));
        put(8192,2);put(8193,9);put(8194,7);
        run(0xa5);assert(result()==63);
        query(160,6);put(8193,13);
        query(128,6);assert(result()==42);
        query(129,6);send('R');send(32);send(1);assert(receive()==13);
        query(161,6);assert(result()==63);
        std::cout<<"PASS independent cores, private context images and selection bounds\n";
    }
    std::cout<<"PASS serial netlist/RTL comparison, UART GEMM -6, rejected opcode, recovery 42, "
             <<count<<" cycles\n";
}
