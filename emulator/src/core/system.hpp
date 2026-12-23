#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <stdexcept>
#include <iostream>

namespace npu {
using Image = std::vector<uint8_t>;
using Descriptor = std::array<uint32_t,8>;
using Queue = std::vector<Descriptor>;
void validate(const Queue&, size_t);

class Device {
public:
    uint64_t cycles = 0, transferred = 0, steps = 0, stalls = 0;
    void run(const Queue& q, Image& host, unsigned stall_period=0, std::ostream* trace=nullptr);
};
}
