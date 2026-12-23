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
    std::cout<<source<<"\n";
    // Emit ordinary Verilog object macros for the structural board top.
    auto instance=[](const char* path,unsigned index) {
        std::ifstream file(path);
        if(!file) throw std::runtime_error(path);
        std::ostringstream result;
        for(std::string line;getline(file,line);) {
            for(auto pos=line.find("$i");pos!=std::string::npos;pos=line.find("$i"))
                line.replace(pos,2,std::to_string(index));
            result<<" \\\n    "<<line;
        }
        return result.str();
    };
    auto mux=[](unsigned count,std::string selector,std::string stem) {
        std::string value=stem+std::to_string(count-1);
        while(--count) {
            auto k=std::to_string(count-1);
            value=selector+" == "+k+" ? "+stem+k+" : "+value;
        }
        return value;
    };
    std::cout<<"`define OPENNPU_CONTEXT_BANKS";
    for(unsigned i=0;i<cfg.threads;++i)
        std::cout<<instance("rtl/fpga/context_bank.sv.in",i);
    std::cout<<" \\\n    assign input_byte = "<<mux(cfg.threads,"context_id","read_")<<";\n";
    std::cout<<"`define OPENNPU_CORE_ARRAY";
    for(unsigned i=0;i<cfg.cores;++i)
        std::cout<<" \\\n    logic [3:0] context_"<<i<<";"<<instance("rtl/fpga/core_instance.sv.in",i);
    std::cout<<" \\\n    assign host_q = "<<mux(cfg.cores,"core_id","result_")<<";"
             <<" \\\n    assign led = "<<mux(cfg.cores,"core_id","status_")<<";\n";
    std::cout<<"`define OPENNPU_CONTEXT_SELECT";
    for(unsigned i=0;i<cfg.cores;++i)
        std::cout<<" \\\n    if (change_context && select_"<<i<<") context_"<<i<<" <= next_context;"
                 <<" \\\n    if (reset) context_"<<i<<" <= 0;";
    std::cout<<"\n";
} catch(const std::exception& e){ std::cerr<<e.what()<<'\n'; return 1; }
