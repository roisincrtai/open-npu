#pragma once
#include "system.hpp"

namespace opennpu {
inline void rtl_submit(const npu::Queue& queue,npu::Image& image,uint64_t& total) {
    npu::Device chip;
    chip.run(queue,image);
    total+=chip.cycles;
}
}
