// Generate a per-build hardware configuration and a periodic issue gate.
// The supported PCI queue stays INT8. The packed product is a second lane.
#include "config.hpp"
#include "hbm.hpp"
#include <numeric>
int main() try {
    cluster::Config cfg;
    npu::HBM memory(cfg.gb,cfg.id.model,true);
    unsigned width=cfg.precision=="1.58"?0:cluster::number("NPU_PRECISION","8",32);
    if(width && (width==2 || (width&(width-1)))) throw std::invalid_argument("precision");
    unsigned total=cfg.active*cfg.cores, on=std::min(total,cfg.cap);
    unsigned unit=std::gcd(on,total);
    unsigned period=total/unit;
    if(period>1024) throw std::invalid_argument("power ratio requires a period over 1024 cycles");
    std::cout<<"module chip_profile (\n"
             <<"    input wire [31:0] tick,\n"
             <<"    output wire ready,\n"
             <<"    output wire [31:0] cores, contexts, packed_bits, hbm_gb, pci, chips, mhz, cap, active\n"
             <<");\n"
             <<"    assign ready = (tick % "<<period<<") < "<<on/unit<<";\n"
             <<"    assign cores = "<<cfg.cores<<";\n"
             <<"    assign contexts = "<<cfg.threads<<";\n"
             <<"    assign packed_bits = "<<width<<";\n"
             <<"    assign hbm_gb = "<<cfg.gb<<";\n"
             <<"    assign pci = "<<cfg.pci<<";\n"
             <<"    assign chips = "<<cfg.chips<<";\n"
             <<"    assign mhz = "<<cfg.mhz<<";\n"
             <<"    assign cap = "<<cfg.cap<<";\n"
             <<"    assign active = "<<cfg.active<<";\n"
             <<"endmodule\n";
} catch(const std::exception& e){ std::cerr<<e.what()<<'\n'; return 1; }
