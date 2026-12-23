#include "system.hpp"
#include <cassert>
#include <algorithm>
extern "C" int oncc_launch(uint8_t*,uint32_t,int(*)(const uint32_t*,uint32_t,uint8_t*,uint32_t));
static int submit(const uint32_t* words,uint32_t count,uint8_t* data,uint32_t size) {
    npu::Queue commands(count);
    for(auto& d:commands) {std::copy_n(words,8,d.begin()); words+=8;}
    npu::Image image(data,data+size);
    npu::Device chip;
    chip.run(commands,image);
    assert(chip.steps==2 && chip.cycles);
    std::copy_n(image.begin(),2,data);
    return 0;
}
int main() {
    // [2,-3] x [[4,1],[-1,2]] + [2,-1], followed by nearest-even /2.
    uint8_t input[16]={2,253,4,1,255,2,0,0,2,0,0,0,255,255,255,255};
    assert(oncc_launch(input,15,submit)==-1 && oncc_launch(input,16,nullptr)==-1);
    assert(oncc_launch(input,16,submit)==0 && input[0]==6 && input[1]==254);
    std::cout<<"PASS native launch, RTL fused projection, ties and bounds\n";
}
