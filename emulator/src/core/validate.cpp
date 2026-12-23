#include "system.hpp"
namespace npu {
using U = uint64_t;
struct Range {
    U start,end;
    bool hits(Range other) const { return start < other.end && other.start < end; }
};

static Range span(U base,U count,U width=1,U limit=131072) {
    if (base%width || !count || base>limit || count>(limit-base)/width)
        throw std::invalid_argument("invalid memory span");
    return {base,base+count*width};
}

void validate(const Queue& queue,size_t host_size) {
    if (queue.empty() || queue.size()>UINT32_MAX || host_size>UINT32_MAX)
        throw std::invalid_argument("invalid submission size");
    for (auto [op,d,a,b,m,n,k,s]:queue) {
        if (op==1 || op==2) {
            if (b || n || k || s) throw std::invalid_argument("reserved DMA fields");
            span(op==1 ? d : a,m);
            span(op==1 ? a : d,m,1,host_size);
        } else if (op==3) {
            auto out=span(d,U(m)*n,4);
            if (s || out.hits(span(a,U(m)*k)) || out.hits(span(b,U(k)*n)))
                throw std::invalid_argument("invalid GEMM");
        } else if (op==4) {
            auto out=span(d,U(m)*n,4);
            if (s || k || (a!=d && out.hits(span(a,U(m)*n,4))) || out.hits(span(b,n,4)))
                throw std::invalid_argument("invalid ADD");
        } else if (op==5) {
            if (b || n || k || s>31 || span(d,m).hits(span(a,m,4)))
                throw std::invalid_argument("invalid REQUANT");
        } else throw std::invalid_argument("invalid opcode");
    }
}
}
