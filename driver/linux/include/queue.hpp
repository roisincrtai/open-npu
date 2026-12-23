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
}
