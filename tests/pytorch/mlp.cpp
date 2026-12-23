// Explicit data-parallel backpropagation.
#include "cifar.hpp"

struct Gradient {
    Tensor dw,dv,da,db;
    double loss;
    int64_t correct;
    Stats work;
};

int main(int argc,char** argv) try {
    int devices=argc==1?4:std::stoi(argv[1]);
    TORCH_CHECK(devices>=1 && devices<=4);
    std::cout<<"CIFAR-10   |   MLP 48 - 16 - 10   |   SGD   |   "<<devices
             <<" PCI devices   |   batch 64"<<std::endl;
    std::cout<<std::fixed<<std::setprecision(4);
    at::set_num_threads(1);
    at::manual_seed(483);
    c10::InferenceMode guard;
    auto [x,y]=load(false);
    auto [test,labels]=load(true);
    Tensor w=at::randn({48,16})*.18, v=at::randn({16,10})*.2;
    Tensor a=at::zeros({16}), b=at::zeros({10});
    auto mm=[](Tensor l,Tensor r){return opennpu::matmul(l,r,Target::device);};
    auto evaluate=[&] {
        auto logits=mm((mm(test,w)+a).relu(),v)+b;
        auto loss=-logits.log_softmax(1).gather(1,labels.unsqueeze(1)).mean().item<double>();
        auto acc=logits.argmax(1).eq(labels).to(at::kFloat).mean().item<double>();
        std::cout<<"CIFAR-10 test=10000 loss="<<loss<<" accuracy="<<100*acc<<"%"<<" cycles="<<stats.cycles<<std::endl;
        return loss;
    };
    double before=evaluate();
    std::array<Stats,4> usage{};
    int batches=0;
    double loss=0;
    int64_t correct=0;
    for(int i=0;i<x.size(0);i+=64) {
        int count=std::min<int64_t>(64,x.size(0)-i);
        std::vector<std::future<Gradient>> shards;
        for(int slot=0;slot<devices;++slot) {
            int start=slot*count/devices, size=(slot+1)*count/devices-start;
            shards.emplace_back(std::async(std::launch::async,[&,slot,start,size] {
                c10::InferenceMode inference;
                TORCH_CHECK(opennpu_select_device(slot)==0);
                stats={};
                auto input=x.narrow(0,i+start,size);
                auto target=y.narrow(0,i+start,size);
                auto hidden=(mm(input,w)+a).relu();
                auto logits=mm(hidden,v)+b;
                auto ce=-logits.log_softmax(1).gather(1,target.unsqueeze(1)).sum().item<double>();
                auto hits=logits.argmax(1).eq(target).sum().item<int64_t>();
                auto err=logits.softmax(1);
                err.scatter_add_(1,target.unsqueeze(1),-at::ones({size,1}));
                err/=count;
                auto dh=mm(err,v.t())*hidden.gt(0);
                auto dv=mm(hidden.t(),err);
                auto dw=mm(input.t(),dh);
                TORCH_CHECK(stats.products==5 && stats.cycles && stats.submissions);
                return Gradient{dw,dv,dh.sum(0),err.sum(0),ce,hits,stats};
            }));
        }
        // All workers must finish reading this version of the weights before SGD.
        std::vector<Gradient> gradients;
        for(auto& task:shards) gradients.push_back(task.get());
        for(int slot=0;slot<devices;++slot) {
            auto& g=gradients[slot];
            loss+=g.loss;
            correct+=g.correct;
            usage[slot].cycles+=g.work.cycles;
            usage[slot].submissions+=g.work.submissions;
            v-=.07*g.dv; w-=.07*g.dw;
            a-=.07*g.da; b-=.07*g.db;
        }
        ++batches;
        if(batches%100==0 || i+count==x.size(0))
            std::cout<<"Train  "<<std::setw(5)<<i+count<<"/50000    loss="<<loss/(i+count)
                     <<"    accuracy="<<100.*correct/(i+count)<<"%"<<std::endl;
    }
    uint64_t cycles=0;
    for(int slot=0;slot<devices;++slot) {
        std::cout<<"/dev/opennpu"<<slot<<"   submissions="<<usage[slot].submissions
                 <<"   RTL cycles="<<usage[slot].cycles<<std::endl;
        cycles+=usage[slot].cycles;
    }
    TORCH_CHECK(evaluate()<before,"held-out loss did not improve");
    std::cout<<"PASS CIFAR-10 train=50000 batches="<<batches<<" training_cycles="<<cycles<<std::endl;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
