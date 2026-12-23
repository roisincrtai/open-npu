#include "chip.h"
#include <cassert>
#include <random>
#include <iostream>

int main() {
    rtl_link_tx tx{};
    rtl_link_rx rx{};
    auto clock=[&] {
        rtl_link_tx_eval(&tx);
        rx.width=tx.width;
        rx.symbols=tx.symbols;
        rx.valid=tx.valid;
        rx.ready=tx.ready;
        rx.reset=tx.reset;
        rtl_link_rx_eval(&rx);
        rtl_link_tx_edge(&tx);
        rtl_link_rx_edge(&rx);
    };
    std::mt19937_64 random(483);
    for(unsigned width:{1,2,4,8}) {
        tx.reset=1;clock();tx.reset=0;
        tx.launch=1;tx.frame=random();tx.lanes=3;clock();
        assert(!tx.remaining);
        tx.lanes=width;clock();tx.launch=0;
        tx.ready=1;clock();
        tx.reset=1;clock();tx.reset=0;
        assert(!tx.remaining && !rx.done && !rx.received);
        for(int i=0;i<256;++i) {
            uint64_t frame=random();
            tx.launch=1;tx.frame=frame;tx.lanes=width;clock();
            tx.frame=~frame;tx.launch=0;tx.lanes=width==1?8:1;
            for(unsigned bit=0;bit<64;bit+=width) {
                tx.ready=0;clock();
                assert(!rx.done && tx.remaining==64-bit && tx.width==width);
                assert(tx.symbols==((frame>>bit)&((1u<<width)-1)));
                tx.ready=1;clock();
                assert(bool(rx.done)==(bit+width==64));
            }
            assert(rx.received==frame && !tx.remaining);
        }
    }
    std::cout<<"PASS 1024 SerDes frames, lane order, stalls, reset and width latching\n";
}
