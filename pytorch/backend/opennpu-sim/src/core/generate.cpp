// Native inference for the pinned TinyStories-1M GPT-Neo state dictionary.
// Read known tensor records directly, without interpreting a pickle program.
#include "backend.hpp"
#include <ATen/Parallel.h>
#include <caffe2/serialize/inline_container.h>
#include <iostream>
using namespace opennpu;

class TinyStories {
    caffe2::serialize::PyTorchStreamReader file;
    std::map<int,Tensor> tensors;
    Tensor weight(int id,int rows,int cols=0) {
        if(!tensors.count(id)) {
            auto [record,size]=file.getRecord("data/"+std::to_string(id));
            TORCH_CHECK(size==sizeof(float)*rows*std::max(1,cols),"unexpected tensor ",id);
            auto value=at::from_blob(record.get(),{rows,std::max(1,cols)},at::kFloat).clone();
            tensors[id]=cols ? value : value.flatten();
        }
        return tensors.at(id);
    }
public:
    explicit TinyStories(const std::string& path):file(path){}
    Tensor logits(const std::vector<int64_t>& tokens,Target mode) {
        auto word=weight(0,50257,64);
        int64_t n=tokens.size();
        auto x=word.index_select(0,at::tensor(tokens,at::kLong))+weight(1,2048,64).narrow(0,0,n);
        auto norm=[&](int i){return at::layer_norm(x,{64},weight(i,64),weight(i+1,64),1e-5);};
        auto dot=[&](Tensor a,Tensor b){return opennpu::matmul(a,b,mode);};
        for(int layer=0;layer<8;++layer) {
            int i=2+layer*15;
            auto h=norm(i);
            auto heads=[&](int j){return dot(h,weight(i+j,64,64).t()).view({n,16,4}).transpose(0,1);};
            auto key=heads(4), value=heads(5), query=heads(6);
            auto scores=dot(query,key.transpose(-1,-2));
            auto mask=at::ones({n,n},at::kBool).tril();
            if(layer%2) mask=mask.triu(-255);
            auto prob=scores.masked_fill(~mask,-INFINITY).softmax(-1);
            auto context=dot(prob,value).transpose(0,1).reshape({n,64});
            x=x+(dot(context,weight(i+7,64,64).t())+weight(i+8,64));
            auto ff=at::gelu(dot(norm(i+9),weight(i+11,256,64).t())+weight(i+12,256),"tanh");
            x=x+(dot(ff,weight(i+13,64,256).t())+weight(i+14,64));
        }
        return dot(norm(122),word.t()).select(0,n-1);
    }
};
int main(int argc,char** argv) try {
    at::set_num_threads(1);
    c10::InferenceMode guard;
    if(argc<3) throw std::invalid_argument("generate CHECKPOINT opennpu[-sim] [steps [token IDs...]]");
    TinyStories model(argv[1]);
    Target mode=target(argv[2]);
    int steps=argc>3 ? std::stoi(argv[3]) : 3;
    std::vector<int64_t> ids{7454,2402,257,640}; // Once upon a time
    if(argc>4) ids.clear();
    for(int i=4;i<argc;++i) ids.push_back(std::stoi(argv[i]));
    TORCH_CHECK(steps>0 && ids.size()+steps<=2049);
    uint64_t cycles=0;
    for(int i=0;i<steps;++i) {
        auto ref=model.logits(ids,Target::host);
        stats={};
        auto result=model.logits(ids,mode);
        auto token=result.argmax().item<int64_t>();
        auto cosine=at::cosine_similarity(ref,result,0).item<float>();
        std::cout<<argv[2]<<" step="<<i<<" token="<<token<<" eager="<<ref.argmax().item<int64_t>()
                 <<" cosine="<<cosine<<" cycles="<<stats.cycles<<" submissions="<<stats.submissions
                 <<" products="<<stats.products<<" ops="<<stats.ops<<" bytes="<<stats.bytes<<std::endl;
        TORCH_CHECK(stats.cycles && cosine>.9);
        if(argc<=4 && i<3) TORCH_CHECK(token==std::vector<int64_t>({11,612,373})[i]);
        cycles+=stats.cycles;
        ids.push_back(token);
    }
    std::cout<<"PASS trained generation cycles="<<cycles<<" estimated_device_ms_at_100MHz="<<cycles/1e5<<'\n';
    if(argc<=4 && steps==3) std::cout<<"Once upon a time, there was\n";
} catch(const std::exception& e){ std::cerr<<e.what()<<'\n'; return 1; }
