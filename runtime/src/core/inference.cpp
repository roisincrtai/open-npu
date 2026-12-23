#include "inference.hpp"
#include <algorithm>

namespace npu {
Matrix Runtime::project(const Matrix& x,const Matrix& w,const std::vector<int32_t>& bias,unsigned shift) {
    if (x.empty() || w.empty() || bias.empty()) throw std::invalid_argument("empty input");
    for (const auto& row:w) if (row.size()!=bias.size()) throw std::invalid_argument("weight shape");
    Matrix y(x.size(),std::vector<int8_t>(bias.size()));
    // Keep an entire reduction local. Split output rows and columns as needed.
    for (size_t r=0; r<x.size();) {
        size_t rows=std::min<size_t>(64,x.size()-r);
        const size_t k=w.size();
        while (rows && rows*k+k+5*rows+7>131072) --rows;
        if (!rows) throw std::length_error("reduction requires K splitting");
        size_t width=(131072-rows*k-3)/(k+4+5*rows);
        Matrix part(x.begin()+r,x.begin()+r+rows);
        for (size_t c=0; c<bias.size(); c+=width) {
            size_t cols=std::min(width,bias.size()-c);
            Matrix weights;
            for (const auto& row:w) weights.emplace_back(row.begin()+c,row.begin()+c+cols);
            auto job=compile(part,weights,{bias.begin()+c,bias.begin()+c+cols},shift);
            accelerator.run(job.queue,job.image);
            cycles+=accelerator.cycles;
            ++submissions;
            for (size_t i=0; i<rows; ++i)
                std::copy_n(job.image.begin()+i*cols,cols,y[r+i].begin()+c);
        }
        r+=rows;
    }
    return y;
}
}
