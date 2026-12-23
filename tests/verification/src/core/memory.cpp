#include "system.hpp"
#include "hbm.hpp"
#include <cassert>
template<class F> void reject(F fn) {
    try { fn(); } catch(const std::exception&){ return; }
    throw std::runtime_error("invalid memory profile accepted");
}
int main() {
    for(unsigned gb:{2,8,80,160}) {
        std::string model=gb<80?"tiny-"+std::to_string(gb)+"G":"Micro-8x8";
        npu::HBM m(gb,model,gb<80);
        assert(!m.allocated());
        m.window(0,4); m.at(3)=42;
        m.window(m.capacity-4,4);
        m.at(0)=2; m.at(1)=3;
        npu::Device chip;
        chip.run({{1,0,0,0,2},{3,4,0,1,1,1,1},{2,0,4,0,4}},m);
        assert(m.at(0)==6 && m.at(3)==0 && chip.cycles==117);
        m.window(0,4); assert(m.at(3)==42);
        assert(m.allocated()==8192);
        reject([&]{m.window(m.capacity-3,4);});
        reject([&]{m.window(UINT64_MAX,2);});
        reject([&]{m.at(4);});
        if(gb<80) reject([&]{npu::HBM invalid(gb,model,false);});
    }
    reject([]{npu::HBM invalid(8,"OpenNPU",true);});
    reject([]{npu::HBM invalid(80,"tiny-2G",true);});
    std::cout<<"PASS 80/160 GB HBM, tiny-2G and tiny-8G VM boundaries\n";
}
