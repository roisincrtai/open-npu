#pragma once
#include "queue.hpp"
#include <algorithm>
#include <optional>

namespace oncc {
struct Program {
    npu::Queue commands;
    uint32_t image_bytes, rhs_offset, bias_offset, output_bytes;
};

// A kernel consumes row-major signed bytes. A fused linear layer additionally
// consumes aligned i32 bias words and produces rounded saturated bytes.
inline Program lower(uint32_t m,uint32_t k,uint32_t n,std::optional<uint32_t> shift={}) {
    constexpr uint32_t ram=128*1024;
    if(!m || !n || !k || m>ram || n>ram || k>ram || (shift && *shift>31))
        throw std::invalid_argument("invalid dimensions or shift");
    const uint64_t rhs=uint64_t(m)*k, bytes=rhs+uint64_t(k)*n;
    const uint64_t bias=(bytes+3)&~uint64_t(3);
    const uint64_t acc=bias+(shift?4*n:0), elements=uint64_t(m)*n;
    const uint64_t tail=acc+4*elements;
    if(tail+(shift?elements:0)>ram)
        throw std::invalid_argument("kernel exceeds 128 KiB scratchpad, tile the operands");
    uint32_t load=shift?acc:bytes, result=shift?elements:4*elements;
    Program p{{},std::max(load,result),uint32_t(rhs),uint32_t(bias),result};
    auto base=uint32_t(acc);
    p.commands={{1,0,0,0,load},{3,base,0,p.rhs_offset,m,n,k}};
    if(shift) {
        p.commands.push_back({4,base,base,p.bias_offset,m,n});
        p.commands.push_back({5,uint32_t(tail),base,0,uint32_t(elements),0,0,*shift});
    }
    p.commands.push_back({2,0,uint32_t(shift?tail:acc),0,result});
    return p;
}
}
