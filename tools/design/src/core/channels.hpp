#pragma once
#include "rtl.hpp"
#include <stdexcept>
#include <algorithm>
#include <array>
#include <cstdint>

namespace study {
// Traffic is one continuous stream of 128-byte transfers. Stripe burst i onto
// (i * stride) mod 32. A stride of 32 deliberately aliases all traffic.
inline uint64_t service(uint64_t bytes, unsigned stride=1) {
    std::array<bandwidth_budget,32> channels{};
    for (uint64_t i=0;i<(bytes+127)/128;++i)
        channels[i*stride%channels.size()].demand++;
    uint64_t cycles=0;
    for (auto& ch:channels) {
        ch.reset=1; ch.eval(); ch.edge(); ch.reset=0;
        ch.enable=1;
        uint64_t time=0;
        while (ch.served<ch.demand) {
            ch.eval(); ch.edge();
            if (++time>2ull*ch.demand+1) throw std::runtime_error("memory stalled");
        }
        cycles=std::max(cycles,time);
    }
    return cycles;
}
}
