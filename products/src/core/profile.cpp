// Generate a per-build hardware configuration and a periodic issue gate.
// The supported PCI queue stays INT8. The packed product is a second lane.
#include "config.hpp"
#include "hbm.hpp"
#include <numeric>
#include <fstream>
#include <sstream>
int main() try {
    cluster::Config cfg;
    npu::HBM memory(cfg.gb,cfg.id.model,true);
    unsigned width=cfg.precision=="1.58"?0:cluster::number("NPU_PRECISION","8",32);
    if(width && width!=3 && (width==2 || (width&(width-1)))) throw std::invalid_argument("precision");
    unsigned total=cfg.active*cfg.cores, on=std::min(total,cfg.cap);
    unsigned unit=std::gcd(on,total);
    unsigned period=total/unit;
    if(period>1024) throw std::invalid_argument("power ratio requires a period over 1024 cycles");
    std::ifstream input("rtl/core/chip_profile.sv.in");
    if(!input) throw std::runtime_error("missing chip profile template");
    std::ostringstream text;
    text<<input.rdbuf();
    auto source=text.str();
    auto fill=[&](const std::string& key,unsigned value) {
        size_t at=0;
        while((at=source.find(key,at))!=std::string::npos)
            source.replace(at,key.size(),std::to_string(value));
    };
    fill("$period",period); fill("$on",on/unit);
    fill("$cores",cfg.cores); fill("$contexts",cfg.threads); fill("$bits",width);
    fill("$gb",cfg.gb); fill("$pci",cfg.pci); fill("$chips",cfg.chips);
    fill("$mhz",cfg.mhz); fill("$cap",cfg.cap); fill("$active",cfg.active);
    if(source.find('$')!=std::string::npos) throw std::runtime_error("unknown profile parameter");
    std::cout<<source;
} catch(const std::exception& e){ std::cerr<<e.what()<<'\n'; return 1; }
