#pragma once
#include "inference.hpp"
#include <cmath>
#include <algorithm>

namespace miira {
using npu::Matrix;
inline double silu(double x) { return x/(1+std::exp(-x)); }
inline int8_t quantize(double x) {
    return int8_t(std::clamp(std::nearbyint(x),-128.,127.));
}

// A two-stage Cauchy/hyperbolic lattice with independent per-channel state.
class Lattice {
    int channels, memory;
    std::vector<std::array<double,2>> history;
public:
    Lattice(int c,int m):channels(c),memory(m),history(c*m) {}
    Matrix process(const Matrix& input,const Matrix& gates,const Matrix& params) {
        Matrix output(input.size(),std::vector<int8_t>(channels));
        for (size_t t=0;t<input.size();++t) for (int c=0;c<channels;++c) {
            const auto& p=params[t];
            double y=0;
            for (int d=0;d<memory;++d) {
                auto& state=history[c*memory+d];
                double level[3]{};
                double u=input[t][c]/8.*silu(input[t][channels+d]/8.);
                for (int s=1;s>=0;--s) {
                    double a=p[2*c+s]/8., b=p[2*channels+2*c+s]/8.;
                    double r=1/(1+b*b), sin=std::tanh(a), cos=1/std::cosh(a);
                    level[s+1]=r*(sin*u+cos*state[s]);
                    u=r*(cos*u-sin*state[s]);
                }
                level[0]=u;
                state={level[0],level[1]};
                for (int s=0;s<3;++s)
                    y+=level[s]*p[4*channels+3*c+s]*p[7*channels+s*memory+d]/64.;
            }
            output[t][c]=quantize(8*y*silu(gates[t][c]/8.));
        }
        return output;
    }
};
}
