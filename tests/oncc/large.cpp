#include <cassert>
#include <cstdint>
#include <iostream>
extern "C" int oncc_launch(uint8_t*,uint32_t,int(*)(const uint32_t*,uint32_t,uint8_t*,uint32_t));
static uint8_t input[80000];
static int check(const uint32_t* words,uint32_t count,uint8_t* data,uint32_t size) {
    assert(data==input && size==sizeof input && count==3);
    assert(words[0]==1 && words[4]==size && words[8]==3 && words[14]==40000 && words[16]==2);
    return -57;
}
int main() {
    assert(oncc_launch(nullptr,80000,check)==-1);
    assert(oncc_launch(input,79999,check)==-1);
    assert(oncc_launch(input,80000,nullptr)==-1);
    assert(oncc_launch(input,80000,check)==-57);
    assert(oncc_launch(input,UINT32_MAX,check)==-57);
    std::cout<<"PASS native large image, unsigned capacity, null pointers, callback status\n";
}
