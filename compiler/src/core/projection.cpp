#include "projection.hpp"

namespace npu {
Program compile(const Matrix& x,const Matrix& w,const std::vector<int32_t>& bias,unsigned shift) {
    if (x.empty() || w.empty() || bias.empty() || shift>31 ||
        x.size()>131072 || w.size()>131072 || bias.size()>131072)
        throw std::invalid_argument("invalid projection shape");
    uint32_t m=x.size(), k=w.size(), n=bias.size();
    if (uint64_t(m)*k + uint64_t(k)*n + 4*n + 5ull*m*n > 131072)
        throw std::length_error("tile too large");
    uint32_t weights=m*k, offset=(weights+k*n+3)&~3u;
    uint32_t acc=offset+4*n, out=acc+4*m*n;
    if (out+m*n>131072) throw std::length_error("padding exceeds SRAM");
    Program p;
    auto append=[&](const Matrix& source,unsigned cols) {
        for (const auto& row:source) {
            if (row.size()!=cols) throw std::invalid_argument("ragged matrix");
            p.image.insert(p.image.end(),row.begin(),row.end());
        }
    };
    append(x,k); append(w,n);
    p.image.resize(offset);
    for (auto v:bias) for (int j=0; j<4; ++j) p.image.push_back(uint32_t(v)>>(8*j));
    p.image.resize(std::max(acc,m*n));
    p.queue={{1,0,0,0,acc},{3,acc,0,weights,m,n,k},{4,acc,acc,offset,m,n},
             {5,out,acc,0,m*n,0,0,shift},{2,0,out,0,m*n}};
    return p;
}
}
