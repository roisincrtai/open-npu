#pragma once
#include <array>
#include <map>
#include <string>
#include <stdexcept>
#include <cstdint>

namespace npu {
// External backing store. The RTL uses 32-bit offsets into a bounded DMA
// window. Window placement and capacity use 64-bit byte addresses.
class HBM {
    using Page=std::array<uint8_t,4096>;
    std::map<uint64_t,Page> pages;
    uint64_t base=0, length=0;
public:
    const uint64_t capacity;
    HBM(unsigned gb,const std::string& model,bool vm):capacity(uint64_t(gb)*1000000000) {
        if(model=="tiny-2G" || model=="tiny-8G") {
            if(!vm || gb!=(model=="tiny-2G"?2u:8u)) throw std::invalid_argument("tiny profiles are VM tests only");
        } else if(gb!=80 && gb!=160) throw std::invalid_argument("production HBM is 80 or 160 GB");
    }
    void window(uint64_t start,uint64_t size) {
        if(!size || size>UINT32_MAX || start>capacity || size>capacity-start)
            throw std::out_of_range("HBM window");
        base=start;
        length=size;
    }
    uint8_t& at(uint32_t offset) {
        if(offset>=length) throw std::out_of_range("HBM offset");
        uint64_t address=base+offset;
        return pages[address/4096][address%4096];
    }
    uint64_t allocated() const { return pages.size()*4096; }
    size_t size() const { return length; }
};
}
