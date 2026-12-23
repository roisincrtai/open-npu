// Estimate device time from actual per-device cycle counts. The process
// labels identify test scenarios. No foundry delay model is assumed.
#include "budget.hpp"
#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <cassert>
#include <string>

static double milliseconds(uint64_t cycles,double ghz) {
    return cycles/(ghz*1e6);
}
int main(int argc,char** argv) try {
    if(argc!=2 && argc!=6)
        throw std::invalid_argument("silicon WORKLOADS [N7_GHz N7_TBps N4_GHz N4_TBps]");
    assert(milliseconds(1000000,1.)==1.);
    for(int node=0;node<2;++node) {
        study::Design design{1,8,node?1.2:.8,node?3.2:2.,400,600,.5};
        if(argc==6) {
            design.ghz=std::stod(argv[2+2*node]);
            design.bandwidth_tb=std::stod(argv[3+2*node]);
        }
        design.validate();
        std::cout<<std::fixed<<std::setprecision(4)<<(node?"4":"7")<<" nm scenario   "
            <<design.ghz<<" GHz   "<<design.bandwidth_tb<<" TB/s   "
            <<design.period_ps()<<" ps   one 8x8 tile peak "<<design.tops()*1000<<" GOPS\n"
            <<"workload,critical_cycles,device_ms,ms_at_75pct_clock,ms_at_125pct_clock\n";
        std::ifstream input(argv[1]);
        size_t rows=0;
        for(std::string line;std::getline(input,line);) {
            if(line.empty() || line[0]=='#') continue;
            std::istringstream row(line);
            std::string name;
            uint64_t cycles;
            if(!(row>>name>>cycles) || !cycles || line.find('-' ,line.find_first_of(" \t"))!=std::string::npos)
                throw std::invalid_argument("bad workload");
            std::cout<<name<<','<<cycles<<','<<milliseconds(cycles,design.ghz)<<','
                     <<milliseconds(cycles,design.ghz*.75)<<','<<milliseconds(cycles,design.ghz*1.25)<<'\n';
            ++rows;
        }
        if(!rows) throw std::runtime_error("missing workload data");
        // Separate unbuilt design. Its roofline must not be used to divide
        // cycle counts for the existing RTL.
        design.clusters=208;
        design.side=64;
        // Alternative design hypothesis: replace each pair of integer lanes
        // by one dense BF16 FMA unit. No sparsity multiplier is applied.
        const double bf16=design.tops()/2;
        const double bytes=2.*(4096+4096*4096)+4.*4096;
        const double intensity=2.*4096*4096/bytes;
        std::cout<<"Study per chip: HBM "<<design.bandwidth_tb<<" TB/s   dense BF16 "
                 <<bf16<<" TFLOP/s ("<<bf16/1000<<" PFLOP/s)   cold 1x4096x4096 ceiling "
                 <<std::min(bf16,intensity*design.bandwidth_tb)<<" TFLOP/s\n"
                 <<"Four independent chips: "<<bf16*4/1000<<" BF16 PFLOP/s   "
                 <<4*design.bandwidth_tb<<" TB/s aggregate local HBM\n";
        std::cout<<"Exploratory 208 x 64x64 array peak "<<design.tops()
                 <<" TOPS, cold GEMM 1x4096x4096 ceiling "<<design.cold_gemm(1,4096,4096)<<" TOPS\n";
    }
} catch(const std::exception& e){ std::cerr<<e.what()<<'\n'; return 1; }
