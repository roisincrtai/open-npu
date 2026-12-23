#pragma once
#include "system.hpp"

namespace npu {
using Matrix = std::vector<std::vector<int8_t>>;
struct Program {
    Queue queue;
    Image image;
};
Program compile(const Matrix& x, const Matrix& w, const std::vector<int32_t>& bias, unsigned shift);
}
