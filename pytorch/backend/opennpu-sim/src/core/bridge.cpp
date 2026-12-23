#include <algorithm>
#ifndef OPENNPU_DEVICE_ONLY
#include "system.hpp"
#endif
#include "submit.hpp"

// Per-thread choice for synchronous data-parallel workers.
extern "C" int opennpu_select_device(int index) {
    if(index < -1 || index > 4095) return -EINVAL;
    npu::selected_device=index;
    return 0;
}

// C ABI for contiguous row-major signed bytes. Return raw INT32 results so
// the host can apply each row and column's floating-point scale exactly once.
extern "C" int opennpu_mm(const int8_t* lhs,const int8_t* rhs,int32_t* output,
                          uint32_t m,uint32_t k,uint32_t n,int clocked,uint64_t* stats) {
    if (!lhs || !rhs || !output || !stats || !m || !n || !k) return 1;
    try {
#ifdef OPENNPU_DEVICE_ONLY
        if (clocked) return -ENOTSUP;
#else
        npu::Device device;
#endif
        stats[0]=stats[1]=0;
        for (size_t i=0;i<m;i+=64) for (size_t j=0;j<n;j+=128) {
            uint32_t rows=std::min<size_t>(64,m-i), cols=std::min<size_t>(128,n-j);
            std::vector<uint32_t> sums(rows*cols);
            for (size_t r=0;r<k;r+=480) {
                uint32_t depth=std::min<size_t>(480,k-r);
                uint32_t b=rows*depth, bytes=b+depth*cols, acc=(bytes+3)&~3u;
                uint32_t size=rows*cols*4;
                npu::Image host(std::max(size,bytes));
                for (uint32_t u=0;u<rows;++u)
                    std::copy_n(lhs+(i+u)*k+r,depth,host.begin()+u*depth);
                for (uint32_t t=0;t<depth;++t)
                    std::copy_n(rhs+(r+t)*n+j,cols,host.begin()+b+t*cols);
                npu::Queue queue={{1,0,0,0,bytes},{3,acc,0,b,rows,cols,depth},{2,0,acc,0,size}};
#ifndef OPENNPU_DEVICE_ONLY
                if (clocked) {
                    device.run(queue,host);
                    stats[0]+=device.cycles;
                } else
#endif
                {
                    uint64_t cycles=0;
                    if (int status=npu::submit_chip(queue,host,cycles)) return -status;
                    stats[0]+=cycles;
                }
                ++stats[1];
                for (size_t p=0;p<sums.size();++p) for (unsigned byte=0;byte<4;++byte)
                    sums[p]+=uint32_t(host[4*p+byte])<<(8*byte);
            }
            for (size_t u=0;u<rows;++u) for (size_t v=0;v<cols;++v) {
                auto x=sums[u*cols+v];
                output[(i+u)*n+j+v]=x<=INT32_MAX ? int32_t(x) : -1-int32_t(~x);
            }
        }
        return 0;
    } catch (const std::exception&) { return 2; }
}
