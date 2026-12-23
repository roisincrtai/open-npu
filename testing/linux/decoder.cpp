// Forward pass for the two pinned checkpoints. Weights are streamed per
// layer, so a CPU reference and a PCI pass fit in the 4 GB Linux VM.
#include "backend.hpp"
#include <ATen/Parallel.h>
#include <fstream>
#include <sstream>
#include <iostream>
#include <map>
#include <cmath>

using namespace opennpu;
struct Entry {
    uint64_t offset,bytes;
    std::vector<int64_t> shape;
    at::ScalarType type;
};
class Weights {
    std::ifstream file;
    std::map<std::string,Entry> entries;
public:
    explicit Weights(std::string name):file(name+".safetensors",std::ios::binary) {
        uint64_t header=0;
        TORCH_CHECK(file.read(reinterpret_cast<char*>(&header),8) && header<10000000);
        std::ifstream table(name+".tsv");
        for(std::string line;std::getline(table,line);) {
            std::istringstream row(line);
            std::string key,dtype;
            uint64_t begin,end;
            int rank;
            TORCH_CHECK(row>>key>>dtype>>begin>>end>>rank);
            if(rank<1 || rank>2) continue;
            if(key.rfind("transformer.",0)==0) key.erase(0,12);
            TORCH_CHECK(begin<end && end<600000000);
            TORCH_CHECK(dtype=="F32" || dtype=="BF16" || dtype=="F16");
            Entry e{8+header+begin,end-begin,{},dtype=="F32"?at::kFloat:(dtype=="BF16"?at::kBFloat16:at::kHalf)};
            uint64_t bytes=e.type==at::kFloat?4:2;
            for(int i=0;i<rank;++i) {
                int64_t d;
                TORCH_CHECK(row>>d && d>0 && d<=65536);
                e.shape.push_back(d);
                bytes*=d;
            }
            TORCH_CHECK(bytes==e.bytes && entries.emplace(key,e).second);
        }
    }
    Tensor operator()(std::string key) {
        TORCH_CHECK(entries.count(key),"missing weight ",key);
        auto& e=entries.at(key);
        auto t=at::empty(e.shape,e.type);
        file.seekg(e.offset);
        TORCH_CHECK(file.read(static_cast<char*>(t.data_ptr()),e.bytes));
        return t.to(at::kFloat);
    }
};
static Tensor decode(Weights& w, bool smol,Tensor ids,Target mode) {
    auto mm=[&](Tensor x,Tensor y){return opennpu::matmul(x,y,mode);};
    const int64_t n=ids.numel(),heads=smol?9:12,hidden=heads*64;
    auto word=w(smol?"model.embed_tokens.weight":"wte.weight");
    auto x=word.index_select(0,ids);
    if(!smol) x+=w("wpe.weight").narrow(0,0,n);
    auto norm=[&](Tensor y,std::string name) {
        if(smol) return y*at::rsqrt(y.square().mean(-1,true)+1e-5)*w(name+".weight");
        return at::layer_norm(y,{hidden},w(name+".weight"),w(name+".bias"),1e-5);
    };
    auto split=[&](Tensor y) {return y.reshape({n,-1,64}).transpose(0,1);};
    auto angle=at::arange(n,at::kFloat).unsqueeze(1)*at::exp(at::arange(32,at::kFloat)*(-std::log(10000.)/32));
    auto phase=at::cat({angle,angle},1);
    auto rotate=[&](Tensor y) {
        auto parts=y.chunk(2,-1);
        return y*phase.cos()+at::cat({-parts[1],parts[0]},-1)*phase.sin();
    };
    for(int layer=0;layer<(smol?30:12);++layer) {
        auto p=(smol?"model.layers.":"h.")+std::to_string(layer)+".";
        auto linear=[&](Tensor y,std::string name) {
            auto weights=w(p+name+".weight");
            if(smol) return mm(y,weights.t());
            return mm(y,weights)+w(p+name+".bias");
        };
        auto y=norm(x,p+(smol?"input_layernorm":"ln_1"));
        Tensor q,k,v;
        if(smol) {
            q=rotate(split(linear(y,"self_attn.q_proj")));
            k=rotate(split(linear(y,"self_attn.k_proj"))).repeat_interleave(3,0);
            v=split(linear(y,"self_attn.v_proj")).repeat_interleave(3,0);
        } else {
            auto parts=linear(y,"attn.c_attn").chunk(3,-1);
            q=split(parts[0]); k=split(parts[1]); v=split(parts[2]);
        }
        auto scores=mm(q,k.transpose(-1,-2))/8.;
        auto mask=at::ones({n,n},at::kBool).triu(1);
        auto context=mm(scores.masked_fill(mask,-INFINITY).softmax(-1),v).transpose(0,1).reshape({n,hidden});
        x=x+linear(context,smol?"self_attn.o_proj":"attn.c_proj");
        y=norm(x,p+(smol?"post_attention_layernorm":"ln_2"));
        if(smol) x=x+linear(at::silu(linear(y,"mlp.gate_proj"))*linear(y,"mlp.up_proj"),"mlp.down_proj");
        else x=x+linear(at::gelu(linear(y,"mlp.c_fc"),"tanh"),"mlp.c_proj");
        if(mode==Target::device && (layer+1)%3==0)
            std::cout<<(smol?"SmolLM":"GPT-2")<<" layer="<<layer+1<<" cycles="<<stats.cycles<<std::endl;
    }
    return mm(norm(x,smol?"model.norm":"ln_f").narrow(0,n-1,1),word.t()).flatten();
}
int main(int argc,char** argv) try {
    TORCH_CHECK(argc==4);
    at::set_num_threads(1);
    c10::InferenceMode guard;
    std::string model=argv[1];
    bool smol=model=="smol";
    TORCH_CHECK(smol || model=="gpt2");
    Weights weights(model);
    auto ids=at::tensor({std::stoi(argv[2]),std::stoi(argv[3])},at::kLong);
    auto cpu=decode(weights,smol,ids,Target::host);
    auto result=decode(weights,smol,ids,Target::device);
    auto cosine=at::cosine_similarity(cpu,result,0).item<double>();
    std::cout<<model<<" next_id="<<result.argmax().item<int64_t>()<<" fp32_id="<<cpu.argmax().item<int64_t>()
        <<" cosine="<<cosine<<" cycles="<<stats.cycles<<" submissions="<<stats.submissions
        <<" products="<<stats.products<<std::endl;
    TORCH_CHECK(stats.products==(smol?751:337) && stats.cycles && cosine>.90 && result.isfinite().all().item<bool>());
    std::cout<<"PASS "<<model<<" PCI inference"<<std::endl;
} catch(const std::exception& e){ std::cerr<<e.what()<<'\n';return 1; }
