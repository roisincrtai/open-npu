#pragma once
#include "queue.hpp"

namespace npu {
void validate(const Queue&, size_t);

class HBM;
class Device {
    template<class Memory> void clock(const Queue&,Memory&,unsigned,std::ostream*);
public:
    uint64_t cycles = 0, transferred = 0, steps = 0, stalls = 0;
    void run(const Queue&,HBM&);
    void run(const Queue& q, Image& host, unsigned stall_period=0, std::ostream* trace=nullptr);
};
}
