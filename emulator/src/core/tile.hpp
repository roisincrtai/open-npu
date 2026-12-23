#pragma once
#include "rtl.hpp"

// One streamed operand per cycle, eight row and eight column broadcasts per K.
struct Tile {
    std::array<tensor_lane,64> lanes{};
    void tick(bool clear, bool step, int row, int col, uint8_t data) {
        for (int i=0; i<64; ++i) {
            auto& lane=lanes[i];
            lane.clear=clear;
            lane.enable=step;
            lane.accept_a=i/8==row;
            lane.accept_b=i%8==col;
            lane.data=data;
            lane.eval();
            lane.edge();
        }
    }
};
