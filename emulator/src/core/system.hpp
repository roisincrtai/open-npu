#pragma once
#include "tile.hpp"
#include "monitor.hpp"
#include <vector>
#include <stdexcept>
#include <iostream>

namespace npu {
using Image = std::vector<uint8_t>;
using Descriptor = std::array<uint32_t,8>;
using Queue = std::vector<Descriptor>;
void validate(const Queue&, size_t);

class Device {
    rv32 cpu;
    queue_control control;
    sequencer seq;
    scratch ram;
    Tile tile;
    vector_lane vec;
    requant quant;
public:
    uint64_t cycles = 0, transferred = 0, steps = 0, stalls = 0;
    bool tick(const Queue& q, Image& host, bool ready, std::ostream* trace = nullptr);
    void run(const Queue& q, Image& host, unsigned stall_period=0, std::ostream* trace=nullptr);
};
}
