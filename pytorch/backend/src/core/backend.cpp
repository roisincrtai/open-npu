#include "gradient.hpp"
#include "registry.hpp"
#include "operators.hpp"
#include <torch/library.h>
#include <torch/csrc/jit/passes/subgraph_rewrite.h>
#include <system_error>
extern "C" int opennpu_mm(const int8_t*,const int8_t*,int32_t*,uint32_t,uint32_t,uint32_t,int,uint64_t*);

namespace opennpu {
thread_local Stats stats;
Target target(const std::string& name) {
    if(name=="opennpu") return Target::device;
    if(name=="opennpu-sim") return Target::simulator;
    throw std::invalid_argument("expected opennpu or opennpu-sim");
}
Tensor integer_mm(Tensor a,Tensor b,Target mode) {
    TORCH_CHECK(a.device().is_cpu() && b.device().is_cpu() && a.scalar_type()==at::kChar &&
        b.scalar_type()==at::kChar && a.dim()==2 && b.dim()==2 && a.size(1)==b.size(0));
    int64_t m=a.size(0), k=a.size(1), n=b.size(1);
    TORCH_CHECK(std::min({m,n,k})>0 && std::max({m,n,k})<=UINT32_MAX && mode!=Target::host);
    a=a.contiguous();
    b=b.contiguous();
    Tensor c=at::empty({m,n},at::kInt);
    uint64_t counts[2]{};
    int status=opennpu_mm(a.data_ptr<int8_t>(),b.data_ptr<int8_t>(),c.data_ptr<int32_t>(),
                           m,k,n,mode==Target::simulator,counts);
    if(status<0) throw std::system_error(-status,std::generic_category(),"OpenNPU device");
    TORCH_CHECK(status==0,"RTL job failed");
    stats.cycles+=counts[0];
    stats.submissions+=counts[1];
    ++stats.products;
    stats.ops+=2ull*m*k*n;
    stats.bytes+=m*k+k*n+4*m*n;
    return c;
}
Tensor matmul(Tensor a,Tensor b,Target mode) {
    if(mode!=Target::host && a.dim() && b.dim() && (a.dim()==1 || b.dim()==1)) {
        auto result=opennpu::matmul(a.dim()==1?a.unsqueeze(0):a,b.dim()==1?b.unsqueeze(-1):b,mode);
        if(a.dim()==1) result=result.squeeze(-2);
        if(b.dim()==1) result=result.squeeze(-1);
        return result;
    }
    if(mode==Target::host || a.dim()<2 || b.dim()<2 || !a.numel() || !b.numel() ||
       !a.device().is_cpu() || !b.device().is_cpu() || a.scalar_type()!=b.scalar_type() ||
       !(a.scalar_type()==at::kFloat || a.scalar_type()==at::kHalf || a.scalar_type()==at::kBFloat16) ||
       !a.isfinite().all().item<bool>() || !b.isfinite().all().item<bool>())
        return at::matmul(a,b);
    if(at::GradMode::is_enabled() && (a.requires_grad()||b.requires_grad()))
        return MatrixProduct::apply(a,b,mode);
    auto dtype=a.scalar_type();
    a=a.to(at::kFloat);
    b=b.to(at::kFloat);
    auto sx=a.abs().amax(-1,true)/127, sy=b.abs().amax(-2,true)/127;
    sx=at::where(sx>0,sx,1.);
    sy=at::where(sy>0,sy,1.);
    auto x=(a/sx).round().clamp(-127,127).to(at::kChar);
    auto y=(b/sy).round().clamp(-127,127).to(at::kChar);
    auto shape=at::infer_size(a.sizes().slice(0,a.dim()-2),b.sizes().slice(0,b.dim()-2));
    Tensor out;
    if(b.dim()==2) {
        out=integer_mm(x.reshape({-1,x.size(-1)}),y,mode);
    } else {
        auto expand=[&](Tensor v) {
            auto dims=shape;
            dims.insert(dims.end(),{v.size(-2),v.size(-1)});
            return v.expand(dims).flatten(0,-3);
        };
        x=expand(x);
        y=expand(y);
        std::vector<Tensor> batch;
        for(int64_t i=0;i<x.size(0);++i) batch.push_back(integer_mm(x[i],y[i],mode));
        out=at::stack(batch);
    }
    shape.insert(shape.end(),{a.size(-2),b.size(-1)});
    return (out.reshape(shape).to(at::kFloat)*sx*sy).to(dtype);
}
template<Target T> Tensor mm(const Tensor& a,const Tensor& b) { return matmul(a,b,T); }
template<Target T> Tensor linear(const Tensor& a,const Tensor& w,const std::optional<Tensor>& bias) {
    auto result=matmul(a,w.t(),T);
    return bias ? result+*bias : result;
}
template<Target T> Tensor convolution(const Tensor& x,const Tensor& w,const std::optional<Tensor>& bias,
                                      at::IntArrayRef stride,at::IntArrayRef pad,at::IntArrayRef dilation,int64_t groups) {
    return opennpu::conv2d(x,w,bias,stride,pad,dilation,groups,T);
}
template<Target T> Tensor outer(const Tensor& a,const Tensor& b) {
    TORCH_CHECK(a.dim()==1 && b.dim()==1);
    return opennpu::matmul(a.unsqueeze(1),b.unsqueeze(0),T);
}
template<Target T> Tensor inner(const Tensor& a,const Tensor& b) {
    if(!a.dim() || !b.dim() || !a.numel() || !b.numel()) return at::inner(a,b);
    auto shape=a.sizes().slice(0,a.dim()-1).vec();
    shape.insert(shape.end(),b.sizes().begin(),b.sizes().end()-1);
    return opennpu::matmul(a.reshape({-1,a.size(-1)}),b.reshape({-1,b.size(-1)}).t(),T).reshape(shape);
}
enum class Sum { matrix, batch, rank_one };
template<Target T, Sum reduction> Tensor accumulate(const Tensor& bias,const Tensor& a,const Tensor& b,
                                                    const at::Scalar& beta,const at::Scalar& alpha) {
    auto output=reduction==Sum::rank_one?outer<T>(a,b):opennpu::matmul(a,b,T);
    if(reduction==Sum::batch) output=output.sum(0);
    // Keep a zero bias derivative even when beta=0 and the bias contains NaNs.
    auto term=beta.equal(0)?at::where(at::zeros_like(bias,at::kBool),bias,0.):bias*beta;
    return output*alpha+term;
}
template<Target T> Tensor sdpa(const Tensor& q,const Tensor& k,const Tensor& v,const std::optional<Tensor>& mask,
                               double dropout,bool causal,std::optional<double> scale,bool gqa) {
    if(mask || dropout!=0 || scale || gqa || q.dim()<3)
        return at::scaled_dot_product_attention(q,k,v,mask,dropout,causal,scale,gqa);
    return opennpu::attention(q,k,v,T,causal);
}
template<Target T> void register_backend(torch::Library& m,const std::string& prefix) {
    m.def((prefix+"mm").c_str(), &mm<T>);
    m.def((prefix+"linear").c_str(), &linear<T>);
    m.def((prefix+"outer").c_str(), &outer<T>);
    m.def((prefix+"inner").c_str(), &inner<T>);
    m.def((prefix+"addmm").c_str(), &accumulate<T,Sum::matrix>);
    m.def((prefix+"addbmm").c_str(), &accumulate<T,Sum::batch>);
    m.def((prefix+"addr").c_str(), &accumulate<T,Sum::rank_one>);
    m.def((prefix+"conv2d").c_str(), &convolution<T>);
    m.def((prefix+"scaled_dot_product_attention").c_str(), &sdpa<T>);
}
TORCH_LIBRARY(opennpu,m) {
    register_backend<Target::simulator>(m,"sim_");
    register_backend<Target::device>(m,"chip_");
}
torch::jit::Module compile(const torch::jit::Module& model,Target mode) {
    auto result=model.clone();
    if(mode==Target::host) return result;
    torch::jit::SubgraphRewriter pass;
    const std::map<std::string,std::string> alias={
        {"matmul","mm"},{"bmm","mm"},{"mv","mm"},{"dot","mm"},{"vdot","mm"},
        {"ger","outer"},{"baddbmm","addmm"},{"addmv","addmm"}
    };
    for(const auto& [op,names]:schemas) {
        std::string args="(%";
        for(char c:names) {if(c==',') args+=", %"; else args+=c;}
        args+=")";
        auto pattern=[&](std::string fn) {
            return "graph"+args+":\n  %r = "+fn+args+"\n  return (%r)";
        };
        pass.RegisterRewritePattern(pattern("aten::"+op),pattern(std::string("opennpu::")+
            (mode==Target::device?"chip_":"sim_")+(alias.count(op)?alias.at(op):op)));
    }
    for(auto sub:result.modules()) for(auto method:sub.get_methods()) {
        auto graph=method.graph();
        pass.runOnGraph(graph);
    }
    return result;
}
}
