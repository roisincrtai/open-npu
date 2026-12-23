#include "fabric.hpp"

namespace fpga {
// First byte first, MSB first. Pad only the trailing low bits of the final
// byte. The serial loader must stop after exactly fabric.bits() valid edges.
std::vector<uint8_t> Route::encode() const {
    std::vector<uint8_t> bytes((fabric.bits()+7)/8);
    size_t index=0;
    auto put=[&](uint64_t value,unsigned n) {
        while(n) {
            auto bit=(value>>(--n))&1;
            bytes.at(index/8)|=uint8_t(bit<<(7-index%8));
            ++index;
        }
    };
    for(unsigned r=fabric.rows;r--;) for(unsigned i=fabric.lanes;i--;) {
        const Site* site=i<rows[r].size()?&rows[r][i]:nullptr;
        put(site?site->truth:0,1u<<fabric.k);
        for(unsigned j=fabric.k;j--;)
            put(site && j<site->pins.size()?site->pins[j]:0,fabric.select_bits());
    }
    for(auto it=sinks.rbegin();it!=sinks.rend();++it) put(*it,fabric.select_bits());
    if(index!=fabric.bits()) throw std::logic_error("incorrect chain length");
    return bytes;
}
}
