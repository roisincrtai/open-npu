#include "ulx3s.hpp"
#include <iostream>
#include <stdexcept>

int main() {
    ulx3s board;
    for (bool inject : {false,true,false}) {
        board.reset_n=0;
        board.eval(); board.edge();
        board.reset_n=1;
        unsigned ticks=0;
        while (ticks<1000) {
            board.eval();
            if (board.finished) break;
            if (inject && board.launch && board.index==4) board.dut.block_ram.ram0.at(14)^=1;
            board.edge();
            ++ticks;
        }
        if (board.checked!=6 || !board.finished || board.led!=(inject ? 0xe1u : 0xa5u))
            throw std::runtime_error("board self-test mismatch at "+std::to_string(ticks)+
                                     " led="+std::to_string(board.led));
        std::cout << "ULX3S RTL " << (inject ? "corruption detected" : "known answer passed")
                  << " LED=0x" << std::hex << board.led << std::dec << " cycles=" << ticks << '\n';
    }
}
