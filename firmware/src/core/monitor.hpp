#pragma once
#include <array>
#include <cstdint>

namespace firmware {
// RV32I polling loop. The queue peripheral advances only on completion.
constexpr std::array<uint32_t,4> monitor = {
    0x00002023, // sw zero,0(zero)    submit
    0x00402083, // lw x1,4(zero)      poll idle
    0xfe008ee3, // beq x1,zero,-4
    0xff5ff06f  // jal zero,-12
};
}
