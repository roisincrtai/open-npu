#pragma once
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace study {
struct Design {
    unsigned clusters, side;
    double ghz, bandwidth_tb, watts, area_mm2, compute_fraction;
    double lanes() const { return double(clusters)*side*side; }
    double tops() const { return 2*lanes()*ghz/1000; }
    double period_ps() const { return 1000/ghz; }
    double lane_um2() const { return area_mm2*1e6*compute_fraction/lanes(); }
    double mac_pj() const { return watts*compute_fraction*2/tops(); }
    double balance() const { return tops()/bandwidth_tb; }
    double cold_gemm(unsigned m,unsigned n,unsigned k) const {
        if (!m || !n || !k) throw std::invalid_argument("zero dimension");
        const double intensity=2./(1./m+1./n+4./k);
        return std::min(tops(),intensity*bandwidth_tb);
    }
    void validate() const {
        for (double v:{double(clusters),double(side),ghz,bandwidth_tb,watts,area_mm2,compute_fraction})
            if (!std::isfinite(v) || v<=0) throw std::invalid_argument("invalid budget");
        if (compute_fraction>1) throw std::invalid_argument("invalid fraction");
    }
};
}
