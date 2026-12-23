#include "backend.hpp"
#include "registry.hpp"
#include <ATen/Parallel.h>
#include <iostream>

using namespace opennpu;
int main(int argc,char** argv) try {
    auto mode=target(argc==2?argv[1]:"opennpu-sim");
    at::set_num_threads(1);
    at::manual_seed(941);
    auto a=at::randn({2,3})*.3, b=at::randn({3,4})*.3;
    auto u=at::randn({3})*.3,v=at::randn({3})*.3;
    auto x=at::randn({2,2,3})*.3, y=at::randn({2,3,4})*.3;
    for(const auto& [op,names]:schemas) {
        torch::jit::Module model("Kernel");
        std::string args="a,b";
        Tensor left=a,right=b,extra=at::zeros({2,4});
        if(op=="bmm" || op=="addbmm" || op=="baddbmm") {left=x;right=y;}
        if(op=="addr" || op=="ger" || op=="outer" || op=="inner" || op=="dot" || op=="vdot") {
            left=u;right=v;extra=at::zeros({3,3});
        }
        if(op=="addmv" || op=="mv") {right=v;extra=at::zeros({2});}
        if(names.find("beta")!=std::string::npos) args="c,a,b,beta=2,alpha=0.5";
        if(op=="linear") {args="a,b,c";right=b.t();extra=at::ones({4});}
        if(op=="conv2d") {
            left=at::randn({1,3,4,4})*.3;right=at::randn({4,3,2,2})*.3;
            extra=at::randn({4});args="a,b,c,[2,2],[0,0],[1,1],1";
        }
        if(op=="scaled_dot_product_attention") {left=x;right=x;extra=x;args="a,b,c";}
        model.define("def forward(self, a, b, c):\n    return torch."+op+"("+args+")\n");
        auto expected=model.forward({left,right,extra}).toTensor();
        stats={};
        auto actual=compile(model,mode).forward({left,right,extra}).toTensor();
        TORCH_CHECK(stats.products && stats.cycles && actual.sizes()==expected.sizes()
                    && at::allclose(actual,expected,.04,.025),"operator ",op);
        std::cout<<"PASS "<<op<<" products="<<stats.products<<" cycles="<<stats.cycles<<std::endl;
    }
} catch(const std::exception& e){ std::cerr<<e.what()<<'\n';return 1; }
