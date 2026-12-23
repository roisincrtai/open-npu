#include <cassert>
#include <cstdint>
#include <iostream>
extern "C" int opennpu_mm(const int8_t*,const int8_t*,int32_t*,uint32_t,uint32_t,uint32_t,int,uint64_t*);
int main() {
    int8_t a=2,b=3;
    int32_t result;
    uint64_t stats[2];
    assert(!opennpu_mm(&a,&b,&result,1,1,1,1,stats));
    assert(result==EXPECTED && stats[0]==CYCLES);
    std::cout<<"PASS compiled bridge result="<<result<<" cycles="<<stats[0]<<'\n';
}
