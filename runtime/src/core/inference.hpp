#pragma once
#include "projection.hpp"
namespace npu {
class Runtime {
    Device accelerator;
public:
    uint64_t cycles=0, submissions=0;
    Matrix project(const Matrix& x,const Matrix& w,const std::vector<int32_t>& bias,unsigned shift);
};
}
