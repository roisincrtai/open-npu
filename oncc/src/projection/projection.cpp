#include "projection.hpp"
#include "../core/lowering.hpp"

namespace npu {
Program compile(const Matrix& x,const Matrix& w,const std::vector<int32_t>& bias,unsigned shift) {
    if (x.empty() || w.empty() || bias.empty() || shift>31 ||
        x.size()>131072 || w.size()>131072 || bias.size()>131072)
        throw std::invalid_argument("invalid projection shape");
    uint32_t m=x.size(), k=w.size(), n=bias.size();
    auto kernel=oncc::lower(m,k,n,shift);
    Program p;
    auto append=[&](const Matrix& source,unsigned cols) {
        for (const auto& row:source) {
            if (row.size()!=cols) throw std::invalid_argument("ragged matrix");
            p.image.insert(p.image.end(),row.begin(),row.end());
        }
    };
    append(x,k); append(w,n);
    p.image.resize(kernel.bias_offset);
    for (auto v:bias) for (int j=0; j<4; ++j) p.image.push_back(uint32_t(v)>>(8*j));
    p.image.resize(kernel.image_bytes);
    p.queue=std::move(kernel.commands);
    return p;
}
}
