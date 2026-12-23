#pragma once
#include "submit.hpp"

namespace opennpu {
inline int pci_submit(const npu::Queue& queue,npu::Image& image,uint64_t& total) {
    uint64_t cycles=0;
    int status=npu::submit_chip(queue,image,cycles);
    if(!status) total+=cycles;
    return -status;
}
}
