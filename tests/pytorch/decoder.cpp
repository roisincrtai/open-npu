// Forward pass for the two pinned checkpoints. Weights are streamed per
// layer, so a CPU reference and a PCI pass fit in the 4 GB Linux VM.
#include "backend.hpp"
#include <ATen/Parallel.h>
#include <fstream>
#include <sstream>
#include <iostream>
#include <map>
#include <array>
#include <future>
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
// Split independent columns (linear projections) or heads (attention).
// Each shard keeps the complete reduction axis and its quantization scales.
class ParallelDecoder {
    struct Shard {Tensor output; Stats work;};
    std::array<Stats,4> usage{};
public:
    uint64_t cycles=0, critical=0, submissions=0, products=0;
    Tensor operator()(Tensor x,Tensor y) {
        const bool heads=y.dim()==3;
        const int axis=heads?0:1;
        TORCH_CHECK(x.dim()==y.dim() && (heads || y.dim()==2) && y.size(axis)>=4);
        std::vector<std::future<Shard>> tasks;
        for(int slot=0;slot<4;++slot) {
            int64_t start=y.size(axis)*slot/4, count=y.size(axis)*(slot+1)/4-start;
            tasks.push_back(std::async(std::launch::async,[=] {
                c10::InferenceMode guard;
                TORCH_CHECK(opennpu_select_device(slot)==0);
                stats={};
                auto out=opennpu::matmul(heads?x.narrow(0,start,count):x,
                                         y.narrow(axis,start,count),Target::device);
                TORCH_CHECK(stats.products==uint64_t(heads?count:1) && stats.submissions && stats.cycles);
                return Shard{out,stats};
            }));
        }
        uint64_t longest=0;
        std::vector<Tensor> parts;
        for(int slot=0;slot<4;++slot) {
            auto shard=tasks[slot].get();
            parts.push_back(shard.output);
            usage[slot].cycles+=shard.work.cycles;
            usage[slot].submissions+=shard.work.submissions;
            cycles+=shard.work.cycles;
            submissions+=shard.work.submissions;
            longest=std::max(longest,shard.work.cycles);
        }
        critical+=longest;
        products+=heads?y.size(0):1;
        return at::cat(parts,axis);
    }
    void report() const {
        for(int i=0;i<4;++i)
            std::cout<<"/dev/opennpu"<<i<<"     submissions="<<usage[i].submissions
                     <<"     RTL cycles="<<usage[i].cycles<<'\n';
        std::cout<<"Aggregate cycles="<<cycles<<"   critical cycles="<<critical
                 <<"   submissions="<<submissions<<"   logical products="<<products<<'\n';
    }
};
static Tensor decode(Weights& w, bool smol, Tensor ids, ParallelDecoder* devices) {
    auto mm=[&](Tensor x,Tensor y) {
        return devices ? (*devices)(x,y) : opennpu::matmul(x,y,Target::host);
    };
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
        if(devices && (layer+1)%(smol?10:4)==0)
            std::cout<<(smol?"SmolLM":"GPT-2")<<" layer="<<layer+1<<"    aggregate RTL cycles="<<devices->cycles<<std::endl;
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
    std::cout<<(smol?"SmolLM-135M":"GPT-2 124M")<<"   |   4 PCI devices   |   column and attention head sharding"
             <<"   |   input IDs "<<argv[2]<<" "<<argv[3]<<std::endl;
    auto cpu=decode(weights,smol,ids,nullptr);
    ParallelDecoder devices;
    auto result=decode(weights,smol,ids,&devices);
    auto cosine=at::cosine_similarity(cpu,result,0).item<double>();
    devices.report();
    std::cout<<model<<" next_id="<<result.argmax().item<int64_t>()<<" fp32_id="<<cpu.argmax().item<int64_t>()
        <<" cosine="<<cosine<<std::endl;
    TORCH_CHECK(devices.products==(smol?751:337) && devices.critical && cosine>.90 && result.isfinite().all().item<bool>());
    std::cout<<"PASS "<<model<<" PCI inference"<<std::endl;
} catch(const std::exception& e){ std::cerr<<e.what()<<'\n';return 1; }
