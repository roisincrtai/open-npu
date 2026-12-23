#include "cifar.hpp"
#include "operators.hpp"

using Weights=std::vector<Tensor>;
struct Result {
    Weights gradient;
    double loss;
    int64_t correct;
    Stats work;
};

static Tensor forward(Tensor input,const Weights& w,bool vit) {
    auto mm=[](Tensor a,Tensor b){return opennpu::matmul(a,b,Target::device);};
    // Strided shared 2x2 filter on 4x4 RGB. The four outputs are patch tokens.
    auto z=opennpu::conv2d(input.view({-1,3,4,4}),w[0],w[1],{2,2},{0,0},{1,1},1,Target::device);
    auto h=z.flatten(2).transpose(1,2);
    if(vit) {
        h=h+w[4];
        auto qkv=mm(at::layer_norm(h,{8}),w[5]).chunk(3,-1);
        h=h+mm(opennpu::attention(qkv[0],qkv[1],qkv[2],Target::device),w[6]);
        h=h+mm(at::gelu(mm(at::layer_norm(h,{8}),w[7])),w[8]);
    } else h=h.relu();
    return mm(h.flatten(1),w[2])+w[3];
}
int main(int argc,char** argv) try {
    TORCH_CHECK(argc==2,"vision cnn|vit");
    bool vit=std::string(argv[1])=="vit";
    TORCH_CHECK(vit || std::string(argv[1])=="cnn");
    at::set_num_threads(1);
    at::manual_seed(483);
    const int train=4096,test=1024,batch=64,shard=batch/4;
    std::cout<<std::fixed<<std::setprecision(4)<<"CIFAR-10   |   "<<(vit?"Tiny ViT":"CNN")
             <<"   |   four PCI devices   |   SGD   |   batch 64   |   LibTorch autograd"<<std::endl;
    auto [x,y]=load(false);
    auto [xt,yt]=load(true);
    Weights w{at::randn({8,3,2,2})*.22,at::zeros({8}),at::randn({32,10})*.16,at::zeros({10})};
    if(vit) w.insert(w.end(),{at::randn({4,8})*.1,at::randn({8,24})*.2,at::randn({8,8})*.2,
                              at::randn({8,16})*.2,at::randn({16,8})*.15});
    std::array<Stats,4> usage{};
    auto epoch=[&](bool training) {
        int count=training?train:test;
        double total=0;
        int64_t correct=0;
        for(int i=0;i<count;i+=batch) {
            std::vector<std::future<Result>> workers;
            for(int slot=0;slot<4;++slot) workers.push_back(std::async(std::launch::async,[&,slot] {
                TORCH_CHECK(opennpu_select_device(slot)==0);
                stats={};
                Weights local;
                for(auto& param:w) local.push_back(param.detach().requires_grad_(training));
                auto start=i+slot*shard;
                auto input=(training?x:xt).narrow(0,start,shard);
                auto target=(training?y:yt).narrow(0,start,shard);
                auto logits=forward(input,local,vit);
                auto loss=-logits.log_softmax(1).gather(1,target.unsqueeze(1)).sum();
                auto hits=logits.argmax(1).eq(target).sum().item<int64_t>();
                Weights grad;
                auto fwd=stats.products;
                TORCH_CHECK(fwd==uint64_t(vit?6+2*shard:2));
                if(training) {
                    (loss/batch).backward();
                    TORCH_CHECK(stats.products>fwd);
                    for(auto& p:local) {
                        TORCH_CHECK(p.grad().defined() && p.grad().isfinite().all().item<bool>());
                        grad.push_back(p.grad());
                    }
                }
                return Result{grad,loss.item<double>(),hits,stats};
            }));
            std::vector<Result> results;
            for(auto& t:workers) results.push_back(t.get());
            for(int slot=0;slot<4;++slot) {
                auto& r=results[slot];
                auto& u=usage[slot];
                u.submissions+=r.work.submissions;
                u.cycles+=r.work.cycles;
                total+=r.loss;
                correct+=r.correct;
                for(size_t p=0;p<r.gradient.size();++p) w[p]-=(vit?.025:.08)*r.gradient[p];
            }
            if((i+batch)%1024==0)
                std::cout<<(training?"Train  ":"Test   ")<<i+batch<<"/"<<count<<"    loss="<<total/(i+batch)
                         <<"    accuracy="<<100.*correct/(i+batch)<<"%"<<std::endl;
        }
        return total/count;
    };
    double before=epoch(false);
    epoch(true);
    double after=epoch(false);
    for(int slot=0;slot<4;++slot)
        std::cout<<"/dev/opennpu"<<slot<<"   submissions="<<usage[slot].submissions
                 <<"   RTL cycles="<<usage[slot].cycles<<std::endl;
    TORCH_CHECK(after<before,"held-out loss did not improve");
    std::cout<<"PASS "<<(vit?"Tiny ViT":"CNN")<<" forward, backward and held-out loss   |   counters include evaluation"<<std::endl;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
