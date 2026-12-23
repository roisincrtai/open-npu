// Trusted TorchScript causal models with a single [batch,time] token input.
#include "backend.hpp"
#include <ATen/Parallel.h>
#include <torch/csrc/jit/serialization/import.h>
#include <iostream>
#include <sstream>

int main(int argc,char** argv) try {
    if(argc!=5) throw std::invalid_argument("npu-model FILE opennpu[-sim] STEPS 'TOKEN IDS'");
    at::set_num_threads(1);
    c10::InferenceMode guard;
    auto model=torch::jit::load(argv[1],at::kCPU);
    model.eval();
    auto compiled=opennpu::compile(model,opennpu::target(argv[2]));
    const int steps=std::stoi(argv[3]);
    std::istringstream input(argv[4]);
    std::vector<int64_t> ids;
    for(int64_t v;input>>v;) {
        if(v<0) throw std::invalid_argument("negative token ID");
        ids.push_back(v);
    }
    TORCH_CHECK(input.eof() && !ids.empty() && steps>0 && steps<=4096);
    for(int i=0;i<steps;++i) {
        auto tokens=at::tensor(ids,at::kLong).unsqueeze(0);
        opennpu::stats={};
        auto output=compiled.forward({tokens});
        auto scores=output.isTuple() ? output.toTuple()->elements().at(0).toTensor() : output.toTensor();
        TORCH_CHECK(scores.dim()==3 && scores.size(0)==1 && scores.size(1)>0);
        auto last=scores[0][-1];
        TORCH_CHECK(last.isfinite().all().item<bool>() && opennpu::stats.cycles,
                    "invalid logits or no accelerated matrix operations");
        ids.push_back(last.argmax().item<int64_t>());
        std::cout<<"step="<<i<<" token="<<ids.back()<<" cycles="<<opennpu::stats.cycles
                 <<" products="<<opennpu::stats.products<<" submissions="<<opennpu::stats.submissions<<std::endl;
    }
} catch(const std::exception& e){ std::cerr<<e.what()<<'\n'; return 1; }
