#include "lattice.hpp"
#include <random>

using namespace miira;

int main(int argc,char** argv) {
    if (argc!=9) return 2;
    int width=std::stoi(argv[1]), channels=std::stoi(argv[2]), control=std::stoi(argv[3]);
    int memory=std::stoi(argv[4]), order=std::stoi(argv[5]);
    if (width!=512 || channels!=1024 || control!=32 || memory!=16 || order!=2) return 2;
    npu::Runtime rt;
    Matrix tokens;
    for (int i=6;i<argc;++i) {
        std::mt19937 embed(std::stoul(argv[i]));
        tokens.emplace_back(width);
        for (auto& x:tokens.back()) x=int(embed()%17)-8;
    }
    auto layer=[&](const Matrix& x,int cols,int seed,unsigned shift) {
        std::mt19937 rng(seed);
        Matrix weights(x.front().size(),std::vector<int8_t>(cols));
        for (auto& row:weights) for (auto& v:row) v=int(rng()%9)-4;
        auto y=rt.project(x,weights,std::vector<int32_t>(cols),shift);
        // Independent, untiled scalar baseline with a floating point exact binary scale.
        for (size_t i=0;i<x.size();++i) for (int j=0;j<cols;++j) {
            int64_t sum=0;
            for (size_t k=0;k<weights.size();++k) sum+=x[i][k]*weights[k][j];
            if (y[i][j]!=quantize(std::ldexp(double(sum),-int(shift))))
                throw std::runtime_error("Miira projection mismatch");
        }
        return y;
    };
    auto input=layer(tokens,channels+memory,1,5);
    auto gate=layer(tokens,channels,2,5);
    auto ctrl=layer(tokens,control,3,5);
    for (auto& row:ctrl) for (auto& value:row) value=quantize(silu(value/8.)*8);
    auto params=layer(ctrl,7*channels+3*memory,4,3);
    auto mixed=Lattice(channels,memory).process(input,gate,params);
    Lattice decode(channels,memory);
    for (size_t i=0;i<tokens.size();++i)
        if (decode.process({input[i]},{gate[i]},{params[i]}).front()!=mixed[i])
            throw std::runtime_error("decode state mismatch");
    auto result=layer(mixed,width,5,7);
    int64_t checksum=0;
    for (const auto& row:result) for (auto v:row) checksum+=v;
    std::cout << "Miira XS projections=5 submissions=" << rt.submissions
              << " cycles=" << rt.cycles << " checksum=" << checksum << '\n';
    return checksum!=-72 || rt.submissions!=19;
}
