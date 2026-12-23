#include "operators.hpp"
#include <ATen/Parallel.h>
#include <unistd.h>
#include <iostream>

int main() try {
    using namespace opennpu;
    at::set_num_threads(1);
    at::manual_seed(7);
    auto sim=target("opennpu-sim");
    auto a=at::randint(-128,128,{65,481},at::kChar);
    auto b=at::randint(-128,128,{129,481},at::kChar).t();
    auto expected=at::mm(a.to(at::kFloat),b.to(at::kFloat)).to(at::kInt);
    TORCH_CHECK(integer_mm(a,b,sim).equal(expected) && stats.submissions==8);
    bool rejected=false;
    try { integer_mm(a,a,sim); } catch(const c10::Error&){ rejected=true; }
    TORCH_CHECK(rejected);
    stats={};
    auto x=at::randn({2,1,3,7}),y=at::randn({1,3,7,5});
    TORCH_CHECK(at::allclose(opennpu::matmul(x,y,sim),at::matmul(x,y),.04,.07));
    TORCH_CHECK(opennpu::matmul(x*0,y,sim).equal(at::matmul(x*0,y)) && stats.products==12);
    torch::jit::Module model("Layer");
    model.define(R"JIT(
        def forward(self, x, w, b, v):
            return torch.matmul(torch.relu(torch.linear(x, w, b)), v)
    )JIT");
    std::vector<torch::jit::IValue> args{at::randn({2,3,8}),at::randn({12,8})/4,
                                         at::randn({12}),at::randn({12,5})/4};
    auto ref=model.forward(args).toTensor();
    stats={};
    auto result=compile(model,sim).forward(args).toTensor();
    TORCH_CHECK(stats.products==2 && stats.cycles && at::allclose(result,ref,.03,.035));
    auto chip=compile(model,target("opennpu"));
    if(access("/dev/opennpu0",F_OK)==0) {
        TORCH_CHECK(chip.forward(args).toTensor().equal(result));
    } else {
        bool missing=false;
        try { chip.forward(args); }
        catch(const std::exception& e){missing=std::string(e.what()).find("OpenNPU device")!=std::string::npos;}
        TORCH_CHECK(missing);
    }
    auto prior=stats.products;
    auto input=at::ones({3,5}).requires_grad_(true);
    opennpu::matmul(input,at::ones({5,2}),sim).sum().backward();
    TORCH_CHECK(input.grad().eq(2).all().item<bool>() && stats.products==prior+2);
    auto im=at::randn({2,3,6,6}).requires_grad_(true);
    auto filter=(at::randn({4,3,2,2})*.2).requires_grad_(true);
    auto conv=opennpu::conv2d(im,filter,{}, {2,2},{0,0},{1,1},1,sim);
    auto baseline=at::conv2d(im,filter,{}, {2,2},at::IntArrayRef{0,0},{1,1},1);
    TORCH_CHECK(at::allclose(conv,baseline,.03,.035));
    conv.sum().backward();
    auto dw=filter.grad().clone();
    filter.mutable_grad()=at::Tensor();
    baseline.sum().backward();
    TORCH_CHECK(at::allclose(dw,filter.grad(),.04,.10));
    auto q=at::randn({2,3,4}).requires_grad_(true);
    auto att=opennpu::attention(q,q,q,sim,true);
    TORCH_CHECK(at::allclose(att,opennpu::attention(q,q,q,Target::host,true),.05,.05));
    att.sum().backward();
    TORCH_CHECK(q.grad().isfinite().all().item<bool>());
    torch::jit::Module fixture("Causal");
    fixture.register_buffer("weight",at::eye(8));
    fixture.define(R"JIT(
        def forward(self, tokens):
            x = torch.embedding(self.weight, tokens)
            return torch.matmul(x, self.weight)
    )JIT");
    fixture.save("build/causal.pt");
    std::cout<<"PASS LibTorch graph, integer tails, broadcast, gradients, device path\n";
} catch(const std::exception& e){std::cerr<<e.what()<<'\n'; return 1; }
