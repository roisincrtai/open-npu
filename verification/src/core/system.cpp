#include "projection.hpp"
#include "../../reference/cpp/functional.hpp"
#include <cassert>
#include <random>
#include <sstream>
using namespace npu;

static Image reference(const Queue& q,Image host) {
    Image local(131072), wire(q.size()*32);
    for(size_t i=0;i<q.size();++i)
        for(size_t j=0;j<8;++j) put_word(wire,i*32+j*4,q[i][j]);
    for(size_t i=0;i<wire.size();i+=32) execute(wire,i,host,local);
    return host;
}
static Image check(Queue q,Image host,unsigned stall=0) {
    auto expected=reference(q,host);
    Device d;
    d.run(q,host,stall);
    assert(expected==host && d.cycles && bool(d.stalls)==bool(stall));
    return host;
}
template<class F> void reject(F fn) {
    try { fn(); } catch(const std::exception&) { return; }
    throw std::logic_error("accepted invalid job");
}
int main(int argc,char**) {
    auto p=compile({{2,-3,5,1},{1,0,-2,4}},{{1,-2,3},{4,5,-6},{-2,3,1},{7,0,-4}},{3,2,-1},1);
    auto demo=check(p.queue,p.image);
    demo.resize(6);
    assert(demo==Image({251,255,12,18,253,248}));
    std::cout<<"PASS projection [-5 -1 12] [18 -3 -8]\n";
    if(argc>1) return 0;
    std::mt19937 rng(17);
    auto data=[&](unsigned m,unsigned n){
        Matrix x(m,std::vector<int8_t>(n));
        for(auto& row:x) for(auto& a:row) a=int(rng()%256)-128;
        return x;
    };
    for(unsigned s=0;s<32;++s) {
        unsigned m=1+rng()%19,n=1+rng()%17,k=1+rng()%17;
        std::vector<int32_t> bias(n);
        for(auto& v:bias) v=rng()%3 ? int(rng()%1001)-500 : rng()%2 ? INT32_MIN : INT32_MAX;
        auto program=compile(data(m,k),data(k,n),bias,s);
        for(unsigned period:{0,2,7}) {
            Device d;
            auto actual=program.image;
            d.run(program.queue,actual,period);
            assert(actual==reference(program.queue,program.image));
            assert(d.steps==((m+7)/8)*((n+7)/8)*k && bool(period)==bool(d.stalls));
        }
    }
    for(int start=-128;start<128;start+=64) {
        Image input(65536);
        for(int i=0;i<64;i++) input[i]=start+i;
        for(int i=0;i<256;i++) input[64+i]=i-128;
        auto out=check({{1,0,0,0,320},{3,320,0,64,64,256,1},{2,0,320,0,65536}},input);
        for(int i=0;i<64;++i) for(int j=0;j<256;++j)
            assert(word(out,4*(256*i+j))==uint32_t((i+start)*(j-128)));
    }
    Image host(16);
    put_word(host,0,INT32_MAX); put_word(host,4,0x80000000); put_word(host,8,1); put_word(host,12,~0u);
    auto sum=check({{1,0,0,0,16},{4,16,0,8,1,2},{2,0,16,0,8}},host);
    assert(word(sum,0)==0x80000000 && word(sum,4)==INT32_MAX);
    host.resize(52);
    int i=0;
    for(int v:{INT32_MIN,-257,-7,-5,-3,-1,0,1,3,5,7,255,INT32_MAX}) put_word(host,4*i++,v);
    auto out=check({{1,0,0,0,52},{5,52,0,0,13,0,0,1},{2,0,52,0,13}},host);
    out.resize(13);
    assert(out==Image({128,128,252,254,254,0,0,0,2,2,4,127,127}));
    assert(check({{1,131071,1,0,1},{2,0,131070,0,2},{1,0,1,0,1},{2,2,0,0,1}},
                 {'a','b','c'})==Image({0,'b','b'}));
    assert(check({{2,0,131071,0,1}},{'x'})==Image({0}));
    std::ostringstream trace;
    Device d;
    d.run({{1,131071,0,0,1},{2,1,131071,0,1}},host,2,&trace);
    assert(trace.str().find("\n1,0,0,")!=std::string::npos);
    for(auto invalid:Queue{{99},{1},{1,0,15,0,2},{2,0,131072,0,1},{2,0,0,0,1,1},
        {3,1,8,9,1,1,1},{3,0,0,8,1,1,1},{3,0,0,0,~0u,1,~0u},{4,4,0,16,1,2},
        {4,0,0,0,1,1},{4,0,0,0,1u<<31,1u<<31},{5,3,0,0,1},{5,8,0,0,1,0,0,32}}) {
        reject([&]{validate({invalid},16);});
        reject([&]{reference({invalid},Image(16));});
    }
    reject([]{validate({},16);});
    reject([]{compile(Matrix(256,{0}),Matrix(1,std::vector<int8_t>(256)),std::vector<int32_t>(256),0);});
    reject([]{compile({{1,2}},{{3}},{4},0);});
    reject([]{compile({{1}},{{3}},{4},32);});
    std::cout<<"PASS queue, DMA, all INT8 pairs, 32 shifts, stalls, trace and malformed jobs\n";
}
