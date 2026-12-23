#pragma once
#include "rtl.hpp"
#include <vector>
#include <algorithm>
#include <stdexcept>

namespace study {
struct Work {
    unsigned m,n,k;
    uint64_t ops() const { return 2ull*m*n*k; }
    uint64_t bytes() const { return uint64_t(m)*k + uint64_t(k)*n + 4ull*m*n; }
};

struct Schedule {
    uint64_t compute_cycles=0;
    unsigned tiles=0, busy=0;
};

// Output-stationary analytical clusters. Unlike the Micro RTL, a full
// cluster is assumed to consume a whole rank-one update each active cycle.
inline Schedule schedule(Work w,unsigned count) {
    if (!count || !w.m || !w.n || !w.k) throw std::invalid_argument("invalid workload");
    cluster_dispatch d;
    d.clusters=count;
    d.tiles=((w.m+63)/64)*((w.n+63)/64);
    d.reset=1; d.eval(); d.edge(); d.reset=0;
    std::vector<uint64_t> free_at(count);
    unsigned issued=0;
    for (uint64_t time=0;issued<d.tiles;++time) {
        d.ready=free_at.at(d.endpoint)<=time;
        d.eval();
        if (!d.valid || d.tile!=issued || d.endpoint!=issued%count)
            throw std::logic_error("dispatch ordering");
        if (d.ready) {
            free_at[d.endpoint]=time+w.k;
            ++issued;
        }
        d.edge();
    }
    d.eval();
    if (d.valid) throw std::logic_error("dispatch overrun");
    unsigned busy=std::count_if(free_at.begin(),free_at.end(),[](auto n){return n!=0;});
    return {*std::max_element(free_at.begin(),free_at.end()),issued,busy};
}
}
