#pragma once
#include "backend.hpp"
#include <ATen/Parallel.h>
#include <fstream>
#include <array>
#include <future>
#include <iomanip>
#include <iostream>

using namespace opennpu;
static std::pair<Tensor,Tensor> load(bool test) {
    int count=test?10000:50000;
    auto x=at::empty({count,48},at::kFloat);
    auto y=at::empty({count},at::kLong);
    auto data=x.data_ptr<float>();
    std::ifstream input;
    for(int i=0;i<count;++i) {
        if(i%10000==0) input=std::ifstream("cifar-10-batches-bin/"+
            (test?std::string("test_batch"):"data_batch_"+std::to_string(i/10000+1))+".bin",std::ios::binary);
        std::array<unsigned char,3073> row{};
        TORCH_CHECK(input.read(reinterpret_cast<char*>(row.data()),row.size()) && row[0]<10);
        y.data_ptr<int64_t>()[i]=row[0];
        // Non-overlapping 8x8 RGB averages.
        for(int p=0;p<48;++p) {
            unsigned sum=0;
            for(int a=0;a<8;++a) for(int b=0;b<8;++b)
                sum+=row[1+(p/16)*1024+(p/4%4*8+a)*32+(p%4)*8+b];
            *data++=(sum/64.f-120.f)/64.f;
        }
    }
    return {x,y};
}
