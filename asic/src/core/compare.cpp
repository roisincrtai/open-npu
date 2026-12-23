#include "schedule.hpp"
#ifdef PROFILE_H
#include "channels.hpp"
#endif
#include "budget.hpp"
#include <iomanip>
#include <iostream>

int main() {
    using namespace study;
#ifdef PROFILE_H
    Design design{208,64,1.2,4,400,600,.5};
    const double gpu_tops=1979, gpu_tb=3.35;
    if (service(0)!=0 || service(4096)!=2 || service(4096,32)!=40 || service(32*128*625)!=768)
        throw std::logic_error("channel striping");
#else
    Design design{64,64,1.2,2,400,600,.5};
    const double gpu_tops=624, gpu_tb=2.039;
#endif
    std::cout << "M,N,K,tiles,active,cycles,compute_us,memory_us,model_us,useful_TOPS,gpu_floor_us\n";
    for (Work w: {Work{1,4096,4096},{32,4096,4096},{512,4096,4096},
                  {3,1024,512},{65,129,33},{1024,4096,4096}}) {
        auto result=schedule(w,design.clusters);
        double compute=result.compute_cycles/(design.ghz*1000);
#ifdef PROFILE_H
        double memory=service(w.bytes())/(design.ghz*1000);
#else
        double memory=w.bytes()/(design.bandwidth_tb*1e6);
#endif
        double latency=std::max(compute,memory);
        double gpu=std::max(w.ops()/(gpu_tops*1e6),w.bytes()/(gpu_tb*1e6));
        std::cout << w.m << ',' << w.n << ',' << w.k << ',' << result.tiles << ','
                  << result.busy << ',' << result.compute_cycles << ',' << std::fixed
                  << std::setprecision(7) << compute << ',' << memory << ',' << latency
                  << ',' << w.ops()/(latency*1e6) << ',' << gpu << '\n';
    }
}
